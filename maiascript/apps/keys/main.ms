// Portable keyboard and numeric matrix. Submitted text stays in memory.
import maia.app;
import maia.ui;
import maia.pointer;
import maia.keyboard;

extern i32 host_has_arg(string arg);

ui.Keyboard* keyboard;
ui.ButtonMatrix* pad;
ui.TextArea* editor;
string line;
string visible;
i32 used = 0;
i32 cursor = 0;

string padLabel(i32 index) {
    if (index == 0) { return "7"; }
    if (index == 1) { return "8"; }
    if (index == 2) { return "9"; }
    if (index == 3) { return "4"; }
    if (index == 4) { return "5"; }
    if (index == 5) { return "6"; }
    if (index == 6) { return "1"; }
    if (index == 7) { return "2"; }
    if (index == 8) { return "3"; }
    if (index == 9) { return "."; }
    if (index == 10) { return "0"; }
    return "Del";
}

void redraw() {
    i32 i = 0;
    while (i < cursor) { visible[i] = line[i]; i = i + 1; }
    visible[cursor] = 124;
    while (i < used) { visible[i + 1] = line[i]; i = i + 1; }
    visible[used + 1] = 0;
    editor->setText(visible);
}

void onKey(i32 key) {
    if (key == 130) {
        if (cursor > 0) { cursor = cursor - 1; }
    } else if (key == 131) {
        if (cursor < used) { cursor = cursor + 1; }
    } else if (key == 8 || key == 127) {
        if (!cursor) { return; }
        cursor = cursor - 1;
        i32 i = cursor;
        while (i < used) { line[i] = line[i + 1]; i = i + 1; }
        used = used - 1;
    } else if (key == 13) {
        fill_rect(320, 554, 804, 44, 0x1082);
        draw_text(338, 560, line, 0xffff, 0);
        cursor = 0;
        used = 0;
        line[0] = 0;
    } else {
        if (key < 32 || key > 126 || used >= 40) { return; }
        i32 i = used;
        while (i > cursor) { line[i] = line[i - 1]; i = i - 1; }
        line[cursor] = key;
        used = used + 1;
        cursor = cursor + 1;
        line[used] = 0;
    }
    redraw();
}

void onPad(i32 index) {
    if (index == 11) { onKey(8); return; }
    string label = padLabel(index);
    onKey(label[0]);
}

void onPointer(ui.PointerEvent* e) {
    keyboard->handlePointer(e);
    pad->handlePointer(e);
}

void tap(i32 x, i32 y) {
    dispatchPointer(ui.Pointer.Down, x, y);
    dispatchPointer(ui.Pointer.Up, x, y);
}

i32 pointerTest() {
    dispatchPointer(ui.Pointer.Down, 930, 321);
    dispatchPointer(ui.Pointer.Move, 1020, 321);
    dispatchPointer(ui.Pointer.Up, 930, 321);
    tap(200, 322);
    if (used) { return 1; }
    tap(170, 500);
    tap(160, 410);
    tap(930, 321);
    tap(380, 500);
    tap(160, 410);
    if (used != 3 || line[0] != 65 || line[1] != 97 || line[2] != 55) { return 2; }
    tap(1110, 500);
    tap(280, 500);
    tap(160, 322);
    if (used != 3 || line[1] != 33 || line[2] != 55) { return 3; }
    tap(806, 500);
    if (used || cursor) { return 4; }
    return 0;
}

i32 main() {
    ui.Window* win = ui.Window("MaiaScript  /  Keys", 1100, 580);
    keyboard = ui.Keyboard(win);
    pad = ui.ButtonMatrix(win, 3, 4, 84, 58);
    editor = ui.TextArea(win, 0);
    line = malloc(41);
    visible = malloc(42);
    if (!keyboard || !pad || !editor || !line || !visible) { return 10; }
    line[0] = 0;
    win->show();
    draw_text(130, 130, "Type up to 40 characters. Enter submits the line.", 0xffff, 0);
    editor->rel_x = 40;
    editor->rel_y = 104;
    editor->w = 1018;
    editor->h = 60;
    redraw();
    draw_text(130, 258, "Keyboard", 0x7f9a, 0);
    draw_text(900, 258, "ButtonMatrix", 0x7f9a, 0);
    draw_text(130, 560, "Submitted", 0x7f9a, 0);
    fill_rect(320, 554, 804, 44, 0x1082);
    keyboard->setPosition(40, 230);
    keyboard->onKey(onKey);
    keyboard->render();
    pad->setPosition(810, 230);
    pad->setLabels(padLabel);
    pad->onSelect(onPad);
    pad->render();
    win->onPointer(onPointer);
    pointer.bind(win);
    host_bind_key(onKey);
    i32 result = 0;
    if (host_has_arg("--pointer-test")) { result = pointerTest(); }
    else { result = app.run(); }
    pointer.unbind();
    keyboard->dispose();
    delete keyboard;
    delete pad;
    free(visible);
    free(line);
    return result;
}
