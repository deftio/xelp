/* SPDX-License-Identifier: BSD-2-Clause */
#include "xelp.h"
#include "board.h"

static XELP console;
static DemoBoard board;

static XELPRESULT rgb(XELP *x, const char *line, int len)
{
    DemoBoard *device = (DemoBoard *)XELP_GET_APP_PTR(*x);
    XELPNUM rgb[3];
    const char *argv[4];
    int argc, i;

    if (XelpBuf2Argv(x, line, len, &argc, argv, 4) != XELP_S_OK || argc != 4)
        goto usage;
    for (i = 0; i < 3; i++) {
        if (XelpArgvNum(argv, argc, i + 1, &rgb[i]) != XELP_S_OK ||
            rgb[i] < 0 || rgb[i] > 255)
            goto usage;
    }
    for (i = 0; i < 3; i++) device->rgb[i] = (int)rgb[i];
    device->enabled = 1;
    update_led(device);
    XelpOut(x, "Color set\n", 0);
    return XELP_S_OK;

usage:
    XelpOut(x, "Usage: rgb <red> <green> <blue> (0-255)\n", 0);
    return XELP_E_ERR;
}

static XELPRESULT blink(XELP *x, const char *line, int len)
{
    DemoBoard *device = (DemoBoard *)XELP_GET_APP_PTR(*x);
    XELPNUM interval;
    const char *argv[2];
    int argc;

    if (XelpBuf2Argv(x, line, len, &argc, argv, 2) != XELP_S_OK || argc != 2 ||
        XelpArgvNum(argv, argc, 1, &interval) != XELP_S_OK || interval < 0 ||
        (interval != 0 && interval < 250) || interval > 5000) {
        XelpOut(x, "Usage: blink <0 or 250-5000 ms>\n", 0);
        return XELP_E_ERR;
    }
    device->interval_ms = (int)interval;
    device->enabled = 1;
    update_led(device);
    XelpOut(x, interval ? "Blinking\n" : "Steady\n", 0);
    return XELP_S_OK;
}

static XELPRESULT adc(XELP *x, const char *line, int len)
{
    const char *extra;
    int extra_len;

    if (XelpArgStr(line, len, 1, &extra, &extra_len) == XELP_S_OK) {
        XelpOut(x, "Usage: adc\n", 0);
        return XELP_E_ERR;
    }
    XelpOut(x, "ADC = ", 0);
    XelpOutUNum(x, (XELPUNUM)board_adc(), XELP_NUM_DEC);
    XelpPutc(x, '\n');
    return XELP_S_OK;
}

static XELPRESULT toggle(XELP *x, XELPKEYCODE key)
{
    DemoBoard *device = (DemoBoard *)XELP_GET_APP_PTR(*x);
    (void)key;
    device->enabled = !device->enabled;
    update_led(device);
    return XELP_S_OK;
}

static void output(XELP *x, char c)
{
    (void)x;
    board_putc((unsigned char)c);
}

static void mode_changed(XELP *x, int mode)
{
    (void)x;
    board_mode(mode);
}

static const XELPCLIFuncMapEntry commands[] = {
    { &rgb, "rgb", "<r> <g> <b>  Set color (0-255, decimal or 0x hex)" },
    { &blink, "blink", "<ms>  Blink every 250-5000 ms, or 0 for steady" },
    { &adc, "adc", "Read the analog input slider" },
    XELP_FUNC_ENTRY_LAST
};

static const XELPKeyFuncMapEntry keys[] = {
    { &toggle, 'l', "Toggle LED (Esc then l, Ctrl+P to return to CLI)" },
    XELP_FUNC_ENTRY_LAST
};

void demo_reset(void)
{
    reset_board(&board);
    XelpInit(&console, "xelp browser demo");
    XELP_SET_APP_PTR(console, &board);
    XELP_SET_FN_OUT(console, &output);
    XELP_SET_FN_EMCHG(console, &mode_changed);
    XELP_SET_FN_CLI(console, commands);
    XELP_SET_FN_KEY(console, keys);
    board_mode(XELP_MODE_CLI);
    /* Empty Enter draws the configured prompt through the normal byte path. */
    XelpParseKey(&console, '\n');
}

void demo_input(int byte)
{
    XelpParseKey(&console, (char)byte);
}
