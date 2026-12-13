/*
 * multi-instance-example.c -- two xelp consoles on two UARTs, one set of
 * callbacks, one command table.
 *
 * Every xelp callback receives the instance that called it, and each
 * instance carries a pointer to application data (mpAppPtr).  So one
 * output function serves every port: it looks up the port the calling
 * console is attached to.  The same holds for commands: they print through
 * `ths` and the text goes to the port that typed the command.
 *
 *   - cli_a: debug console on UART0
 *   - cli_b: field service port on UART1
 *
 * Copy this file, fill in the two PORT: functions, and add more ports by
 * adding entries to gPorts.
 */

#include "xelp.h"

/* ------------------------------------------------------------------ */
/* Per-port data: long-lived (static), one per UART                    */
/* ------------------------------------------------------------------ */

typedef struct {
    int         uart;       /* hardware UART number                    */
    const char *name;       /* shown by the whoami command             */
} Port;

static Port gPorts[2] = {
    { 0, "debug (UART0)"   },
    { 1, "service (UART1)" }
};

/* PORT: write one byte to UART n (busy-wait on TX ready, then write) */
static void uart_write(int n, char c) { (void)n; (void)c; }
/* PORT: return 1 and a byte in *c if UART n has received one */
static int  uart_read(int n, char *c) { (void)n; (void)c; return 0; }

/* ------------------------------------------------------------------ */
/* One set of callbacks for every console                              */
/* ------------------------------------------------------------------ */

static void port_putc(XELP *ths, char c)
{
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}

static void port_bksp(XELP *ths)
{
    port_putc(ths, '\b'); port_putc(ths, ' '); port_putc(ths, '\b');
}

/* ------------------------------------------------------------------ */
/* Shared commands -- ths is whichever console typed the command       */
/* ------------------------------------------------------------------ */

static XELPRESULT cmd_status(XELP *ths, const char *args, int len)
{
    (void)args; (void)len;
    XelpOut(ths, "System OK\n", 0);
    return XELP_S_OK;
}

static XELPRESULT cmd_whoami(XELP *ths, const char *args, int len)
{
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    (void)args; (void)len;
    XelpOut(ths, p ? p->name : "?", 0);
    XelpOut(ths, "\n", 0);
    return XELP_S_OK;
}

/* help is built in; one const table serves both consoles */
static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_status, "status", "system status"           },
    { &cmd_whoami, "whoami", "which port am I on"      },
    XELP_FUNC_ENTRY_LAST
};

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

static XELP cli[2];

int main(void)
{
    int i;
    char c;
    static const char *about[2] = { "Debug Console (UART0)", "Service Port (UART1)" };

    for (i = 0; i < 2; i++) {
        XelpInit(&cli[i], about[i]);
        XELP_SET_FN_OUT(cli[i], &port_putc);
        XELP_SET_FN_BKSP(cli[i], &port_bksp);
        XELP_SET_FN_CLI(cli[i], commands);
        XELP_SET_APP_PTR(cli[i], &gPorts[i]);   /* after XelpInit, which clears it */
        XelpPrompt(&cli[i]);                     /* first prompt */
    }

    /* Main loop: one task owns both consoles and polls both UARTs */
    for (;;) {
        for (i = 0; i < 2; i++)
            while (uart_read(gPorts[i].uart, &c))
                XelpParseKey(&cli[i], c);
    }
}
