/*
  SPDX-License-Identifier: BSD-2-Clause

  @xelp.h - header file for xelp command interpreter
 		
  @copy Copyright (c) 2005-2026, M. A. Chatterjee
  @author M A Chatterjee <deftio [at] deftio [dot] com>
  
  This file contains header definitions for the xelp simple embedded command interpreter.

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

#ifndef __XELPh__
#define __XELPh__

#include "xelpcfg.h"  /* this file has config options such as escape chars and included modules */

#ifdef __cplusplus
extern "C"
{
#endif

#define XELP_VERSION      (0x00000405UL) /* 32-bit version: 0x00MMmmpp (major.minor.patch) */
#define XELP_VER_MAJOR(v) (((v) >> 16) & 0xFF)
#define XELP_VER_MINOR(v) (((v) >>  8) & 0xFF)
#define XELP_VER_PATCH(v) ( (v)        & 0xFF)

#if defined (__SDCC_mcs51)   /* the SDCC 8051 compiler needs this for setting  */
#define REENTRANT_SDCC __reentrant 
#else 
#define REENTRANT_SDCC 
#endif 

#ifdef XELP_ENABLE_FULL 			/* see xelpcfg.h */
#define XELP_ENABLE_KEY 		1   /* enable direct key press mode                            */
#define XELP_ENABLE_CLI         1   /* enable command line prompt, scripting abilities         */
#define XELP_ENABLE_THR 		1   /* enable THRU mode (redirect to other peripherals)        */
#define XELP_ENABLE_HELP		1   /* compile in built-in help function.               	   */
#endif

#ifndef XELP_REGS_SZ
#define XELP_REGS_SZ 			(4) /* 4 callee-clobbers-all return registers per instance */
#endif

#if (XELP_REGS_SZ < 4)
#undef XELP_REGS_SZ
#define XELP_REGS_SZ (4)
#endif

/*****************************************************************************
 XELP_BANNER_STR stores the following logo as a string:
           _       
       ___| |_ __  
 \ \/ / _ \ | '_ \ 
  >  <  __/ | |_) |
 /_/\_\___|_| .__/ 
            |_|    

 no compiled library space is used for this string.  
 XELP_BANNER_STR is only stored in client code if its used in the target application.
 (e.g. its a MACRO so its not put in your code unless its used.)

 If used it takes 115 bytes (incl null terminator) 
 Note: there are 6 rows of 19 chars each for those wanting to use skip-ptr logic for char displays.

 printf style usage:
 
 printf(XELP_BANNER_STR);


 */
#define XELP_BANNER_STR  "          _       \n__  _____| |_ __  \n\\ \\/ / _ \\ | '_ \\ \n >  <  __/ | |_) |\n/_/\\_\\___|_| .__/ \n           |_|    \n"

/*****************************************************************************
 error code handling.  {errors < 0, OK==0, warnings > 0}
 Note that success is 0 (like  posix command line return)
*/

typedef int XELPRESULT; 		

#ifndef XELPREG
typedef int XELPREG;
#endif

typedef unsigned long XELPKEYCODE;

/* XELPKEYCODE constants for multi-byte keys.
   Packed little-endian: byte[0] in bits 0-7, byte[1] in 8-15, etc.
   Single-char keys are their natural value (e.g. 'a' == 0x61).
   Multi-byte keys are always >= 0x100 (byte[1] != 0). */
#define XELP_KEYCODE_UP    (0x00415B1BUL)  /* ESC [ A */
#define XELP_KEYCODE_DOWN  (0x00425B1BUL)  /* ESC [ B */
#define XELP_KEYCODE_RIGHT (0x00435B1BUL)  /* ESC [ C */
#define XELP_KEYCODE_LEFT  (0x00445B1BUL)  /* ESC [ D */
#define XELP_KEYCODE_HOME  (0x00485B1BUL)  /* ESC [ H */
#define XELP_KEYCODE_END   (0x00465B1BUL)  /* ESC [ F */
#define XELP_KEYCODE_INS   (0x7E325B1BUL)  /* ESC [ 2 ~ */
#define XELP_KEYCODE_KDEL  (0x7E335B1BUL)  /* ESC [ 3 ~ */
#define XELP_KEYCODE_PGUP  (0x7E355B1BUL)  /* ESC [ 5 ~ */
#define XELP_KEYCODE_PGDN  (0x7E365B1BUL)  /* ESC [ 6 ~ */

#define XELP_KC_B0(k)  ((char)( (k)        & 0xFF))
#define XELP_KC_B1(k)  ((char)(((k) >>  8) & 0xFF))
#define XELP_KC_B2(k)  ((char)(((k) >> 16) & 0xFF))
#define XELP_KC_B3(k)  ((char)(((k) >> 24) & 0xFF))
#define XELP_KC_IS_MULTI(k) ((k) >= 0x100UL)

#define XELP_S_NOTFOUND	    (2)
#define XELP_W_WARN   		(1)
#define XELP_S_OK	 		(0)

#define XELP_E_ERR			(-1)
#define XELP_E_CMDBUFFULL 	(-2)
#define XELP_E_CMDNOTFOUND  (-3)
#define XELP_E_OVERFLOW     (-4)   /* a valid numeral outside the destination's range */
#define XELP_E_LAYOUT       (-5)   /* the instance was built with other settings than xelp.c (see XELP_LAYOUT_SIG) */

#define XELP_T_OK(r) ((r)>=0) 	/* simple macro for testing OK or warning (e.g. not a failure) */


#ifndef XELP_HIST_DEPTH
#define XELP_HIST_DEPTH		(4)  /* history ring depth (overridable)     */
#endif

#ifndef XELP_CMDBUFSZ
#define XELP_CMDBUFSZ 		(64)
#endif

/**
 used by tokenizer function
 */
#define XELP_TOK_ONLY 		(0x0)
#define XELP_TOK_LINE		(0x1)

/*****************************************************************************
 XelpBuf struct contains a text buffer. this is used by both the tokenizers and script engines

 when manually setting the params make sure the following relations
 are true as they are required for proper parsing:
 s <= p <= e

 */
typedef struct {
    const char* s;  /* start of buf                    */
    const char* p;  /* current position                */
    const char* e;  /* s + buflen (end of buffer)      */
}XelpBufC;  /* const buffer */


typedef struct {
    char* s;  /* start of buf                    */
    char* p;  /* current position                */
    char* e;  /* s + buflen  (end of buffer)     */
} XelpBufW;  /* Writable eg non-const buffer     */

#define XelpBuf XelpBufW

/* XelpBuf MACROS */
#define XELP_XB_INIT(xb,buf,buflen)       {xb.s=buf; xb.p=buf; xb.e = xb.s+buflen;}      /* init from raw ptr  with length              */
#define XELP_XB_INIT_PTRS(xb,bs,bp,be)    {xb.s=bs; xb.p=bp; xb.e=be;}                   /* init from 3 raw pointrs                     */
#define XELP_XB_INIT_BP(xb,buf,pos,buflen) {xb.s=buf; xb.p=buf+pos; xb.e = xb.s+buflen;} /* init from raw pts and set 'cursor' position */

/* XelpBuf const macros (no data changed) */
#define XELP_XB_COPY(a,b)                 {b.s=a.s; b.p=a.p; b.e=a.e;}                   /* copy params from XelpBuf a to XelpBuf b     */
#define XELP_XB_PTR(x)                    (x.s)                                           /* get start pos                               */
#define XELP_XB_LEN(x)                    ((int)((x.e)- (x.s)))                           /* get length in bytes of XelpBuf              */
#define XELP_XB_POS(x)                    ((int)(x.p-x.s))                                /* return current position as int              */

/* XelpBuf writing and setting */
#define XELP_XB_PUTC(x,ch)                {if (x.p<x.e){*(x.p)++ =ch;}}                  /* write char to buf */
#define XELP_XB_PUTC_RAW(x,ch)            {*(x.p)++=ch;}                                  /* write char to buf no bounds check*/
#define XELP_XB_GETC(x,ch)                {if (x.p<x.e){ch=(*x.p);x.p++;}}               /* get next char */
#define XELP_XB_TOP(x)                    {x.p=x.s;}                                      /* set pos ptr to beginning */


/*****************************************************************************
 Forward declaration -- allows function pointers to reference the XELP instance
 */
struct XELP_tag;

/*****************************************************************************
 Platform callbacks.  Every callback receives the instance that called it,
 the same way command handlers do, so one function can serve any number of
 consoles (look up per-port state with XELP_GET_APP_PTR).
 */
typedef void (*XelpOutFn) (struct XELP_tag *ths, char c)   REENTRANT_SDCC; /* emit one char (output and error channels) */
typedef void (*XelpBkspFn)(struct XELP_tag *ths)           REENTRANT_SDCC; /* destructive backspace at the CLI prompt    */
typedef void (*XelpThruFn)(struct XELP_tag *ths, char c)   REENTRANT_SDCC; /* forward one key in THR (pass-through) mode */
typedef void (*XelpModeFn)(struct XELP_tag *ths, int mode) REENTRANT_SDCC; /* entry mode changed (XELP_MODE_*)           */

/*****************************************************************************
 KeyFuncMap declares single key launched functions
 all functions must take a single integer as the parameter
 */
typedef struct
{
	XELPRESULT (*mFunPtr)(struct XELP_tag *, XELPKEYCODE) REENTRANT_SDCC;	/* function pointer to user-supplied fnc(ths, keycode) */
	XELPKEYCODE mKey;						    /* key press code (single char or packed multi-byte)  */
	const char* mpHelpString;				    /* use NULL or 0 if no help string is to be provided  */
}XELPKeyFuncMapEntry;


/*****************************************************************************
 CLIFuncMap declares functions that are launched in command line mode.
 The handler receives the raw command line as (args, len).  When
 XELP_ENABLE_ARGV is defined, XelpBuf2Argv / XELP_PARSE_ARGV can split
 the line into argc/argv with quote and escape handling.
 The arguments include the command name, e.g.
 myFunction arg1 arg2 : arg3 arg4;
 */
typedef struct
{
	XELPRESULT (*mFunPtr)(struct XELP_tag *, const char *pArgString, int maxbuflen) REENTRANT_SDCC ;	/* fn ptr to command */
	const char* mpCmd;                         /* name of cmd at run-time / in script                    */
	const char* mpHelpString;                  /* optional help string                                   */
}XELPCLIFuncMapEntry; 

/*****************************************************************************
 XELP_FUNC_ENTRY_LAST ends every CLI and KEY table.

 Why a terminator instead of a count: a terminated table carries its own
 end, so it works through any pointer -- passed to a function, kept in an
 array of command sets, or swapped at run time with XELP_SET_FN_CLI(x, other).
 A count would have to travel with every pointer, and sizeof only works
 where the array itself is visible.  The instance stores one pointer per
 table and no size, the table can be const and live in flash, and the same
 table serves C and the C++ wrapper.

 The one rule: every walk (dispatch, help, everything) stops at the first
 entry whose function pointer is 0.  A CLI entry also needs a name; an
 entry with a function and a null name is skipped.  Forgetting the
 terminator walks off the end of the array.
 */
#define XELP_FUNC_ENTRY_LAST	{0,0,0}


/*****************************************************************************
 key code mappings.  useful as defaults but you can any other keys in xelpcfg.h
*/
#define XELPKEY_CTA      (0x01)  /* CTRL-A  */
#define XELPKEY_CTC      (0x03)  /* CTRL-C  */
#define XELPKEY_CTK      (0x0b)  /* CTRL-K  key mode defualt key */
#define XELPKEY_CTP      (0x10)  /* CTRL-P  key mode default CLI */
#define XELPKEY_CTS      (0x13)  /* CTRL-S  */
#define XELPKEY_CTT      (0x14)  /* CTRL-T  thru mode default key */
#define XELPKEY_CTX      (0x18)  /* CTRL-X  */

#define XELPKEY_ENTER    ('\n')  /* Enter Key for Cmd Mode */
#define XELPKEY_SPC      (0x20)  /* space char             */
#define XELPKEY_BKSP	 (0x7)	 /* legacy constant: BEL, ignored in CLI */
#define XELPKEY_BS       (0x08)  /* ASCII BS               */
#define XELPKEY_DEL		 (0x7f)	 /* DEL                    */
#define XELPKEY_ESC 	 (0x1b)  /* Escape                 */


/*****************************************************************************
 Live command modes:
 XELP_MODE_CLI   -- each key is stored in buffer until ENTER pressed. (default)
 XELP_MODE_KEY   -- each single key press is evaluated as a command
 XELP_MODE_THR   -- each key is passed to the mpfThru() function.  (see docs)

 See also xelpcfg.h  which has compilation control directives if some modes are not needed.

 */
 
#define XELP_MODE_CLI 	(0x00)  
#define XELP_MODE_KEY	(0x01)	
#define XELP_MODE_THR	(0x02)


/*****************************************************************************
 XELP definition
 A runtime instance of the interpretor.  If enough memory exists several instances can
 be run at the same time.

 see xelpcfg.h for configuration options.
*/

typedef struct XELP_tag
{
	/* Field order is part of the size budget.  Small, often-used fields come
	   first and the buffers last, because the short load and store
	   instructions only reach the first bytes of a struct: Thumb ldrb 31 and
	   ldr 124, AVR ldd 63, and similar limits on RV32C and Xtensa.  With the
	   64-byte line buffer ahead of them, every access to the output callback
	   or the mode cost an extra address computation (about 200 bytes of code
	   on Cortex-M0, 330 on AVR).  Code reaches fields by name, never by
	   position, so the order is free to change; keep new small fields above
	   the buffers. */
	unsigned int			mLayout;		 /* layout signature, set by XelpInit; always the first member (see XELP_LAYOUT_SIG) */
	int						mCurMode;	     /* current mode of Xelp inst - skc/CLI/thru    */
	char					mOutEnable;		 /* 0 = mute all output, nonzero = normal        */
	char					mEchoChar;		 /* '\0' = normal, '\1' = suppress, else mask    */
	char					mKeyLen;		 /* decoder state (0 = idle)                   */
#ifdef XELP_ENABLE_CLI
	char					mLineOver;		 /* line flags: overflow, saved overflow, masked */
#endif
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
	char					mLastWasCR;		 /* a CR submitted a CLI line; consume paired LF */
#endif
	XELPKEYCODE				mKeyAccum;		 /* packed key being assembled                  */

	/****
	platform-dependent dispatch functions  (light-weight hardware abstraction layer)
	Each receives the calling instance.  Any left unset (0) is simply not called.
	*/
	XelpOutFn  mpfOut;            /* emit one char to the console                            */
	XelpOutFn  mpfErr;            /* emit one char of diagnostics (optional, see XelpErr)    */
	XelpModeFn mpfEditModeChg;    /* called when the entry mode changes (optional)           */
#ifdef XELP_ENABLE_THR
	XelpThruFn mpfPassThru;       /* forward keys in thru mode                               */
#endif
#ifdef XELP_ENABLE_CLI
	XelpBkspFn mpfBksp;           /* destructive backspace at the CLI prompt                 */
#endif

#ifdef XELP_ENABLE_CLI						 /* if CLI and script support enabled           */
    XelpBuf                 mCmdXB;          /* the line: s start, p end, e capacity        */
#ifdef XELP_ENABLE_LINE_EDIT
	char*					mCur;			 /* cursor position in [mCmdXB.s .. mCmdXB.p]  */
#endif
	const XELPCLIFuncMapEntry *mpCLIModeFuncs; /* command mode function dispatch (may be const/flash) */
	XELPRESULT (*mpfDefCLI)(struct XELP_tag *, const char *, int) REENTRANT_SDCC; /* default handler for unknown commands */
#endif
#ifdef XELP_ENABLE_KEY						 /* if single-key commands enabled              */
	const XELPKeyFuncMapEntry *mpKeyModeFuncs; /* key mode function dispatch (may be const/flash) */
	XELPRESULT (*mpfDefKey)(struct XELP_tag *, XELPKEYCODE) REENTRANT_SDCC; /* default handler for unmapped keys */
#endif
#ifdef XELP_CLI_PROMPT 						 /* CLI prompt enabled (xelpcfg.h)              */
	const char*				mpPrompt;		 /* this instance's prompt; XelpInit sets XELP_CLI_PROMPT, 0 = none */
#endif
	const char* 			mpAboutMsg;      /* Used as beginning of help message           */

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_HISTORY)
	/* Ring indices and lengths are plain int, not char.  mHistBrowse holds -1
	   as its "not browsing" sentinel, and plain char is unsigned on most ARM
	   and embedded targets -- there -1 stores as 255 and the == -1 test can
	   never fire (issue #18).  int is the native register width on 16/32/64-bit
	   targets, so byte-width fields buy nothing: they cost sign-extend/mask ops
	   on access and get padded back to word alignment anyway.  int also removes
	   the XELP_HIST_DEPTH <= 127 ceiling these fields would otherwise carry. */
	int   mHistWrite;    /* next write slot (ring index)                          */
	int   mHistCount;    /* entries stored (0..DEPTH)                             */
	int   mHistBrowse;   /* browse position (-1 = not browsing)                    */
	int   mHistSavedLen; /* length of saved in-progress line                      */
#endif

	/****
	mpAppPtr -- optional pointer to application-owned context for this instance
	(a port descriptor, a session, roles or permissions).  Borrowed: xelp stores
	and returns it, and never dereferences, allocates, frees or type-checks it.
	XelpInit() sets it to 0; attach it after initialization with
	XELP_SET_APP_PTR and read it in callbacks with XELP_GET_APP_PTR.  The
	application keeps the object alive while any callback can use it, and
	synchronizes changes to it.  XelpCopy() copies the pointer value, so a copy
	initially shares the same object.  Use a data pointer here; function
	pointers belong in the callback fields.
	*/
	void*      mpAppPtr;

	XELPREG					mR[XELP_REGS_SZ]; /* return registers (callee-clobbers-all, see docs) */

	/* Buffers last, so they never push a scalar out of short-offset reach. */
#ifdef XELP_ENABLE_CLI
	char					mCmdMsgBuf[XELP_CMDBUFSZ]; 	/* cli string buffer storage        */
#endif
#ifdef XELP_ENABLE_ARGV						 /* if structured argv parsing enabled          */
	char					mArgvBuf[XELP_ARGVBUFSZ]; /* scratch buffer for XelpBuf2Argv    */
#endif
#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_HISTORY)
	char  mHistSaved[XELP_CMDBUFSZ]; /* stash of in-progress line on first UP   */
	char  mHistBuf[XELP_HIST_DEPTH][XELP_CMDBUFSZ]; /* history ring             */
#endif
}XELP;


