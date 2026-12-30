// Widget gallery for the current maia.ui library. All rendering stays in
// MaiaScript so the same controls can be exercised on desktop and Tab5.
import maia.app;
import maia.ui;
import maia.pointer;
import maia.controls;

extern i32 host_has_arg(string arg);

ui.Window* win;
ui.Slider* level;
ui.CheckBox* grid;
ui.Switch* warm;
ui.Bar* meter;
ui.ListView* events;
ui.TextArea* editor;
ui.Dialog* dialog;
graphics.Canvas* chart;
string entry;
i32 used = 0;
i32 modal = 0;

void selectEvent(i32 row) {
    // The gallery displays at most seven rows.
    string digit = malloc(2);
    if (!digit) { return; }
    digit[0] = 49 + row;
    digit[1] = 0;
    fill_rect(1060, 350, 36, 36, 0x10a3);
    draw_text(1070, 354, digit, 0xffff, 0x10a3);
    display_sync();
    free(digit);
}

void clearEvents() {
    fill_rect(1060, 350, 36, 36, 0x10a3);
    events->clear();
}

void logEvent(string name) {
    if (events->count >= 7) { clearEvents(); }
    events->add(name);
}

void drawChart(graphics.Canvas* c) {
    c->clear(0x0863);
    i32 color = 0x36d5;
    if (warm->isChecked()) { color = 0xfd68; }
    i32 x = 12;
    while (x < 420) {
        if (grid->isChecked()) {
            c->line(x, 12, x, 174, 0x21a8, 1);
        }
        i32 h = 12 + (x * 7 % 113) * level->getValue() / 10;
        c->fillRect(x, 174 - h, 20, h, color);
        x = x + 30;
    }
    c->line(12, 174, 418, 174, 0x8c97, 2);
}

void changeColor(i32 value) {
    chart->render();
    logEvent("Switch  /  toggle");
}

void changeLevel(i32 value) {
    meter->setValue(value * 10);
    chart->render();
    logEvent("Slider  /  change");
}

void changeGrid(i32 value) {
    chart->render();
    logEvent("CheckBox  /  toggle");
}

void lower() {
    if (!modal && level->getValue() > 0) { level->setValue(level->getValue() - 1); }
}
void higher() {
    if (!modal && level->getValue() < 10) { level->setValue(level->getValue() + 1); }
}
void toggleGrid() {
    if (!modal) { grid->toggle(); }
}
void clearLog() {
    if (!modal) { clearEvents(); }
}
void notifyDemo() {
    if (!modal) {
        ui.notify("Hello from MaiaScript");
        logEvent("Notification  /  show");
    }
}

void paintPanels() {
    fill_rect(620, 182, 22, 452, 0x10a2);
    fill_rect(160, 182, 460, 452, 0x10a3);
    fill_rect(642, 182, 478, 452, 0x10a3);
    draw_text(178, 198, "Slider", 0x7f9a, 0);
    level->render();
    grid->render();
    warm->render();
    draw_text(502, 294, "Warm", 0xffff, 0);
    meter->setValue(level->getValue() * 10);
    draw_text(178, 354, "Canvas", 0x7f9a, 0);
    chart->render();
    draw_text(662, 198, "TextArea  /  type here", 0x7f9a, 0);
    editor->setText(entry);
    draw_text(662, 354, "ListView  /  events", 0x7f9a, 0);
    events->clear();
}

void answer(i32 yes) {
    modal = 0;
    if (yes) {
        used = 0;
        entry[0] = 0;
        level->setValue(6);
        grid->setChecked(1);
        warm->setChecked(0);
    }
    paintPanels();
    if (yes) { logEvent("Dialog  /  reset"); }
    else { logEvent("Dialog  /  cancel"); }
    delete dialog;
}

void acceptDialog() {
    if (modal) { dialog->triggerResult(1); }
}
void cancelDialog() {
    if (modal) { dialog->triggerResult(0); }
}
void resetDemo() {
    if (modal) { return; }
    modal = 1;
    dialog = ui.confirm("Reset the gallery?");
    dialog->onResult(answer);
    host_bind_button(470, 390, acceptDialog);
    host_bind_button(590, 390, cancelDialog);
}

void onPointer(ui.PointerEvent* event) {
    if (modal) { return; }
    level->handlePointer(event);
    grid->handlePointer(event);
    warm->handlePointer(event);
    events->handlePointer(event);
}

