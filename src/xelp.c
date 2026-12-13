/*
 SPDX-License-Identifier: BSD-2-Clause

 @xelp.c - implementation
 		
 @copy Copyright (c) 2005-2026, M. A. Chatterjee
 @author M A Chatterjee <deftio [at] deftio [dot] com>
 
 This file contains implementation for the xelp simple embedded command  interpreter.
 
 @license: 
	Copyright (c) 2005-2026, M. A. Chatterjee <deftio at deftio dot com>
	All rights reserved.

	Redistribution and use in source and binary forms, with or without
	modification, are permitted provided that the following conditions are met:

	* Redistributions of source code must retain the above copyright notice, this
	  list of conditions and the following disclaimer.

	* Redistributions in binary form must reproduce the above copyright notice,
	  this list of conditions and the following disclaimer in the documentation
	  and/or other materials provided with the distribution.

	THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
	AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
	IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
	DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
	FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
	DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
	SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
	CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
	OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
	OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 
 */
#include "xelp.h" 		 

/* xelp.c's own layout signature (see XELP_LAYOUT_SIG in xelp.h), and the
   check at the top of every function that takes an instance.  A console
   whose XelpInit was refused (built with other settings) has mLayout 0, so
   it does nothing and reports XELP_E_LAYOUT instead of writing through
   fields that sit somewhere else in the caller's object. */
#define _XELP_SIG            XELP_LAYOUT_SIG
#define _XELP_BAD(ths)       ((ths)->mLayout != _XELP_SIG)
#define _XELP_CHECK(ths)     { if (_XELP_BAD(ths)) return XELP_E_LAYOUT; }
#define _XELP_CHECK_VOID(ths) { if (_XELP_BAD(ths)) return; }
#ifndef __CC65__   /* cc65 rejects casts in array bounds (see the number checks below) */
typedef char _xelp_check_sig_nonzero[(_XELP_SIG != 0) ? 1 : -1];   /* 0 marks a refused console */
#endif

/* The mode a new or restarted console starts in. */
#if defined(XELP_ENABLE_CLI)
#define _XELP_START_MODE XELP_MODE_CLI
#elif defined(XELP_ENABLE_KEY)
#define _XELP_START_MODE XELP_MODE_KEY
#elif defined(XELP_ENABLE_THR)
#define _XELP_START_MODE XELP_MODE_THR
#else
#define _XELP_START_MODE XELP_MODE_CLI
#endif

/**
local defines (this file only)
 */
/* _xelp_emit() is the one place xelp calls the output callback.  Every
   console output path (XelpOut, XelpPutc, echo, prompt, help, cursor moves,
   redraw) goes through it, so the callback always receives the instance.
   Mute (mOutEnable) and echo (mEchoChar) are separate guards layered on top
   by the callers below. */
static void _xelp_emit(XELP *ths, char c) {
    if (ths->mpfOut) ths->mpfOut(ths, c);
}

/* static version kept separate from public XelpPutc -- the compiler can
   inline this at each call site, saving ~44 bytes vs routing through the
   non-static XelpPutc which must emit a callable symbol. */
static void _xelp_putc(XELP *ths, char c) {
    if (ths->mOutEnable) _xelp_emit(ths, c);
}
#define _PUTC(c)    _xelp_putc(ths, (c))
#define _XOUTC(x,c) _xelp_putc((x), (c))

#ifdef XELP_ENABLE_CLI
#define _LINE_OVERFLOW       1
#define _LINE_SAVED_OVERFLOW 2
#define _LINE_MASKED         4

static int _xelpMaskSelected(const XELP *ths) {
    return ths->mEchoChar != XELP_ECHO_NORMAL && ths->mEchoChar != XELP_ECHO_OFF;
}

static int _xelpEditorVisible(const XELP *ths) {
    return ths->mOutEnable && ths->mEchoChar != XELP_ECHO_OFF &&
           (ths->mEchoChar != XELP_ECHO_NORMAL || !(ths->mLineOver & _LINE_MASKED));
}

static void _xelp_echo(XELP *ths, char c) {
    if (_xelpEditorVisible(ths))
        _xelp_emit(ths, ths->mEchoChar == XELP_ECHO_NORMAL ? c : ths->mEchoChar);
}
#define _ECHO(c)    _xelp_echo(ths, (c))

static void _xelpEraseTail(XELP *ths) {
    if (!_xelpEditorVisible(ths)) return;
    if (ths->mpfBksp) {
        ths->mpfBksp(ths);
    } else {
        _xelp_emit(ths, '\b');
        _xelp_emit(ths, ' ');
        _xelp_emit(ths, '\b');
    }
}
#endif

/* Enter key test for interactive mode — respects XELP_ENTER_CR / XELP_ENTER_LF
   from xelpcfg.h.  Only used in XelpParseKey; script parsing is unaffected. */
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
#define _XELP_IS_ENTER(ch) ((ch) == '\n' || (ch) == '\r')
#elif defined(XELP_ENTER_CR)
#define _XELP_IS_ENTER(ch) ((ch) == '\r')
#else
#define _XELP_IS_ENTER(ch) ((ch) == '\n')
#endif

#if (defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT)) || defined(XELP_ENABLE_ARGV)
/*****************************************
 _xelp_copy() - forward byte copy for separate buffers (a history entry
 into the line, the line into history).  Also safe when dst <= src in the
 same buffer, which is how XelpBuf2Argv uses it.  It never compares
 pointers, so it is portable for buffers in different objects; use
 _xelp_memmove only for shifts inside one buffer.
 */
static void _xelp_copy(char *dst, const char *src, int n) {
    while (n-- > 0) *dst++ = *src++;
}
#endif

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT)
static void _xelp_cursor(XELP *ths, char c) {
    if (_xelpEditorVisible(ths))
        _xelp_emit(ths, c);
}
#define _CURSOR(c)  _xelp_cursor(ths, (c))
/*****************************************
 _xelp_memmove() - overlap-safe byte shift inside the CLI line buffer
 (insert shifts right, delete shifts left).  dst and src must point into
 the same buffer: the dst < src test is only defined there.  For separate
 buffers use _xelp_copy.  n == 0 is a no-op.
 */
static void _xelp_memmove(char *dst, const char *src, int n) {
    if (dst < src) {                   /* shift-left: copy forward  */
        const char *e = src + n;
        while (src < e) *dst++ = *src++;
    } else {                           /* shift-right: copy backward */
        const char *e = src;
        dst += n; src += n;
        while (src > e) *--dst = *--src;
    }
}
#endif

/*****************************************
 _xelpKeyAccum() - key-input accumulator state machine.

 This is separate from the main CLI/script parser (the PSM tokenizer in
 gPSMStates).  The two state machines handle different layers:

   _xelpKeyAccum   → byte layer: assembles raw bytes into keycodes
   gPSMStates/PSM  → token layer: splits a text buffer into commands

 _xelpKeyAccum runs inside XelpParseKey() which feeds one hardware byte
 at a time.  It packs bytes into a XELPKEYCODE (unsigned long, little-endian):

   byte[0] in bits  0-7   (always present)
   byte[1] in bits  8-15  (ESC [ ... sequences)
   byte[2] in bits 16-23
   byte[3] in bits 24-31

 Single chars complete immediately (keycode == the char value).
 ESC is held for CSI ('['), SS3 ('O'), or standalone dispatch with the
 following byte reprocessed once. Long CSI keys drain to their final byte
 without dispatch. An invalid continuation starts a fresh key.

 The PSM tokenizer, by contrast, works on whole buffers submitted via
 XelpParse/XelpParseXB and never sees raw hardware bytes.

 Returns 1 for a dispatchable key, 0 when there is no key yet.
 */
static int _xelpKeyAccum(XELP *ths, char byte, int *reprocess) {
    unsigned char ub = (unsigned char)byte;
    XELPKEYCODE k = ths->mKeyAccum;
    int state = ths->mKeyLen;
    ths->mKeyLen = 0;

    if (state == 1) {                           /* ESC seen */
        if (ub == '[' || ub == 'O') {
            ths->mKeyAccum = k | ((XELPKEYCODE)ub << 8);
            ths->mKeyLen = 2;
            return 0;
        }
        *reprocess = 1;                         /* bare ESC, then this byte */
        return 1;
    }
    if (state == 2 && k == 0x4F1BUL) {          /* SS3: one printable suffix */
        if ((ub >= 'A' && ub <= 'D') || ub == 'H' || ub == 'F') {
            ths->mKeyAccum = 0x5B1BUL | ((XELPKEYCODE)ub << 16);
            return 1;
        }
        if (ub >= 0x20 && ub <= 0x7E) return 0;
    } else if (state >= 2) {                    /* CSI */
        if (ub >= 0x40 && ub <= 0x7E) {         /* final byte */
            if (state == 4) return 0;           /* too long: consumed */
            ths->mKeyAccum = k | ((XELPKEYCODE)ub << (state == 2 ? 16 : 24));
            return 1;
        }
        if (ub >= 0x20 && ub <= 0x3F) {         /* parameter or intermediate */
            if (state == 2) ths->mKeyAccum = k | ((XELPKEYCODE)ub << 16);
            ths->mKeyLen = (char)(state == 2 ? 3 : 4);
            return 0;
        }
    }
    ths->mKeyAccum = ub;                        /* a fresh key */
    if (ub != XELPKEY_ESC) return 1;
    ths->mKeyLen = 1;
    return 0;
}

