/*
 * platform.cpp -- xelp C++ example, Raspberry Pi Pico SDK (RP2040, RP2350).
 *
 * Everything platform-specific is in this file; lines you may need to
 * change are marked PORT:.  The commands are in commands.cpp, identical on
 * every platform.
 *
 *   mkdir build && cd build && cmake .. -DPICO_BOARD=pico && make
 *   then copy xelp_example.uf2 to the board in BOOTSEL mode.
 */
#include "pico/stdlib.h"

#include "XelpCLI.h"
#include "commands.h"

/* PORT: console output goes to the Pico SDK's stdio (USB or UART, see CMakeLists.txt) */
static void out(XELP*, char c) { putchar_raw(c); }

/* PORT: map LED numbers to GPIOs.  LED 0 is the board LED (not on Pico W). */
void led_set(int n, bool on)
{
#ifdef PICO_DEFAULT_LED_PIN
    if (n == 0) gpio_put(PICO_DEFAULT_LED_PIN, on);
#else
    (void)n; (void)on;
#endif
}

static XelpCLI cli;

int main()
{
    stdio_init_all();
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif

    cli.init(kAbout, &out);
    cli.commands(kCommands);
    cli.onUnknown(&unknown_command);
    cli.parseKey('\n');                /* first prompt */

    for (;;) {                         /* one loop owns the console */
        int c = getchar_timeout_us(10000);
        if (c != PICO_ERROR_TIMEOUT)
            cli.parseKey((char)c);
    }
}