void typeKey(i32 key) {
    if (modal) {
        if (key == 13) { acceptDialog(); }
        else if (key == 27) { cancelDialog(); }
        return;
    }
    if (key == 8 || key == 127) {
        if (used > 0) { used = used - 1; }
    } else if (key == 13) {
        logEvent("TextArea  /  submit");
        used = 0;
    } else if (key >= 32 && key <= 126 && used < 25) {
        entry[used] = key;
        used = used + 1;
    } else { return; }
    entry[used] = 0;
    editor->setText(entry);
}

// Exercise the same window and controls without a physical touch source.
i32 pointerTest() {
    dispatchPointer(ui.Pointer.Down, 186, 258);
    if (level->getValue() != 0 || meter->getValue() != 0) { return 1; }
    dispatchPointer(ui.Pointer.Move, 750, 350);
    if (level->getValue() != 10 || meter->getValue() != 100) { return 2; }
    dispatchPointer(ui.Pointer.Up, 750, 350);
    dispatchPointer(ui.Pointer.Move, 186, 258);
    if (level->getValue() != 10) { return 3; }
    dispatchPointer(ui.Pointer.Down, 210, 300);
    dispatchPointer(ui.Pointer.Move, 220, 300);
    dispatchPointer(ui.Pointer.Up, 220, 300);
    if (grid->isChecked()) { return 4; }
    dispatchPointer(ui.Pointer.Down, 440, 300);
    dispatchPointer(ui.Pointer.Up, 440, 300);
    if (!warm->isChecked()) { return 5; }
    dispatchPointer(ui.Pointer.Down, 700, 436);
    dispatchPointer(ui.Pointer.Up, 700, 436);
    if (events->getSelected() != 1) { return 6; }
    clearEvents();
    dispatchPointer(ui.Pointer.Down, 700, 436);
    dispatchPointer(ui.Pointer.Up, 700, 436);
    if (events->getSelected() != -1) { return 7; }
    return 0;
}

i32 main() {
    win = ui.Window("MaiaScript Widget Gallery", 1000, 600);
    win->show();
    ui.Column* col = ui.Column(win);
    ui.Row* row = ui.Row(col);
    row->setItemWidth(141);
    row->setGap(16);
    ui.Button* minus = ui.Button(row, "Level -");
    minus->onClick(lower);
    ui.Button* plus = ui.Button(row, "Level +");
    plus->onClick(higher);
    ui.Button* check = ui.Button(row, "Grid");
    check->onClick(toggleGrid);
    ui.Button* clear = ui.Button(row, "Clear");
    clear->onClick(clearLog);
    ui.Button* toast = ui.Button(row, "Notify");
    toast->onClick(notifyDemo);
    ui.Button* reset = ui.Button(row, "Reset");
    reset->onClick(resetDemo);

    level = ui.Slider(win, 0, 10, 6);
    level->setPosition(46, 182);
    level->setSize(408, 32);
    level->background = 0x10a3;
    level->onChange(changeLevel);
    grid = ui.CheckBox(win, "Show grid", 1);
    grid->setPosition(40, 234);
    grid->onToggle(changeGrid);
    warm = ui.Switch(win, 0);
    warm->setPosition(284, 232);
    warm->onToggle(changeColor);
    meter = ui.Bar(win);
    meter->setPosition(172, 304);
    meter->setSize(280, 12);
    editor = ui.TextArea(win, 0);
    editor->rel_x = 522;
    editor->rel_y = 182;
    editor->w = 438;
    editor->h = 66;
    entry = malloc(26);
    if (!entry) { return 1; }
    entry[0] = 0;
    events = ui.ListView(win);
    events->rel_x = 522;
    events->rel_y = 338;
    events->w = 438;
    events->h = 200;
    events->onSelect(selectEvent);
    chart = ui.Canvas(win);
    chart->x = 178;
    chart->y = 398;
    chart->w = 424;
    chart->h = 200;
    chart->onDraw(drawChart);
    paintPanels();
    ui.Label* hint = ui.Label(win, "Drag the slider, click Show grid or type text.");
    hint->setPosition(42, 565);
    logEvent("Window  /  ready");
    host_bind_key(typeKey);
    win->onPointer(onPointer);
    pointer.bind(win);
    i32 result = 0;
    if (host_has_arg("--pointer-test")) {
        result = pointerTest();
    } else {
        result = app.run();
    }
    pointer.unbind();
    return result;
}