#if (defined(XELP_ENABLE_HELP) && defined(XELP_ENABLE_KEY)) || \
    (defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT))
/*****************************************
 _xelpCsiFinal() - the identifying byte of a CSI keycode, else 0.  Keycodes
 pack their bytes little-endian, so ESC [ x is 0x00xx5B1B and ESC [ n ~ is
 0x7Enn5B1B: x is a letter (Up is 'A'), n a digit (Delete is '3').  The help
 key names and the editor both look keys up by this one byte.
 */
static char _xelpCsiFinal(XELPKEYCODE k) {
    char c = (char)(k >> 16);
    if ((k & 0xFFFFUL) != 0x5B1BUL) return 0;                       /* ESC [ */
    if ((k >> 24) != (XELPKEYCODE)(c >= 'A' ? 0 : '~')) return 0;   /* x, or n ~ */
    return c;
}
#endif

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT)
/*****************************************
 _xelpSplice() - the one line edit.  Replaces del bytes at a with the n bytes
 at src, redraws, and leaves the cursor just after the new bytes.  Every
 change inside the line is one call:

     insert ch      (mCur,   0, &ch, 1)
     Backspace      (mCur-1, 1, 0,   0)
     Delete         (mCur,   1, 0,   0)
     Ctrl+U         (start,  len, 0, 0)
     history recall (start,  len, 0, 0) then (start, 0, entry, elen)

 The display follows the buffer: back up from the cursor to a, print from a
 to the new end, blank one cell for each byte the line got shorter by, then
 back up over everything past the new cursor.  The caller guarantees
 a <= mCur and that the result fits (see _xelpEditByte and the history
 entries, which are never longer than a line).
 */
static void _xelpSplice(XELP *ths, char *a, int del, const char *src, int n) {
    int tail = (int)(ths->mCmdXB.p - a) - del, k;   /* bytes kept after the edit */
    char *p;
    /* Every byte goes out through _CURSOR or _ECHO, which check visibility
       and the mask for that byte.  A callback can change echo or mute while
       the line is redrawn, and a masked line must never show in clear. */
    for (p = ths->mCur; p > a; p--) _CURSOR('\b');   /* back up to a */
    /* buffer: shift the tail, copy in the new bytes */
    _xelp_memmove(a + n, a + del, tail);
    _xelp_copy(a, src, n);
    ths->mCur = a + n;
    ths->mCmdXB.p = ths->mCur + tail;
    /* display: reprint, blank what the line lost, back up to the cursor */
    for (p = a; p < ths->mCmdXB.p; p++) _ECHO(*p);
    for (k = n; k < del; k++) { _CURSOR(' '); tail++; }
    /* Keep this a plain countdown.  avr-gcc 7.3 with LTO misjudged the reach
       of a short branch in an earlier shape of these two loops, and the
       Arduino AVR sketches failed to link (R_AVR_7_PCREL). */
    while (tail--) _CURSOR('\b');
}
#endif

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
/* replace the whole line with a history entry or the saved draft */
static void _xelpHistReplaceLine(XELP *ths, const char *src, int slen) {
    /* Two steps, so the bytes sent match a user clearing the line and typing
       the entry: blank the old line, then insert the new one. */
    _xelpSplice(ths, ths->mCmdXB.s, (int)(ths->mCmdXB.p - ths->mCmdXB.s), 0, 0);
    _xelpSplice(ths, ths->mCmdXB.s, 0, src, slen);
}

/*****************************************
 _xelpHistSave() - save the line to the history ring.  Called at Enter
 before the line resets.  Skips empty lines, masked lines and a repeat of
 the newest entry.
 */
static void _xelpHistSave(XELP *ths) {
    int len = (int)(ths->mCmdXB.p - ths->mCmdXB.s);
    char *dst;
    if (len <= 0 || _xelpMaskSelected(ths) || (ths->mLineOver & _LINE_MASKED)) return;
    if (ths->mHistCount > 0 && XelpStrEq(ths->mCmdXB.s, len,
            ths->mHistBuf[(ths->mHistWrite ? ths->mHistWrite : XELP_HIST_DEPTH) - 1]) == XELP_S_OK)
        return;
    dst = ths->mHistBuf[ths->mHistWrite];
    _xelp_copy(dst, ths->mCmdXB.s, len);
    dst[len] = 0;
    if (++ths->mHistWrite >= XELP_HIST_DEPTH)   /* compare-and-wrap: no runtime % */
        ths->mHistWrite = 0;
    if (ths->mHistCount < XELP_HIST_DEPTH)
        ths->mHistCount++;
}

/*****************************************
 _xelpHistRecall() - Up (dir -1, older) or Down (dir +1, newer).
 mHistBrowse is -1 when not browsing, else 0 (oldest) .. count-1 (newest).
 The first Up saves the draft and starts one past the newest, so Down
 back to that position restores the draft.
 */
static void _xelpHistRecall(XELP *ths, int dir) {
    int b = ths->mHistBrowse, len;
    if (_xelpMaskSelected(ths) || (ths->mLineOver & _LINE_MASKED)) return;
    if (b < 0) {
        if (dir > 0 || ths->mHistCount == 0) return;   /* only Up starts a browse */
        len = (int)(ths->mCmdXB.p - ths->mCmdXB.s);
        _xelp_copy(ths->mHistSaved, ths->mCmdXB.s, len);
        ths->mHistSavedLen = len;
        /* the saved line keeps its overlong mark */
        ths->mLineOver = (char)((ths->mLineOver & _LINE_OVERFLOW) ? _LINE_SAVED_OVERFLOW : 0);
        b = ths->mHistCount;
    }
    b += dir;
    if (b < 0) return;                                 /* already at the oldest */
    if (b == ths->mHistCount) {                        /* past the newest: the draft */
        ths->mHistBrowse = -1;
        _xelpHistReplaceLine(ths, ths->mHistSaved, ths->mHistSavedLen);
        ths->mLineOver = (char)((ths->mLineOver & _LINE_SAVED_OVERFLOW) ? _LINE_OVERFLOW : 0);
        return;
    }
    ths->mHistBrowse = b;
    /* mHistWrite - mHistCount + b lies in (-DEPTH, DEPTH) */
    b += ths->mHistWrite - ths->mHistCount;
    if (b < 0) b += XELP_HIST_DEPTH;
    _xelpHistReplaceLine(ths, ths->mHistBuf[b], XelpStrLen(ths->mHistBuf[b]));
    ths->mLineOver &= _LINE_SAVED_OVERFLOW;            /* a history entry is complete */
}
#endif /* XELP_ENABLE_CLI && XELP_ENABLE_LINE_EDIT && XELP_ENABLE_HISTORY */

#if defined(XELP_ENABLE_HELP) && defined(XELP_ENABLE_KEY)
/*****************************************
 _xelpKeyName() - print the human-readable name of a keycode in help output
 and return its length in bytes.  Output follows the mute setting.
 */
static int _xelpKeyName(XELP *ths, XELPKEYCODE key) {
    /* three bytes per key: its _xelpCsiFinal byte, then a two-letter name */
    static const char names[] = "AUp" "BDn" "CRt" "DLt" "HHm" "FEn" "3Dl" "2In" "5PU" "6PD";
    const char *p;
    char c = _xelpCsiFinal(key);
    int i, n = 0;
#define _KN_PUT(c) do { _XOUTC(ths, (c)); n++; } while (0)
    if (!XELP_KC_IS_MULTI(key)) { _KN_PUT((char)key); return n; }
    for (p = names; *p; p += 3)             /* c == 0 (not CSI) matches nothing */
        if (*p == c) { _KN_PUT(p[1]); _KN_PUT(p[2]); return n; }
    /* anything else prints as hex: 0x, then at least two digits */
    _KN_PUT('0'); _KN_PUT('x');
    for (i = 28; i >= 0; i -= 4) {
        char nib = (char)((key >> i) & 0xF);
        if (nib || i < 8) _KN_PUT((char)(nib + (nib < 10 ? '0' : 'A' - 10)));
    }
#undef _KN_PUT
    return n;
}
#endif

#if defined(XELP_ENABLE_HELP) && (defined(XELP_ENABLE_CLI) || defined(XELP_ENABLE_KEY))
/*****************************************
 _xelpHelpRow() - finish a help line after a name of len bytes: pad to the
 description column w (capped at XELP_HELP_PAD) plus two spaces, or a tab
 when XELP_HELP_PAD is 0, then the description and LF (TIO-20).
 */
static void _xelpHelpRow(XELP *ths, int len, int w, const char *desc) {
#if XELP_HELP_PAD > 0
    if (w > XELP_HELP_PAD) w = XELP_HELP_PAD;
    len = (len < w ? w - len : 0) + 2;
    while (len--) _PUTC(' ');
#else
    (void)len; (void)w;
    _PUTC('\t');
#endif
    XelpOut(ths, desc, XELP_HELP_MAXSTR);
    _PUTC('\n');
}
#endif