/*****************************************************************************
 XELP_LAYOUT_SIG -- the layout of XELP as this translation unit sees it.

 XELP's size and field offsets depend on the settings (the feature switches,
 XELP_CMDBUFSZ, XELP_HIST_DEPTH and the others below).  The application that
 allocates a console and the xelp.c that drives it must be built with the
 same settings, or the library writes and reads the wrong bytes.  The usual
 way to get this wrong is a #define in an Arduino sketch: the sketch sees it
 and the separately compiled library does not.

 XelpInit and XelpCopy are macros that pass the caller's XELP_LAYOUT_SIG to
 the library, which compares it with its own:

   - on a mismatch, XelpInit writes 0 to mLayout and nothing else, and
     returns XELP_E_LAYOUT.  mLayout is always the first member, so that one
     write is inside the caller's object whatever its layout.
   - on a match, XelpInit stores the signature in mLayout.

 Every library function that takes an instance checks mLayout first and
 returns XELP_E_LAYOUT (doing nothing) when it is wrong, so a console that
 failed to initialize stays inert even when the application ignores the
 result.  The signature is a constant expression (no code in the caller
 beyond passing it).  It only has to tell different builds apart, so it is a
 simple mix of the values, truncated to unsigned int.
 */
#ifdef XELP_ENABLE_CLI
#define _XELP_L_CLI   1UL
#else
#define _XELP_L_CLI   0UL
#endif
#ifdef XELP_ENABLE_LINE_EDIT
#define _XELP_L_EDIT  2UL
#else
#define _XELP_L_EDIT  0UL
#endif
#ifdef XELP_ENABLE_HISTORY
#define _XELP_L_HIST  4UL
#else
#define _XELP_L_HIST  0UL
#endif
#ifdef XELP_ENABLE_ARGV
#define _XELP_L_ARGV  8UL
#else
#define _XELP_L_ARGV  0UL
#endif
#ifdef XELP_ENABLE_KEY
#define _XELP_L_KEY   16UL
#else
#define _XELP_L_KEY   0UL
#endif
#ifdef XELP_ENABLE_THR
#define _XELP_L_THR   32UL
#else
#define _XELP_L_THR   0UL
#endif
#ifdef XELP_CLI_PROMPT
#define _XELP_L_PRMT  64UL
#else
#define _XELP_L_PRMT  0UL
#endif
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
#define _XELP_L_CRLF  128UL
#else
#define _XELP_L_CRLF  0UL
#endif
#define _XELP_L_FLAGS (_XELP_L_CLI | _XELP_L_EDIT | _XELP_L_HIST | _XELP_L_ARGV | \
                       _XELP_L_KEY | _XELP_L_THR  | _XELP_L_PRMT | _XELP_L_CRLF)

