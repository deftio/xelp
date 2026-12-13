/**
  SPDX-License-Identifier: BSD-2-Clause

  @xelpcfg.h - header file for xelp command interpreter

  @copy Copyright (c) 2005-2026, M. A. Chatterjee
  @author M A Chatterjee <deftio [at] deftio [dot] com>
  @license BSD 2-Clause, see LICENSE.txt

  This file contains build-flags used to control what features are used in the xelp command library compilation.

  comment in or out to reduce libary size or set configuration such as key map.

 */

#ifndef __XELP_CONFIG_H__
#define __XELP_CONFIG_H__


/****************************************************************************************************
 Key mappings. Prefer control bytes so ordinary CLI text stays available.
 Mode switches take priority over the active mode's input rules.
 */

#ifndef XELPKEY_CLI
#define XELPKEY_CLI      (XELPKEY_CTP)  /* enter command mode     */
#endif
#ifndef XELPKEY_KEY
#define XELPKEY_KEY      (XELPKEY_ESC)  /* enter single key mode  */
#endif
#ifndef XELPKEY_THR
#define XELPKEY_THR      (XELPKEY_CTT)  /* enter thru mode        */
#endif
#ifndef XELPKEY_KILL
#define XELPKEY_KILL     (0x15)         /* Ctrl+U: clear CLI line */
#endif

/****************************************************************************************************
 Enter key detection for interactive mode (XelpParseKey).
 XELP_ENTER_LF: accept LF (\n, 0x0A) as ENTER.
 XELP_ENTER_CR: accept CR (\r, 0x0D) as ENTER.
 Enable both to accept either character — recommended for cross-platform use.
 Only affects interactive input (XelpParseKey); script parsing always uses \n.
 */
#ifndef XELP_ENTER_LF
#define XELP_ENTER_LF  1
#endif
#ifndef XELP_ENTER_CR
#define XELP_ENTER_CR  1
#endif

/****************************************************************************************************
 Escape character mappings:  used to skip symbols that otherwise might be parsed such as ; or "
 */
#ifndef XELP_CLI_ESC
#define XELP_CLI_ESC		('`')		  /* character used  for escaping at command line or in script */
#endif
#ifndef XELP_QUO_ESC
#define XELP_QUO_ESC		('\\')		/* character used  for escaping inside quoted strings        */
#endif

/****************************************************************************************************
 Quoted-string escape map: packed key-value pairs for escape expansion inside
 double-quoted arguments (XelpBuf2Argv).  Each entry is two adjacent chars:
 the first is the character after XELP_QUO_ESC, the second is the replacement
 byte.  A lone '\0' terminates the list.  Characters not in this table pass
 through unchanged (so \\ -> \ and \" -> " work without entries).
 Override to add \r, \0, \a, etc. or set to "" to disable escape expansion.
 */
#ifndef XELP_ESC_MAP
#define XELP_ESC_MAP  "n\x0A" "t\x09"  ""
#endif



/****************************************************************************************************
 Enable CLI Mode.
 definining this flag includes support for interactive command line.  Script support also requires this.

 */
#ifndef XELP_ENABLE_CLI
#define XELP_ENABLE_CLI       1
#endif

/****************************************************************************************************
 Enable Line Editing in CLI Mode.
 When defined, provides cursor movement (left/right, Home/End), mid-line insert,
 and delete-at-cursor using only \b for terminal repositioning.
 Requires XELP_ENABLE_CLI. Adds ~450 bytes on ARM Thumb, ~710 on AVR.
 When not defined, CLI uses append-only input with mpfBksp callback.
 */
#ifndef XELP_ENABLE_LINE_EDIT
#define XELP_ENABLE_LINE_EDIT 1
#endif

