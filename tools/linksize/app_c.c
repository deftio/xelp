/* Linked-size app, C89: two consoles on two UARTs, the platform callbacks,
   number parsing and history.  Builds against 0.3.5 and 0.4.0 (the callback
   signatures differ; everything else is the same code). */
#include "xelp.h"

static volatile char *const UART_TX[2] = { (volatile char *)0x40004000, (volatile char *)0x40004400 };
static volatile int gSink;

#if XELP_VERSION >= 0x00000400UL
static void out(XELP *x, char c) { *UART_TX[(int)(long)XELP_GET_APP_PTR(*x)] = c; }
static void bksp(XELP *x) { out(x, '\b'); out(x, ' '); out(x, '\b'); }
static XELPRESULT cmd_set(XELP *x, const char *a, int n) {
    XELPNUM v;
    if (XelpArgNum(a, n, 1, &v) != XELP_S_OK) return XELP_E_ERR;
    gSink = (int)v; XelpOut(x, "ok\n", 0); return XELP_S_OK;
}
#else
static void out0(char c) { *UART_TX[0] = c; }
static void out1(char c) { *UART_TX[1] = c; }
static void bksp0(void) { out0('\b'); out0(' '); out0('\b'); }
static void bksp1(void) { out1('\b'); out1(' '); out1('\b'); }
static XELPRESULT cmd_set(XELP *x, const char *a, int n) {
    int v;
    if (XelpArgInt(a, n, 1, &v) != XELP_S_OK) return XELP_E_ERR;
    gSink = v; XelpOut(x, "ok\n", 0); return XELP_S_OK;
}
static XELPRESULT cmd_help(XELP *x, const char *a, int n) { (void)a; (void)n; return XelpHelp(x); }
#endif

static const XELPCLIFuncMapEntry cmds[] = {
    { &cmd_set, "set", "set <n>" },
#if XELP_VERSION < 0x00000400UL
    { &cmd_help, "help", "help" },
#endif
    XELP_FUNC_ENTRY_LAST
};
static XELP cli[2];

int main(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        XelpInit(&cli[i], "linked-size app");
#if XELP_VERSION >= 0x00000400UL
        XELP_SET_FN_OUT(cli[i], &out);
        XELP_SET_FN_BKSP(cli[i], &bksp);
        XELP_SET_APP_PTR(cli[i], (void *)(long)i);
#else
        XELP_SET_FN_OUT(cli[i], i ? &out1 : &out0);
        XELP_SET_FN_BKSP(cli[i], i ? &bksp1 : &bksp0);
#endif
        XELP_SET_FN_CLI(cli[i], (XELPCLIFuncMapEntry *)cmds);
    }
    for (;;) { XelpParseKey(&cli[gSink & 1], (char)gSink); }
}