#define _XELP_MIX(h, v)  ((h) * 31UL + (v))
#define XELP_LAYOUT_SIG ((unsigned int)(                                      \
    _XELP_MIX(_XELP_MIX(_XELP_MIX(_XELP_MIX(_XELP_MIX(_XELP_MIX(_XELP_MIX(    \
    _XELP_MIX(0x584CUL, sizeof(XELP)), _XELP_L_FLAGS), XELP_CMDBUFSZ),        \
    XELP_ARGVBUFSZ), XELP_HIST_DEPTH), XELP_REGS_SZ), sizeof(XELPREG)),       \
    sizeof(XELPNUM))))

/*****************************************************************************
 XELP API Functions Here
 */

/* XelpInit(ths, about) initializes an instance: every field cleared, then
   the defaults (prompt, starting mode).  It returns XELP_S_OK, or
   XELP_E_LAYOUT when this file and xelp.c were built with different
   settings (see XELP_LAYOUT_SIG above).  A call XelpInit(...) is the
   macro; the function of the same name (declared first, so the macro does
   not touch the declaration) is for code that takes its address, and
   cannot check the caller's layout. */
XELPRESULT XelpInitLayout (XELP *ths, const char *pAboutMsg, unsigned int layout);
XELPRESULT XelpInit       (XELP *ths, const char *pAboutMsg);
#define XelpInit(ths, pAboutMsg)  XelpInitLayout((ths), (pAboutMsg), XELP_LAYOUT_SIG)

