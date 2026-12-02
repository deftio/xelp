/*
 * bare-metal-example.c -- Minimal xelp example for bare-metal targets.
 *
 * Demonstrates CLI mode, KEY mode, and THR mode on a system with a single
 * UART. No OS, no stdlib, no ncurses. This is the starting point for
 * porting xelp to a new microcontroller.
 *
 * Replace the UART stubs with your hardware-specific code.
 */

#include "xelp.h"

/* ------------------------------------------------------------------ */
/* Platform stubs -- replace with your hardware                        */
/* ------------------------------------------------------------------ */

static void uart_putc(XELP *ths, char c)
{
    (void)ths;   /* one UART here; see multi-instance for routing by ths */
    /* TODO: write c to UART TX register */
    /* while (!UART_TX_READY); UART_TX_REG = c; */
    (void)c;
}

static void uart_bksp(XELP *ths)
{
    uart_putc(ths, '\b');
    uart_putc(ths, ' ');
    uart_putc(ths, '\b');
}

static int uart_rx_ready(void)
{
    /* TODO: return nonzero if a byte is available */
    return 0;
}

static char uart_getc(void)
{
    /* TODO: return the received byte */
    return 0;
}

/* ------------------------------------------------------------------ */
/* KEY mode commands (single keypress, no ENTER)                       */
/* ------------------------------------------------------------------ */

static XELPRESULT key_help(XELP *ths, XELPKEYCODE c)
{
    (void)c;
    return XelpHelp(ths);
}

static XELPRESULT key_banner(XELP *ths, XELPKEYCODE c)
{
    (void)c;
    XelpOut(ths, XELP_BANNER_STR, 0);
    return XELP_S_OK;
}

static const XELPKeyFuncMapEntry key_commands[] = {
    { &key_help,   '?', "show help"     },
    { &key_banner, 'b', "print banner"  },
    XELP_FUNC_ENTRY_LAST
};

/* ------------------------------------------------------------------ */
/* CLI mode commands (type command, press ENTER)                        */
/* ------------------------------------------------------------------ */

static XELPRESULT cmd_echo(XELP *ths, const char *args, int len)
{
    XelpOut(ths, args, len);
    XelpOut(ths, "\n", 0);
    return XELP_S_OK;
}

static XELPRESULT cmd_info(XELP *ths, const char *args, int len)
{
    (void)args; (void)len;
    XelpOut(ths, "XELP size: ", 0);
    XelpOutNum(ths, (XELPNUM)sizeof(XELP), 0);     /* xelp's own formatter: no printf */
    XelpOut(ths, " bytes\n", 0);
    return XELP_S_OK;
}

/* "help" is built in (XELP_HELP_CMD); tables can be const and live in flash */
static const XELPCLIFuncMapEntry cli_commands[] = {
    { &cmd_echo, "echo", "echo args back"       },
    { &cmd_info, "info", "show system info"     },
    XELP_FUNC_ENTRY_LAST
};

/* ------------------------------------------------------------------ */
/* THR mode pass-through (redirect keys to another peripheral)         */
/* ------------------------------------------------------------------ */

static void thr_passthrough(XELP *ths, char c)
{
    (void)ths;
    /* TODO: forward c to a second UART (modem, debug port, etc.) */
    (void)c;
}

/* ------------------------------------------------------------------ */
/* Mode change callback (optional)                                     */
/* ------------------------------------------------------------------ */

static void on_mode_change(XELP *ths, int mode)
{
    /* the callback gets the instance that changed mode */
    if (mode == XELP_MODE_CLI)
        XelpOut(ths, "[CLI mode]\n", 0);
    else if (mode == XELP_MODE_KEY)
        XelpOut(ths, "[KEY mode]\n", 0);
    else if (mode == XELP_MODE_THR)
        XelpOut(ths, "[THR mode]\n", 0);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

XELP cli;

int main(void)
{
    XelpInit(&cli, "Bare Metal Example v1.0\n");

    /* Wire up the platform abstraction layer */
    XELP_SET_FN_OUT(cli, &uart_putc);
    XELP_SET_FN_BKSP(cli, &uart_bksp);
    XELP_SET_FN_THR(cli, &thr_passthrough);
    XELP_SET_FN_EMCHG(cli, &on_mode_change);

    /* Register command tables */
    XELP_SET_FN_KEY(cli, key_commands);
    XELP_SET_FN_CLI(cli, cli_commands);

    /* Print startup banner and help */
    XelpOut(&cli, XELP_BANNER_STR, 0);
    XelpHelp(&cli);

    /* Show initial prompt */
    XelpParseKey(&cli, '\n');

    /* Main loop */
    for (;;) {
        if (uart_rx_ready()) {
            XelpParseKey(&cli, uart_getc());
        }
    }
}
