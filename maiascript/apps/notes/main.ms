import maia.app;
import maia.ui;
import maia.fs;

extern i32 host_fs_read_into(string path, string dest, i32 capacity);

ui.TextArea* editor;
string currentPath;

string buffer;
string visible;
i32 length = 0;
i32 cursor = 0;

// The expanded text area fits ten rows of 44 double-width glyphs.
void redraw() {
    i32 start = 0;
    i32 rows = 0;
    i32 col = 0;
    i32 i = 0;
    while (i < cursor) {
        col++;
        if (buffer[i] == 10 || col == 44) {
            rows++;
            col = 0;
            if (rows == 10) {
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
    while (i <= length && rows < 10) {
        i32 ch = 124;
        if (i < cursor) { ch = buffer[i]; }
        if (i > cursor) { ch = buffer[i - 1]; }
        visible[pos] = ch;
        pos++;
        col++;
        if (ch == 10 || col == 44) {
            if (ch != 10 && rows < 9) {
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

    editor = ui.TextArea(layout, 1);
    editor->setExpand(1);

    buffer = malloc(2050);
    visible = malloc(461);
    if (!buffer || !visible) { return 1; }
    length = host_fs_read_into(currentPath, buffer, 2050);
    if (length < 0 || length > 2048) {
        ui.notify("Cannot load. Use Editor.");
        free(buffer);
        free(visible);
        return 1;
    }
    cursor = length;
    redraw();
    host_bind_key(onKey);
    i32 result = app.run();
    free(visible);
    free(buffer);
    return result;
}
