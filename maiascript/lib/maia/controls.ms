#pragma once
#include "../ui.ms"

// Additional widgets are opt-in to keep small RV32 applications compact.
namespace ui {
    class Bar {
        Window* parent;
        i32 rel_x;
        i32 rel_y;
        i32 w;
        i32 h;
        i32 percent;

        void setPosition(i32 x, i32 y) {
            rel_x = x;
            rel_y = y;
        }

        void setSize(i32 width, i32 height) {
            if (width > 0 && height > 0) {
                w = width;
                h = height;
            }
        }

        i32 getValue() const { return percent; }

        void setValue(i32 value) {
            if (value < 0) { value = 0; }
            if (value > 100) { value = 100; }
            percent = value;
            this.render();
        }

        void render() {
            if (!parent) { return; }
            i32 x = parent->x + rel_x;
            i32 y = parent->y + rel_y;
            fill_rect(x, y, w, h, 0x39e7);
            i32 width = w * percent / 100;
            if (width > 0) { fill_rect(x, y, width, h, 0x36d5); }
            display_sync();
        }
    }

    Bar* Bar(Window* win) {
        Bar* bar = new Bar();
        bar->parent = win;
        bar->rel_x = 24;
        bar->rel_y = 230;
        bar->w = 200;
        bar->h = 12;
        bar->percent = 0;
        return bar;
    }

    class Switch {
        Window* parent;
        i32 rel_x;
        i32 rel_y;
        i32 checked;
        i32 callback_ptr;

        void setPosition(i32 x, i32 y) {
            rel_x = x;
            rel_y = y;
        }

        i32 isChecked() const { return checked; }
        void onToggle(i32 cb) { callback_ptr = cb; }

        void render() {
            if (!parent) { return; }
            i32 x = parent->x + rel_x;
            i32 y = parent->y + rel_y;
            i32 track = 0x4208;
            i32 offset = 4;
            if (checked) {
                track = 0x04b3;
                offset = 36;
            }
            fill_rect(x, y, 64, 32, track);
            fill_rect(x + offset, y + 4, 24, 24, 0xffff);
            display_sync();
        }

        void setChecked(i32 value) {
            if (value != 0) { value = 1; }
            if (value == checked) { return; }
            checked = value;
            this.render();
            if (callback_ptr != 0) {
                i32 cb = callback_ptr;
                cb(checked);
            }
        }

        void toggle() { this.setChecked(1 - checked); }

        void handlePointer(PointerEvent* e) {
            if (!parent || e->type != ui.Pointer.Down) { return; }
            i32 x = e->x - parent->x - rel_x;
            i32 y = e->y - parent->y - rel_y;
            if (x >= 0 && x < 64 && y >= 0 && y < 32) { this.toggle(); }
        }
    }

    Switch* Switch(Window* win, i32 initial) {
        Switch* control = new Switch();
        control->parent = win;
        control->rel_x = 24;
        control->rel_y = 270;
        control->checked = initial != 0;
        control->callback_ptr = 0;
        return control;
    }
}
