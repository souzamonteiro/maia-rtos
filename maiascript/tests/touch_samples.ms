// Bounded Tab5 probe. Log counts only, without saving coordinates.
import maia.touch;
extern void delay_ms(i32 ms);
extern i32 printf(string format, ...);

i32 main() {
    i32 pressed = 0;
    i32 released = 0;
    i32 unavailable = 0;
    for (i32 i = 0; i < 100; i++) {
        i32 state = touch.read();
        if (state < 0) {
            unavailable++;
        } else if (state == 0) {
            released++;
        } else {
            i32 x = touch.getX();
            i32 y = touch.getY();
            if (x < 0 || x >= 1280 || y < 0 || y >= 720) { return 1; }
            pressed++;
        }
        delay_ms(20);
    }
    printf("pressed=%d released=%d unavailable=%d\n", pressed, released, unavailable);
    if (unavailable == 100) { return 2; }
    return 42;
}
