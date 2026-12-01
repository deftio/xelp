// Linked-size app, C++ on 0.3.5: the same two consoles and three commands,
// written with the 0.3.5 wrapper (XelpArduino.h desktop path, C++17).
#include "xelp.h"
#include "XelpArduino.h"

static volatile char* const UART_TX[2] = { (volatile char*)0x40004000, (volatile char*)0x40004400 };
static volatile int gSink;
static void out0(char c) { *UART_TX[0] = c; }
static void out1(char c) { *UART_TX[1] = c; }

int main()
{
    XelpCLI cli[2];
    for (int i = 0; i < 2; i++) {
        cli[i].begin("linked-size app", i ? &out1 : &out0);
        cli[i].commands({
            { "set", "set <n>", [](XelpCLI& c, int argc, const char** argv) {
                int v; if (XelpCLI::argInt(argv, argc, 1, &v) == XELP_S_OK) { gSink = v; c.print("ok\n"); } } },
            { "num", "show", [](XelpCLI& c, int, const char**) { c.print("n\n"); } },
            { "who", "which console", [](XelpCLI& c, int, const char**) { c.print("w\n"); } },
        });
    }
    for (;;) { cli[gSink & 1].parseKey((char)gSink); }
}
