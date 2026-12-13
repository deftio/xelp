/*
 * commands.h -- the commands every xelp C++ platform example shares.
 *
 * This file and commands.cpp are byte-identical in every examples/cpp/
 * directory (`make validate` checks), so a command written here builds
 * unchanged on POSIX, Arduino, ESP-IDF, the Pico SDK and bare metal.
 * Platform code lives in one other file (platform.cpp, or the .ino on
 * Arduino); every line there that you may need to change is marked PORT:.
 */
#ifndef XELP_EXAMPLE_COMMANDS_H
#define XELP_EXAMPLE_COMMANDS_H

#include "XelpCLI.h"

/* About text for init()/begin(). */
extern const char kAbout[];

/* The shared handlers, for platforms that build a bigger table. */
void       cmd_info(XelpCLI& c, int argc, const char** argv);
XELPRESULT cmd_led (XelpCLI& c, int argc, const char** argv);
XELPRESULT cmd_num (XelpCLI& c, int argc, const char** argv);
void       cmd_echo(XelpCLI& c, int argc, const char** argv);

/* The shared table entries.  A platform that adds its own commands writes
     XELP_CMD_TABLE(kMine, XELP_EXAMPLE_COMMANDS, XELP_CMD(cmd_extra, "extra", "platform command"));
   and still gets every shared command from this one definition. */
#define XELP_EXAMPLE_COMMANDS \
    XELP_CMD(cmd_info, "info", "library version"), \
    XELP_CMD(cmd_led,  "led",  "led <n> on|off"), \
    XELP_CMD(cmd_num,  "num",  "num <n> -- decimal and hex"), \
    XELP_CMD(cmd_echo, "echo", "echo <args...>")

/* The command table: help is built in, then the shared commands.
   One const table serves any number of consoles.  commands.cpp defines it
   with XELP_CMD_TABLE_EXTERN; this declaration lets other files use it. */
extern const XelpCLI::Cmd kCommands[];

/* For cli.onUnknown(): reports a command that is not in the table. */
XELPRESULT unknown_command(XelpCLI& c, const char* line, int len);

/* Provided by the platform file: switch LED n on or off. */
void led_set(int n, bool on);

#endif
