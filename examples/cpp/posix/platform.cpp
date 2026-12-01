/*
 * platform.cpp -- xelp C++ example, POSIX (Linux, macOS, WSL).
 *
 * Everything platform-specific is in this file.  Lines you may need to
 * change are marked PORT:.  The commands are in commands.cpp, identical on
 * every platform.
 *
 * Build and run:   make run        (or: make, then ./build/xelp-example)
 * Type "help".  CTRL-C or CTRL-D quits.
 */
#include <stdio.h>
#include <unistd.h>
#include <termios.h>

#include "XelpCLI.h"
#include "commands.h"

/* Per-port context, attached with setAppPtr().  It must outlive the console
   (here it is static), and xelp only borrows it. */
struct Port {
    int fd;                                   /* PORT: your output handle */
};
static Port gStdout = { 1 };

/* PORT: send one byte to the port the calling console is attached to */
static void port_out(XELP* x, char c)
{
    Port* p = static_cast<Port*>(XelpCLI::from(x).appPtr());
    if (p) { if (write(p->fd, &c, 1) < 0) { /* nothing useful to do */ } }
}

/* PORT: the example's LEDs are bits in a variable */
static unsigned long gLeds;
void led_set(int n, bool on)
{
    if (on) gLeds |=  (1UL << n);
    else    gLeds &= ~(1UL << n);
}

static XelpCLI cli;

int main()
{
    /* PORT: raw, unechoed input when stdin is a terminal (xelp echoes) */
    struct termios saved, raw;
    bool tty = isatty(0) && tcgetattr(0, &saved) == 0;
    if (tty) {
        raw = saved;
        raw.c_lflag &= ~(ICANON | ECHO | ISIG);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(0, TCSANOW, &raw);
    }

    /* init() first: it resets everything, including the app pointer */
    cli.init(kAbout, &port_out);
    cli.setAppPtr(&gStdout);
    cli.commands(kCommands);
    cli.onUnknown(&unknown_command);
    cli.parseKey('\n');                      /* first prompt */

    /* one task owns the console: read a byte, feed it, repeat */
    unsigned char c;
    while (read(0, &c, 1) == 1) {
        if (c == 0x03 || c == 0x04) break;   /* CTRL-C, CTRL-D */
        cli.parseKey((char)c);
    }

    if (tty) tcsetattr(0, TCSANOW, &saved);
    putchar('\n');
    return 0;
}