#if defined(XELP_ENABLE_HELP) && defined(XELP_ENABLE_CLI)
#if XELP_HELP_PAD > 0 && XELP_HELP_MAXSTR > 0
/*****************************************
 _xelpHelpLen() - bytes XelpHelp prints for a name, bounded like the print
 */
static int _xelpHelpLen(const char *s) {
    int n = 0;
    while (n < XELP_HELP_MAXSTR && s[n]) n++;
    return n;
}
#define _HELP_LEN(s) _xelpHelpLen(s)
#elif XELP_HELP_PAD > 0
#define _HELP_LEN(s) XelpStrLen(s)
#else
#define _HELP_LEN(s) 0
#endif

/*****************************************
 _xelpHelpCmd() - one CLI help line
 */
static void _xelpHelpCmd(XELP *ths, const char *name, int w, const char *desc) {
    XelpOut(ths, name, XELP_HELP_MAXSTR);
    _xelpHelpRow(ths, _HELP_LEN(name), w, desc);
}
#endif

/*****************************************
 XelpStrLen() - find length of a string in bytes assuming its null terminated
 */
int XelpStrLen (const char* c) {
    int l=0;
    while (*c++ != 0) {
        l++;
    }
    return l;
}

/*****************************************
 _xelpPuts() - send a string to the normal output (err = 0) or the error
 output (err = 1): up to maxlen bytes when maxlen > 0, else to the null.
 XelpOut and XelpErr share it.  The callback is looked up again for every
 byte, because a callback may change or clear it partway through.  With no
 callback the loop stops at once: nothing else runs between bytes, so a
 missing callback cannot come back, and a message with no sink costs nothing.
 */
static void _xelpPuts(XELP *ths, int err, const char *msg, int maxlen) {
	XelpOutFn fn;
	if (!msg) return;
	while (*msg) {
		fn = err ? ths->mpfErr : ths->mpfOut;
		if (!fn) break;
		fn(ths, *msg++);
		if (maxlen > 0 && --maxlen == 0) break;
	}
}

/*****************************************
 XelpOut() - print a string through the normal output (obeys mute).
 */
XELPRESULT XelpOut (XELP *ths, const char* msg, int maxlen)
{
	_XELP_CHECK(ths);
	if (ths->mOutEnable) _xelpPuts(ths, 0, msg, maxlen);
	return XELP_S_OK;
}

/*****************************************
 XelpErr() - print a string to the instance's error channel.
 The error-channel twin of XelpOut (same msg/maxlen rules).  The error
 callback ignores mute, so diagnostics still go out while normal output is
 off.  With no error callback set, XELP_ERR_FALLBACK decides: 0 drops the
 text, 1 sends it through the normal output path (which respects mute).
 The core never calls this itself; it reports through r0.
 */
XELPRESULT XelpErr (XELP *ths, const char* msg, int maxlen)
{
	_XELP_CHECK(ths);
#if XELP_ERR_FALLBACK
	if (!ths->mpfErr) return XelpOut(ths, msg, maxlen);
#endif
	_xelpPuts(ths, 1, msg, maxlen);
	return XELP_S_OK;
}

XELPRESULT XelpPutc(XELP *ths, char c)
{
	_XELP_CHECK(ths);
	_xelp_putc(ths, c);  /* reuse static version to avoid code duplication */
	return XELP_S_OK;
}

/*****************************************
 XelpCopy() - copy an instance and rebase its self-pointers onto dst.
 The only pointers into the instance's own storage are mCmdXB (s, p, e)
 and mCur; everything else is copied by value (see xelp.h).

 No memcpy, on purpose: xelp has no library dependencies, so it never
 touches the programmer's link line.  Assigning the struct (*dst = *src)
 makes compilers emit a memcpy call even with -ffreestanding, so this is
 an explicit byte loop, and `make symcheck` proves no compiler turns it
 back into a library call.
 */
XELPRESULT XelpCopyLayout(XELP *dst, const XELP *src, unsigned int layout)
{
	char *d;
	const char *s;
	int i;

	if (layout != _XELP_SIG) {     /* the caller's XELP is not ours: dst may be smaller */
		dst->mLayout = 0;          /* first member: inside dst whatever its layout */
		return XELP_E_LAYOUT;
	}
	_XELP_CHECK(src);              /* src was never initialized, or was refused */
	if (dst == src) return XELP_S_OK;
	d = (char *)dst;
	s = (const char *)src;
	i = (int)sizeof(XELP);
	while (i--)
		*d++ = *s++;
#ifdef XELP_ENABLE_CLI
	dst->mCmdXB.s = dst->mCmdMsgBuf + (src->mCmdXB.s - src->mCmdMsgBuf);
	dst->mCmdXB.p = dst->mCmdMsgBuf + (src->mCmdXB.p - src->mCmdMsgBuf);
	dst->mCmdXB.e = dst->mCmdMsgBuf + (src->mCmdXB.e - src->mCmdMsgBuf);
#ifdef XELP_ENABLE_LINE_EDIT
	dst->mCur     = dst->mCmdMsgBuf + (src->mCur     - src->mCmdMsgBuf);
#endif
#endif
	return XELP_S_OK;
}

#ifdef XELP_ENABLE_CLI
static void _xelpResetLine(XELP *ths) {
    XELP_XB_TOP(ths->mCmdXB);
    ths->mLineOver = 0;
#ifdef XELP_ENABLE_LINE_EDIT
    ths->mCur = ths->mCmdXB.s;
#endif
#ifdef XELP_ENABLE_HISTORY
    ths->mHistBrowse = -1;
    ths->mHistSavedLen = 0;
#endif
}

#endif

/* Cancel pending input: the line (CLI), the key decoder and CR/LF state.
   XelpDiscardInput and XelpRestart share it. */
static void _xelpDiscard(XELP *ths) {
#ifdef XELP_ENABLE_CLI
	_xelpResetLine(ths);
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
	ths->mLastWasCR = 0;
#endif
#endif
	ths->mKeyAccum = 0;
	ths->mKeyLen = 0;
}

#ifdef XELP_ENABLE_CLI
/*****************************************
 XelpDiscardInput() - silently cancel pending interactive input (see xelp.h).
 */
void XelpDiscardInput(XELP *ths)
{
	_XELP_CHECK_VOID(ths);
	_xelpDiscard(ths);
}
#endif

/*****************************************
 XelpRestart() - start a new session, keeping the configuration (see xelp.h).
 The rule: what the remote user can change from the keyboard is reset,
 what only the application's code can set is kept.  A mask is the
 exception the other way: the application sets it, but for one line, and
 a session that ends mid-password must not leave it on for the next user.
 */
XELPRESULT XelpRestart(XELP *ths)
{
	int i;
	_XELP_CHECK(ths);
	_xelpDiscard(ths);
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_HISTORY)
	ths->mHistWrite = 0;
	ths->mHistCount = 0;
#endif
	if (ths->mEchoChar != XELP_ECHO_OFF)
		ths->mEchoChar = XELP_ECHO_NORMAL;
	for (i = 0; i < XELP_REGS_SZ; i++)
		ths->mR[i] = 0;
	if (ths->mCurMode != _XELP_START_MODE) {
		ths->mCurMode = _XELP_START_MODE;
		if (ths->mpfEditModeChg)
			ths->mpfEditModeChg(ths, ths->mCurMode);
	}
	return XELP_S_OK;
}

/*****************************************
 XelpPrompt() - print the prompt the way Enter does (see xelp.h).
 _xelpHandleEnter calls it too, so there is one rule for when it prints.
 */
XELPRESULT XelpPrompt(XELP *ths)
{
	_XELP_CHECK(ths);
#if defined(XELP_ENABLE_CLI) && defined(XELP_CLI_PROMPT)
	if (ths->mCurMode == XELP_MODE_CLI)
		XelpOut(ths, ths->mpPrompt, -1);	/* 0 prints nothing (TIO-21) */
#endif
	return XELP_S_OK;
}
/******************************************
 XelpHelp() - print out help strings for functions
 see xelpcfg.h for setting or overriding
 XELP_HELP_ABT_STR, XELP_HELP_KEY_STR, XELP_HELP_CLI_STR
 */
