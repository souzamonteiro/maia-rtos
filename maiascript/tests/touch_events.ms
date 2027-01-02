import maia.app;
import maia.touch;
extern void draw_window(i32 x, i32 y, i32 w, i32 h, string title, i32 accent);
extern void host_bind_pointer(i32 callback);
extern i32 printf(string format, ...);

void sample(i32 phase) {
    i32 state = touch.read();
    i32 x = touch.getX();
    i32 y = touch.getY();
    printf("%d %d %d %d %d\n", phase, state, x, y, touch.read());
}

void checkHeld() {
    sample(0);
    app.onInterval(0, 20);
    if (touch.read() == 0) { app.quit(0); }
}

void pointerEvent(i32 phase, i32 x, i32 y) {
    sample(phase);
    if (phase != 3) { app.onInterval(checkHeld, 20); }
}

i32 main() {
    draw_window(100, 100, 600, 400, "Touch probe", 42);
    host_bind_pointer(pointerEvent);
    return app.run();
}
