import maia.app;
import maia.ui;
import maia.fs;
import maia.pointer;
import maia.keyboard;

extern i32 host_has_arg(string arg);

extern i32 host_fs_read_into(string path, string dest, i32 capacity);

ui.TextArea* editor;
string currentPath;
ui.Keyboard* keyboard;
i32 keyboardOpen = 0;
i32 fullHeight = 0;

string buffer;
string visible;
i32 length = 0;
i32 cursor = 0;

// The expanded text area fits ten rows of 44 double-width glyphs.
void redraw() {
    i32 pageRows = 10;
    if (keyboardOpen) { pageRows = 3; }
    i32 start = 0;
    i32 rows = 0;
    i32 col = 0;
    i32 i = 0;
    while (i < cursor) {
        col++;
        if (buffer[i] == 10 || col == 44) {
            rows++;
            col = 0;
            if (rows == pageRows) {
                start = i + 1;
                rows = 0;
            }
        }
        i++;
    }
    i32 pos = 0;
    col = 0;
    rows = 0;
    i = start;
    while (i <= length && rows < pageRows) {
        i32 ch = 124;
        if (i < cursor) { ch = buffer[i]; }
        if (i > cursor) { ch = buffer[i - 1]; }
        visible[pos] = ch;
        pos++;
        col++;
        if (ch == 10 || col == 44) {
            if (ch != 10 && rows < pageRows - 1) {
                visible[pos] = 10;
                pos++;
            }
            rows++;
            col = 0;
        }
        i++;
    }
    visible[pos] = 0;
    editor->setText(visible);
}

void saveFile() {
    if (host_fs_write_text(currentPath, buffer) == length) {
        ui.notify("Saved /sd/notes.txt");
    } else {
        ui.notify("Save failed");
    }
}

void clearFile() {
    length = 0;
    cursor = 0;
    buffer[0] = 0;
    redraw();
    ui.notify("Editor cleared");
}

void onKey(i32 key) {
    if (key == 130) {
        if (cursor > 0) { cursor = cursor - 1; }
    } else if (key == 131) {
        if (cursor < length) { cursor = cursor + 1; }
    } else if (key == 8 || key == 127) {
        if (cursor == 0) { return; }
        cursor = cursor - 1;
        i32 j = cursor;
        while (j < length) {
            buffer[j] = buffer[j + 1];
            j++;
        }
        length = length - 1;
    } else {
        if (key == 13) { key = 10; }
        if (key != 10 && (key < 32 || key > 126)) { return; }
        if (length >= 2048) {
            ui.notify("Note full (2048 bytes)");
            return;
        }
        i32 k = length;
        while (k >= cursor) {
            buffer[k + 1] = buffer[k];
            k--;
        }
        buffer[cursor] = key;
        cursor = cursor + 1;
        length = length + 1;
    }
    redraw();
}

void toggleKeys() {
    keyboardOpen = 1 - keyboardOpen;
    editor->h = fullHeight;
    if (keyboardOpen) {
        editor->setText("");
        editor->h = 128;
        keyboard->render();
    }
    redraw();
}

void onPointer(ui.PointerEvent* e) {
    if (keyboardOpen) { keyboard->handlePointer(e); }
}

void tap(i32 x, i32 y) {
    dispatchPointer(ui.Pointer.Down, x, y);
    dispatchPointer(ui.Pointer.Up, x, y);
}

// Exercise editing in memory without opening or writing the user's file.
i32 pointerTest() {
    toggleKeys();
    tap(310, 558);
    tap(310, 466);
    tap(470, 466);
    tap(550, 558);
    tap(390, 466);
    if (length != 3 || cursor != 2 || buffer[0] != 65 || buffer[1] != 115 || buffer[2] != 100) { return 2; }
    tap(960, 466);
    tap(820, 558);
    tap(940, 558);
    toggleKeys();
    if (length != 3 || cursor != 3 || buffer[0] != 65 || buffer[1] != 100 || buffer[2] != 10) { return 3; }
    return 0;
}

i32 main() {
    currentPath = "/sd/notes.txt";
    ui.Window* win = ui.Window("Maia Notes", 800, 520);
    win->show();

    ui.Column* layout = ui.Column(win);
    layout->setPadding(20);
    layout->setGap(12);

    ui.Row* toolbar = ui.Row(layout);
    ui.Button* btnSave = ui.Button(toolbar, "Save");
    btnSave->onClick(saveFile);

    ui.Button* btnClear = ui.Button(toolbar, "Clear");
    btnClear->onClick(clearFile);

    ui.Button* btnKeys = ui.Button(toolbar, "Keys");
    btnKeys->onClick(toggleKeys);
    keyboard = ui.Keyboard(win);
    if (!keyboard) { return 1; }
    keyboard->setPosition(40, 253);
    keyboard->onKey(onKey);
    editor = ui.TextArea(layout, 1);
    editor->rel_y = 72;
    editor->setExpand(1);
    fullHeight = editor->h;

    buffer = malloc(2050);
    visible = malloc(461);
    if (!buffer || !visible) { return 1; }
    i32 testing = host_has_arg("--pointer-test");
    if (testing) { buffer[0] = 0; }
    else { length = host_fs_read_into(currentPath, buffer, 2050); }
    if (length < 0 || length > 2048) {
        ui.notify("Cannot load. Use Editor.");
        free(buffer);
        free(visible);
        return 1;
    }
    cursor = length;
    redraw();
    host_bind_key(onKey);
    win->onPointer(onPointer);
    pointer.bind(win);
    i32 result = 0;
    if (testing) { result = pointerTest(); }
    else { result = app.run(); }
    pointer.unbind();
    keyboard->dispose();
    delete keyboard;
    free(visible);
    free(buffer);
    return result;
}
