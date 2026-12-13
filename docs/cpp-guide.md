# xelp C++ guide

xelp's C++ side has two headers: a portable wrapper, and a thin Arduino layer on top of it. Commands are plain functions, tables are the core's const tables, and any number of consoles can share one table.

* **`XelpCLI.h`** - class `XelpCLI`. Pure C++11. It includes only `xelp.h` and uses no standard library, heap, exceptions or RTTI. It builds unchanged on POSIX, Arduino, ESP-IDF, the Pico SDK and bare metal.
* **`XelpArduino.h`** - class `XelpArduino`. An Arduino `Print` bound to a `Stream`, with `begin()` and `poll()`. Only Arduino code includes it.

To bind a console to a platform's port, start from the example for that platform in [`examples/cpp/`](../examples/cpp/) and change the lines marked `PORT:`.

## A console in a few lines

```cpp
#include "XelpCLI.h"

static void out(XELP*, char c) { uart_write(c); }          /* your port */

static XELPRESULT cmd_led(XelpCLI& c, int argc, const char** argv) {
    XELPNUM n;
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) {
        c.println("usage: led <n> on|off");
        return XELP_E_ERR;
    }
    led_set((int)n, XelpCLI::argIs(argv, argc, 2, "on"));
    return XELP_S_OK;
}

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_led, "led", "led <n> on|off")
);

XelpCLI cli;

void start() {
    cli.init("My Device", &out);
    cli.commands(kCmds);          /* help is built in */
    cli.prompt();                 /* the first prompt */
}
void on_byte(char c) { cli.parseKey(c); }   /* from your input loop */
```

`XelpCLI::init(about, out)` resets the console and installs its output
callback. On Arduino, `XelpArduino::begin(about, stream)` resets the console
and binds its input and output stream. `prompt()` prints the prompt the way
Enter does, for the first one.

## Sessions and settings

