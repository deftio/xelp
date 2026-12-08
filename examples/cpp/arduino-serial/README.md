# xelp C++ example: Arduino, any board on Serial

A console on `Serial` using `XelpArduino`, so the console is also an Arduino `Print`: the setup prints a float with `cli.print(x, 2)`. Built for AVR (Uno), ESP32 and RP2040 in the release matrix. The commands come from `commands.cpp`, which is byte-identical in every example under `examples/cpp/`.

## What to copy

The whole `arduino-serial` folder (`arduino-serial.ino`, `commands.cpp`, `commands.h`). Install xelp from the Library Manager.

## What to change

Every line you may need to change is marked `PORT:` in the platform file: The serial port and speed, and `led_set()` (LED 0 is `LED_BUILTIN`). Nothing outside the platform file needs to change.

## Build

Open `arduino-serial.ino` in the Arduino IDE and upload, or:

```bash
arduino-cli compile --fqbn arduino:avr:uno --upload -p <port> .
```

From a clone instead of an installed library, add `--library <path-to-xelp>`. Serial Monitor: 115200 baud, line ending Newline.

## What you should see

Type a few commands; the session looks like this (`make validate` checks the same commands on the host):

```
xelp>info
xelp 0.4.2
xelp>led 0 on
led 0 on
xelp>num 0x7f
127  0x7f
xelp>bogus
unknown command: bogus
xelp>help
xelp example -- type help

CLI functions
info  library version
led   led <n> on|off
num   num <n> -- decimal and hex
echo  echo <args...>
help  list commands
xelp>
```

## Rules

These are in the code where they apply; they are what "holding it right" means:

* **One owner** - one task or loop makes every call on a console (`parseKey`, `run`, configuration). Input from an interrupt or another task goes to the owner through a queue or ring buffer.
* **Init first** - `init()` (or `begin()` on Arduino) resets everything, including the application pointer, so attach context with `setAppPtr()` after it.
* **Long-lived context** - whatever `setAppPtr()` points at must outlive the console: static or global, never a local that goes out of scope.
* **Commands stay portable** - put commands in `commands.cpp` as plain functions taking `XelpCLI&`, and they build unchanged on every platform. Platform code stays in the platform file.