/* XelpRestart() starts a new session on a configured instance, for example
   when a new user connects.  It resets what the remote user can change from
   the keyboard and keeps what only the application's code sets:

     cleared   the pending line and cursor, the key decoder, CR/LF state,
               history and the saved draft, the registers, and an echo mask
               (a mask guards one line in progress)
     restored  the starting mode (CLI when compiled in, else KEY, else THR);
               the mode-change callback runs if the mode changes
     kept      tables, default handlers, callbacks, prompt, about text,
               mpAppPtr, mute, and echo off

   Call it between input calls, not from inside a handler. */
XELPRESULT XelpRestart (XELP *ths);

/* XelpPrompt() prints the instance's prompt, as Enter does after a command
   runs: only in CLI mode, through the normal output (so mute applies), and
   nothing when the prompt is 0 or "" or the build has no prompt.  The
   pending line, history and registers are not touched.  Use it for the
   first prompt, once the output is bound. */
XELPRESULT XelpPrompt  (XELP *ths);

#define XELP_SET_ABOUT(ths,pAboutMsg)     (ths.mpAboutMsg=pAboutMsg)/* change the about message        */

/*  Macros to set function pointer arrays	  */
#define XELP_SET_FN_CLI(ths,pfaCLI)	     ((ths).mpCLIModeFuncs=(pfaCLI))   /* load CLI fns table (const or not) */
#define XELP_SET_FN_KEY(ths,pfaKey)	     ((ths).mpKeyModeFuncs=(pfaKey))   /* load KEY fns table (const or not) */
#define XELP_SET_FN_DEF_CLI(ths,pfDef)   (ths.mpfDefCLI=pfDef)        /* default handler for unknown cmds*/
#define XELP_SET_FN_DEF_KEY(ths,pfDef)   (ths.mpfDefKey=pfDef)        /* default handler for unmapped keys*/

