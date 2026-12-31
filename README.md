# MaiaRTOS

![alt text](<images/MaiaRTOS_ Sistema em Tempo Real.png>)

**Independent, bare-metal, SMP-capable real-time operating system** for embedded C and C++ applications. First target: **Espressif ESP32-P4 / M5Stack Tab5**. Future ports are intended.

> **[MaiaRTOS 1.0.0-alpha](docs/releases/1.0.0-alpha.md)** — The native ESP32-P4 build runs the Tab5 desktop, shell, MaiaScript apps and Camera Studio. The companion ESP32-C6 still uses Espressif firmware. See the [release notes and build instructions](docs/releases/1.0.0-alpha.md) and [port checklist](docs/plans/CHECKLIST_P4_NO_FREERTOS.md).

Read the [MaiaScript Native manuals](maiascript/docs/manual/README.md) or [open the PDF](maiascript/docs/manual/MaiaScript-Native.pdf).

Try the [MaiaScript Widget Gallery on macOS](maiascript/desktop/README.md)
to run the gallery, scientific calculator, Alarm and Notes without a board.

## Non-negotiable principles

- The native P4 build must remain independent of FreeRTOS headers, APIs, libraries and runtime. Historical reference trees are outside this build.
- Zero Arduino framework or IDE dependencies.
- Kernel is independent of MaiaWASMVM and MaiaOS; those are optional downstream consumers.
- C11 core, RISC-V assembly where necessary; C ABI usable from C++.
- Layered architecture; no ESP32-P4 register accesses in generic kernel code.
- Toolchain and flashing utilities from Espressif may be used; ESP-IDF is **not** a runtime dependency.
- Document uncertainty; do not fabricate register addresses, peripheral behavior, or successful tests.

## Architecture

```text
Applications (C/C++) / optional MaiaWASMVM -> MaiaOS
                  |
Optional services: VFS / graphics / networking / USB
                  |
Device framework and drivers
                  |
MaiaRTOS kernel: scheduler / SMP / IPC / memory / timers
                  |
SoC HAL (ESP32-P4) + Architecture port (RISC-V)
                  |
BSP (M5Stack Tab5) / startup / image / linker
                  |
Hardware
```

The diagram expresses responsibilities, **not** a strict linear call hierarchy. The architecture port is CPU-specific; the SoC layer is chip-specific; BSP is board-specific.

## Start here

1. Read [Architecture](docs/architecture/OVERVIEW.md), [Requirements](docs/requirements/REQUIREMENTS.md), and [Hardware evidence](docs/hardware/ESP32P4_TAB5.md).
2. Agents: read [AGENTS.md](AGENTS.md) and your specific [agent playbook](docs/agents/ANTIGRAVITY.md) or [Codex handoff](docs/agents/CODEX.md).
3. Review the [roadmap](docs/plans/ROADMAP.md) and [current status](docs/plans/STATUS.md).
4. Never claim hardware functionality without captured evidence.

## Build status

The `maia-host` CMake preset runs the host-side architecture-contract tests:
`cmake --preset maia-host && cmake --build --preset maia-host && ctest --preset maia-host`.
This does **not** produce ESP32-P4 firmware.

## Repository structure

`arch/` CPU port; `soc/` SoC support; `boards/` board definitions; `kernel/` OS-independent mechanisms; `drivers/` peripherals; `services/` optional facilities; `include/maia/` public API; `tests/` validation; `examples/` applications; `docs/` specs and agent plans.

## License

MIT for original project files. Third-party code must not be imported without
explicit review, attribution and license compatibility. The Helix MP3 decoder
is an explicitly approved exception under RPSL 1.0; its license and required
notices are in [LICENSES/](LICENSES/). Vendor technical documentation is
reference material, not a license to copy code.
