/*
 * commands_transcript.cpp -- host test for the commands shared by every
 * examples/cpp/ platform example.
 *
 * Builds examples/cpp/posix/commands.cpp (identical in every example) with
 * a capture port, sets the console up exactly as examples/cpp/posix does,
 * feeds tests/cpp/commands_session.txt byte by byte, and writes the
 * transcript to stdout.  tools/cpp-examples-check.sh compares it with
 * tests/cpp/commands_expected.txt and requires 100% line coverage of
 * commands.cpp.  The posix example run on the same session must produce
 * the same transcript.
 */
#include <stdio.h>
#include "XelpCLI.h"
#include "commands.h"

static void out(XELP*, char c) { putchar(c); }

static unsigned long gLeds;
void led_set(int n, bool on)
{
    if (on) gLeds |=  (1UL << n);
    else    gLeds &= ~(1UL << n);
}

int main(int argc, char** argv)
{
    if (argc != 2) { fprintf(stderr, "usage: %s session.txt\n", argv[0]); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }

    static XelpCLI cli;
    cli.init(kAbout, &out);
    cli.commands(kCommands);
    cli.onUnknown(&unknown_command);
    cli.parseKey('\n');

    int c;
    while ((c = fgetc(f)) != EOF) cli.parseKey((char)c);
    fclose(f);
    putchar('\n');
    /* led 3 on then off: no LEDs left on */
    return gLeds == 0 ? 0 : 1;
}