/****************************************************************************************************
 Enable Command History (UP/DOWN arrow recall).
 When defined, provides a ring buffer of previously entered commands that can
 be browsed with UP/DOWN arrows. Requires XELP_ENABLE_CLI and XELP_ENABLE_LINE_EDIT.
 XELP_HIST_DEPTH sets the number of commands stored (default 4, overridable via
 compiler flag or xelp_ovr.h when XELP_CONFIG_OVERRIDE is defined).
 RAM cost per instance: XELP_HIST_DEPTH * XELP_CMDBUFSZ (ring) + XELP_CMDBUFSZ
 (stashed in-progress line) + 4 ints (ring indices and saved length).  At the
 defaults on a 32-bit target that is 4*64 + 64 + 16 = 336 bytes.
 The indices are int rather than char deliberately -- see the note on the
 history fields in xelp.h (issue #18).
 Code cost: ~400 bytes on ARM Thumb, ~580 on ARM32, ~650 on AVR (-Os).
 */
#ifndef XELP_ENABLE_HISTORY
#define XELP_ENABLE_HISTORY 1
#endif

/****************************************************************************************************
 Enable structured argument parsing (argc/argv).
 When defined, adds XelpBuf2Argv, XelpArgvNum, and XelpArgvStr functions and a
 dedicated scratch buffer (XELP_ARGVBUFSZ bytes) to each XELP instance.  Provides
 null-terminated tokens with quote and escape processing, and random access by
 index -- the standard argc/argv convention for command handlers.
 Requires XELP_ENABLE_CLI (turned off without it, below).
 RAM cost: XELP_ARGVBUFSZ bytes per instance (separate from the CLI line buffer).
 Code cost: ~530 bytes (x86-64 -Os), ~700 bytes (ARM Thumb -Os).
 Leaving undefined saves both the code and the per-instance RAM.
 */
#ifndef XELP_ENABLE_ARGV
#define XELP_ENABLE_ARGV    1
#endif


/****************************************************************************************************
 Enable KEY Mode.
 definining this flag includes support for key mode (each immediate press is used as a command such as in a menu systems) without pressing ENTER.

 leaving undefined saves about 100-600 bytes (target dependent)
 */
#ifndef XELP_ENABLE_KEY
#define XELP_ENABLE_KEY 	  1
#endif


/****************************************************************************************************
 Enable THRU Mode.
 definining this flag includes support for redirecting key commands to the mpfThru function.
 Thru mode is useful for redirecting all key strokes to another peripheral such as a modem or other serial console based embedded system.

 leaving undefined saves about 40-90 bytes (target dependent)
 */
#ifndef XELP_ENABLE_THR
#define XELP_ENABLE_THR 	  1
#endif

/****************************************************************************************************
 Compile built-in help function.
 Leaving undefined saves ~340-940 bytes. (target dependent)
 XELP_HELP_XXX_STR  are the strings used to prefix sections in the online help.  See examples or docs
 */
#ifndef XELP_ENABLE_NUMOUT
#define XELP_ENABLE_NUMOUT    1   /* XelpOutNum / XelpOutUNum integer output (division-free); parsing comes with CLI */
#endif

#ifndef XELP_ENABLE_HELP
#define XELP_ENABLE_HELP	  1
#endif

/****************************************************************************************************
 Help related controls
 */
#ifndef XELP_HELP_KEY_STR
#define XELP_HELP_KEY_STR    "\nKey functions\n"        /* Help section for single-key press commands such as menus */
#endif
#ifndef XELP_HELP_CLI_STR
#define XELP_HELP_CLI_STR    "\nCLI functions\n"        /* Help string displayed before script or CLI commands      */
#endif
#ifndef XELP_HELP_ABT_STR
#define XELP_HELP_ABT_STR    (ths->mpAboutMsg)		      /* You may set to any null terminated string e.g. "My Embedded System About Message" */
#endif

/* XELP_HELP_CMD -- the command word xelp answers itself with XelpHelp(), when
   XELP_ENABLE_HELP is on.  The application's own table is searched first, so
   a table entry with this name always wins; the built-in runs only when no
   entry matched, before the default handler.  #undef it in xelp_ovr.h to turn
   the built-in off, or redefine it (for example to "?"). */
#ifndef XELP_HELP_CMD
#define XELP_HELP_CMD        "help"
#endif
#ifndef XELP_HELP_CMD_STR
#define XELP_HELP_CMD_STR    "list commands"            /* help line shown for the built-in command */
#endif