#ifdef XELP_ENABLE_HELP
XELPRESULT XelpHelp(XELP* ths)
{
#ifdef XELP_ENABLE_KEY
	const XELPKeyFuncMapEntry *e;
	int pass;
	char mute;
#endif
#ifdef XELP_ENABLE_CLI
	const XELPCLIFuncMapEntry *s;
	int builtin = 0;
#endif
	int w = 0, n;   /* w: the longest name in a section; the row caps it (TIO-20) */

	_XELP_CHECK(ths);
	XelpOut(ths,XELP_HELP_ABT_STR,XELP_HELP_MAXSTR);
#ifdef XELP_ENABLE_KEY
	e = ths->mpKeyModeFuncs;
	if (e && e->mFunPtr) {
		XelpOut(ths,XELP_HELP_KEY_STR,XELP_HELP_MAXSTR);
		/* pass 0 measures the names with output muted (skipped when
		   XELP_HELP_PAD is 0), pass 1 prints them with the caller's setting */
		mute = ths->mOutEnable;
		for (pass = XELP_HELP_PAD > 0 ? 0 : 1; pass < 2; pass++) {
			ths->mOutEnable = pass ? mute : 0;
			for (e = ths->mpKeyModeFuncs; e->mFunPtr; e++) {
				n = _xelpKeyName(ths, e->mKey);
				if (!pass) { if (n > w) w = n; }
				else _xelpHelpRow(ths, n, w, e->mpHelpString);
			}
		}
	}
	w = 0;
#endif
#ifdef XELP_ENABLE_CLI
#ifdef XELP_HELP_CMD
	/* list the built-in help command too, unless the table has its own */
	builtin = 1;
#endif
	for (s = ths->mpCLIModeFuncs; s && s->mFunPtr; s++) {
		if (!s->mpCmd) continue;           /* nameless entry: skipped, as in dispatch */
#ifdef XELP_HELP_CMD
		if (XelpStrEq(XELP_HELP_CMD, XelpStrLen(XELP_HELP_CMD), s->mpCmd) == XELP_S_OK)
			builtin = 0;
#endif
		if ((n = _HELP_LEN(s->mpCmd)) > w) w = n;
	}
#ifdef XELP_HELP_CMD
	if (builtin && (n = _HELP_LEN(XELP_HELP_CMD)) > w) w = n;
#endif
	s = ths->mpCLIModeFuncs;
	if ((s && s->mFunPtr) || builtin) {
		XelpOut(ths,XELP_HELP_CLI_STR,XELP_HELP_MAXSTR);
		for (; s && s->mFunPtr; s++)
			if (s->mpCmd)                  /* nameless entry: skipped, as in dispatch */
				_xelpHelpCmd(ths, s->mpCmd, w, s->mpHelpString);
#ifdef XELP_HELP_CMD
		if (builtin)
			_xelpHelpCmd(ths, XELP_HELP_CMD, w, XELP_HELP_CMD_STR);
#endif
	}
#endif
	(void)w; (void)n;   /* a THR-only build lists no sections */
	return XELP_S_OK;
}
#endif
/*****************************************
 XelpInit() - initialize an instance (see xelp.h).
 The caller passes its own XELP_LAYOUT_SIG through the XelpInit macro.  On a
 mismatch nothing but mLayout (the first member, inside the caller's object
 whatever its layout) is written.

 The zeroing is a byte loop rather than "= {0}" or memset: no library calls
 (see XelpCopy), and it also clears instances that were not statically
 allocated.
 */
XELPRESULT XelpInitLayout(XELP *ths, const char *pAboutMsg, unsigned int layout)
{
	int i;
	char *p;

	if (layout != _XELP_SIG) {
		ths->mLayout = 0;
		return XELP_E_LAYOUT;
	}
	i = (int)sizeof(XELP);
	p = (char *)ths;
	while (i--)
		*p++ = 0;

	ths->mLayout = _XELP_SIG;
	ths->mOutEnable = 1;
	ths->mpAboutMsg = pAboutMsg;
	ths->mCurMode = _XELP_START_MODE;
#ifdef XELP_ENABLE_CLI
	/* mCmdXB and mCmdMsgBuf exist only with XELP_ENABLE_CLI (see xelp.h) */
	XELP_XB_INIT(ths->mCmdXB,ths->mCmdMsgBuf,XELP_CMDBUFSZ-1);
#ifdef XELP_CLI_PROMPT
	ths->mpPrompt = XELP_CLI_PROMPT;	/* the default; set per instance with XELP_SET_VAL_CLI_PROMPT (TIO-21) */
#endif
#endif
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT)
	ths->mCur = ths->mCmdXB.s;
#endif
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_HISTORY)
	ths->mHistBrowse = -1;
#endif
	/* All other fields, including every callback pointer, were zeroed by the loop above. */
	return XELP_S_OK;
}

/* The functions behind the XelpInit and XelpCopy macros (xelp.h), for code
   that takes their address.  They cannot see the caller's layout, so they
   pass the library's own. */
#undef XelpInit
#undef XelpCopy
XELPRESULT XelpInit(XELP *ths, const char *pAboutMsg)
{
	return XelpInitLayout(ths, pAboutMsg, _XELP_SIG);
}
XELPRESULT XelpCopy(XELP *dst, const XELP *src)
{
	return XelpCopyLayout(dst, src, _XELP_SIG);
}
/********************************************************
 XelpStrEq2 (pbuf, pend, cmd)
  Compare a pointer-pair buffer [pbuf..pend) to a null-terminated string cmd.
  This is the primary comparison function; XelpStrEq is a thin wrapper.
 */
#ifdef XELP_ENABLE_CLI
XELPRESULT XelpStrEq2 (const char* pbuf, const char* pend, const char *cmd)
{
	while(pbuf<pend){
		if (*cmd == 0)
			return XELP_S_NOTFOUND;
		if (*pbuf++ != *cmd++)
			return XELP_S_NOTFOUND;
	}
	if (*cmd != 0)
		return XELP_S_NOTFOUND;
	return XELP_S_OK;
}
/****************************
 XelpStrEq() : length-based wrapper around XelpStrEq2.
 cmd is assumed to be 0 terminated e.g. "mycommand" === mycommand\0
*/
XELPRESULT XelpStrEq (const char* pbuf, int blen, const char *cmd)
{
	return XelpStrEq2(pbuf, pbuf + blen, cmd);
}
/********************************************************
 XelpBufCmp() : test if 2 buffers have byte for byte equality.  Used for finding if tokens match commands or labels
 The buffers are specified by their start and end pointers [as .. ae] and [bs .. be]
 cmpType: (comparison type)
 XELP_CMP_TYPE_BUF : both buffers are only tested for byte for byte comparison by length (\0 is not treated as end-of-buf)
 XELP_CMP_TYPE_A0  : buffer as..ae also treats \0 as a end of buffer 
 XELP_CMP_TYPE_A0B0  : if either buffer has \0 that is treated as the end of the buffer in addition to reaching the end ptr

 returns XELP_S_OK if they are equal else XELP_S_NOTFOUND 
 
*/
XELPRESULT XelpBufCmp (const char *as, const char *ae, const char *bs, const char *be, int cmpType) 
{
    while ((as < ae) && (bs < be) ) {
        if (*as != *bs)
            return XELP_S_NOTFOUND;

        if (cmpType == XELP_CMP_TYPE_A0) {
            if (*as == 0) {ae = as+1;}
        }

        if (cmpType == XELP_CMP_TYPE_A0B0) {
            if (*as == 0) {ae = as+1;}
            if (*bs == 0) {be = bs+1;}
        }
        
        as++;
        bs++;
    }
    if ((as == ae) && (bs == be)) /* both ptrs shoud be at end of buf now (includes null term case if applicable) */
        return XELP_S_OK;

    return XELP_S_NOTFOUND; 
}
/********************************************************
 XelpFindTok() : find a matching token in a buffer.  The buffer is a XelpBuf, the token is passed as 
    ptr to its beginning and a ptr to one position beyond its end 
 
 srchType: 
 XELP_TOK_ONLY  : find the next token (if any) that matches the supplied token
 XELP_TOK_LINE  : find the next token that matches the supplied token, but only if its the first token of the line.
 if successful returns XELP_S_OK and x->p points to the position _just_after_ the found token.
 else returns XELP_S_NOTFOUND and (x->p) == (x->e)

*/

XELPRESULT XelpFindTok(XelpBuf *x, const char *t0s, const char *t0e, int srchType) 
{
    XelpBuf tok;
    
    while (XELP_S_OK == XelpTokLineXB(x,&tok,srchType)) {
        if (XELP_S_OK == XelpBufCmp(t0s,t0e,tok.s,tok.p,XELP_CMP_TYPE_BUF))
            return XELP_S_OK;
    }
    return XELP_S_NOTFOUND;
}
#endif
/********************************************************
XELPRESULT XelpExecKC(char)  : (execute key-command)

Attempts to execute first matching single-key command.  
the key value is passed to the command as an int

This is used in KEY (menu driven) mode or can be called from any C function.  

e.g.
XelpExecKC(myInstance,'a');  // execute the single key command 'a' if it exists

*/
#ifdef XELP_ENABLE_KEY
XELPRESULT XelpExecKC(XELP* ths, XELPKEYCODE key) {
	const XELPKeyFuncMapEntry *p;
	_XELP_CHECK(ths);
	p = ths->mpKeyModeFuncs;
    if (p)
    {
        while (p->mFunPtr) {
            if (p->mKey == key)			{
                ths->mR[0] = p->mFunPtr(ths, key);
                return ths->mR[0];
            }
            p++;
        }
    }
    if (ths->mpfDefKey) {
        ths->mR[0] = ths->mpfDefKey(ths, key);
    } else {
        ths->mR[0] = XELP_S_NOTFOUND;
    }
    return ths->mR[0];
}
#endif

#ifdef XELP_ENABLE_CLI
/*****************************/
/* machine generated section */
/**
 begin parser state machine model.
 */
#define _EF_TS     (0x01) /* set token 0 start (1st token from buf start) */
#define _EF_TE     (0x02) /* set token 0 end */
#define _EF_LE     (0x04) /* set line end */