/*  Macros to set Platform Abstraction Layer Functions.

    Each setter first makes an arity check: a call to the function with the
    0.4.0 argument list, inside "0 && (...)", so it is type-checked by the
    compiler but never evaluated and generates no code.  A callback written
    for 0.3.x (without the XELP* argument) passes too many arguments and is a
    hard compile error on every C89 compiler, not just a warning.

    Because of that check, a setter cannot take 0.  XelpInit() already clears
    every callback; to unbind one at run time use the XELP_CLR_FN_* macros. */
#define XELP_SET_FN_OUT(ths,pfOut) \
    ((void)(0 && ((pfOut)((XELP*)0, '\0'), 0)), (ths).mpfOut = (pfOut))          /* print out chars     */
#define XELP_SET_FN_THR(ths,pfThru) \
    ((void)(0 && ((pfThru)((XELP*)0, '\0'), 0)), (ths).mpfPassThru = (pfThru))   /* Thru callback       */
#define XELP_SET_FN_ERR(ths,pfErr) \
    ((void)(0 && ((pfErr)((XELP*)0, '\0'), 0)), (ths).mpfErr = (pfErr))          /* Error callback      */
#define XELP_SET_FN_EMCHG(ths,pfEMCHG) \
    ((void)(0 && ((pfEMCHG)((XELP*)0, 0), 0)), (ths).mpfEditModeChg = (pfEMCHG)) /* Entry Mode Change   */
