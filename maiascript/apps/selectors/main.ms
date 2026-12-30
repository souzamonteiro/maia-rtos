// Portable selector examples for the desktop runner and native Tab5.
import maia.app;
import maia.ui;
import maia.pointer;
import maia.selectors;

extern i32 host_has_arg(string arg);
ui.Window* win;
ui.Dropdown* menu;
ui.Roller* wheel;
ui.SpinBox* amount;
ui.ListView* list;

string palette(i32 index) {
    if (index == 0) { return "Ocean"; }
    if (index == 1) { return "Amber"; }
    if (index == 2) { return "Orchid"; }
    return "Mint";
}

string month(i32 index) {
    if (index == 0) { return "January"; }
    if (index == 1) { return "February"; }
    if (index == 2) { return "March"; }
    if (index == 3) { return "April"; }
    if (index == 4) { return "May"; }
    if (index == 5) { return "June"; }
    if (index == 6) { return "July"; }
    if (index == 7) { return "August"; }
    if (index == 8) { return "September"; }
    if (index == 9) { return "October"; }
    if (index == 10) { return "November"; }
    return "December";
}

void preview(i32 index) {
    i32 color = 0x04df;
    if (menu->getSelected() == 1) { color = 0xfd84; }
    if (menu->getSelected() == 2) { color = 0xb3ff; }
    if (menu->getSelected() == 3) { color = 0x36d5; }
    fill_rect(800, 400, 292, 154, 0x1082);
    fill_rect(800, 400, 8, 154, color);
    draw_text(826, 418, month(wheel->getSelected()), 0xffff, 0);
    i32 row = list->getSelected();
    if (row >= 0) { draw_text(826, 458, month(row), color, 0); }
    else { draw_text(826, 458, "Pick a row", 0x8c97, 0); }
    fill_rect(826, 508, 240, 14, 0x4208);
    fill_rect(826, 508, 120 + amount->getValue() * 10, 14, color);
    display_sync();
}

void onPointer(ui.PointerEvent* e) {
    if (menu->isOpen()) { menu->handlePointer(e); return; }
    menu->handlePointer(e);
    wheel->handlePointer(e);
    amount->handlePointer(e);
    list->handlePointer(e);
}

void tap(i32 x, i32 y) {
    dispatchPointer(ui.Pointer.Down, x, y);
    dispatchPointer(ui.Pointer.Up, x, y);
}

i32 pointerTest() {
    tap(200, 224);
    tap(1060, 230);
    if (menu->isOpen() || amount->getValue() != 0) { return 1; }
    tap(200, 224);
    tap(200, 310);
    if (menu->getSelected() != 1) { return 2; }
    tap(528, 320);
    if (wheel->getSelected() != 1) { return 3; }
    tap(820, 232);
    if (amount->getValue() != -1) { return 4; }
    dispatchPointer(ui.Pointer.Down, 510, 530);
    dispatchPointer(ui.Pointer.Move, 510, 240);
    dispatchPointer(ui.Pointer.Up, 510, 240);
    if (list->getFirst() != 6 || list->getSelected() != -1) { return 5; }
    tap(520, 420);
    if (list->getSelected() != 6) { return 6; }
    return 0;
}

i32 main() {
    win = ui.Window("MaiaScript  /  Selectors", 1000, 600);
    win->show();
    menu = ui.Dropdown(win, 4, palette);
    wheel = ui.Roller(win, 12, month);
    amount = ui.SpinBox(win, -10, 10, 0);
    list = ui.ListView(win);
    if (!menu || !wheel || !amount || !list) { return 20; }
    menu->setPosition(40, 152);
    wheel->setPosition(350, 152);
    amount->setPosition(660, 152);
    list->rel_x = 350;
    list->rel_y = 340;
    list->w = 260;
    list->h = 154;
    menu->onSelect(preview);
    wheel->onSelect(preview);
    amount->onChange(preview);
    list->onSelect(preview);
    draw_text(180, 120, "Choose a palette, two months and a level.", 0xffff, 0);
    draw_text(180, 174, "Dropdown", 0x7f9a, 0);
    draw_text(490, 174, "Roller", 0x7f9a, 0);
    draw_text(800, 174, "SpinBox", 0x7f9a, 0);
    draw_text(800, 280, "Range  -10 to 10", 0x8c97, 0);
    draw_text(490, 362, "ListView", 0x7f9a, 0);
    draw_text(800, 362, "Preview", 0x7f9a, 0);
    draw_text(180, 590, "Drag the months up or down. Tap a row to select it.", 0x7f9a, 0);
    menu->render();
    wheel->render();
    amount->render();
    list->setSource(12, month);
    preview(0);
    win->onPointer(onPointer);
    pointer.bind(win);
    i32 result = 0;
    if (host_has_arg("--pointer-test")) { result = pointerTest(); }
    else { result = app.run(); }
    pointer.unbind();
    return result;
}