#define _PS_SEEK   (0x00)  /* seek next token0 */
#define _PS_ESCA   (0x01)  /* esc sequence */
#define _PS_TOK0   (0x02)  /* token0 (the command / opterator)*/
#define _PS_CMNT   (0x03)  /* single-line comment */
#define _PS_SEOL   (0x04)  /* seek end-of-line */
#define _PS_QUOT   (0x05)  /* quoted string */
#define _PS_QESC   (0x06)  /* quoted esc char */
#define _PS_QEND   (0x07)  /* quoted end */
#define _PS_PREV   (0x08)  /* use previous state (spec case) */
#define _PS_EOS    (0xff)  /* end of table.  actually never used */

/* Each entry is two bytes: the character to match (0 matches anything and
   ends every state's list), then the exec flags in the high nibble over the
   next state in the low one.  _PSM() builds an entry.  gPSMJumpTable holds
   the byte offset where each state's list starts. */
#define _PSM(ch, flags, next)  (ch), (char)(((flags) << 4) | (next))
static const char gPSMStates[62]= {
/* _PS_SEEK */ _PSM(' ',          0,               _PS_SEEK), /* space is token separator                        */
/* _PS_SEEK */ _PSM('\t',         0,               _PS_SEEK), /* tab is also token sep                           */
/* _PS_SEEK */ _PSM('\n',         0,               _PS_SEEK), /* newline is token sep                            */
/* _PS_SEEK */ _PSM(';',          0,               _PS_SEEK), /* ; with no token started, nothing to end         */
/* _PS_SEEK */ _PSM(XELP_CLI_ESC, 0,               _PS_ESCA), /* enter CLI escape mode                           */
/* _PS_SEEK */ _PSM('#',          0,               _PS_CMNT), /* enter single line comment                       */
/* _PS_SEEK */ _PSM('\"',         _EF_TS,          _PS_QUOT), /* enter quoted string token                       */
/* _PS_SEEK */ _PSM(0,            _EF_TS,          _PS_TOK0), /* anything else starts the token                  */
/* _PS_ESCA */ _PSM(0,            0,               _PS_PREV), /* any char returns to the previous state          */
/* _PS_TOK0 */ _PSM(' ',          _EF_TE,          _PS_SEOL), /* end of 1st token                                */
/* _PS_TOK0 */ _PSM('\t',         _EF_TE,          _PS_SEOL), /* end of 1st token                                */
/* _PS_TOK0 */ _PSM('#',          _EF_TE | _EF_LE, _PS_CMNT), /* comment ends the token and the line             */
/* _PS_TOK0 */ _PSM(';',          _EF_TE | _EF_LE, _PS_SEEK), /* terminator ends the token and the line          */
/* _PS_TOK0 */ _PSM('\n',         _EF_TE | _EF_LE, _PS_SEEK), /* newline ends the token and the line             */
/* _PS_TOK0 */ _PSM(0,            0,               _PS_TOK0), /* keep adding to token                            */
/* _PS_CMNT */ _PSM('\n',         0,               _PS_SEEK), /* end of line terminates comment                  */
/* _PS_CMNT */ _PSM(0,            0,               _PS_CMNT), /* keep eating chars until eol reached             */
/* _PS_SEOL */ _PSM(';',          _EF_LE,          _PS_SEEK), /* end of statement reached                        */
/* _PS_SEOL */ _PSM('\n',         _EF_LE,          _PS_SEEK), /* end of line reached                             */
/* _PS_SEOL */ _PSM('#',          _EF_LE,          _PS_CMNT), /* comment start                                   */
/* _PS_SEOL */ _PSM(XELP_CLI_ESC, 0,               _PS_ESCA), /* esc char -- skip next char                      */
/* _PS_SEOL */ _PSM('\"',         0,               _PS_QUOT), /* enter quoted str (own escape and exit states)   */
/* _PS_SEOL */ _PSM(0,            0,               _PS_SEOL), /* keep seeking EOL                                */
/* _PS_QUOT */ _PSM('\"',         0,               _PS_QEND), /* closing quote: QEND looks at the next char      */
/* _PS_QUOT */ _PSM(XELP_QUO_ESC, 0,               _PS_QESC), /* handle esc inside quoted str                    */
/* _PS_QUOT */ _PSM(0,            0,               _PS_QUOT), /* keep going thru quoted string                   */
/* _PS_QESC */ _PSM(0,            0,               _PS_QUOT), /* skip over next char (esc'd)                     */
/* _PS_QEND */ _PSM('#',          _EF_TE | _EF_LE, _PS_CMNT), /* exit quote in to comment                        */
/* _PS_QEND */ _PSM(';',          _EF_TE | _EF_LE, _PS_SEEK), /* exit quote with terminal                        */
/* _PS_QEND */ _PSM('\n',         _EF_TE | _EF_LE, _PS_SEEK), /* exit quote at end of line                       */
/* _PS_QEND */ _PSM(0,            _EF_TE,          _PS_SEOL), /* exit quote                                      */
};

static unsigned char const gPSMJumpTable[8]= {
  0 /* _PS_SEEK */,
 16 /* _PS_ESCA */,
 18 /* _PS_TOK0 */,
 30 /* _PS_CMNT */,
 34 /* _PS_SEOL */,
 46 /* _PS_QUOT */,
 52 /* _PS_QESC */,
 54 /* _PS_QEND */
};

/********************************************************
  XelpTokLineXB(buf, output, srch) - main tokenizer - handles whitespaces, linefeeds, comments, quoted strings

  if srchType == XELP_TOK_ONLY ==> looks for next token starting from position buf->p.  
  if srchType == XELP_TOK_LINE ==> looks for entire line with tok(s,p,e)  returning (tok0 start, tok0 end, end of line) 

 */
XELPRESULT XelpTokLineXB (XelpBuf *buf, XelpBuf *tok, int srchType) {
 	const char *s;		 /*parser state ptr */
	char cs=_PS_SEEK,prev=_PS_SEEK,tmp,fl;   
	int tm=1; /*  (token mode) allows capture of t0e, t0s only for first token seen */

    if ((buf->p) >= (buf->e)) {  return XELP_S_NOTFOUND; }

    /* Give the output a defined value on every path.  The state table always
       marks a token start before it reports a token end or line end, but
       compilers cannot see that through the table, and GCC -O3 (ARM) and
       avr-gcc warn that tok may be used uninitialized in the caller. */
    tok->s = tok->p = tok->e = buf->p;

	while ((buf->p) < (buf->e)) {
		s = gPSMStates+(int)(gPSMJumpTable[(unsigned int)cs]); /* index in to state array quickly */
		/* Loops until a match: every state ends with a default (0) entry. */
		while (*s && *(buf->p) != *s)
			s += 2;
		fl = (char)((unsigned char)s[1] >> 4);           /* exec flags: high nibble */
		if (tm) {
			if (fl & _EF_TS) { tok->s = (buf->p); }
			if (fl & _EF_TE) { tok->p = (buf->p);
				if (XELP_TOK_ONLY == srchType) { tok->e = buf->e; return XELP_S_OK; }
				tm = 0;
			}
		}
		if (fl & _EF_LE) { tok->e = (buf->p); return XELP_S_OK; }
		tmp = cs;
		cs = (char)(s[1] & 0x0F);                        /* next state: low nibble */
		if (cs == _PS_PREV) cs = prev;
		prev = tmp; 
		/* end of parser state update */

		(buf->p)++; /* advance char ptr */
	}
    /* Buffer exhausted before a token was completed.  If tok->s was never
       assigned (_EF_TS never fired) we must return NOTFOUND — otherwise the
       caller would use the uninitialised tok->s pointer, causing a SEGV in
       XelpStrEq during command dispatch.  States where _EF_TS has not fired:
         _PS_SEEK  – still looking for a token
         _PS_CMNT  – inside a comment (no token started)
         _PS_ESCA  – consumed a CLI escape char at end-of-buffer
       Bug found by libFuzzer: input " ` \n" (backtick = XELP_CLI_ESC) left
       the tokeniser in _PS_ESCA at EOB, returning OK with garbage tok->s. */
    if (tm && (cs == _PS_SEEK || cs == _PS_CMNT || cs == _PS_ESCA))
        return XELP_S_NOTFOUND;
    if (tm)
        tok->p  = buf->p;
    tok->e  = buf->p;

    return XELP_S_OK;
    
}

/********************************************************
 XelpParseXB() parse buffer and execute commands 
 */

