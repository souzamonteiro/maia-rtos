import maia.buffer;

i32 main() {
    u8[8] a;
    u8[8] b;
    if (!buffer.fill(a, 8, 511, 8) || a[7] != 255) { return 1; }
    a[0] = 0;
    a[1] = 1;
    a[2] = 2;
    a[3] = 3;
    if (!buffer.copy(b, 8, a, 8, 8) || !buffer.equal(a, 8, b, 8)) { return 2; }
    if (buffer.copy(b + 1, 7, b, 8, 7) || buffer.copy(b, 8, b + 1, 7, 7)) { return 3; }
    if (buffer.copy(b, 7, a, 8, 8) || buffer.move(b, 8, a, 7, 8)) { return 4; }
    if (buffer.fill(b, 8, 9, -1) || buffer.fill(b, 8, 9, 9)) { return 5; }
    if (!buffer.equal(a, 8, b, 8) || buffer.equal(a, 8, b, 7)) { return 6; }
    if (!buffer.move(b + 1, 7, b, 8, 7) || b[1] != 0 || b[4] != 3) { return 7; }
    if (buffer.equal(a, 8, b, 8)) { return 8; }
    if (!buffer.move(b, 8, b + 1, 7, 7) || !buffer.equal(a, 8, b, 8)) { return 9; }
    if (!buffer.copy(b + 4, 4, b, 4, 4) || b[7] != 3 || memcmp(a, b, 8) <= 0) { return 10; }
    if (!buffer.equal(0, 0, 0, 0) || buffer.fill(0, 1, 0, 1)) { return 11; }
    if (!buffer.copy(0, 0, 0, 0, 0) || !buffer.move(0, 0, 0, 0, 0)) { return 12; }
    if (memset(a, 0, 1) != a || memcpy(b, a, 1) != b || memmove(a, a, 8) != a) { return 13; }
    return 42;
}
