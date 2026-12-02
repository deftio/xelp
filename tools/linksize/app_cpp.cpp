// Linked-size app, C++ (0.4.0): two consoles, one const table, cmd<&fn>.
#include "XelpCLI.h"

static volatile char* const UART_TX[2] = { (volatile char*)0x40004000, (volatile char*)0x40004400 };
static volatile int gSink;

static void out(XELP* x, char c) { *UART_TX[(int)(long)XelpCLI::from(x).appPtr()] = c; }
static XELPRESULT cmd_set(XelpCLI& c, int argc, const char** argv) {
    XELPNUM v;
    if (XelpCLI::argNum(argv, argc, 1, &v) != XELP_S_OK) return XELP_E_ERR;
    gSink = (int)v; c.println("ok"); return XELP_S_OK;
}
static void cmd_num(XelpCLI& c, int, const char**) { c.printNum(gSink, XELP_NUM_HEX | XELP_NUM_PFX); c.println(); }
static void cmd_who(XelpCLI& c, int, const char**) { c.println((int)(long)c.appPtr()); }
static const XelpCLI::Cmd kCmds[] = {
    { &XelpCLI::cmd<&cmd_set>, "set", "set <n>" },
    { &XelpCLI::cmd<&cmd_num>, "num", "show" },
    { &XelpCLI::cmd<&cmd_who>, "who", "which console" },
    XELP_FUNC_ENTRY_LAST
};

int main()
{
    XelpCLI cli[2];                  // in main's frame: no global constructors needed
    for (int i = 0; i < 2; i++) {
        cli[i].init("linked-size app", &out);
        cli[i].setAppPtr((void*)(long)i);
        cli[i].commands(kCmds);
    }
    for (;;) { cli[gSink & 1].parseKey((char)gSink); }
}
