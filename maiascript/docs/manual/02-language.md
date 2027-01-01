# Language reference

This reference distinguishes three kinds of evidence. A **run** listing has an expected result in the compiler emulator. A **module** listing must compile to a relocatable ELF file. A **grammar** entry describes a form recognized by the language definition. It may lack correct code generation or a required host service.

The grammar lives in `docs/MaiaScript_Native_v0_1_MaiaCC.ebnf`. For implementation questions inspect `src/parser.cpp`, `src/codegen_riscv.cpp` and the regression pairs in `tests/pairs/`. The portable subset below is deliberately conservative.

## Source files and names

Use the extension `.ms`. A file can declare functions, types, namespaces, imports, external functions and global data. The command-line emulator starts at main. The compiler also emits the module entry label `maia_module_main` for that function.

- Names are case-sensitive. Begin with an ASCII letter or underscore and continue with letters, digits or underscores.
- Use `//` for a line comment and `/* ... */` for a block comment.
- Use double quotes for strings, single quotes for a character. The grammar includes escapes for newline, carriage return, tab, zero, quotes and backslash.
- Prefer decimal integers and `0x` hexadecimal. Binary integers use the 0b prefix. Use a decimal point or exponent for a floating literal. Do not assume a literal suffix changes arithmetic precision.
- End declarations and expressions with a semicolon. Use braces around the branches of if and the bodies of loops.

### Reserved words

| Group | Tokens |
|---|---|
| Modules | import, export, as, namespace, extern |
| Definitions | struct, class, public, private, protected, const, static, auto |
| Lifetime | new, delete, defer, unsafe, sizeof, asm |
| Decisions | if, else, switch, case, default |
| Repetition | while, do, for, foreach, break, continue |
| Return and values | return, true, false, null, Result, Option |
| Types | void, bool, char, string, i8, i16, i32, i64, u8, u16, u32, u64, f32, f64 |

## Declarations and types

Write the type before the name. Initialize every local before reading it. Within a function, `auto name = expression;` and `const name = expression;` infer a type. At file scope the grammar uses a type after const or static. Avoid relying on compile-time enforcement of visibility or immutability in untested contexts.

<!-- run declarations 21 -->
```cpp
const i32 factor = 3;
i32 main() {
    auto n = 5;
    const extra = 2;
    return (n + extra) * factor;
}
```

| Spelling | Intended role | Guidance for RV32 |
|---|---|---|
| void | Function without a returned value | Use an explicit return type |
| bool | Truth value | Conditions also accept integer expressions |
| char, i8, u8 | Byte-sized elements | Use byte indexing for text buffers |
| i16, u16 | Halfword elements | Confirm load and store behavior before defining a binary protocol |
| i32, u32 | Word-sized integers | Prefer i32 for ordinary calculations. Test high-bit unsigned behavior separately |
| f32 | Single precision | Exercise conversions and compare with a tolerance |
| i64, u64, f64 | Wider numeric forms | Grammar and size support alone do not establish full arithmetic or ABI support |
| string | Address of zero-terminated bytes | A copy of the address can still refer to shared storage |
| T*, T[N] | Pointer, fixed array | Carry lengths explicitly. Keep the referent alive |
| Result<T,E> | Success or error | Check the active alternative before extracting it |
| Option<T>, T?, T[] | Additional grammar forms | No portable execution contract established here |

### Arithmetic conversions

<!-- run floating 22 -->
```cpp
f32 adjust(f32 a, f32 b) {
    return a * b + 2.5;
}

i32 main() {
    f32 x = adjust(4.0, 5.0);
    i32 whole = x;
    return whole;
}
```

The positive value 22.5 converts to 22 in this example. Explicit intermediate variables make the conversion visible. Avoid depending on overflow, division by zero or a particular conversion for out-of-range inputs.

## Expressions and precedence

The table follows the EBNF from tightest binding to loosest. It describes parsing. Consult the limitations below before using the entire table.

| Level | Forms |
|---|---|
| Postfix | call, index, member, pointer member, postfix increment/decrement, result propagation |
| Unary | `!`, `~`, unary `+` and `-`, dereference `*`, address `&`, prefix `++` and `--` |
| Product | `*`, `/`, `%` |
| Sum | `+`, `-` |
| Shift | `<<`, `>>` |
| Comparison | `<`, `<=`, `>`, `>=` |
| Equality | `==`, `!=` |
| Bitwise, three levels | AND, then XOR, then OR |
| Logical, two levels | AND, then OR |
| Conditional | `condition ? yes : no` |
| Assignment | Simple and compound assignments, right associative in the grammar |

