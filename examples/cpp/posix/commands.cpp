/*
 * commands.cpp -- the commands every xelp C++ platform example shares.
 * Byte-identical in every examples/cpp/ directory.  See commands.h.
 *
 * Each handler is a plain function taking the console that ran it, so its
 * output goes back to that console, whichever port it is on.
 */
#include "commands.h"

const char kAbout[] = "xelp example -- type help\n";

/* info: library version, from XELP_VERSION (0x00MMmmpp) */
void cmd_info(XelpCLI& c, int, const char**)
{
    c.print("xelp ");
    c.print((unsigned)((XELP_VERSION >> 16) & 0xFF)); c.print('.');
    c.print((unsigned)((XELP_VERSION >> 8) & 0xFF));  c.print('.');
    c.println((unsigned)(XELP_VERSION & 0xFF));
}

/* led <n> on|off: one handler for every LED, reading its arguments and
   calling the platform's led_set().  Per-command data lives here, not in
   the table. */
XELPRESULT cmd_led(XelpCLI& c, int argc, const char** argv)
{
    XELPNUM n;
    bool on  = XelpCLI::argIs(argv, argc, 2, "on");
    bool off = XelpCLI::argIs(argv, argc, 2, "off");
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK ||
        n < 0 || n > 31 || !(on || off)) {
        c.println("usage: led <0-31> on|off");
        return XELP_E_ERR;
    }
    led_set((int)n, on);
    c.print("led ");
    c.print((int)n);
    c.println(on ? " on" : " off");
    return XELP_S_OK;
}

/* num <n>: a number in decimal and hex, with xelp's own formatter */
XELPRESULT cmd_num(XelpCLI& c, int argc, const char** argv)
{
    XELPNUM v;
    if (argc != 2 || XelpCLI::argNum(argv, argc, 1, &v) != XELP_S_OK) {
        c.println("usage: num <n>   (decimal, 0x hex or h-suffix hex)");
        return XELP_E_ERR;
    }
    c.printNum(v);
    c.print("  ");
    c.printNum(v, XELP_NUM_HEX | XELP_NUM_PFX);
    c.println();
    c.r1() = (XELPREG)v;
    return XELP_S_OK;
}

/* echo <args...>: print the arguments back */
void cmd_echo(XelpCLI& c, int argc, const char** argv)
{
    for (int i = 1; i < argc; i++) {
        if (i > 1) c.print(' ');
        c.print(argv[i]);
    }
    c.println();
}

/* unknown commands: say so, and keep XELP_E_CMDNOTFOUND in r0() */
XELPRESULT unknown_command(XelpCLI& c, const char* line, int len)
{
    int n = 0;
    while (n < len && line[n] != ' ' && line[n] != '\t') n++;   /* first word */
    c.print("unknown command: ");
    c.println(line, n);
    return XELP_E_CMDNOTFOUND;
}

const XelpCLI::Cmd kCommands[] = {
    XELP_EXAMPLE_COMMANDS,
    XELP_FUNC_ENTRY_LAST
};