* **`restart()`** - starts a new session on a configured console, for
  example when a new peer connects over BLE. It clears the line, history,
  key decoder, registers and an echo mask, and returns to the starting mode.
  Tables, callbacks, prompt, hooks, `appPtr()`, mute and echo off are kept
  (and on Arduino the stream and CR LF setting). Use it instead of replaying
  `init()` and the whole setup. [Terminal contract](terminal.md#lost-bytes-reconnects-and-several-consoles)
* **`discardInput()`** - drops a damaged partial line and keeps history, for
  lost bytes on a connection that continues.
* **Settings must match** - `XELP_CMDBUFSZ`, the feature switches and the
  other settings change the console's layout, so build `xelp.c` and the code
  that declares consoles with the same ones. If they differ, `init()` and
  `begin()` return `XELP_E_LAYOUT` (`begin()` also prints why on its stream),
  and the console does nothing.

## Commands

`XELP_CMD_TABLE(table, entry, ...)` declares a `static constexpr` array of
`XelpCLI::Cmd` entries and appends `XELP_FUNC_ENTRY_LAST`. The first argument
is an array name you choose, such as `kCmds`. Give it one or more entries
separated by commas and end the declaration with `);`. After initializing a
console, pass the array to `cli.commands(kCmds)`. Several consoles can share
the array because each stores a pointer to it.

`XELP_CMD_TABLE` and `XELP_KEY_TABLE` were introduced in 0.4.4 and work with
both wrappers. For a table used from other source files, define it once with
`XELP_CMD_TABLE_EXTERN` (or `XELP_KEY_TABLE_EXTERN`, since 0.4.5) and declare
it in a header:

```cpp
/* commands.h */
extern const XelpCLI::Cmd kCommands[];

/* commands.cpp */
XELP_CMD_TABLE_EXTERN(kCommands,
    XELP_CMD(cmd_led, "led", "led <n> on|off")
);
```

The extern form is still `constexpr`, so the table is built at compile time.

Introduced in 0.4.4, `XELP_CMD(handler, name, help)` creates a table entry for
any of these named, non-overloaded functions. The macro reports the accepted
signatures at compile time if the handler type does not match.
With `XelpArduino.h`, the same macro also accepts `XelpArduino&` in the argv forms.

| Handler | Result |
|---|---|
| `XELPRESULT f(XelpCLI&, int argc, const char** argv)` | Returns a result in `r0()` |
| `void f(XelpCLI&, int argc, const char** argv)` | Reports `XELP_S_OK` |
| `XELPRESULT f(XELP* x, const char* line, int len)` | Receives the raw line and returns a result in `r0()` |

`XELP_CMD` uses the same compile-time adapter as `&XelpCLI::cmd<&f>` or
`&XelpArduino::cmd<&f>` for argv handlers. Tables can stay `const` and live in
flash. The argv form handles quotes and escapes and reports `XELP_E_ERR` if the
line exceeds `XELP_MAX_EASY_ARGV` arguments. It requires `XELP_ENABLE_ARGV`.
Raw handlers get the whole line, and `XelpCLI::from(x)` gives them the console.

Argument helpers: `XelpCLI::argNum(argv, argc, n, &v)` (a signed `XELPNUM`), `argStr(argv, argc, n, &s, &len)` and `argIs(argv, argc, n, "word")`. For a raw span, `cli.split(line, len, &argc, argv, max)` builds argv.

## Single-key bindings

`XELP_KEY_TABLE(table, entry, ...)` declares a `static constexpr` array of
`XelpCLI::Key` entries and appends the terminator. Use `XELP_KEY(handler,
keycode, help)` for each entry. The handler can return `XELPRESULT` or `void`
and takes `(XelpCLI&, XELPKEYCODE)`, or `(XelpArduino&, XELPKEYCODE)` when
using `XelpArduino.h`. A raw C handler has the signature `XELPRESULT
f(XELP*, XELPKEYCODE)`. Use a character or a multi-byte constant such as
`XELP_KEYCODE_UP` as the keycode.

```cpp
static void key_star(XelpCLI& c, XELPKEYCODE) { c.print('*'); }
XELP_KEY_TABLE(kKeys,
    XELP_KEY(key_star, '*',             "print a star"),
    XELP_KEY(key_star, XELP_KEYCODE_UP, "also on Up")
);
```

After `init()` or `begin()`, call `cli.keys(kKeys)`. The handlers run when
the console is in [KEY mode](terminal.md#modes-cli-key-and-thr).

## Unknown commands

Unknown commands go to one hook per console: `cli.onUnknown(&f)` with `XELPRESULT f(XelpCLI&, const char* line, int len)`, or a C-signature `XELPRESULT f(XELP*, const char* line, int len)`. It gets the raw line, and its result lands in `r0()`. `nullptr` clears it, and the last registration wins. With no hook, an unknown command leaves `XELP_E_CMDNOTFOUND` in `r0()`. `setDefaultCommandHandler(f)` is the same hook under the C name (`XELP_SET_FN_DEF_CLI`).

## Lambdas

Plain functions are the recommended form at every language level. Lambdas work in some places, with one trap:

* **C++20** - `{ &XelpCLI::cmd<+[](XelpCLI& c, int argc, const char** argv) { ... }>, "led", "..." }` works inline in a `const` table, needs nothing new from xelp, and stays constant-initialized. The unary `+` turns the lambda into a function pointer.
* **C++17** - an argv lambda works through a named pointer, `constexpr auto* kLed = [](XelpCLI& c, int argc, const char** argv) { ... };` then `cmd<kLed>`. That reads about the same as a named function.
* **C++11 and C++14 (Arduino ESP32 2.x, AVR)** - a capture-less lambda with the C signature compiles directly in a table, but before C++17 the conversion is not `constexpr`. The whole table then moves to RAM and is filled by a static constructor before `main()`, which bare-metal startup code may never run. Nothing warns. Use named functions on these language levels.

Capturing lambdas do not fit a table at any level; per-console data goes through `setAppPtr()`.

## Results

A command's result is in `r0()`. `run(script)` returns the parser's own status, which does not depend on any command's result. Commands can return extra values in `r1()` to `r3()`.

## Output

Every output call goes through the console's output function, so it reaches the console that ran the command, and mute applies.

* **Text** - `print(const char*)`, `print(const char* span, int len)` (exactly `len` bytes), `print(char)`, `println(...)` and `println()`, which writes `\n`.
* **Integers** - `print(42)`, `println(n)` and `printNum(v, fmt)` / `printUNum(v, fmt)` with `XELP_NUM_HEX`, `XELP_NUM_PFX`, `XELP_NUM_ZPAD` and a width. Integer printing needs `XELP_ENABLE_NUMOUT` (on by default). Without it, a number passed to `print` does not compile, rather than printing as a character.
* **Floats** - not printed by the portable wrapper, which rejects them at compile time. Use fixed units (tenths, millivolts), or Arduino `Print`.
* **Diagnostics** - `err(text)` writes to the error channel, set by `init(about, out, err)` or `setErrorOutput()`. It ignores mute.
* **Echo and mute** - `echo(XELP_ECHO_NORMAL | XELP_ECHO_OFF | '*')` and `outputEnable(bool)`.

## Callbacks

`init(about, out, err)` sets the output and error functions. `setOutput`, `setErrorOutput`, `setBackspace`, `setPassThru` and `setModeChangeHandler` take the typed callback (`void(XELP*, char)`, `void(XELP*)`, `void(XELP*, int)`), so a function with the wrong argument list, such as a 0.3.x callback without `XELP*`, does not compile. Passing `nullptr` unbinds a callback, and `init()` clears them all. In C the same contract holds through the `XELP_SET_FN_*` macros, with `XELP_CLR_FN_*` to unbind, since the C macros cannot take `0`.

## Context per console

`setAppPtr(p)` attaches your own data to a console, and `appPtr()` returns it. The C API uses the same slot (`XELP_SET_APP_PTR`). Typical uses are the port a console is on, a session, or permissions. The pointer is borrowed: the console never reads, frees or copies what it points at. `init()` clears it, so attach it after `init()`.

```cpp
struct Port { int uart; const char* name; };
static Port gUsb = { 0, "usb" }, gBle = { 1, "ble" };      /* long-lived */

static void out(XELP* x, char c) {
    Port* p = static_cast<Port*>(XelpCLI::from(x).appPtr());
    uart_write(p->uart, c);
}
static void cmd_whoami(XelpCLI& c, int, const char**) {
    c.println(static_cast<Port*>(c.appPtr())->name);
}
```

## Several consoles

Each `XelpCLI` is independent: its own line buffer, history, mode, registers, hook and context. One output function and one const table serve them all, because every callback and command receives the console that called it. `XelpCLI::from(x)` recovers the console from the `XELP*` a callback gets. It is a cast: `XelpCLI` keeps the `XELP` as its first member.

Copies (copy constructor, assignment) copy the configuration and the current line, with the internal buffer pointers rebased. Output, hooks, tables and the application pointer are copied as pointer values, so bind a copy to its own port and context before using it on another transport.

## Arduino

Lines end in CR LF on an `XelpArduino`: xelp's own output (Enter, help) is
converted to match `Print::println()`. The adapter converts bare LF on its
normal stream and preserves existing CR LF across writes. `begin()` turns this
on; call `crlf(false)` after it for a peer that needs bare LF. A separately
bound error stream keeps its own line endings. [Terminal contract](terminal.md#line-endings)

```cpp
#include <XelpArduino.h>

XelpArduino usb;

static void cmd_temp(XelpArduino& c, int, const char**) {
    c.println(readTemp(), 2);         /* Arduino Print: floats, String, Printable */
}
XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_temp, "temp", "read sensor")
);

void setup() { Serial.begin(115200); usb.begin("My Device", Serial); usb.commands(kCmds); usb.prompt(); }
void loop()  { usb.poll(); }
```

* **`begin(about, stream)`** - resets the console and binds a `Stream`. `poll()` reads the stream, and `errOutput(stream)` sends diagnostics elsewhere. Set xelp options as build flags, not with `#define` in the sketch ([quick start](quickstart.md#changing-a-setting)); a mismatch makes `begin()` print why and return `XELP_E_LAYOUT`.
* **Handlers** can take `XelpArduino&` for Arduino printing or `XelpCLI&` for portable code. One table can mix both `XELP_CMD` forms and raw C handlers. A raw handler reaches the adapter with `XelpArduino::from(x)`.
* **`write(uint8_t)`** - every `Print` call ends here, so output goes through the console (mute applies) to that console's stream.
* **Arduino-only handlers** - a table that uses `XelpArduino&` handlers belongs on an `XelpArduino`. On a plain `XelpCLI`, those entries return `XELP_E_ERR` instead of running and write `xelp: this command needs an XelpArduino console` to the error channel. The table is a plain array of `XelpCLI::Cmd`, which is what lets it be shared, declared `extern` and walked by C, so the wrapper type is not part of it and this cannot be caught at compile time.

## Rules that keep it safe

* **One owner** - one task or loop makes every call on a console (`parseKey`, `run`, configuration, copying). Input from an interrupt or another task goes to the owner through a queue. The wrapper has no locks and never blocks. See `examples/cpp/esp32-arduino-ble` for a BLE task handing input to `loop()`.
* **Static allocation** - the wrapper uses no heap, no `std::` types, no exceptions, no RTTI and no function-local statics with run-time initialization (those take a lock on ESP32 and are unsafe in an interrupt). `make tests-cpp` checks that the wrapper links against nothing but xelp's C API.
* **Lifetimes** - the about text, prompt, tables and application context are stored by pointer and must outlive the console.

## Platforms

| Platform | Example |
|---|---|
| Linux, macOS, WSL | [`examples/cpp/posix`](../examples/cpp/posix/) |
| Arduino on Serial | [`examples/cpp/arduino-serial`](../examples/cpp/arduino-serial/) |
| ESP32, USB serial and BLE together | [`examples/cpp/esp32-arduino-ble`](../examples/cpp/esp32-arduino-ble/) |
| ESP-IDF | [`examples/cpp/esp-idf`](../examples/cpp/esp-idf/) |
| Raspberry Pi Pico SDK | [`examples/cpp/pico-sdk`](../examples/cpp/pico-sdk/) |
| Bare metal | [`examples/cpp/bare-metal`](../examples/cpp/bare-metal/) |

Each example has the same shape: shared `commands.cpp`/`commands.h` (identical in all of them) and one platform file with `PORT:` markers.
