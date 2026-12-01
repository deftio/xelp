/*
 * arduino-serial.ino -- xelp C++ example, any Arduino board on Serial.
 *
 * Everything platform-specific is in this file; lines you may need to
 * change are marked PORT:.  The commands are in commands.cpp, identical on
 * every platform (POSIX, ESP-IDF, Pico SDK, bare metal).
 *
 * Open the Serial Monitor at 115200 baud (line ending: Newline) and type
 * "help".  Tested on AVR (Uno), ESP32 and RP2040.
 */
#include <XelpArduino.h>
#include "commands.h"

XelpArduino cli;                       /* a console bound to a Stream */

/* PORT: map LED numbers to pins.  LED 0 is the board LED. */
void led_set(int n, bool on)
{
#ifdef LED_BUILTIN
    if (n == 0) digitalWrite(LED_BUILTIN, on ? HIGH : LOW);
#else
    (void)n; (void)on;
#endif
}

void setup()
{
    Serial.begin(115200);              /* PORT: your serial port and speed */
#ifdef LED_BUILTIN
    pinMode(LED_BUILTIN, OUTPUT);
#endif

    cli.begin(kAbout, Serial);         /* begin() resets everything, then binds Serial */
    cli.commands(kCommands);
    cli.onUnknown(&unknown_command);

    /* The console is an Arduino Print: floats, String, Printable all work */
    cli.print("ready, uptime ");
    cli.print(millis() / 1000.0, 2);
    cli.println(" s");
    cli.parseKey('\n');                /* first prompt */
}

void loop()
{
    cli.poll();                        /* feed whatever Serial has received */
}
