# Multi-Instance

This example runs two independent xelp consoles on two UARTs. They share one output function, one backspace function and one command table. xelp has no global state, so each console keeps its own line buffer, mode, history and registers.

## How it works

Every xelp callback receives the instance that called it, and each instance carries a pointer to application data (`mpAppPtr`). The output function looks up the port of the calling console:

```c
typedef struct { int uart; const char *name; } Port;
static Port gPorts[2] = { { 0, "debug (UART0)" }, { 1, "service (UART1)" } };

static void port_putc(XELP *ths, char c) {
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}
...
XelpInit(&cli[i], about[i]);
XELP_SET_FN_OUT(cli[i], &port_putc);
XELP_SET_FN_CLI(cli[i], commands);          /* one const table for both */
XELP_SET_APP_PTR(cli[i], &gPorts[i]);       /* after XelpInit, which clears it */
```

Commands print through `ths`, so their output goes to the port that typed the command. The `whoami` command reads the same pointer to report which port it's on.

## How to use

1. Copy `multi-instance-example.c` into your project, with `xelp.c`, `xelp.h` and `xelpcfg.h` from `src/`.
2. Fill in the two `PORT:` functions, `uart_write` and `uart_read`.
3. Add more ports by adding entries to `gPorts`.

## Rules

* **Long-lived context** - the `Port` objects are static. The pointer is borrowed: xelp stores it and hands it back, and never frees or copies the object.
* **Attach after init** - `XelpInit` clears the application pointer, so set it afterwards.
* **One owner** - one task (here, the main loop) makes every xelp call for both consoles. If two tasks or an interrupt feed input, hand the bytes to the owner through a queue.

## Architecture

```
UART0 rx ──> XelpParseKey(&cli[0], c) ──┐
                                        ├──> port_putc(ths, c) ──> gPorts[?].uart
UART1 rx ──> XelpParseKey(&cli[1], c) ──┘        (looks up ths's Port)
```
