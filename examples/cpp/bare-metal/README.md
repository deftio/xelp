# xelp C++ example: Bare metal (any MCU, no OS, no libc)

The smallest port: two functions to fill in (send a byte, receive a byte) and a main loop. No heap, no C or C++ library and no global constructors are needed; the release build links it with `-nostdlib` for Cortex-M0. The commands come from `commands.cpp`, which is byte-identical in every example under `examples/cpp/`.

## What to copy

`platform.cpp`, `commands.cpp`, `commands.h`, and `xelp.c`, `xelp.h`, `xelpcfg.h`, `XelpCLI.h` from `src/`.

## What to change

Every line you may need to change is marked `PORT:` in the platform file: `uart_put()`, `uart_get()` and `led_set()`. Nothing outside the platform file needs to change.

## Build

Compile the three files with your toolchain, for example:

```bash
arm-none-eabi-gcc -mcpu=cortex-m0 -mthumb -Os -c xelp.c
arm-none-eabi-g++ -mcpu=cortex-m0 -mthumb -Os -std=c++11 -fno-exceptions -fno-rtti -c platform.cpp commands.cpp
```

Then link with your startup code and linker script.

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
