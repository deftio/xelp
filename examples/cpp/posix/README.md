# xelp C++ example: POSIX (Linux, macOS, WSL)

A console on the terminal. It is also the reference that `make validate` runs end to end against the shared transcript. The commands come from `commands.cpp`, which is byte-identical in every example under `examples/cpp/`.

## What to copy

`platform.cpp`, `commands.cpp`, `commands.h`, `Makefile`, and `xelp.c`, `xelp.h`, `xelpcfg.h`, `XelpCLI.h` from `src/` (the Makefile points `XELP` at them).

## What to change

Every line you may need to change is marked `PORT:` in the platform file: The output function (`write` to a file descriptor), the per-port `Port` struct and the raw terminal setup. Nothing outside the platform file needs to change.

## Build

```bash
make run        # build and run; type help, CTRL-C or CTRL-D quits
```

## What you should see

Type a few commands; the session looks like this (`make validate` checks the same commands on the host):

```
xelp>info
xelp 0.4.3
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
