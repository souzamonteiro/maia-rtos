// This module must link and run without any allocator imports.
i32 cleaned = 0;

Result<i32, i32> readValue(i32 n) {
    if (n < 0) { return Err(7); }
    return Ok(n);
}

Result<i32, i32> forward(Result<i32, i32> input) {
    defer cleaned++;
    i32 n = input?;
    return Ok(n + 1);
}

Result<i32, i32> snapshot(Result<i32, i32> input) {
    defer input = Err(8);
    return input;
}

i32 sum(Result<i32, i32> a, Result<i32, i32> b) {
    return a.value() + b.value();
}

i32 main() {
    Result<i32, i32> a = Ok(19);
    Result<i32, i32> b = a;
    a = Err(6);
    if (a.error() != 6 || b.value() != 19) { return 1; }
    if (snapshot(b).value() != 19 || b.value() != 19) { return 2; }
    if (sum(readValue(19), readValue(23)) != 42) { return 3; }
    for (i32 i = 0; i < 4096; i++) {
        Result<i32, i32> good = forward(readValue(i));
        Result<i32, i32> bad = forward(readValue(-1));
        if (good.value() != i + 1 || bad.error() != 7) { return 4; }
        if (readValue(-1).orElse(42) != 42) { return 5; }
    }
    if (cleaned != 8192) { return 6; }
    return 42;
}
