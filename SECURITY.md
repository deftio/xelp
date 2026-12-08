# Security Policy

xelp parses input that often comes from outside the device: a serial port, USB, BLE or a network bridge. A bug in the parser, line editor or key decoder can be a security bug on the device that embeds it, so reports are welcome.

## Supported versions

Fixes go into the latest release. Older releases are not patched; upgrade to the latest one.

| Version | Supported |
|---------|-----------|
| 0.4.x (latest) | Yes |
| 0.3.x and earlier | No |

## Reporting a vulnerability

Please report privately through GitHub: on the repository's **Security** tab, choose **Report a vulnerability** ([direct link](https://github.com/deftio/xelp/security/advisories/new)). Do not open a public issue for a vulnerability.

A useful report includes:

- **Version** - the xelp release or commit.
- **Build** - the target, compiler and flags, and your `xelp_ovr.h` if you use one.
- **Input** - the bytes that trigger the problem (a fuzz reproducer is ideal), and the calls that feed them (`XelpParseKey`, `XelpParse`, `XelpBuf2Argv`).
- **Effect** - what happens: a crash, an out-of-bounds read or write, a command that should not run.

You will get an acknowledgement, and the fix is credited in the changelog unless you prefer otherwise.

## Scope

In scope: the library in `src/` (`xelp.c`, `xelp.h`, `xelpcfg.h`, `XelpCLI.h`, `XelpArduino.h`).

Out of scope, but still welcome as ordinary issues:

- **Examples** - the code under `examples/` is sample code. It is a starting point for an application, not a hardened product.
- **Application policy** - xelp does not authenticate users or decide which commands a console may run. That is the application's job, for example through the per-console context (`XELP_SET_APP_PTR`), as the BLE example shows with its `admin` command.
- **Transport security** - encryption and pairing on serial, USB or BLE belong to the transport and the application.

## How xelp is tested

- **Fuzzing** - libFuzzer harnesses for `XelpParseKey`, `XelpParse` and `XelpBuf2Argv`, under AddressSanitizer and UndefinedBehaviorSanitizer, run in CI on every pull request.
- **Sanitizers and coverage** - the unit suites run under the same sanitizers, with 100% line coverage of `xelp.c`.
- **Static analysis** - CodeQL runs in CI and must report no findings.
- **No dynamic memory, no libc** - xelp has no heap and no undefined symbols, so there is no allocator or library code to attack through it.

## Privacy

xelp collects no data. It makes no network connections, sends no telemetry, and writes nothing except through the output callbacks the application provides. It keeps only what the application gives it in each instance: the current line, command history and settings. Masked input (`XELP_SET_ECHO`) keeps a line out of history; see [the terminal guide](docs/terminal.md#echo-mask-and-mute). The examples that use WiFi or BLE handle those connections in their own code.
