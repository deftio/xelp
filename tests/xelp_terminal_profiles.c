/* Terminal conformance for every mode combination (TIO-17), including the
   builds without CLI that cannot run the full unit suite.  Each check prints
   "PASS TIO-xx: ..." or "FAIL TIO-xx: ..."; `make io-contract` reads the
   logs, and the program exits nonzero on any failure. */
#include <stdio.h>
#include "xelp.h"

typedef struct {
    char bytes[64];
    int count;
} Capture;

static int failures;

static void check(int ok, const char *msg)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", msg);
    if (!ok) failures++;
}

static void put(XELP *x, char c)
{
    Capture *out = (Capture *)XELP_GET_APP_PTR(*x);
    if (out->count < (int)sizeof(out->bytes)) out->bytes[out->count++] = c;
}

#ifdef XELP_ENABLE_THR
static Capture passed;
static void thr(XELP *x, char c)
{
    (void)x;
    if (passed.count < (int)sizeof(passed.bytes)) passed.bytes[passed.count++] = c;
}
#endif

#ifdef XELP_ENABLE_KEY
static XELPKEYCODE lastKey;
static int keyCount;
static XELPRESULT key(XELP *x, XELPKEYCODE k)
{
    (void)x;
    lastKey = k;
    keyCount++;
    return XELP_W_WARN;
}
static const XELPKeyFuncMapEntry keys[] = {
    { &key, '1', "one" },
    XELP_FUNC_ENTRY_LAST
};
#endif

static void feed(XELP *x, const char *s, int n)
{
    int i;
    for (i = 0; i < n; i++) XelpParseKey(x, s[i]);
}
#define FEED(x, lit) feed((x), (lit), (int)sizeof(lit) - 1)

static void setup(XELP *x, Capture *out, const char *about)
{
    XelpInit(x, about);
    out->count = 0;
    XELP_SET_APP_PTR(*x, out);
    XELP_SET_FN_OUT(*x, &put);
}