/* XELP_HELP_MAXSTR -- how many bytes XelpHelp reads from each help string
   (about text, command names, help strings).  0 (default) means no limit:
   strings print up to their terminator.  A positive value bounds the read,
   which only protects against a string with a missing terminator when at
   least that many bytes are readable.  (0.3.x hardcoded 255.) */
#ifndef XELP_HELP_MAXSTR
#define XELP_HELP_MAXSTR     0
#endif

/* XELP_HELP_PAD -- the column where help descriptions start (TIO-20).  Each
   section pads its names with spaces to its longest name, at most
   XELP_HELP_PAD bytes, then adds two spaces; a longer name gets just the two
   spaces.  0 separates name and description with one tab instead, as before
   0.4.2, and saves the width pass. */
#ifndef XELP_HELP_PAD
#define XELP_HELP_PAD        16
#endif

/****************************************************************************************************
  XELP_CLI_PROMPT -- the default CLI prompt (TIO-21).

  Each instance has its own prompt pointer, mpPrompt.  XelpInit points it at this string, and the CLI
  prints whatever mpPrompt points to.  Change it per instance at any time, for example "ser1>" and
  "ble>" on two ports, or "xelp-admin>" after a login:

    XELP_SET_VAL_CLI_PROMPT(myXelp, "ser1>");    C  (or assign myXelp.mpPrompt directly)
    cli.setPrompt("ser1>");                      C++

  The string is stored by pointer, not copied: it must be null-terminated and outlive its use.
  A null pointer or "" prints no prompt.

  XelpInit reads this setting once per instance; 0.4.2 and earlier read it at every prompt.  A
  setting that calls a function or reads changing state is therefore evaluated only at XelpInit.

  #undef XELP_CLI_PROMPT in xelp_ovr.h to build without a prompt.  That also removes mpPrompt, so
  XELP_SET_VAL_CLI_PROMPT and setPrompt() do not compile in that build.  A build without CLI keeps
  the field and setters, as 0.4.2 did, so setup code shared with CLI builds still compiles; the
  prompt is never printed there.
  In 0.4.2 and earlier the pointer was only used when this was set to (ths->mpPrompt).  That setting
  still compiles (the instance then starts with no prompt until one is set) but is no longer needed.
*/
#ifndef XELP_CLI_PROMPT
#define XELP_CLI_PROMPT		"xelp>"
#endif


/****************************************************************************************************
  XELP_ERR_FALLBACK -- where XelpErr() text goes when no error callback is set.
    0 (default)  drop it.
    1            send it through the normal output channel, which respects mute.  Useful for
                 bring-up builds.  (A fallback that ignored mute would put error text into a
                 data stream, so there is no such option.)
  The error channel itself (XELP_SET_FN_ERR) ignores mute: diagnostics still go out while the
  console is silenced, for example while it streams data.
 */
#ifndef XELP_ERR_FALLBACK
#define XELP_ERR_FALLBACK   0
#endif

/****************************************************************************************************
  XELP_REGS_SZ is the number of callee-clobbers-all return registers per instance.
  R0: command status (written by engine after dispatch).
  R1-R3: command-specific return values (xelp engine never touches these).
  Minimum is 4. Size of each register is set by XELPREG (default is machine int).
 */
#ifndef XELP_REGS_SZ
#define XELP_REGS_SZ    4
#endif

#ifndef XELPREG
#define XELPREG int    /* can change this to a valid C type for your plaform. eg. short, long, _int64 */
#endif

/****************************************************************************************************
  XELP_CMDBUFSZ is the CLI input buffer size in bytes.
  Must be at least 16. The default of 64 is suitable for most embedded targets.
  Override with -DXELP_CMDBUFSZ=128 on the compiler command line, or in xelp_ovr.h.
  RAM cost: XELP_CMDBUFSZ bytes per instance (plus history if enabled).
 */
#ifndef XELP_CMDBUFSZ
#define XELP_CMDBUFSZ       (64)
#endif

/****************************************************************************************************
  XELP_ARGV_MAX is the default maximum number of arguments for XelpBuf2Argv.
  Override with -DXELP_ARGV_MAX=16 on the compiler command line, or in xelp_ovr.h.
 */
#ifndef XELP_ARGV_MAX
#define XELP_ARGV_MAX       8
#endif