#define XELP_SET_FN_BKSP(ths,pfBKSP) \
    ((void)(0 && ((pfBKSP)((XELP*)0), 0)), (ths).mpfBksp = (pfBKSP))             /* Handle Backspace    */

#define XELP_CLR_FN_OUT(ths)    ((ths).mpfOut = 0)
#define XELP_CLR_FN_THR(ths)    ((ths).mpfPassThru = 0)
#define XELP_CLR_FN_ERR(ths)    ((ths).mpfErr = 0)
#define XELP_CLR_FN_EMCHG(ths)  ((ths).mpfEditModeChg = 0)
#define XELP_CLR_FN_BKSP(ths)   ((ths).mpfBksp = 0)

/*  Application context pointer (see mpAppPtr above).  Set 0 to clear. */
#define XELP_SET_APP_PTR(ths,ptr)  ((ths).mpAppPtr = (ptr))
#define XELP_GET_APP_PTR(ths)      ((ths).mpAppPtr)

#define XELP_SET_VAL_CLI_PROMPT(ths,prompt)	((ths).mpPrompt = (prompt))   /* per instance, any time; stored by ptr: \0 terminated, must outlive its use (TIO-21) */

/* Register access macros -- callee-clobbers-all convention.
   R0: command status (written by engine after dispatch).
   R1-R3: command-specific return values (engine never touches these).
   All registers may be overwritten by any command call. 
   */
#define XELP_R0(ths) ((ths).mR[0])
#define XELP_R1(ths) ((ths).mR[1])
#define XELP_R2(ths) ((ths).mR[2])
#define XELP_R3(ths) ((ths).mR[3])

#define XELP_SET_R0(ths,val) ((ths).mR[0]=(val))
#define XELP_SET_R1(ths,val) ((ths).mR[1]=(val))
#define XELP_SET_R2(ths,val) ((ths).mR[2]=(val))
#define XELP_SET_R3(ths,val) ((ths).mR[3]=(val))


/* Echo and output control constants */
#define XELP_ECHO_NORMAL  '\0'   /* echo typed char as-is (default) */
#define XELP_ECHO_OFF     '\1'   /* suppress echo entirely          */