XELPRESULT XelpParseXB (XELP* ths, XelpBuf *args) {
	XelpBuf line;
	const XELPCLIFuncMapEntry *f;
	int matched;

	_XELP_CHECK(ths);
	while (XELP_S_OK ==  XelpTokLineXB(args,&line,XELP_TOK_LINE) ) { /* for each logical line */
		/* Lookup is separate from the result: whether a name matched decides
		   what runs next, never the value a handler returned.  A matched
		   handler's XELP_E_CMDNOTFOUND stays in r0 and goes no further. */
		matched = 0;
		f = ths->mpCLIModeFuncs;
		if (f) {
			for (; f->mFunPtr; f++) {          /* one stop rule: null function ends the table */
				if (f->mpCmd && XELP_S_OK == XelpStrEq2(line.s,line.p,f->mpCmd)) {
					ths->mR[0] = f->mFunPtr(ths, line.s,(int)(line.e-line.s));
					matched = 1;
					break;
				}
			}
		}
#if defined(XELP_ENABLE_HELP) && defined(XELP_HELP_CMD)
		/* built-in help: only when the table has no entry of that name */
		if (!matched && XELP_S_OK == XelpStrEq2(line.s,line.p,XELP_HELP_CMD)) {
			ths->mR[0] = XelpHelp(ths);
			matched = 1;
		}
#endif
		if (!matched) {
			ths->mR[0] = (ths->mpfDefCLI)
				? ths->mpfDefCLI(ths, line.s,(int)(line.e-line.s))
				: XELP_E_CMDNOTFOUND;
		}
	}
	return XELP_S_OK;
}
XELPRESULT XelpParse 		(XELP *ths, const char *buf, int blen)
{
    XelpBuf args;
    XELP_XB_INIT(args,(char*)buf,blen); /* const discard is safe: tokenizer only reads */
    return XelpParseXB(ths,&args);
}
/********************************************************
 XelpTokN() find the nth token (if it exists) - useful for parsing arguments

 XelpTokN finds the nth token (starting from the current buffer position buf->p);
 note: tok has last successfully found token regardless of result (check return value == XELP_S_OK)
 buf.p is pointing to position just after nth token.

 */
XELPRESULT XelpTokN (XelpBuf *buf, int n, XelpBuf *tok)
{
    XELPRESULT r;
    buf->p = buf->s;
    do {
        r = XelpTokLineXB(buf,tok,XELP_TOK_ONLY);
        if (XELP_S_OK != r) {
            tok->p = tok->s;
            tok->e = tok->s;
            break;
        }
    }while (n--);
    
    return r;
}

/********************************************************
 XelpNumToks() find the number of tokens in a buffer.

 */

XELPRESULT XelpNumToks (XelpBuf *b, int *n)
{
    XelpBuf t;
    *n=0;
    while (XELP_S_OK == XelpTokLineXB(b,&t,XELP_TOK_ONLY))
        (*n)++;

    return XELP_S_OK;
}

/********************************************************
 XelpArgs -- sequential argument iterator.
 See xelp.h for API documentation.
 */

XELPRESULT XelpArgsInit (XelpArgs *a, const char *args, int len)
{
    XELP_XB_INIT(a->buf, (char*)args, len);
    return XELP_S_OK;
}

XELPRESULT XelpNextTok (XelpArgs *a, XelpBuf *tok)
{
    /* The tokenizer writes straight into the caller's buffer.  Copying a
       local XelpBuf with *tok = t made GCC emit memcpy at -Os on RISC-V and
       MSP430, even with -ffreestanding. */
    XelpBuf t;
    XELPRESULT r = XelpTokLineXB(&a->buf, tok ? tok : &t, XELP_TOK_ONLY);
    if (r != XELP_S_OK && tok) { tok->s = 0; tok->p = 0; }
    return r;
}

XELPRESULT XelpNextNum (XelpArgs *a, XELPNUM *val)
{
    XelpBuf tok;
    XELPRESULT r = XelpNextTok(a, &tok);
    if (r != XELP_S_OK) return r;
    return XelpStrToNum(tok.s, (int)(tok.p - tok.s), val);
}

XELPRESULT XelpArgCount (XelpArgs *a, int *n)
{
    XelpBuf save;
    XELP_XB_COPY(a->buf, save);
    XELP_XB_TOP(a->buf);
    XelpNumToks(&a->buf, n);
    XELP_XB_COPY(save, a->buf);
    return XELP_S_OK;
}

/********************************************************
 XelpArgNum() - get the Nth argument as a signed number (random access).
 Arg 0 is the command name. Returns XELP_E_ERR if arg N doesn't exist
 or is not a valid number.
 */
XELPRESULT XelpArgNum (const char *args, int len, int n, XELPNUM *val)
{
    XelpBuf b, tok;
    XELP_XB_INIT(b, (char*)args, len);
    if (XelpTokN(&b, n, &tok) != XELP_S_OK) return XELP_E_ERR;
    return XelpStrToNum(tok.s, (int)(tok.p - tok.s), val);
}

/********************************************************
 XelpArgStr() - get the Nth argument as a string span (random access).
 Sets *s to start of token and *slen to its length.
 Token is NOT null-terminated (buffer is not modified).
 Returns XELP_E_ERR if arg N doesn't exist.
 */
XELPRESULT XelpArgStr (const char *args, int len, int n,
                       const char **s, int *slen)
{
    XelpBuf b, tok;
    XELP_XB_INIT(b, (char*)args, len);
    if (XelpTokN(&b, n, &tok) != XELP_S_OK) return XELP_E_ERR;
    *s = tok.s;
    *slen = (int)(tok.p - tok.s);
    return XELP_S_OK;
}

#endif /* XELP_ENABLE_CLI */

#ifdef XELP_ENABLE_ARGV
/********************************************************
 XelpBuf2Argv() - tokenize args into argc/argv using mArgvBuf as scratch.
 Strips quotes, processes escape sequences, null-terminates each token.
 argv[0] = command name per argc/argv convention.
 Returns XELP_E_ERR if input exceeds scratch buffer or too many args.
 args may be a token from an earlier call (it then lies inside mArgvBuf);
 the new tokens replace the old ones.
 */
XELPRESULT XelpBuf2Argv(XELP *ths, const char *args, int len,
                         int *argc, const char **argv, int maxargs)
{
    char *r, *w, *end, c;
    int ac = 0, q, stop;

    *argc = 0;
    _XELP_CHECK(ths);
    r = ths->mArgvBuf;
    w = r;
    if (len <= 0) return XELP_S_OK;
    if (len >= XELP_ARGVBUFSZ) return XELP_E_ERR;    /* tokens and nulls fit in len + 1 */

    /* Copy the line to the start of the scratch buffer, then decode it in
       place: w (write) never passes r (read).  args may itself point into
       mArgvBuf, a token from an earlier call, and a forward copy to the
       start of the buffer is safe for that overlap. */
    _xelp_copy(r, args, len);
    end = r + len;

    for (;;) {
        while (r < end && (*r == ' ' || *r == '\t')) r++;
        if (r >= end || *r == ';' || *r == '\n' || *r == '#') break;
        if (ac >= maxargs) return XELP_E_ERR;
        argv[ac++] = w;
        q = (*r == '"');
        r += q;
        while (r < end) {                             /* decode one token */
            c = *r;
            if (q) {
                r++;
                if (c == '"') break;                  /* closing quote */
                if (c == XELP_QUO_ESC && r < end) {   /* \x: mapped, else itself */
                    const char *m = XELP_ESC_MAP;
                    c = *r++;
                    while (*m) { if (c == m[0]) { c = m[1]; break; } m += 2; }
                }
            } else {
                if (c == ' ' || c == '\t' ||           /* separator: leave it for the */
                    c == ';' || c == '\n' || c == '#') break;   /* outer loop */
                r++;
                if (c == XELP_CLI_ESC) { if (r >= end) break; c = *r++; }
            }
            *w++ = c;
        }
        /* The token's null can land on the separator just read (w == r when
           nothing in the token was quoted or escaped).  Decide whether the
           line ends here before it is overwritten, then step past it. */
        stop = !q && r < end && (*r == ';' || *r == '\n' || *r == '#');
        *w++ = '\0';
        if (stop) break;
        if (r < w) r = w;
    }
    *argc = ac;
    return XELP_S_OK;
}

/********************************************************
 XelpArgvNum() - get argv[n] as a signed number.
 Returns XELP_E_ERR if n is out of range or not a valid number.
 */
XELPRESULT XelpArgvNum(const char **argv, int argc, int n, XELPNUM *val)
{
    if (n < 0 || n >= argc) return XELP_E_ERR;
    return XelpStrToNum(argv[n], XelpStrLen(argv[n]), val);
}

/********************************************************
 XelpArgvStr() - get argv[n] as a string pointer and length.
 Returns XELP_E_ERR if n is out of range.
 */
XELPRESULT XelpArgvStr(const char **argv, int argc, int n, const char **s, int *slen)
{
    if (n < 0 || n >= argc) return XELP_E_ERR;
    *s = argv[n];
    *slen = XelpStrLen(argv[n]);
    return XELP_S_OK;
}
#endif /* XELP_ENABLE_ARGV */

/********************************************************
	XelpParseKey() 
	live command line handling. 
	first looks for mode switch commans (single-key --> cli ---> thru)
	then if in single-key mode looks up single key.
	then if in command mode looks for <ENTER> and the attempts to parse current buffer.

*/
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT)
/* Editor actions for multi-byte keys, as flags.  Testing bits rather than
   comparing values keeps GCC from building a jump table, which would need
   a runtime helper (__gnu_thumb1_case_*) on Cortex-M0. */
