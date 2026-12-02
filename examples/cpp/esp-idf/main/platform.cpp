/*
 * platform.cpp -- xelp C++ example, ESP-IDF (any ESP32 target).
 *
 * Everything platform-specific is in this file; lines you may need to
 * change are marked PORT:.  The commands are in commands.cpp, identical on
 * every platform.
 *
 *   idf.py set-target esp32s3      (PORT: your chip)
 *   idf.py build flash monitor
 *
 * One FreeRTOS task (app_main) owns the console: it reads the UART and
 * makes every xelp call.  Other tasks that want to send input should hand
 * bytes to this task through a queue, never call xelp directly.
 */
#include "driver/uart.h"
#include "driver/gpio.h"

#include "XelpCLI.h"
#include "commands.h"

/* Per-port context, attached with setAppPtr(): long-lived, borrowed by xelp. */
struct Port {
    uart_port_t uart;
};
static Port gConsolePort = { UART_NUM_0 };     /* PORT: the UART your console is on */

static void port_out(XELP* x, char c)
{
    Port* p = static_cast<Port*>(XelpCLI::from(x).appPtr());
    if (p) uart_write_bytes(p->uart, &c, 1);
}

/* PORT: map LED numbers to GPIOs (LED 0 = GPIO 2 on many dev boards) */
void led_set(int n, bool on)
{
    static const gpio_num_t kPins[] = { GPIO_NUM_2 };
    if (n >= 0 && n < (int)(sizeof(kPins) / sizeof(kPins[0]))) {
        gpio_reset_pin(kPins[n]);
        gpio_set_direction(kPins[n], GPIO_MODE_OUTPUT);
        gpio_set_level(kPins[n], on ? 1 : 0);
    }
}

static XelpCLI cli;

extern "C" void app_main(void)
{
    /* PORT: UART driver for the console (the IDF log uses the same port) */
    uart_config_t cfg = {};
    cfg.baud_rate = 115200;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity    = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    uart_driver_install(gConsolePort.uart, 256, 0, 0, nullptr, 0);
    uart_param_config(gConsolePort.uart, &cfg);

    cli.init(kAbout, &port_out);       /* init() first: it clears the app pointer */
    cli.setAppPtr(&gConsolePort);
    cli.commands(kCommands);
    cli.onUnknown(&unknown_command);
    cli.parseKey('\n');                /* first prompt */

    for (;;) {
        uint8_t buf[32];
        int n = uart_read_bytes(gConsolePort.uart, buf, sizeof(buf), pdMS_TO_TICKS(20));
        for (int i = 0; i < n; i++)
            cli.parseKey((char)buf[i]);
    }
}
