import maia.app;
import maia.fs;
import maia.audio;
import maia.sys;
i32 ticks = 0;
void pulse() {
    ticks++;
    if (ticks == 1) { app.onInterval(pulse, 40); }
    if (ticks == 2) { app.quit(0); }
}
i32 main() {
    string buf = malloc(5);
    if (!buf) { return 1; }
    i32 n = fs.readInto("/sd/AP31.txt", buf, 5);
    if (n != 4 || buf[0] != 65 || buf[3] != 68 || buf[4] != 0) { return 2; }
    if (fs.readInto("/sd/AP31.txt", buf, 0) >= 0) { return 3; }
    free(buf);
    if (audio.beep(800, -1) >= 0) { return 4; }
    if (audio.beep(800, 20) != 0) { return 5; }
    app.onTick(pulse);
    app.run();
    return ticks == 2 ? 42 : 6;
}