#define _A_MOVE  1    /* move the cursor            */
#define _A_BACK  2    /* toward the start, or older */
#define _A_ALL   4    /* to the boundary            */
#define _A_HIST  8    /* history recall             */
#define _A_DEL   16   /* forward delete             */
/*****************************************
 _xelpEditAct() - the editor action for a decoded key, 0 for none.  Home and
 End also arrive as ESC [ 1 ~ / ESC [ 7 ~ and ESC [ 4 ~ / ESC [ 8 ~ (xterm,
 rxvt); SS3 keys arrive already as ESC [ x.
 */
static int _xelpEditAct(XELPKEYCODE k) {
    static const char map[] = {         /* _xelpCsiFinal byte, action */
        'D', _A_MOVE | _A_BACK,           /* Left   */
        'C', _A_MOVE,                     /* Right  */
        'H', _A_MOVE | _A_BACK | _A_ALL,  /* Home   */
        '1', _A_MOVE | _A_BACK | _A_ALL,
        '7', _A_MOVE | _A_BACK | _A_ALL,
        'F', _A_MOVE | _A_ALL,            /* End    */
        '4', _A_MOVE | _A_ALL,
        '8', _A_MOVE | _A_ALL,
        '3', _A_DEL,                      /* Delete */
        'A', _A_HIST | _A_BACK,           /* Up     */
        'B', _A_HIST,                     /* Down   */
        0 };
    const char *p;
    char c = _xelpCsiFinal(k);
    for (p = map; *p; p += 2)           /* c == 0 (not CSI) matches nothing */
        if (*p == c) return p[1];
    return 0;
}

/* move cursor left (dir<0) or right (dir>0); all=1 moves to boundary */
static void _xelpCursorMove(XELP *ths, int dir, int all) {
	do {
		if (dir < 0) {
			if (ths->mCur <= ths->mCmdXB.s) break;
			ths->mCur--;
			_CURSOR('\b');
		} else {
			if (ths->mCur >= ths->mCmdXB.p) break;
			_ECHO(*ths->mCur);
			ths->mCur++;
		}
	} while (all);
}
#endif

#ifdef XELP_ENABLE_CLI
/* handle ENTER: echo newline, save to history, execute buffer, reset, show prompt.
   A line that lost characters because the buffer was full is discarded
   without running: its prefix is not the command that was typed.  R0 reports
   XELP_E_CMDBUFFULL and the line is not saved to history. */
static void _xelpHandleEnter(XELP *ths) {
	XelpBuf line;
	_PUTC(XELPKEY_ENTER);
	if (ths->mLineOver & _LINE_OVERFLOW) {
		ths->mR[0] = (XELPREG)XELP_E_CMDBUFFULL;
	} else {
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_LINE_EDIT) && defined(XELP_ENABLE_HISTORY)
		_xelpHistSave(ths);
#endif
		XELP_XB_INIT_PTRS(line, ths->mCmdXB.s, ths->mCmdXB.s, ths->mCmdXB.p);
		XelpParseXB(ths, &line);
	}
	_xelpResetLine(ths);
	XelpPrompt(ths);	/* CLI mode only; 0 prints nothing (TIO-21) */
}

static void _xelpEditByte(XELP *ths, char ch) {
    if (ch == XELPKEY_BS || ch == XELPKEY_DEL) {
#ifdef XELP_ENABLE_LINE_EDIT
        if (ths->mCur < ths->mCmdXB.p) {          /* inside the line */
            if (ths->mCur > ths->mCmdXB.s) _xelpSplice(ths, ths->mCur - 1, 1, 0, 0);
            return;
        }
#endif
        if (ths->mCmdXB.p == ths->mCmdXB.s) return;
        ths->mCmdXB.p--;                          /* at the end: the tail erase */
#ifdef XELP_ENABLE_LINE_EDIT
        ths->mCur = ths->mCmdXB.p;
#endif
        _xelpEraseTail(ths);
        return;
    }
#ifdef XELPKEY_KILL
    if (ch == XELPKEY_KILL) {
#ifdef XELP_ENABLE_LINE_EDIT
        _xelpSplice(ths, ths->mCmdXB.s, (int)(ths->mCmdXB.p - ths->mCmdXB.s), 0, 0);
#else
        while (ths->mCmdXB.p > ths->mCmdXB.s) {
            ths->mCmdXB.p--;
            _xelpEraseTail(ths);
        }
#endif
        _xelpResetLine(ths);
        return;
    }
#endif
    if (_XELP_IS_ENTER(ch)) {
        _xelpHandleEnter(ths);
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
        /* Arm after dispatch. A handler may feed its mode-switch key. */
        ths->mLastWasCR = (char)(ch == '\r');
#endif
        return;
    }
    if ((unsigned char)ch < 0x20 || (unsigned char)ch > 0x7E) return;
    if (ths->mCmdXB.p >= ths->mCmdXB.e) {
        ths->mLineOver |= _LINE_OVERFLOW;
        return;
    }
    if (_xelpMaskSelected(ths)) {
        ths->mLineOver |= _LINE_MASKED;
#ifdef XELP_ENABLE_HISTORY
        ths->mHistBrowse = -1;
        ths->mHistSavedLen = 0;
        ths->mLineOver &= (char)~_LINE_SAVED_OVERFLOW;
#endif
    }
#ifdef XELP_ENABLE_LINE_EDIT
    _xelpSplice(ths, ths->mCur, 0, &ch, 1);
#else
    XELP_XB_PUTC_RAW(ths->mCmdXB, ch);
    _ECHO(ch);
#endif
}
#endif

XELPRESULT XelpParseKey (XELP *ths, char key)
{
	int reprocess;

	_XELP_CHECK(ths);

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
	/* Only a CR that submitted a CLI line claims the following LF. */
	if (ths->mLastWasCR) {
		ths->mLastWasCR = 0;
		if (key == '\n') return XELP_S_OK;
	}
#endif

	do {
		XELPKEYCODE keycode;
		int is_single;
		reprocess = 0;

		if (!_xelpKeyAccum(ths, key, &reprocess))
			return XELP_S_OK; /* incomplete sequence */

		keycode = ths->mKeyAccum;
		is_single = !XELP_KC_IS_MULTI(keycode);

		/* mode-switch check (only for single-char keys) */
		if (is_single) {
			char ch = (char)keycode;
			int i = ths->mCurMode;

			switch (ch) {
#ifdef XELP_ENABLE_CLI
				case XELPKEY_CLI:
					/* always reachable: CLI runs with no table (built-in
					   help, default handler), so KEY mode is never a trap */
					ths->mCurMode = XELP_MODE_CLI;
					break;
#endif
#ifdef XELP_ENABLE_KEY
				case XELPKEY_KEY:
					/* a key table or a default key handler enables KEY
					   mode, matching what XelpExecKC dispatches to */
					ths->mCurMode = (ths->mpKeyModeFuncs || ths->mpfDefKey) ? XELP_MODE_KEY : i;
					break;
#endif
#ifdef XELP_ENABLE_THR
				case XELPKEY_THR:
					ths->mCurMode = (ths->mpfPassThru) ? XELP_MODE_THR : i;
					break;
#endif
				default:
					break;
			}

			if (ths->mCurMode != i) {
				if (ths->mpfEditModeChg)
					ths->mpfEditModeChg(ths, ths->mCurMode);
				continue; /* if reprocess is set, loop; else done */
			}
		}

		/* dispatch by current mode */
		switch(ths->mCurMode) {
			case XELP_MODE_KEY:
#ifdef XELP_ENABLE_KEY
				XelpExecKC(ths, keycode);
#endif
				break;
			case XELP_MODE_THR:
#ifdef XELP_ENABLE_THR
				if (is_single && ths->mpfPassThru)
					ths->mpfPassThru(ths, (char)keycode);
#endif
				break;
			default: /* XELP_MODE_CLI */
#ifdef XELP_ENABLE_CLI
			{
#ifdef XELP_ENABLE_LINE_EDIT
				/* --- Line editing enabled --- */
				if (!is_single) {
					/* multi-byte key in CLI mode */
					/* an editor key acts; any other multi-byte key (act 0) is dropped */
					int act = _xelpEditAct(keycode);
					int dir = (act & _A_BACK) ? -1 : 1;
					if (act & _A_MOVE)
						_xelpCursorMove(ths, dir, act & _A_ALL);
					else if ((act & _A_DEL) && ths->mCur < ths->mCmdXB.p)
						_xelpSplice(ths, ths->mCur, 1, 0, 0);
#ifdef XELP_ENABLE_HISTORY
					else if (act & _A_HIST)
						_xelpHistRecall(ths, dir);
#endif
				}
#endif /* XELP_ENABLE_LINE_EDIT */
				if (is_single) _xelpEditByte(ths, (char)keycode);
			}
#endif /* XELP_ENABLE_CLI */
				break;
		}
	} while (reprocess);

	return XELP_S_OK;
}
/********************************************************
 Numbers: XELPNUM / XELPUNUM parsing and output.

 No runtime division or remainder anywhere (Cortex-M0, AVR, MSP430 and 8051
 have no divide instruction, and a library divide helper would add a link
 dependency).  Overflow checks compare against quotient/remainder constants
 of the limits, which the compiler folds at build time.  Every threshold is
 derived from an UNSIGNED magnitude: C89 leaves the rounding of negative
 division implementation-defined, so nothing is computed from XELPNUM_MIN.
 */

