/* SPDX-License-Identifier: BSD-2-Clause */
#include "XelpCLI.h"
#include "board.h"

static XelpCLI console;
static DemoBoard board;

static XELPRESULT rgb(XelpCLI& cli, int argc, const char** argv)
{
    auto& device = *static_cast<DemoBoard*>(cli.appPtr());
    XELPNUM rgb[3];

    if (argc != 4) goto usage;
    for (int i = 0; i < 3; i++) {
        if (XelpCLI::argNum(argv, argc, i + 1, &rgb[i]) != XELP_S_OK ||
            rgb[i] < 0 || rgb[i] > 255)
            goto usage;
    }
    for (int i = 0; i < 3; i++) device.rgb[i] = static_cast<int>(rgb[i]);
    device.enabled = 1;
    update_led(&device);
    cli.println("Color set");
    return XELP_S_OK;

usage:
    cli.println("Usage: rgb <red> <green> <blue> (0-255)");
    return XELP_E_ERR;
}

static XELPRESULT blink(XelpCLI& cli, int argc, const char** argv)
{
    auto& device = *static_cast<DemoBoard*>(cli.appPtr());
    XELPNUM interval;

    if (argc != 2 || XelpCLI::argNum(argv, argc, 1, &interval) != XELP_S_OK ||
        interval < 0 || (interval != 0 && interval < 250) || interval > 5000) {
        cli.println("Usage: blink <0 or 250-5000 ms>");
        return XELP_E_ERR;
    }
    device.interval_ms = static_cast<int>(interval);
    device.enabled = 1;
    update_led(&device);
    cli.println(interval ? "Blinking" : "Steady");
    return XELP_S_OK;
}

static XELPRESULT adc(XelpCLI& cli, int argc, const char**)
{
    if (argc != 1) {
        cli.println("Usage: adc");
        return XELP_E_ERR;
    }
    cli.print("ADC = ");
    cli.println(static_cast<unsigned int>(board_adc()));
    return XELP_S_OK;
}

static XELPRESULT toggle(XELP* x, XELPKEYCODE)
{
    auto& device = *static_cast<DemoBoard*>(XelpCLI::from(x).appPtr());
    device.enabled = !device.enabled;
    update_led(&device);
    return XELP_S_OK;
}

static void output(XELP*, char c)
{
    board_putc(static_cast<unsigned char>(c));
}

static void mode_changed(XELP*, int mode)
{
    board_mode(mode);
}

static const XelpCLI::Cmd commands[] = {
    { &XelpCLI::cmd<&rgb>, "rgb", "<r> <g> <b>  Set color (0-255, decimal or 0x hex)" },
    { &XelpCLI::cmd<&blink>, "blink", "<ms>  Blink every 250-5000 ms, or 0 for steady" },
    { &XelpCLI::cmd<&adc>, "adc", "Read the analog input slider" },
    XELP_FUNC_ENTRY_LAST
};

static const XelpCLI::Key keys[] = {
    { &toggle, 'l', "Toggle LED (Esc then l, Ctrl+P to return to CLI)" },
    XELP_FUNC_ENTRY_LAST
};

void demo_reset(void)
{
    reset_board(&board);
    console.init("xelp browser demo", &output);
    console.setAppPtr(&board);
    console.setModeChangeHandler(&mode_changed);
    console.commands(commands);
    console.keys(keys);
    board_mode(XELP_MODE_CLI);
    console.parseKey('\n');
}

void demo_input(int byte)
{
    console.parseKey(static_cast<char>(byte));
}
