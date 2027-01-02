import maia.text;
import maia.touch;
extern i32 printf(string format, ...);

i32 main() {
    u8[8] buf;
    buf[7] = 99;
    if (!text.copy(buf, 7, "ação") || text.compare(buf, "ação") != 0) { return 1; }
    if (buf[7] != 99 || text.copy(buf, 6, "abcdef")) { return 2; }
    if (text.compare(buf, "ação") != 0 || text.copy(buf + 1, 7, buf)) { return 3; }
    if (!text.copy(buf, 7, buf) || text.copy(buf, 8, 0)) { return 4; }
    if (strncpy(buf, "X", 7) != buf || buf[0] != 88 || buf[7] != 99) { return 5; }
    for (i32 i = 1; i < 7; i++) { if (buf[i] != 0) { return 6; } }
    buf[3] = 90;
    if (strncpy(buf, "abcd", 3) != buf || buf[2] != 99 || buf[3] != 90) { return 7; }
    if (strncpy(buf, "abc", 0) != buf || buf[3] != 90) { return 8; }
    if (!text.copy(buf, 1, "") || buf[0] != 0 || buf[1] != 98) { return 9; }
    i32 state = touch.read();
    i32 x = touch.getX();
    i32 y = touch.getY();
    printf("poll=%d x=%d y=%d\n", state, x, y);
    if (state < -1 || state > 1) { return 10; }
    if (state < 0 && (x != 0 || y != 0)) { return 11; }
    return 42;
}