/* Echo and output control macros */
#define XELP_SET_OUT_ENABLE(ths, val)  ((ths).mOutEnable = (val))
#define XELP_GET_OUT_ENABLE(ths)       ((ths).mOutEnable)
#define XELP_SET_ECHO(ths, ch)         ((ths).mEchoChar = (ch))
#define XELP_GET_ECHO(ths)             ((ths).mEchoChar)

#ifdef XELP_ENABLE_HELP
XELPRESULT XelpHelp	        (XELP *ths);                             /* print online help (if avail)    */
#endif

/* Xelp API functions */
XELPRESULT XelpOut 		    (XELP *ths, const char* msg, int maxlen);/* print string                    */
XELPRESULT XelpPutc         (XELP *ths, char c);                     /* print single char               */
XELPRESULT XelpErr          (XELP *ths, const char* msg, int maxlen);/* print to the error channel      */

/* XelpCopy() copies an instance and rebases its internal buffer pointers
   onto dst's own buffers, so the copy can be driven independently.  Use it
   to configure one console once and clone it per transport, then rebind
   the copy's output and application context.  Everything else is copied by
   value and stays borrowed: the about text, prompt, both tables, every
   callback and mpAppPtr point at the same objects as the original and need
   the same lifetime guarantees.  XelpCopy(x, x) does nothing.  Do not copy
   an instance while one of its handlers is running.  No library calls:
   the copy is an explicit byte loop (see xelp.c).
   Returns XELP_S_OK; XELP_E_LAYOUT if the caller was built with other
   settings than xelp.c (dst is then marked refused), or if src was never
   initialized (dst is not touched). */
XELPRESULT XelpCopyLayout   (XELP *dst, const XELP *src, unsigned int layout);
XELPRESULT XelpCopy         (XELP *dst, const XELP *src);   /* the function; calls use the macro below */
#define XelpCopy(dst, src)  XelpCopyLayout((dst), (src), XELP_LAYOUT_SIG)

#ifdef XELP_ENABLE_CLI
/* XelpDiscardInput() silently cancels pending interactive input: the
   partial command line, cursor, key-sequence accumulator, CR/LF coalescing
   and any active history browse.  Saved history, mode, tables, callbacks,
   output and echo settings, mpAppPtr and registers are kept.  For a
   transport that loses bytes or changes sessions.  Call it on an
   initialized instance between input or dispatch calls; calls from inside
   a command handler are outside the contract. */
void       XelpDiscardInput (XELP *ths);
#endif
#define XELP_XB_OUT(x,xb)   (XelpOut(x,xb.p,(int)(xb.e-xb.p)))       /* print a XelpBuf from cur pos    */
XELPRESULT XelpExecKC		(XELP *ths, XELPKEYCODE key);		     /* execute key command             */
XELPRESULT XelpParse 		(XELP *ths, const char *buf, int blen);  /* execute CLI or script commands  */
XELPRESULT XelpParseXB      (XELP *ths, XelpBuf *script);            /* execute CLI or script commands  */
XELPRESULT XelpParseKey 	(XELP *ths, char key);				     /* handle keypress at CLI          */

/* XelpTokLineXB is the main tokenizer: it returns the next token or the next whole line.             */
XELPRESULT XelpTokLineXB (XelpBuf *buf, XelpBuf *tok, int srchType);
XELPRESULT XelpTokN (XelpBuf *buf, int n, XelpBuf *tok);
XELPRESULT XelpNumToks (XelpBuf *buf, int *n);

/*****************************************************************************
 XelpArgs -- sequential argument iterator for CLI command handlers.

 Provides O(1)-per-token left-to-right iteration.  argv[0] is the command
 name (no auto-skip).  XelpNextTok yields a XelpBuf (tok.s = start,
 tok.p = end); use XELP_XB_PTR/XELP_XB_LEN or pass to XelpStrEq2.
 Tokens are NOT null-terminated (buffer is not modified).
 Token pointers are valid only during the callback.
 */
typedef struct {
    XelpBuf buf;    /* tokenizer state (cursor advances as tokens are consumed) */
} XelpArgs;

XELPRESULT XelpArgsInit  (XelpArgs *a, const char *args, int len);
XELPRESULT XelpNextTok   (XelpArgs *a, XelpBuf *tok);
XELPRESULT XelpNextNum   (XelpArgs *a, XELPNUM *val);   /* next token as a signed number */
XELPRESULT XelpArgCount  (XelpArgs *a, int *n);

/* Direct-access argument helpers (random access, O(N) per call).
   Arg 0 is the command name, arg 1 is the first real argument. */
XELPRESULT XelpArgNum (const char *args, int len, int n, XELPNUM *val);  /* arg n as a signed number */
XELPRESULT XelpArgStr (const char *args, int len, int n,
                       const char **s, int *slen);

