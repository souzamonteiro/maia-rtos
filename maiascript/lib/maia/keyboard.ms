#pragma once
#include "../ui.ms"

// Matrix cells use pointer input. No native button slots are required.
namespace ui {
    class ButtonMatrix {
        Window* parent;
        i32 x;
        i32 y;
        i32 columns;
        i32 rows;
        i32 pitch;
        i32 height;
        i32 pressed;
        i32 provider;
        i32 callback;

        void setPosition(i32 left, i32 top) { x = left; y = top; }
        void onSelect(i32 cb) { callback = cb; }
        void setLabels(i32 cb) { provider = cb; }

        i32 hit(PointerEvent* e) {
            i32 dx = e->x - parent->x - x;
            i32 dy = e->y - parent->y - y;
            if (dx < 0 || dy < 0 || dx / pitch >= columns || dy / height >= rows) { return -1; }
            if (dx % pitch >= pitch - 4 || dy % height >= height - 4) { return -1; }
            return dy / height * columns + dx / pitch;
        }

        void paint(i32 index, string label, i32 accent) {
            if (index < 0 || index >= columns * rows) { return; }
            i32 left = parent->x + x + index % columns * pitch;
            i32 top = parent->y + y + index / columns * height;
            i32 color = 0x21ab;
            if (accent) { color = 0x046e; }
            if (pressed == index) { color = 0x0535; }
            fill_rect(left, top, pitch - 4, height - 4, color);
            i32 n = 0;
            while (label[n] != 0) { n = n + 1; }
            draw_text(left + (pitch - 4 - n * 16) / 2, top + (height - 36) / 2, label, 0xffff, 0);
        }

        void render() {
            if (!provider) { return; }
            i32 label = provider;
            i32 i = 0;
            while (i < rows * columns) {
                this.paint(i, label(i), 0);
                i = i + 1;
            }
            display_sync();
        }

        // Leaving the original cell cancels the entire gesture.
        i32 track(PointerEvent* e) {
            if (e->type == ui.Pointer.Down) {
                pressed = this.hit(e);
                return -1;
            }
            if (pressed < 0) { return -1; }
            if (this.hit(e) != pressed) { pressed = -1; return -1; }
            if (e->type != ui.Pointer.Up) { return -1; }
            i32 index = pressed;
            pressed = -1;
            return index;
        }

        void handlePointer(PointerEvent* e) {
            i32 before = pressed;
            i32 index = this.track(e);
            if (before != pressed && provider) {
                i32 label = provider;
                if (before >= 0) { this.paint(before, label(before), 0); }
                if (pressed >= 0) { this.paint(pressed, label(pressed), 0); }
                display_sync();
            }
            if (index >= 0 && callback) {
                i32 cb = callback;
                cb(index);
            }
        }
    }

    ButtonMatrix* ButtonMatrix(Window* win, i32 cols, i32 rows, i32 pitch, i32 height) {
        if (!win || cols < 1 || rows < 1 || pitch < 24 || height < 36) { return 0; }
        if (cols > win->w / pitch || rows > win->h / height) { return 0; }
        ButtonMatrix* m = new ButtonMatrix();
        if (!m) { return 0; }
        m->parent = win;
        m->columns = cols;
        m->rows = rows;
        m->pitch = pitch;
        m->height = height;
        m->x = 0;
        m->y = 0;
        m->pressed = -1;
        m->callback = 0;
        m->provider = 0;
        return m;
    }

    class Keyboard {
        ButtonMatrix* letters;
        ButtonMatrix* actions;
        i32 shift;
        i32 symbols;
        i32 callback;
        string glyph;

        void setPosition(i32 left, i32 top) {
            letters->setPosition(left, top);
            actions->setPosition(left, top + 184);
        }
        void onKey(i32 cb) { callback = cb; }

        i32 code(i32 index) {
            if (index == 29) { return 8; }
            if (symbols) {
                // All ASCII punctuation, with Backspace in the same slot.
                if (index < 15) { return 33 + index; }
                if (index < 22) { return 58 + index - 15; }
                if (index < 28) { return 91 + index - 22; }
                if (index == 28) { return 123; }
                if (index < 33) { return 124 + index - 30; }
                return 0;
            }
            string layout = "1234567890qwertyuiopasdfghjkl zxcvbnm,./";
            i32 key = layout[index];
            if (shift && key >= 97 && key <= 122) { key = key - 32; }
            return key;
        }

        void paintKey(i32 index) {
            if (index == 29) { letters->paint(index, "Bksp", 1); return; }
            glyph[0] = this.code(index);
            letters->paint(index, glyph, 0);
        }

        void paintAction(i32 index) {
            if (index == 0) { actions->paint(0, "Shift", shift); }
            if (index == 1) {
                if (symbols) { actions->paint(1, "ABC", 1); }
                else { actions->paint(1, "Sym", 0); }
            }
            if (index == 2) { actions->paint(2, "Left", 0); }
            if (index == 3) { actions->paint(3, "Space", 1); }
            if (index == 4) { actions->paint(4, "Right", 0); }
            if (index == 5) { actions->paint(5, "Enter", 1); }
        }

        void render() {
            i32 i = 0;
            while (i < 40) { this.paintKey(i); i = i + 1; }
            i = 0;
            while (i < 6) { this.paintAction(i); i = i + 1; }
            display_sync();
        }

        void handlePointer(PointerEvent* e) {
            i32 oldKey = letters->pressed;
            i32 oldAction = actions->pressed;
            i32 key = letters->track(e);
            i32 action = actions->track(e);
            if (action == 0 || action == 1) {
                if (action == 0) { shift = 1 - shift; symbols = 0; }
                else { symbols = 1 - symbols; shift = 0; }
                this.render();
                return;
            }
            i32 out = 0;
            if (key >= 0) { out = this.code(key); }
            if (action == 2) { out = 130; }
            if (action == 3) { out = 32; }
            if (action == 4) { out = 131; }
            if (action == 5) { out = 13; }
            if (shift && out >= 65 && out <= 90) {
                shift = 0;
                this.render();
            } else if (oldKey != letters->pressed || oldAction != actions->pressed) {
                if (oldKey >= 0) { this.paintKey(oldKey); }
                if (oldAction >= 0) { this.paintAction(oldAction); }
                if (letters->pressed >= 0) { this.paintKey(letters->pressed); }
                if (actions->pressed >= 0) { this.paintAction(actions->pressed); }
                display_sync();
            }
            if (out && callback) {
                i32 cb = callback;
                cb(out);
            }
        }

        void dispose() {
            delete letters;
            delete actions;
            free(glyph);
        }
    }

    Keyboard* Keyboard(Window* win) {
        if (!win || win->w < 720 || win->h < 230) { return 0; }
        Keyboard* kb = new Keyboard();
        if (!kb) { return 0; }
        kb->letters = ui.ButtonMatrix(win, 10, 4, 72, 46);
        kb->actions = ui.ButtonMatrix(win, 6, 1, 120, 46);
        kb->glyph = malloc(2);
        if (!kb->letters || !kb->actions || !kb->glyph) {
            kb->dispose();
            delete kb;
            return 0;
        }
        string buf = kb->glyph;
        buf[1] = 0;
        kb->shift = 0;
        kb->symbols = 0;
        kb->callback = 0;
        kb->setPosition(0, 0);
        return kb;
    }
}
