/*
 * platform.cpp -- xelp C++ example, bare metal (any MCU, no OS, no libc).
 *
 * Fill in the two PORT: functions for your UART and build platform.cpp,
 * commands.cpp and xelp.c with your toolchain.  Nothing else is needed:
 * no heap, no C or C++ library, no startup-time constructors.
 */
#include "XelpCLI.h"
#include "commands.h"

/* PORT: send one byte (for example: wait for TX empty, write the data register) */
static void uart_put(char c) { (void)c; }

/* PORT: return true and the byte in *c when one has been received */
static bool uart_get(char* c) { (void)c; return false; }

/* PORT: switch LED n on or off */
void led_set(int n, bool on) { (void)n; (void)on; }

static void out(XELP*, char c) { uart_put(c); }

int main()
{
    /* The console lives in main()'s frame: main never returns, and a local
       needs no global-constructor support from your startup code. */
    XelpCLI cli;
    cli.init(kAbout, &out);
    cli.commands(kCommands);
    cli.onUnknown(&unknown_command);
    cli.parseKey('\n');                /* first prompt */

    for (;;) {                         /* one task owns the console */
        char c;
        if (uart_get(&c))
            cli.parseKey(c);
    }
}
