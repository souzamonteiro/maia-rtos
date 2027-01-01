# MaiaScript Native manuals

[Download the combined book (PDF)](MaiaScript-Native.pdf) · [Desktop VM setup](../../desktop/README.md) · [Device CLI](../../../tools/maia-cli/README.md)

The native implementation in MaiaRTOS defines the current MaiaScript language.
The earlier standalone proposal and conceptual manuals are historical design
material. Use this edition for new programs and for a future standalone
distribution. The book follows the RV32 implementation with native control flow and typed UI factories.

| Start here | What you will learn |
| --- | --- |
| [1. Programming in MaiaScript](01-programming.md) | Build the compiler, run examples and develop a measurement program |
| [2. Language reference](02-language.md) | Choose types and expressions, manage ownership, handle errors and recognize compiler limitations |
| [3. Libraries, applications and deployment](03-applications.md) | Build two interactive applications, run the VM, inspect event contracts and prepare a Tab5 module |
| [Library signature index](library-index.md) | Look up definitions by source file and distinguish host declarations from library code |

See the [native and desktop binding table](bindings.md) for the literal
symbols used by the library and applications. Run `python3 docs/manual/bindings.py`
from maiascript/ to refresh it after changing declarations or host hooks.

## Run the listings

From the MaiaRTOS root, use a checkout with the maiaregex submodule,
a C++17 compiler, Make and Python 3.9 or newer.

```sh
git submodule update --init lib/maiaregex
cd maiascript
make build-ui/maiasc
python3 docs/manual/check.py
```

The checker writes fresh copies to `build-ui/manual/examples/`. It checks
19 emulator return values, one rejected source and five compiled ELF modules.
Copy an example elsewhere before modifying it. For the optional GUI tests,
install the [desktop dependencies](../../desktop/README.md#native-rv32-vm)
and run the following from maiascript/ on macOS or Linux.

```sh
make vm-build
python3 docs/manual/check.py --vm-library build-ui/native/libvm_runtime.a
build-ui/native/maia-vm build-ui/manual/examples/welcome.mobj
build-ui/native/maia-vm build-ui/manual/examples/levels.mobj
```

The checker loads both ELF modules into the VM and supplies scripted events
to a recording display. It verifies a button click, label update, switch and
bar. The final two commands open actual windows for manual testing. The
key-value example is compile-only and requires a compatible product runtime.

## Maintain the book

Declare a complete listing with an HTML comment immediately above a cpp
fence. Use `<!-- run example_name 42 -->` for an expected integer return,
`<!-- reject example_name -->` for a syntax error, or
`<!-- module example_name -->` for a compiled application. Choose filenames
that cannot shadow an imported library. The CI check covers the listings
and compares the signature index to the current single-line declarations.

Use Pandoc 3.9 and a Chromium-family browser for publication. Run the
following commands from maiascript/. If the library changes, regenerate
the index with `python3 docs/manual/index.py` and review the differences.

```sh
python3 docs/manual/index.py --check
python3 docs/manual/publish.py
cp build-ui/manual/MaiaScript-Native.pdf docs/manual/
```

Use `--browser PATH` to choose an executable or `--html-only` to omit PDF
generation. The self-contained HTML and PDF are in `build-ui/manual/`.
Review the page layout and example output before publishing an update.
