# Programming in MaiaScript

This book teaches the native MaiaScript compiler in MaiaRTOS. The examples use the checked-in MaiaCC parser and the RV32 code generator. Earlier language proposals used different syntax. Start here even if you have read those proposals.

By the end of this guide you will be able to compile a program, check its return value, process a sequence of readings, handle an error and build a graphical application. The language reference explains the individual constructs. The application guide covers the VM, libraries and Tab5.

## Set up a working directory

Use a checkout of MaiaRTOS. On a Mac or Linux host you need Make, a C++17 compiler and Python 3.9 or later for the example checker. Initialize the maiaregex submodule before compiling. Start in the repository root. Run the remaining shell commands from **maiascript/** unless stated otherwise.

```sh
git submodule update --init lib/maiaregex
cd maiascript
make build-ui/maiasc
python3 docs/manual/check.py
```

The checker extracts the complete listings into `build-ui/manual/examples/`, checks their results and builds the GUI modules. Each listing has its own main function. Edit a copy outside that directory so the checker can regenerate its files. To work without the checker, save any one listing as `lesson.ms` and pass that path to the compiler.

## First program

The checker saves this listing as `hello.ms` in its examples directory. This example prints a message and exits successfully.

<!-- run hello 0 -->
```cpp
import maia.sys;

i32 main() {
    sys.println("Hello, MaiaScript!");
    return 0;
}
```

```sh
build-ui/maiasc build-ui/manual/examples/hello.ms -I lib --run
```

The program prints the greeting. The compiler then prints the return value, 0. The first line imports a library. The namespace used in expressions is `sys`. The function takes no parameters and returns a signed integer. Braces group statements. A semicolon finishes each call and return.

**What runs where?** The compiler translates source to RISC-V instructions. With `--run`, a small emulator inside the compiler executes them. With `-c -o name.mobj`, the compiler packages a module for a compatible runtime. A graphical application needs an event loop and drawing services supplied by the desktop VM or MaiaRTOS.

## Make a measurement meaningful

A sensor reports tenths of a degree. Keep the arithmetic integral until you need a display string. Here 237 represents 23.7 degrees. The function maps a reading to a three-level indication.

<!-- run temperature 2 -->
```cpp
i32 level(i32 tenths) {
    if (tenths < 180) {
        return 0;
    } else if (tenths < 230) {
        return 1;
    }
    return 2;
}

i32 main() {
    i32 sample = 237;
    return level(sample);
}
```

```sh
build-ui/maiasc build-ui/manual/examples/temperature.ms --run --profile
```

Look for `a0 = 2`. The emulator returns that value as the compiler process status. A shell may interpret a perfectly correct nonzero result as failure. Use 0 for a completed command and print data separately when writing a command-line program. Instruction counts describe this emulator run. Do not use them as elapsed time on a device.

**Exercise.** Try 179, 180, 229 and 230. Expect 0, 1, 1 and 2. A test at the exact threshold catches a change from less-than to less-than-or-equal.

## Work with multiple readings

An array stores a fixed number of values. The size goes after the element type. Pass the count separately when passing the start of the array to a function.

<!-- run readings 22 -->
```cpp
i32 mean(i32* values, i32 count) {
    if (count <= 0) { return 0; }
    i32 total = 0;
    for (i32 i = 0; i < count; i++) {
        total += values[i];
    }
    return total / count;
}

i32 main() {
    i32[4] readings;
    readings[0] = 18;
    readings[1] = 21;
    readings[2] = 23;
    readings[3] = 26;
    return mean(readings, 4);
}
```

The valid indexes are 0 through 3. The total is 88. A positive integer division gives 22. Replacing 26 with 27 still gives 22 because the fraction is discarded. If rounding matters, document the policy. Choose input bounds that keep the sum within range.

## Keep state between calls

A running average needs only two fields. A pointer lets a function update the caller's object. The address operator takes the address of a local value. The arrow selects a member through a pointer.

<!-- run aggregate 21 -->
```cpp
struct Samples {
    i32 total;
    i32 count;
};

void add(Samples* s, i32 value) {
    s->total += value;
    s->count += 1;
}

i32 main() {
    Samples s;
    s.total = 0;
    s.count = 0;
    add(&s, 18);
    add(&s, 24);
    return s.total / s.count;
}
```

The storage for s lasts until main returns. Neither call keeps its address. If a callback will run later, keep its data alive for the entire registration period.

## Represent absence explicitly

Returning zero for an empty series makes it indistinguishable from a series whose average is zero. Change the function contract. A result contains either a value or an error. This example assigns error 7 to an empty sample set.

<!-- run checked_mean 7 -->
```cpp
Result<i32, i32> average(i32 sum, i32 count) {
    if (count <= 0) { return Err(7); }
    return Ok(sum / count);
}

i32 main() {
    Result<i32, i32> r = average(0, 0);
    if (r.isError()) { return r.error(); }
    return r.value();
}
```

Change the call to `average(0, 4)`. Expect success with value 0. Keep the test for a valid count inside the function so every caller gets the same behavior.

## Format output and use a library

Use a literal format and matching arguments for the output functions. This example combines integer and floating-point arithmetic. It returns 0 after printing a squared length and its square root.

<!-- run distance 0 -->
```cpp
import maia.sys;
import maia.math;

i32 main() {
    i32 squared = 3 * 3 + 4 * 4;
    f32 length = math.sqrt(25.0);
    sys.printInt(squared);
    sys.printFloat(length);
    return 0;
}
```

Expect 25 and a value near 5. The number of digits depends on the runtime. For calculations that require a precision guarantee, test the library on the intended target. For text input, the GUI guide uses events. The compiler emulator has no general interactive terminal input service.

## Assemble, inspect and diagnose

```sh
build-ui/maiasc build-ui/manual/examples/readings.ms -S -o build-ui/readings.s
build-ui/maiasc build-ui/manual/examples/readings.ms --disasm
build-ui/maiasc build-ui/manual/examples/readings.ms -c -o build-ui/readings.mobj
```

| Compiler option | Purpose |
|---|---|
| -I directory | Add a module search path. Repeat for more directories |
| -S | Generate readable assembly. Use -o with a .s filename to keep it |
| -c | Assemble the program. Use .mobj for modules and .bin for raw images |
| -o path | Select output path and format by extension |
| --run | Run the compiler emulator with a two-million-step limit |
| --disasm | Inspect generated machine instructions |
| --profile | With --run, report the return register and instruction count |
| -v, --verbose | Print diagnostics for individual compiler stages |
| -h, --help | Display the option summary |

The first command writes readable assembly. Find the labels for main and mean. The second decodes the emitted instructions. The third writes an ELF module. Use the filename extension deliberately. A raw binary lacks the relocation information a module loader needs.

When a program fails, separate the stages.

1. **Parsing.** Check the input file, imports, braces, reserved words and semicolons. Reduce the problem to a small main.
2. **Translation.** Compare the generated assembly with the intended operation. A successful parse alone gives no guarantee that a construct works.
3. **Execution.** Check the reported a0 value and the test input. A missing host function requires a runtime that implements it.
4. **Interaction.** If a window opens but no event arrives, check the registration order and whether the application entered its event loop.

This intentionally invalid example omits a semicolon. The checker requires a parse diagnostic.

<!-- reject missing_semicolon -->
```cpp
i32 main() {
    return 42
}
```

## Practice project

Extend the running average to update only for readings from 0 to 100 inclusive. Count invalid readings independently. Test an empty series before dividing. Compare your solution with this one.

<!-- run filter 50 -->
```cpp
i32 main() {
    i32[5] data;
    data[0] = -1;
    data[1] = 0;
    data[2] = 50;
    data[3] = 100;
    data[4] = 101;
    i32 sum = 0;
    i32 valid = 0;
    i32 rejected = 0;
    i32 i = 0;
    while (i < 5) {
        i32 n = data[i];
        if (n >= 0 && n <= 100) {
            sum += n;
            valid += 1;
        } else {
            rejected += 1;
        }
        i += 1;
    }
    if (rejected != 2) { return 1; }
    if (valid == 0) { return 2; }
    return sum / valid;
}
```

The accepted readings are 0, 50 and 100. Both comparisons are safe to evaluate for every input. That detail matters when a condition involves an array access or another operation that needs a guard.