/* Compile-time checks of the configured pair.  The sign relations are
   checked by the preprocessor, which every compiler supports.  The width
   checks use a negative array size, which needs casts in constant
   expressions: cc65 (6502) does not allow those, so it gets a preprocessor
   width check instead.  That one stays cc65-only because it needs unsigned
   preprocessor arithmetic, which some analyzers (cppcheck) get wrong. */
#if !(XELPNUM_MIN < 0)
#error "xelp: XELPNUM_MIN must be negative (XELPNUM is the signed type)"
#endif
#if (XELPNUM_MAX + (XELPNUM_MIN + 1)) != 0
#error "xelp: XELPNUM_MIN must be -XELPNUM_MAX - 1"
#endif
#ifdef __CC65__
#if (XELPUNUM_MAX / 2) != XELPNUM_MAX
#error "xelp: XELPUNUM_MAX must be 2 * XELPNUM_MAX + 1 (the same width as XELPNUM)"
#endif
#else
typedef char _xelp_check_num_signed  [((XELPNUM)-1 < 0) ? 1 : -1];
typedef char _xelp_check_unum_unsigned[((XELPUNUM)-1 > 0) ? 1 : -1];
typedef char _xelp_check_num_same_size[(sizeof(XELPNUM) == sizeof(XELPUNUM)) ? 1 : -1];
typedef char _xelp_check_unum_max    [((XELPUNUM)XELPUNUM_MAX == (XELPUNUM)-1) ? 1 : -1];
typedef char _xelp_check_num_max     [((XELPUNUM)XELPNUM_MAX == ((XELPUNUM)-1 >> 1)) ? 1 : -1];
#endif

#define _XELP_POS_MAG  ((XELPUNUM)XELPNUM_MAX)          /* largest positive signed magnitude */
#define _XELP_NEG_MAG  ((XELPUNUM)XELPNUM_MAX + 1u)     /* magnitude of XELPNUM_MIN          */
#define _XELP_U_MAG    ((XELPUNUM)XELPUNUM_MAX)

#define _XELP_IS_BLANK(c) ((c) == ' ' || (c) == '\t')

#ifdef XELP_ENABLE_CLI   /* parsing serves command arguments: CLI builds only */
/* _xelpStrToMag() - shared parser.  isSigned: 0 unsigned, 1 signed.
   On XELP_S_OK sets *mag and *neg (neg only possible when signed). */
static XELPRESULT _xelpStrToMag(const char *s, int len, int isSigned,
                                XELPUNUM *mag, int *neg)
{
	const char *e;
	XELPUNUM r = 0, t, lim;
	int isHex = 0, over = 0, d;
	char c;

	if (0 == s || len <= 0) return XELP_E_ERR;
	e = s + len;
	while (s < e && _XELP_IS_BLANK(*s)) s++;          /* trim both ends */
	while (e > s && _XELP_IS_BLANK(e[-1])) e--;

	*neg = 0;
	if (s < e && *s == '+') s++;
	else if (s < e && *s == '-') {
		if (!isSigned) return XELP_E_ERR;             /* unsigned: minus is invalid syntax */
		*neg = 1; s++;
	}
	if (e - s >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
		isHex = 1; s += 2;                            /* prefix wins over suffix */
	} else if (e > s && e[-1] == 'h') {
		isHex = 1; e--;
	}
	if (s >= e) return XELP_E_ERR;                    /* no digits */

	/* Overflow without division at run time.  lim is the largest magnitude
	   this call accepts.  Each digit does r = r * base + d, which can go
	   wrong in two ways, and both are caught:
	     - r * base wraps   only when r > U_MAG / base (a compile-time constant)
	     - adding d wraps   only when the sum comes out below t
	   Past those, r > lim catches a value that fits the unsigned type but not
	   this one (for example 2147483648 for a 32-bit signed number).  Once
	   over is set, r is garbage, but the loop keeps going so a malformed
	   character later still gives XELP_E_ERR. */
	lim = !isSigned ? _XELP_U_MAG : *neg ? _XELP_NEG_MAG : _XELP_POS_MAG;
	for (; s < e; s++) {
		c = (char)(*s | 0x20);                          /* 'A'-'F' to 'a'-'f' */
		if (*s >= '0' && *s <= '9')               d = *s - '0';
		else if (isHex && c >= 'a' && c <= 'f')   d = c - 'a' + 10;
		else return XELP_E_ERR;                       /* malformed beats overflow */
		over |= r > (isHex ? (_XELP_U_MAG >> 4) : (_XELP_U_MAG / 10u));
		t = isHex ? (r << 4) : (r << 3) + (r << 1);   /* r*16 or r*10, no multiply */
		r = t + (XELPUNUM)d;
		over |= r < t || r > lim;
	}
	if (over) return XELP_E_OVERFLOW;
	*mag = r;
	return XELP_S_OK;
}

/********************************************************
 XelpStrToNum() / XelpStrToUNum() - see xelp.h for the grammar and results.
 */
XELPRESULT XelpStrToNum(const char *span, int len, XELPNUM *value)
{
	XELPUNUM m = 0;
	int neg = 0;
	XELPRESULT r = _xelpStrToMag(span, len, 1, &m, &neg);
	if (r != XELP_S_OK) return r;
	if (!neg || m == 0)  *value = (XELPNUM)m;
	else                 *value = -(XELPNUM)(m - 1u) - 1;   /* reaches XELPNUM_MIN without overflow */
	return XELP_S_OK;
}

XELPRESULT XelpStrToUNum(const char *span, int len, XELPUNUM *value)
{
	XELPUNUM m = 0;
	int neg = 0;
	XELPRESULT r = _xelpStrToMag(span, len, 0, &m, &neg);
	if (r != XELP_S_OK) return r;
	*value = m;
	return XELP_S_OK;
}
#endif /* XELP_ENABLE_CLI */

#ifdef XELP_ENABLE_NUMOUT
/* Powers of ten for the configured XELPUNUM width, largest first.  Entries
   for wider types are only tokenized, never compiled, on narrower ones. */
static const XELPUNUM _xelpPow10[] = {
#if XELPUNUM_MAX > 0xFFFFFFFFUL
	10000000000000000000UL, 1000000000000000000UL, 100000000000000000UL,
	10000000000000000UL, 1000000000000000UL, 100000000000000UL, 10000000000000UL,
	1000000000000UL, 100000000000UL, 10000000000UL,
#endif
#if XELPUNUM_MAX > 0xFFFFUL
	1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
#endif
	10000U, 1000U, 100U, 10U, 1U
};
#define _XELP_NPOW10 ((int)(sizeof(_xelpPow10) / sizeof(_xelpPow10[0])))

/* _xelpOutMag() - shared formatter: sign, optional 0x, padding, digits. */
static XELPRESULT _xelpOutMag(XELP *ths, XELPUNUM m, int neg, int fmt)
{
	char buf[_XELP_NPOW10];                            /* decimal digits >= hex digits */
	int hex  = (fmt & XELP_NUM_HEX) != 0;
	int pfx  = hex && (fmt & XELP_NUM_PFX);
	int n = 0, i, pad, cnt;
	char c;

	_XELP_CHECK(ths);
	/* Digits into buf, most significant first, by repeated subtraction of
	   each place value (no division): powers of ten from _xelpPow10, powers
	   of sixteen by shifting.  Leading zeros are skipped, but the ones place
	   always prints, so 0 is "0".  The width is known only after this, so
	   the padding and sign go out first and buf last. */
	cnt = hex ? (int)sizeof(XELPUNUM) * 2 : _XELP_NPOW10;
	for (i = 0; i < cnt; i++) {
		XELPUNUM pv = hex ? (XELPUNUM)1 << ((cnt - 1 - i) * 4) : _xelpPow10[i];
		for (c = 0; m >= pv; c++) m -= pv;
		if (c || n || i == cnt - 1) buf[n++] = (char)(c + (c < 10 ? '0' : 'a' - 10));
	}
	pad = XELP_NUM_WIDTH(fmt) - n - neg - (pfx ? 2 : 0);
	if (!(fmt & XELP_NUM_ZPAD)) for (; pad > 0; pad--) _PUTC(' ');
	if (neg) _PUTC('-');
	if (pfx) { _PUTC('0'); _PUTC('x'); }
	for (; pad > 0; pad--) _PUTC('0');
	for (i = 0; i < n; i++) _PUTC(buf[i]);
	return XELP_S_OK;
}

/********************************************************
 XelpOutNum() / XelpOutUNum() - print an integer (see xelp.h for fmt).
 */
XELPRESULT XelpOutNum(XELP *ths, XELPNUM v, int fmt)
{
	/* magnitude via unsigned negation: correct for XELPNUM_MIN too */
	if (v < 0) return _xelpOutMag(ths, (XELPUNUM)0 - (XELPUNUM)v, 1, fmt);
	return _xelpOutMag(ths, (XELPUNUM)v, 0, fmt);
}

XELPRESULT XelpOutUNum(XELP *ths, XELPUNUM v, int fmt)
{
	return _xelpOutMag(ths, v, 0, fmt);
}
#endif /* XELP_ENABLE_NUMOUT */