Write bitwise operators as `&`, `^` and `|`. Logical operators are `&&` and `||`. Logical AND skips its right operand when the left is false. Logical OR skips it when the left is true. Both produce 0 or 1. The conditional operator evaluates exactly one branch.

<!-- run bits 43 -->
```cpp
i32 main() {
    i32 flags = 0x28;
    i32 enabled = flags | 3;
    i32 low = enabled & 7;
    return ((enabled >> 3) << 3) + low;
}
```

Here 0x28 is 40. Setting the lowest two bits gives 43. Use parentheses around masks before comparing. The integer code generator uses arithmetic right shift and signed comparisons in its common path. Do not assume zero filling for negative inputs.

## Control flow and recursion

Use if, else if and else to select a branch. Use while for a precondition and for when the initial value, condition and step belong together. Use break to leave the nearest switch or loop. Continue advances the enclosing loop, even inside a switch. In a for loop it runs the step expression before testing again. In a do loop it checks the condition. Recursion needs a base case and a depth bound.

<!-- run recursion 120 -->
```cpp
i32 factorial(i32 n) {
    if (n <= 1) { return 1; }
    return n * factorial(n - 1);
}

i32 main() {
    return factorial(5);
}
```

The sample accepts only small nonnegative inputs by convention. If input comes from a user, reject invalid values before calling. Recursion and large local arrays compete for stack space.

## Functions, namespaces and imports

Pass arguments in parameter order. A value parameter receives a copy. Pass a pointer to modify caller-owned data. Namespaces group related functions and types. A dot resolves a namespace member.

<!-- run scope 90 -->
```cpp
namespace meter {
    i32 limit(i32 value) {
        if (value < 0) { return 0; }
        if (value > 90) { return 90; }
        return value;
    }
}

i32 main() {
    return meter.limit(125);
}
```

An import such as `import maia.math;` can resolve to `lib/maia/math.ms`. The parser considers the importing file's directory, user search paths and fallback locations. Use `-I lib` explicitly. The resolver also tries the short name for a maia import. The compiler checks the qualified path in all search directories first. A neighboring pointer.ms no longer hides an available maia/pointer.ms. Many files under lib/maia forward to another file with `#include`. Use `#pragma once` in a shared include to avoid repeated definitions. Inspect the namespace inside the library. Its name can differ from the last path component.

An extern declaration names a function the host must supply. Match its return type and parameter order exactly. If a module compiles but fails at load or call time, inspect the imports against that runtime. An extern declaration does not install a driver.

## Arrays, addresses and text

Use `&value` to obtain an address and `*address` to read or replace the referenced value. Pass a pointer and an explicit capacity together. Do not return a pointer to a finished function's local storage.

<!-- run addresses 42 -->
```cpp
void replace(i32* target, i32 n) {
    *target = n;
}

i32 main() {
    i32 answer = 0;
    replace(&answer, 42);
    return answer;
}
```

Index zero is the first element. Text indexes select bytes. For example, the following program returns the ASCII code for M. Use `strings.eq` for content comparisons. Reserve an extra byte for the zero terminator in a writable string. Treat literal storage as read-only. Do not split a multibyte character by editing an arbitrary byte offset.

<!-- run text 77 -->
```cpp
import string;

i32 main() {
    string word = "Maia";
    if (strings.len(word) != 4) { return 1; }
    return word[0];
}
```

## Structs, classes and lifetime

A struct groups fields, as in Samples in the programming guide. Classes also support methods. The following class uses an initialized field and a const query method. A dot works on the object itself. An arrow works through a pointer.

<!-- run objects 3 -->
```cpp
class Counter {
    private i32 value = 0;

    void increment() { value += 1; }
    i32 count() const { return value; }
}

i32 main() {
    Counter local = Counter();
    local.increment();
    Counter* other = new Counter();
    if (!other) { return 1; }
    other->increment();
    other->increment();
    i32 total = local.count() + other->count();
    delete other;
    return total;
}
```

Only the dynamically allocated instance needs delete. Do not delete aliases, local variables or borrowed event pointers. Release owned resources once. Avoid using a pointer after deletion. The command-line emulator's free hook is a no-op, so a successful emulator run cannot demonstrate leak-free execution on hardware.

## Results, propagation and deferred cleanup

