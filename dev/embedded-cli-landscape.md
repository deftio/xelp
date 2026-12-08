# Embedded CLI landscape

2026-12-07 · Working comparison for future xelp releases

Xelp serves firmware teams that want the same console on several boards or
transports. Its combination is a freestanding C89 core, independent
instances, a line editor, single-key menus, and command sequences stored
in ROM. The closest comparisons are LwSHELL for a small heap-free console
and Letter Shell for application-defined keys.

A dash marks a feature outside the verified coverage of this comparison.

| Feature | xelp | LwSHELL | MicroRL | Embedded CLI | Letter Shell | FreeRTOS-Plus-CLI | Zephyr Shell |
|---|---|---|---|---|---|---|---|
| **Target audience** | Firmware teams building service consoles, test jigs, or menus | Firmware teams adding a lightweight command console | Firmware teams with their own dispatcher who want a line editor | Arduino and STM32 developers who want a ready-made interactive console | Firmware teams who want richer debugging, shortcuts, variables, or permissions | FreeRTOS apps that already collect complete commands | Zephyr products that want an integrated shell, logging, and backends |
| **Heap use** | Heap-free core in every profile | Heap-free, with fixed-capacity registration or const tables | Caller-owned editor state and fixed history storage | Caller-provided arena or `malloc` | Caller-provided core buffer, allocator hooks for optional array arguments | Static registration available, dynamic registration uses the FreeRTOS allocator | Statically defined shell instances, with backend and application storage depending on configuration |
| **Multiple instances** | Independent caller-owned `XELP` objects, with instance-aware callbacks and optionally shared const tables | Independent objects through `_ex` APIs | Editor state per `microrl_t`. Print and execute callbacks carry no instance argument | Per-instance buffers and bindings | Several shell objects with a shared, bounded registry | Shared registry and interpreter state. Console front ends serialize dispatch | Multiple instances with shared registered commands |
| **Transport** | Caller supplies byte I/O for UART, USB, BLE, or another stream | Caller supplies input and output | Caller feeds characters and implements output | Caller supplies byte I/O. Core includes an RX FIFO | Caller supplies read and write callbacks | Application supplies a console or another source of complete commands | Built-in backends include UART, USB CDC, BLE, Telnet, and RTT |
| **Portability** | Freestanding C89, with neither OS nor libc dependency | Platform-independent C11 with configurable memory helpers | C99 with libc | C with libc. Designed for embedded targets such as Arduino and STM32 | Bare metal or RTOS. Explicit tables or toolchain-specific command section exports | FreeRTOS-specific | Zephyr-specific |
| **Editing** | Append-only or cursor editing. Backspace, forward Delete, Home/End, and line clear | Basic editing with Backspace and Delete | Cursor, Backspace, Home/End, and configurable terminal escape handling | Backspace and Left/Right cursor motion | Interactive editor with configurable shortcuts | Application-owned | Full editor with cursor motion, Delete, Home/End, and multiline input |
| **History** | Optional fixed-size slots. Preserves the draft while browsing | — | Optional fixed byte budget for variable-length entries | Byte budget, with a 128-byte default in the reviewed implementation | Configurable entry count, backed by the caller’s buffer | Application-owned | Optional history with a configurable byte budget |
| **Completion** | — | — | Application supplies a completion callback | Tab and optional live completion | Command completion | Application-owned | Tab completion and subcommand suggestions |
| **Single-key application actions** | Dedicated KEY mode and a KEY-only build profile | — | Editing shortcuts and a Ctrl+C callback | — | User-defined key bindings within the shell | Application-owned | Editing shortcuts |
| **Pass-through** | THR mode forwards decoded single-byte keys to an application callback | — | — | — | — | Application-owned | Raw-input bypass callback receives transport chunks |
| **Commands from firmware** | Run a sequence directly from a read-only buffer through the same CLI dispatch | Feed command input to an instance. Static command tables can live in ROM | Editor delivers parsed input to an application callback | Feed bytes to the instance and process its receive buffer | — | Dispatch a complete command string | Execute a command line through `shell_execute_cmd()` |
| **References** | [API](../docs/api-reference.md) · [Terminal contract](../docs/terminal.md) · [Porting](../docs/porting.md) | [Features](https://github.com/MaJerle/lwshell#features) · [API](https://docs.majerle.eu/projects/lwshell/en/latest/api-reference/lwshell.html) | [README](https://github.com/Helius/microrl) · [Header](https://raw.githubusercontent.com/Helius/microrl/master/src/microrl.h) · [History config](https://docs.paparazziuav.org/v6.1/microrlConfig_8h_source.html) | [README](https://github.com/funbiscuit/embedded-cli#features) · [Allocation and history source](https://raw.githubusercontent.com/funbiscuit/embedded-cli/master/lib/src/embedded_cli.c#L402) | [README](https://github.com/NevermindZZT/letter-shell/blob/master/README.md) · [Instance source](https://raw.githubusercontent.com/NevermindZZT/letter-shell/master/src/shell.c#L153) | [Core source](https://github.com/FreeRTOS/FreeRTOS/blob/main/FreeRTOS-Plus/Source/FreeRTOS-Plus-CLI/FreeRTOS_CLI.c) | [Shell guide](https://docs.zephyrproject.org/latest/services/shell/index.html) · [Shell API](https://docs.zephyrproject.org/latest/doxygen/html/group__shell__api.html) |

## What this means for xelp

A test jig can start with KEY only, a service console can add CLI and
editing, and a peripheral bridge can add THR using the same instance
model and byte API. The sampled 0.4.2 KEY-only object used 468 bytes of
code on RP2040 and 972 on ATmega328P. Keeping that small entry point makes
the library useful to projects with very different budgets.
[Measurement details](xelp_0.4.2_size_optimization_possibilities.md)

Reliable Enter, Backspace, and editing earn their cost on a console people
use regularly. History should earn its RAM on consoles that need recall.
The next editor size experiment can use a compact key-action table and
check the existing byte-level behavior against the terminal contract.

A future public comparison should report linked flash and RAM for matched
use cases. A dispatcher fed complete lines and a device console fed raw
keystrokes provide different amounts of the application.