int main(void)
{
    XELP x;
    Capture out;

    /* TIO-17: the starting mode is the first compiled of CLI, KEY, THR. */
    setup(&x, &out, "terminal profiles");
#if defined(XELP_ENABLE_CLI)
    check(x.mCurMode == XELP_MODE_CLI, "TIO-17: starts in CLI");
#elif defined(XELP_ENABLE_KEY)
    check(x.mCurMode == XELP_MODE_KEY, "TIO-17: KEY-only and KEY+THR builds start in KEY");
#else
    check(x.mCurMode == XELP_MODE_THR, "TIO-17: THR-only build starts in THR");
#endif

#ifdef XELP_ENABLE_KEY
    XELP_SET_FN_KEY(x, keys);
#endif
#if defined(XELP_ENABLE_HELP) && defined(XELP_ENABLE_KEY) && !defined(XELP_ENABLE_CLI)
    {
        /* TIO-20: the key section pads to its longest key name. */
        static const XELPKeyFuncMapEntry named[] = {
            { &key, '1', "one" },
            { &key, XELP_KEYCODE_UP, "up" },
            XELP_FUNC_ENTRY_LAST
        };
        static const char want[] = "terminal profiles\nKey functions\n1   one\nUp  up\n";
        int i, same;
        XELP_SET_FN_KEY(x, named);
        out.count = 0;
        XelpHelp(&x);
        same = out.count == (int)sizeof(want) - 1;
        for (i = 0; same && i < out.count; i++) same = out.bytes[i] == want[i];
        check(same, "TIO-20: KEY help pads to the longest key name");
        XELP_SET_FN_KEY(x, keys);
    }
#endif
#ifdef XELP_ENABLE_THR
    XELP_SET_FN_THR(x, &thr);
#endif

#ifdef XELP_ENABLE_CLI
    /* TIO-03: the Enter bytes this build accepts. */
    XelpParseKey(&x, 'a');
    check(out.count == 1 && out.bytes[0] == 'a', "TIO-01: CLI echoes a typed character");
    out.count = 0;
    XelpParseKey(&x, '\r');
#ifdef XELP_ENTER_CR
    check(out.count != 0 && out.bytes[0] == '\n', "TIO-03: CR is Enter");
#else
    check(out.count == 0, "TIO-03: CR is not Enter in an LF-only build");
#endif
    out.count = 0;
    XelpParseKey(&x, '\n');
#if defined(XELP_ENTER_CR) && defined(XELP_ENTER_LF)
    check(out.count == 0, "TIO-03: the LF after a CLI CR is the same Enter");
#elif defined(XELP_ENTER_CR)
    check(out.count == 0, "TIO-03: LF is not Enter in a CR-only build");
#else
    check(out.count != 0 && out.bytes[0] == '\n', "TIO-03: LF is Enter");
#endif
#if !defined(XELP_ENABLE_KEY) || !defined(XELP_ENABLE_THR)
    /* a switch key for a compiled-out mode is an ordinary (ignored) control */
    XelpDiscardInput(&x);
    out.count = 0;
    FEED(&x, "\x1b" "b\x14" "c");
    check(x.mCurMode == XELP_MODE_CLI || x.mCurMode == XELP_MODE_KEY || x.mCurMode == XELP_MODE_THR,
          "TIO-04: mode stays valid");
#if !defined(XELP_ENABLE_KEY) && !defined(XELP_ENABLE_THR)
    check(x.mCurMode == XELP_MODE_CLI && out.count == 2 && out.bytes[0] == 'b' && out.bytes[1] == 'c',
          "TIO-17: Esc and Ctrl+T are ordinary keys when KEY and THR are compiled out");
#endif
#endif
#endif

#ifdef XELP_ENABLE_KEY
    /* TIO-05: KEY dispatch, unbound keys, sequences. */
#ifdef XELP_ENABLE_CLI
    FEED(&x, "\x1b");               /* Esc waits; the next byte resolves it */
#endif
    XELP_SET_R0(x, 41);
    keyCount = 0;
    XelpParseKey(&x, '1');
    check(x.mCurMode == XELP_MODE_KEY && keyCount == 1 && lastKey == '1' && XELP_R0(x) == XELP_W_WARN,
          "TIO-05: a bound key runs its handler and r0 holds the result");
    out.count = 0;
    XelpParseKey(&x, '9');
    check(XELP_R0(x) == XELP_S_NOTFOUND && out.count == 0, "TIO-05: unbound key with no default sets XELP_S_NOTFOUND");
    XELP_SET_FN_DEF_KEY(x, &key);
    FEED(&x, "\x1bOA");
    check(lastKey == XELP_KEYCODE_UP, "TIO-02: SS3 Up arrives in KEY as XELP_KEYCODE_UP");
    keyCount = 0;
    FEED(&x, "\x1b[15~\x1b[1;5A");
    check(keyCount == 0, "TIO-02: long CSI keys are consumed without dispatch");
    FEED(&x, "\x1b" "q");
    check(keyCount == 2 && lastKey == 'q' && x.mCurMode == XELP_MODE_KEY,
          "TIO-04: Esc in KEY is an ordinary key, then q, once each");
    FEED(&x, "\r\n");
    check(lastKey == '\n' && keyCount == 4, "TIO-03: KEY receives CR and LF separately");
#endif

#ifdef XELP_ENABLE_THR
    /* TIO-18: THR forwards single bytes unchanged. */
#if defined(XELP_ENABLE_CLI) || defined(XELP_ENABLE_KEY)
    XelpParseKey(&x, XELPKEY_THR);
#endif
    check(x.mCurMode == XELP_MODE_THR, "TIO-04: Ctrl+T reaches THR when a pass-through is set");
    XELP_SET_R0(x, 41);
    passed.count = 0;
    FEED(&x, "\r\n\0\xff\x1b[A\x14");
    check(passed.count == 5 && passed.bytes[0] == '\r' && passed.bytes[1] == '\n' && passed.bytes[2] == 0 &&
          (unsigned char)passed.bytes[3] == 0xff && passed.bytes[4] == 0x14,
          "TIO-18: CR, LF, NUL, 0xff and Ctrl+T forwarded, arrows consumed");
    check(XELP_R0(x) == 41, "TIO-18: forwarding leaves r0 alone");
#endif

    /* TIO-06: recovery.  With CLI, discard; without it, initialize again. */
    FEED(&x, "\x1b[");
#ifdef XELP_ENABLE_CLI
    XelpDiscardInput(&x);
    out.count = 0;
#if defined(XELP_ENABLE_KEY) || defined(XELP_ENABLE_THR)
    XelpParseKey(&x, XELPKEY_CLI);
#endif
    XelpParseKey(&x, 'A');
    check(out.count == 1 && out.bytes[0] == 'A', "TIO-06: discard drops a pending sequence");
#else
    setup(&x, &out, "fresh session");
#ifdef XELP_ENABLE_KEY
    XELP_SET_FN_DEF_KEY(x, &key);
    XelpParseKey(&x, 'A');
    check(lastKey == 'A', "TIO-06: reinitializing starts a fresh decoder (KEY)");
#else
    XELP_SET_FN_THR(x, &thr);
    passed.count = 0;
    XelpParseKey(&x, 'A');
    check(passed.count == 1 && passed.bytes[0] == 'A', "TIO-06: reinitializing starts a fresh decoder (THR)");
#endif
#endif

    /* TIO-06: XelpRestart drops a pending sequence in every build, returns
       to the starting mode and keeps the setup (callbacks, tables). */
    FEED(&x, "\x1b[");
    check(XelpRestart(&x) == XELP_S_OK, "TIO-06: XelpRestart works in this build");
    out.count = 0;
#if defined(XELP_ENABLE_CLI)
    XelpParseKey(&x, 'B');
    check(x.mCurMode == XELP_MODE_CLI && out.count == 1 && out.bytes[0] == 'B',
          "TIO-06: restart drops a pending sequence and returns to CLI");
#elif defined(XELP_ENABLE_KEY)
    lastKey = 0;
    XelpParseKey(&x, 'B');
    check(x.mCurMode == XELP_MODE_KEY && lastKey == 'B', "TIO-06: restart keeps the key handler (KEY)");
#else
    passed.count = 0;
    XelpParseKey(&x, 'B');
    check(x.mCurMode == XELP_MODE_THR && passed.count == 1 && passed.bytes[0] == 'B',
          "TIO-06: restart keeps the pass-through (THR)");
#endif
#if !defined(XELP_ENABLE_CLI)
    out.count = 0;
    check(XelpPrompt(&x) == XELP_S_OK && out.count == 0, "TIO-21: XelpPrompt prints nothing without CLI");
#endif

#if !defined(XELP_ENABLE_CLI)   /* these profiles keep the default prompt */
    {
        /* TIO-21: a build without CLI keeps the prompt setter, as 0.4.2 did,
           so setup code shared with CLI builds compiles.  It prints nothing. */
        int i, shown = 0;
        XELP_SET_VAL_CLI_PROMPT(x, "p>");
        out.count = 0;
        FEED(&x, "A\r\n");
        for (i = 0; i < out.count; i++) if (out.bytes[i] == '>') shown = 1;
        check(x.mpPrompt != 0 && !shown, "TIO-21: the prompt setter builds without CLI and prints nothing");
    }
#endif

    return failures ? 1 : 0;
}
