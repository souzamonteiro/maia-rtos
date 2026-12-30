#pragma once
#include "../ui.ms"

namespace ui {
    // The application reserves the space below the header for the menu.
    class Dropdown {
        Window* parent;
        i32 x;
        i32 y;
        i32 count;
        i32 provider;
        i32 selected;
        i32 opened;
        i32 callback;
        i32 background;

        void setPosition(i32 left, i32 top) { x = left; y = top; }
        void onSelect(i32 cb) { callback = cb; }
        i32 getSelected() const { return selected; }
        i32 isOpen() const { return opened; }

        void render() {
            i32 left = parent->x + x;
            i32 top = parent->y + y;
            i32 label = provider;
            fill_rect(left, top, 260, 44, 0x220a);
            draw_text(left + 12, top + 8, label(selected), 0xffff, 0);
            draw_text(left + 226, top + 8, "v", 0x7f9a, 0);
            fill_rect(left, top + 44, 260, count * 40, background);
            if (opened) {
                i32 i = 0;
                while (i < count) {
                    i32 color = 0x1082;
                    if (selected == i) { color = 0x046e; }
                    fill_rect(left, top + 44 + i * 40, 260, 40, color);
                    draw_text(left + 12, top + 50 + i * 40, label(i), 0xffff, 0);
                    i = i + 1;
                }
            }
            display_sync();
        }

        void handlePointer(PointerEvent* e) {
            if (e->type != ui.Pointer.Down) { return; }
            i32 dx = e->x - parent->x - x;
            i32 dy = e->y - parent->y - y;
            i32 inside = dx >= 0 && dx < 260;
            if (!opened) {
                if (inside && dy >= 0 && dy < 44) {
                    opened = 1;
                    this.render();
                }
                return;
            }
            opened = 0;
            i32 old = selected;
            if (inside && dy >= 44 && dy < 44 + count * 40) {
                selected = (dy - 44) / 40;
            }
            this.render();
            if (old != selected && callback) {
                i32 cb = callback;
                cb(selected);
            }
        }
    }

    Dropdown* Dropdown(Window* win, i32 count, i32 provider) {
        if (!win || count < 1 || !provider) { return 0; }
        Dropdown* d = new Dropdown();
        if (!d) { return 0; }
        d->parent = win;
        d->setPosition(24, 60);
        d->count = count;
        d->provider = provider;
        d->selected = 0;
        d->opened = 0;
        d->callback = 0;
        d->background = 0x18e5;
        return d;
    }

    class Roller {
        Window* parent;
        i32 x;
        i32 y;
        i32 count;
        i32 provider;
        i32 selected;
        i32 callback;
        i32 tracking;
        i32 anchor;
        i32 start;

        void setPosition(i32 left, i32 top) { x = left; y = top; }
        void onSelect(i32 cb) { callback = cb; }
        i32 getSelected() const { return selected; }

        void render() {
            i32 left = parent->x + x;
            i32 top = parent->y + y;
            fill_rect(left, top, 260, 132, 0x1082);
            fill_rect(left, top + 44, 260, 44, 0x046e);
            i32 label = provider;
            i32 row = 0;
            while (row < 3) {
                i32 index = selected + row - 1;
                if (index >= 0 && index < count) {
                    draw_text(left + 16, top + row * 44 + 8, label(index), 0xffff, 0);
                }
                row = row + 1;
            }
            display_sync();
        }

        void setSelected(i32 index) {
            if (index < 0) { index = 0; }
            if (index >= count) { index = count - 1; }
            if (index == selected) { return; }
            selected = index;
            this.render();
            if (callback) {
                i32 cb = callback;
                cb(selected);
            }
        }

        void handlePointer(PointerEvent* e) {
            i32 dx = e->x - parent->x - x;
            i32 dy = e->y - parent->y - y;
            i32 inside = dx >= 0 && dx < 260 && dy >= 0 && dy < 132;
            if (e->type == ui.Pointer.Down) {
                tracking = inside;
                anchor = dy;
                start = selected;
                return;
            }
            if (!tracking) { return; }
            i32 delta = anchor - dy;
            if (delta > 8 || delta < -8) { tracking = 2; }
            if (tracking == 2) {
                if (delta < 0) { delta = delta - 22; }
                else { delta = delta + 22; }
                this.setSelected(start + delta / 44);
            }
            if (e->type == ui.Pointer.Up) {
                if (tracking == 1 && inside && dy / 44 == anchor / 44) {
                    this.setSelected(start + dy / 44 - 1);
                }
                tracking = 0;
            }
        }
    }

    Roller* Roller(Window* win, i32 count, i32 provider) {
        if (!win || count < 1 || !provider) { return 0; }
        Roller* r = new Roller();
        if (!r) { return 0; }
        r->parent = win;
        r->setPosition(24, 60);
        r->count = count;
        r->provider = provider;
        r->selected = 0;
        r->callback = 0;
        r->tracking = 0;
        return r;
    }

    class SpinBox {
        Window* parent;
        i32 x;
        i32 y;
        i32 low;
        i32 high;
        i32 value;
        i32 callback;

        void setPosition(i32 left, i32 top) { x = left; y = top; }
        void onChange(i32 cb) { callback = cb; }
        i32 getValue() const { return value; }

        void render() {
            i32 left = parent->x + x;
            i32 top = parent->y + y;
            string digits = malloc(12);
            if (!digits) { return; }
            i32 i = 11;
            digits[i] = 0;
            i32 n = value;
            while (i == 11 || n != 0) {
                i = i - 1;
                i32 digit = n % 10;
                if (digit < 0) { digit = 0 - digit; }
                digits[i] = 48 + digit;
                n = n / 10;
            }
            if (value < 0) { i = i - 1; digits[i] = 45; }
            fill_rect(left, top, 292, 48, 0x1082);
            fill_rect(left, top, 48, 48, 0x046e);
            fill_rect(left + 244, top, 48, 48, 0x046e);
            draw_text(left + 16, top + 10, "-", 0xffff, 0);
            draw_text(left + 262, top + 10, "+", 0xffff, 0);
            draw_text(left + 58, top + 10, digits + i, 0xffff, 0);
            free(digits);
            display_sync();
        }

        void setValue(i32 next) {
            if (next < low) { next = low; }
            if (next > high) { next = high; }
            if (next == value) { return; }
            value = next;
            this.render();
            if (callback) {
                i32 cb = callback;
                cb(value);
            }
        }

        void handlePointer(PointerEvent* e) {
            if (e->type != ui.Pointer.Down) { return; }
            i32 dx = e->x - parent->x - x;
            i32 dy = e->y - parent->y - y;
            if (dy < 0 || dy >= 48) { return; }
            if (dx >= 0 && dx < 48 && value > low) { this.setValue(value - 1); }
            if (dx >= 244 && dx < 292 && value < high) { this.setValue(value + 1); }
        }
    }

    SpinBox* SpinBox(Window* win, i32 low, i32 high, i32 initial) {
        if (!win || low > high) { return 0; }
        SpinBox* s = new SpinBox();
        if (!s) { return 0; }
        s->parent = win;
        s->setPosition(24, 60);
        s->low = low;
        s->high = high;
        if (initial < low) { initial = low; }
        if (initial > high) { initial = high; }
        s->value = initial;
        s->callback = 0;
        return s;
    }
}