Use `Ok(value)` for success and `Err(code)` for failure. The postfix question mark propagates an error from a result-returning call. Use it in a function returning a compatible result. The following program checks both paths.

<!-- run propagation 19 -->
```cpp
Result<i32, i32> divide(i32 a, i32 b) {
    if (b == 0) { return Err(9); }
    return Ok(a / b);
}

Result<i32, i32> scale(i32 b) {
    i32 quotient = divide(20, b)?;
    return Ok(quotient + 5);
}

i32 main() {
    Result<i32, i32> good = scale(4);
    Result<i32, i32> bad = scale(0);
    if (good.isError()) { return 1; }
    if (bad.isOk()) { return 2; }
    return good.value() + bad.error();
}
```

### Result lifetime

A Result is a value. Local variables and temporaries live in the current
stack frame. Assignments, parameters and returns copy the tag, success word
and error word. A later assignment to one copy leaves the other unchanged.
The compiler saves a return value before running deferred statements.
A successful question mark unwraps the payload. On failure it propagates
the error and performs cleanup. In an integer entry point it returns the
error code.

<!-- run result_copy 42 -->
```cpp
Result<i32, i32> keep(Result<i32, i32> item) {
    defer item = Err(1);
    return item;
}

i32 main() {
    Result<i32, i32> initial = Ok(42);
    Result<i32, i32> saved = keep(initial);
    initial = Err(7);
    return saved.value();
}
```

Use one-word payloads such as i32, f32, strings and object pointers.
A copy of a pointer still references the same object. Follow the payload
owner's release contract. The wrapper needs no delete. Old explicit
deletes of typed Result variables are accepted for source compatibility.
Avoid taking or retaining addresses of temporaries. Result fields, arrays,
pointers to Result and nested Result payloads are unsupported.
Initialize a global Result by assignment inside a function.

Recompile all parts of a module together. Internal RV32 functions return
the three words in a0, a1 and a2. The external module entry and the host
service calls retain their previous interfaces. Existing binaries keep
their original allocation behavior until rebuilt.

### Deferred cleanup

Place a defer after successful acquisition. This example makes cleanup observable to the caller. The compiler regression pair 21 also exercises cleanup on a propagated error.

<!-- run cleanup 42 -->
```cpp
void mark(i32* state) {
    *state = 42;
}

void work(i32* state) {
    defer mark(state);
    return;
}

i32 main() {
    i32 state = 0;
    work(&state);
    return state;
}
```

## Loop, branch and assignment examples

A do loop executes its body at least once. A switch evaluates its selector once. Integer case arms continue into the next arm unless a jump leaves the arm. A default arm runs when no case matches or a previous arm falls through. A defer in a loop body runs when that block ends, including on break and continue.

<!-- run decisions 42 -->
```cpp
i32 main() {
    i32 total = 0;
    i32 n = 0;
    do {
        n++;
        switch (n) {
            case 1: total += 10; break;
            case 2: continue;
            default: total += 11;
        }
    } while (n < 3);
    total <<= 1;
    return total;
}
```

The first pass adds 10. The second skips directly to the loop test. The third adds 11. The left shift doubles 21 to 42.

Use foreach with a named, fixed-length local array or fixed-length array parameter. The variable holds a copy of each element. Use a matching scalar type of at most 32 bits. A pointer alone has no iteration count. Use a counted loop for a pointer and a separately supplied length.

<!-- run select_readings 42 -->
```cpp
i32 main() {
    i32[4] samples;
    samples[0] = 0b1010;
    samples[1] = 0;
    samples[2] = 32;
    samples[3] = -1;
    i32 total = 0;
    foreach (i32 sample : samples) {
        if (sample < 0) { break; }
        if (sample == 0) { continue; }
        total += sample;
    }
    return total == 42 ? total : 1;
}
```

The binary literal represents ten. The zero is skipped and the negative value ends the loop. For integers, compound assignment supports arithmetic, remainder, shifts and bitwise operations. An indexed target such as `a[i++] <<= 1` evaluates the index once.

## Portability limits

The compiler distinguishes overloaded functions by argument count and known argument types. Give widget parents an explicit type. Calls with no unique match produce a code generation error. Avoid relying on implicit conversions to select an overload.

Treat import aliases, exports, named arguments, slices, inline assembly, unsafe blocks and generic options as requiring separate verification. A grammar production cannot by itself guarantee type checking, ownership, execution or portability. The original proposals for SQL, GPU computation, matrices, neural networks and asynchronous functions are outside this native reference.
