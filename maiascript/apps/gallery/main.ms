// Widget gallery for the current maia.ui library. All rendering stays in
// MaiaScript so the same controls can be exercised on desktop and Tab5.
import maia.app;
import maia.ui;

ui.Window* win;
ui.Slider* level;
ui.CheckBox* grid;
ui.ListView* events;
ui.TextArea* editor;
ui.Dialog* dialog;
graphics.Canvas* chart;
string entry;
i32 used = 0;
i32 modal = 0;

void logEvent(string name) {
    if (events->count >= 7) { events->clear(); }
    events->add(name);
}

void drawChart(graphics.Canvas* c) {
    c->clear(0x0863);
    i32 x = 12;
    while (x < 420) {
        if (grid->isChecked()) {
            c->line(x, 12, x, 174, 0x21a8, 1);
        }
        i32 h = 12 + (x * 7 % 113) * level->getValue() / 10;
        c->fillRect(x, 174 - h, 20, h, 0x36d5);
        x = x + 30;
    }
    c->line(12, 174, 418, 174, 0x8c97, 2);
}

void changeLevel(i32 value) {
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
    if (!modal) { events->clear(); }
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
    level->onChange(changeLevel);
    grid = ui.CheckBox(win, "Show grid", 1);
    grid->setPosition(40, 234);
    grid->onToggle(changeGrid);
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
    chart = ui.Canvas(win);
    chart->x = 178;
    chart->y = 398;
    chart->w = 424;
    chart->h = 200;
    chart->onDraw(drawChart);
    paintPanels();
    ui.Label* hint = ui.Label(win, "Use the toolbar above or type and press Enter.");
    hint->setPosition(42, 565);
    logEvent("Window  /  ready");
    host_bind_key(typeKey);
    return app.run();
}