/*
  XELP_ARGVBUFSZ is the scratch buffer size for XelpBuf2Argv tokenization.
  Defaults to XELP_CMDBUFSZ.  Override to a larger value if variable expansion
  or long script lines may produce arguments longer than the CLI input buffer.
  RAM cost: XELP_ARGVBUFSZ bytes per instance (only when XELP_ENABLE_ARGV).
 */
#ifndef XELP_ARGVBUFSZ
#define XELP_ARGVBUFSZ      XELP_CMDBUFSZ
#endif


/**
 Enables all features, and modes. at the expense of library size. See docs for compile sizes on tested platorms.
 */


/* #define XELP_ENABLE_FULL	  1 */


/****************************************************************************************************
 XELP_CONFIG_OVERRIDE -- customize the library without modifying source files.

 To use your own configuration:
   1. Define XELP_CONFIG_OVERRIDE in your compiler flags (-DXELP_CONFIG_OVERRIDE)
   2. Create xelp_ovr.h in your include path
   3. Use #undef to disable features or #undef + #define to change values.
      Anything you don't touch keeps its default from above.

 xelp_ovr.h is included AFTER the defaults so that #undef works correctly.

 Example xelp_ovr.h -- a different default prompt and no thru mode:

   #undef  XELP_CLI_PROMPT
   #define XELP_CLI_PROMPT   "dev>"

   #undef  XELP_ENABLE_THR

 See docs/build-profiles.md for more examples.
 */
#ifdef XELP_CONFIG_OVERRIDE
#include "xelp_ovr.h"
#endif

/****************************************************************************************************
 XELPNUM / XELPUNUM -- the integer types of the number parsers and formatters
 (XelpStrToNum, XelpStrToUNum, XelpOutNum, XelpOutUNum, XelpNextNum, XelpArgNum, XelpArgvNum).

 Default: long / unsigned long.  C89 guarantees long is at least 32 bits, which covers the values
 people print most (timestamps, addresses, ADC sums) even where int is 16 bits (AVR, MSP430).
 Set all five names together, in xelp_ovr.h or on the command line; for example on a part where
 32-bit arithmetic is too costly:

   #include <limits.h>
   #define XELPNUM       int
   #define XELPUNUM      unsigned int
   #define XELPNUM_MAX   INT_MAX
   #define XELPNUM_MIN   INT_MIN
   #define XELPUNUM_MAX  UINT_MAX

 The pair must be the same size, XELPNUM signed and XELPUNUM unsigned; xelp.c checks this at compile
 time.  These are defined after xelp_ovr.h so an override needs no #undef.
 */
#ifndef XELPNUM
#include <limits.h>   /* compiler-provided constants only (a freestanding C89 header, no library) */
#define XELPNUM       long
#define XELPUNUM      unsigned long
#define XELPNUM_MAX   LONG_MAX
#define XELPNUM_MIN   LONG_MIN
#define XELPUNUM_MAX  ULONG_MAX
#endif
#if !defined(XELPUNUM) || !defined(XELPNUM_MAX) || !defined(XELPNUM_MIN) || !defined(XELPUNUM_MAX)
#error "xelp: define XELPNUM, XELPUNUM, XELPNUM_MAX, XELPNUM_MIN and XELPUNUM_MAX together"
#endif

/****************************************************************************************************
 On/off switches: =0 means off.

 The switches below are tested with defined() everywhere, so each one is
 normalized here, after xelp_ovr.h, before anything reads it:

   not defined            the default above (on)
   #define X  (empty)     on
   -DX, -DX=1, X=2 ...    on
   -DX=0, #define X 0     off  (the same as #undef X)

 The first test is true only for an empty definition (`~(~ + 0) == 0` and
 `~(~ + 1) == 1`; for any number, at least one of them fails), so an empty
 #define stays on instead of reading as 0.  This runs before the layout
 signature in xelp.h, so a library and an application built with the same
 switches, written either way, agree.
 */
