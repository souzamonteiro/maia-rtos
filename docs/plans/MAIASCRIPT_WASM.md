# MaiaScript WebAssembly backend and optional runtime

**Decision recorded 2026-12-21.** Resume this work after MaiaRTOS 1.0.0
final. The native RV32 compiler remains the Tab5 target throughout the
[1.0 release series](ROADMAP.md#maiartos-100-release-sequence). The
experiment adds no dependency to the kernel, firmware or release builds.

## What already works

The standalone sibling directory `../maiascript-wasm-poc` contains
`mswat.cpp`, `Makefile`, `test.mjs` and a README. It is a local experiment
outside this repository. The tested inputs were MaiaRTOS `38b72bd` and
MaiaWASM `31150d8`.

The MaiaCC-generated MaiaScript parser produces the same AST used by
the native compiler. The experimental backend walks that AST to emit
WAT. MaiaWASM assembles the WAT into a module exporting `main() -> i32`.
The compiler runs on the host. The resulting module runs in a WebAssembly
engine. MaiaWASM supplies the assembler, not the embedded execution engine.

On macOS, `make test` in the experiment compared Node.js with the existing
RV32 emulator and fixture expectations. WABT independently validated and
interpreted the seven generated modules.

| Fixture | Return value | Module bytes |
|---|---:|---:|
| Return | 42 | 39 |
| Arithmetic | 38 | 55 |
| Branch | 9 | 60 |
| Loop | 15 | 79 |
| Function call | 36 | 57 |
| Bitwise operations | 53 | 49 |
| Recursive factorial | 120 | 73 |

Four negative tests rejected an out-of-scope variable, an unknown variable,
a floating-point literal and an incorrect argument count. Module sizes
exclude the runtime. The tested subset uses signed 32-bit integers, no
linear memory and no imports. Pointers, strings, full semantic checks,
external services and GUI applications remain open. No browser, Windows,
Linux or embedded execution was verified in this experiment.

## Where to resume after 1.0.0

1. Reproduce the tests. Evaluate a selectable `maiasc --target wasm32`
   backend alongside native RV32. Preserve the MaiaCC grammar and parser.
2. Define a versioned host interface. Start with a text write that checks
   the guest buffer offset and length. Test the same module in Node.js and
   a browser, including invalid ranges.
3. Compare the import and memory conventions of MaiaC, MaiaCpp and MaiaJS
   before sharing adapters for files, graphics and other MaiaRTOS services.
4. Evaluate an optional MaiaWASMVM interpreter with explicit memory, stack
   and execution budgets. Measure it on real hardware. A native ESP32-S3
   port of MaiaRTOS still requires Xtensa startup and context switching.
5. Revisit desktop applications, LVGL bindings and debugging on macOS,
   Linux and Windows once the service interface is stable.