#ifdef XELP_ENABLE_ARGV
/* Tokenize args into argc/argv using ths->mArgvBuf as scratch buffer.
   Strips quotes, processes escape sequences, null-terminates each token.
   argv[0] = command name per argc/argv convention.
   Returns XELP_E_ERR if input exceeds scratch buffer or too many args. */
XELPRESULT XelpBuf2Argv(XELP *ths, const char *args, int len,
                         int *argc, const char **argv, int maxargs);

/* Get argv[n] as a signed number (XelpStrToNum rules).  XELP_E_ERR if n is out
   of range or not numeric, XELP_E_OVERFLOW if it does not fit. */
XELPRESULT XelpArgvNum(const char **argv, int argc, int n, XELPNUM *val);

/* Get argv[n] as a string pointer and length. */
XELPRESULT XelpArgvStr(const char **argv, int argc, int n, const char **s, int *slen);

/* Convenience macro for command handlers (C99+ / C++).
   Declares local 'int argc' and 'const char *argv[XELP_ARGV_MAX]',
   tokenizes args, returns XELP_E_ERR on failure.
   Place at the top of a handler body, before other statements. */
#define XELP_PARSE_ARGV(ths, args, len) \
    const char *argv[XELP_ARGV_MAX]; \
    int argc = 0; \
    if (XelpBuf2Argv((ths), (args), (len), &argc, argv, XELP_ARGV_MAX) \
        != XELP_S_OK) \
        return XELP_E_ERR
#endif

int        XelpStrLen(const char* c);                               /* compute length of null terminated string. */ 
XELPRESULT XelpStrEq (const char* pbuf, int blen, const char *cmd);
XELPRESULT XelpStrEq2 (const char* pbuf, const char* pend, const char *cmd);
/*****************************************************************************
 Numbers.  Signed and unsigned APIs, typed XELPNUM / XELPUNUM (see xelpcfg.h).

 Parsing: a bounded, read-only span; leading and trailing spaces and tabs are
 trimmed and the whole rest must be the numeral.  Decimal, hex with a 0x or 0X
 prefix, or hex with an h suffix (FFh).  The signed parser accepts an optional
 + or -; the unsigned parser accepts an optional + and rejects -.  Returns
 XELP_S_OK, XELP_E_OVERFLOW for a valid numeral outside the type's range, or
 XELP_E_ERR for anything malformed.  On failure *value is left unchanged.

 Output (XELP_ENABLE_NUMOUT): fmt = flags | minimum width (0..31).  The width
 covers the whole field, sign and 0x included, as in printf.  With ZPAD the
 zeros go between the sign/prefix and the digits.  Hex digits are lowercase.
 A negative number in hex prints as -0x... .  Output goes through the
 instance's output path, so mute applies.  No division is used anywhere.

 Round trip: decimal and XELP_NUM_HEX|XELP_NUM_PFX output parse back to the
 same value across each type's full range.  Unprefixed hex is for display.

   XelpOutNum (ths, -12, 0);                                       "-12"
   XelpOutUNum(ths, a, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 10);  "0x2000fff0"
 */
#define XELP_NUM_DEC    0x000   /* decimal (default)                      */
#define XELP_NUM_HEX    0x100   /* hexadecimal, lowercase digits          */
#define XELP_NUM_ZPAD   0x400   /* pad with '0' instead of ' '            */
#define XELP_NUM_PFX    0x800   /* "0x" prefix (hex round trips)          */
#define XELP_NUM_WIDTH(fmt) ((fmt) & 0x1F)

#ifdef XELP_ENABLE_CLI
XELPRESULT XelpStrToNum (const char *span, int len, XELPNUM  *value);
XELPRESULT XelpStrToUNum(const char *span, int len, XELPUNUM *value);
#endif
#ifdef XELP_ENABLE_NUMOUT
XELPRESULT XelpOutNum   (XELP *ths, XELPNUM  v, int fmt);
XELPRESULT XelpOutUNum  (XELP *ths, XELPUNUM v, int fmt);
#endif
XELPRESULT XelpFindTok(XelpBuf *x, const char *t0s, const char *t0e, int srchType); /* find matching tok (next tok || next label) */

/* XelpBufCmp() compare buffers / string */
XELPRESULT XelpBufCmp (const char *as, const char *ae, const char *bs, const char * be, int cmpType); 
#define XELP_CMP_TYPE_BUF   (0x00) /* both buffers are only tested for byte for byte comparison by length (\0 is ignored)       */
#define XELP_CMP_TYPE_A0    (0x01) /* buffer a also treats \0 as a end of buffer                                                */
#define XELP_CMP_TYPE_A0B0  (0x11) /* if either buffer has \0 that is treated as the end of the buffer like in stdlib::strcmp() */


#ifdef __cplusplus
}
#endif

#endif /* __XELPh__ */
