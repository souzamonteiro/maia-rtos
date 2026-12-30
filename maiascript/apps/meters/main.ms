// The same RV32 module runs on the desktop emulator and native Tab5.
import maia.app;
import maia.ui;
import maia.pointer;
import maia.meters;
import maia.sys;

extern i32 host_has_arg(string arg);
extern void host_bind_interval(i32 cb, i32 period_ms);

ui.Window* win;
ui.Arc* arc;
ui.LED* lamp;
ui.Spinner* spin;
ui.Scale* scale;
string number;
i32 timed = 0;
i32 frames = 0;
u32 started;

void showLevel(i32 value) {
    lamp->setBrightness(value);
    scale->setValue(value);
    i32 i = 0;
    if (value == 100) { number[i] = 49; i = i + 1; }
    if (value >= 10) { number[i] = 48 + value / 10 % 10; i = i + 1; }
    number[i] = 48 + value % 10;
    number[i + 1] = 37;
    number[i + 2] = 0;
    draw_text(356 - (i + 2) * 8, 318, number, 0xffff, 0);
    display_sync();
}

void showState() {
    fill_rect(886, 428, 218, 36, 0x1082);
    if (spin->isRunning()) { draw_text(901, 430, "Tap to pause", 0x7f9a, 0); }
    else { draw_text(894, 430, "Tap to resume", 0xfda3, 0); }
    display_sync();
}

void onPointer(ui.PointerEvent* e) {
    if (timed) { return; }
    arc->handlePointer(e);
    if (e->type == ui.Pointer.Down && e->x >= 886 && e->x < 1104 &&
        e->y >= 238 && e->y < 464) {
        if (spin->isRunning()) { spin->stop(); }
        else { spin->start(); }
        showState();
    }
}

void onFrame() {
    spin->advance();
    if (timed) {
        frames = frames + 1;
        if (frames == 16) {
            printf("[Meters] 16 steps in %d ms\n", millis() - started);
            app.quit(0);
        }
    }
}

i32 pointerTest() {
    dispatchPointer(ui.Pointer.Down, 356, 330);
    if (arc->getValue() != 65) { return 1; }
    dispatchPointer(ui.Pointer.Up, 356, 330);
    dispatchPointer(ui.Pointer.Down, 278, 408);
    if (lamp->getBrightness() != 0 || scale->getValue() != 0) { return 2; }
    dispatchPointer(ui.Pointer.Move, 356, 220);
    if (arc->getValue() != 50 || scale->getValue() != 50) { return 3; }
    dispatchPointer(ui.Pointer.Move, 434, 408);
    dispatchPointer(ui.Pointer.Up, 434, 408);
    dispatchPointer(ui.Pointer.Move, 356, 220);
    if (lamp->getBrightness() != 100 || scale->getValue() != 100) { return 4; }
    dispatchPointer(ui.Pointer.Down, 995, 330);
    dispatchPointer(ui.Pointer.Up, 995, 330);
    onFrame();
    if (spin->getPhase() != 0 || spin->isRunning()) { return 5; }
    dispatchPointer(ui.Pointer.Down, 995, 330);
    dispatchPointer(ui.Pointer.Up, 995, 330);
    onFrame();
    if (spin->getPhase() != 1) { return 6; }
    return 0;
}

i32 main() {
    win = ui.Window("MaiaScript  /  Meters", 1080, 620);
    arc = ui.Arc(win, 110, 65);
    lamp = ui.LED(win, 51, 0x37f8);
    spin = ui.Spinner(win, 70);
    scale = ui.Scale(win, 880);
    number = malloc(5);
    if (!arc || !lamp || !spin || !scale || !number) { return 20; }
    win->show();
    draw_text(140, 110, "Drag the dial to change the brightness and level.", 0xffff, 0);
    fill_rect(136, 158, 440, 326, 0x1082);
    fill_rect(594, 158, 256, 326, 0x1082);
    fill_rect(868, 158, 276, 326, 0x1082);
    draw_text(160, 170, "Arc", 0x7f9a, 0);
    draw_text(618, 170, "LED", 0x7f9a, 0);
    draw_text(892, 170, "Spinner", 0x7f9a, 0);
    draw_text(160, 502, "Scale", 0x7f9a, 0);
    draw_text(192, 604, "0", 0xffff, 0);
    draw_text(624, 604, "50", 0xffff, 0);
    draw_text(1056, 604, "100", 0xffff, 0);
    arc->setCenter(256, 280);
    lamp->setCenter(622, 280);
    spin->setCenter(895, 280);
    scale->setPosition(100, 500);
    arc->background = 0x1082;
    lamp->background = 0x1082;
    spin->background = 0x1082;
    arc->onChange(showLevel);
    arc->render();
    showLevel(arc->getValue());
    spin->render();
    showState();
    win->onPointer(onPointer);
    pointer.bind(win);
    i32 result = 0;
    if (host_has_arg("--pointer-test")) { result = pointerTest(); }
    else {
        timed = host_has_arg("--timer-test");
        host_bind_interval(onFrame, 80);
        started = millis();
        result = app.run();
        if (timed && (frames != 16 || spin->getPhase() != 0)) { result = 7; }
    }
    pointer.unbind();
    free(number);
    return result;
}