#if defined(XELP_ENABLE_FULL) && !((~(~XELP_ENABLE_FULL + 0) == 0) && (~(~XELP_ENABLE_FULL + 1) == 1)) && ((XELP_ENABLE_FULL + 0) == 0)
#undef XELP_ENABLE_FULL
#endif
#if defined(XELP_ENABLE_CLI) && !((~(~XELP_ENABLE_CLI + 0) == 0) && (~(~XELP_ENABLE_CLI + 1) == 1)) && ((XELP_ENABLE_CLI + 0) == 0)
#undef XELP_ENABLE_CLI
#endif
#if defined(XELP_ENABLE_LINE_EDIT) && !((~(~XELP_ENABLE_LINE_EDIT + 0) == 0) && (~(~XELP_ENABLE_LINE_EDIT + 1) == 1)) && ((XELP_ENABLE_LINE_EDIT + 0) == 0)
#undef XELP_ENABLE_LINE_EDIT
#endif
#if defined(XELP_ENABLE_HISTORY) && !((~(~XELP_ENABLE_HISTORY + 0) == 0) && (~(~XELP_ENABLE_HISTORY + 1) == 1)) && ((XELP_ENABLE_HISTORY + 0) == 0)
#undef XELP_ENABLE_HISTORY
#endif
#if defined(XELP_ENABLE_ARGV) && !((~(~XELP_ENABLE_ARGV + 0) == 0) && (~(~XELP_ENABLE_ARGV + 1) == 1)) && ((XELP_ENABLE_ARGV + 0) == 0)
#undef XELP_ENABLE_ARGV
#endif
#if defined(XELP_ENABLE_KEY) && !((~(~XELP_ENABLE_KEY + 0) == 0) && (~(~XELP_ENABLE_KEY + 1) == 1)) && ((XELP_ENABLE_KEY + 0) == 0)
#undef XELP_ENABLE_KEY
#endif
#if defined(XELP_ENABLE_THR) && !((~(~XELP_ENABLE_THR + 0) == 0) && (~(~XELP_ENABLE_THR + 1) == 1)) && ((XELP_ENABLE_THR + 0) == 0)
#undef XELP_ENABLE_THR
#endif
#if defined(XELP_ENABLE_NUMOUT) && !((~(~XELP_ENABLE_NUMOUT + 0) == 0) && (~(~XELP_ENABLE_NUMOUT + 1) == 1)) && ((XELP_ENABLE_NUMOUT + 0) == 0)
#undef XELP_ENABLE_NUMOUT
#endif
#if defined(XELP_ENABLE_HELP) && !((~(~XELP_ENABLE_HELP + 0) == 0) && (~(~XELP_ENABLE_HELP + 1) == 1)) && ((XELP_ENABLE_HELP + 0) == 0)
#undef XELP_ENABLE_HELP
#endif
#if defined(XELP_ENTER_LF) && !((~(~XELP_ENTER_LF + 0) == 0) && (~(~XELP_ENTER_LF + 1) == 1)) && ((XELP_ENTER_LF + 0) == 0)
#undef XELP_ENTER_LF
#endif
#if defined(XELP_ENTER_CR) && !((~(~XELP_ENTER_CR + 0) == 0) && (~(~XELP_ENTER_CR + 1) == 1)) && ((XELP_ENTER_CR + 0) == 0)
#undef XELP_ENTER_CR
#endif

/* Auto-disable dependent features when their base is missing.
   LINE_EDIT and ARGV require CLI; HISTORY requires LINE_EDIT.  The prompt is not
   removed without CLI, so prompt setters still compile there (see XELP_CLI_PROMPT).
   This prevents compile errors from invalid override combinations. */
#if defined(XELP_ENABLE_LINE_EDIT) && !defined(XELP_ENABLE_CLI)
#undef XELP_ENABLE_LINE_EDIT
#endif
#if defined(XELP_ENABLE_ARGV) && !defined(XELP_ENABLE_CLI)
#undef XELP_ENABLE_ARGV
#endif
#if defined(XELP_ENABLE_HISTORY) && !defined(XELP_ENABLE_CLI)
#undef XELP_ENABLE_HISTORY
#endif
#if defined(XELP_ENABLE_HISTORY) && !defined(XELP_ENABLE_LINE_EDIT)
#undef XELP_ENABLE_HISTORY
#endif

#endif  /* __XELP_CONFIG_H__ */
