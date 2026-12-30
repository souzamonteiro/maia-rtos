#pragma once
#include "../ui.ms"

namespace ui {
    // Bhaskara's sine approximation, scaled by 1000. A turn has 400
    // units so 100 equal steps cover the dial's three-quarter sweep.
    i32 dialSin(i32 angle) {
        i32 a = angle % 400;
        i32 sign = 1;
        if (a >= 200) { a = a - 200; sign = -1; }
        i32 p = a * (200 - a);
        return sign * 4000 * p / (50000 - p);
    }

    i32 percent(i32 level) {
        if (level < 0) { return 0; }
        if (level > 100) { return 100; }
        return level;
    }

    void disk(i32 x, i32 y, i32 radius, i32 color) {
        i32 dx = radius;
        i32 dy = 0;
        while (dy <= radius) {
            while (dx * dx + dy * dy > radius * radius) { dx = dx - 1; }
            fill_rect(x - dx, y + dy, 2 * dx + 1, 1, color);
            if (dy > 0) { fill_rect(x - dx, y - dy, 2 * dx + 1, 1, color); }
            dy = dy + 1;
        }
    }

    class Arc {
        Window* parent;
        i32 x;
        i32 y;
        i32 radius;
        i32 background;
        i32 color;
        i32 value;
        i32 dragging;
        i32 callback;

        void setCenter(i32 cx, i32 cy) { x = cx; y = cy; }
        i32 getValue() const { return value; }
        void onChange(i32 cb) { callback = cb; }

        void render() {
            i32 cx = parent->x + x;
            i32 cy = parent->y + y;
            i32 edge = radius + 16;
            fill_rect(cx - edge, cy - edge, edge * 2, edge * 2, background);
            i32 i = 0;
            i32 lastX = 0;
            i32 lastY = 0;
            i32 knobX = 0;
            i32 knobY = 0;
            while (i <= 100) {
                i32 px = cx + radius * ui.dialSin(250 + 3 * i) / 1000;
                i32 py = cy + radius * ui.dialSin(150 + 3 * i) / 1000;
                if (i > 0) {
                    i32 ink = 0x3a2d;
                    if (i <= value) { ink = color; }
                    draw_line(lastX, lastY, px, py, ink, 10);
                }
                if (i == value) { knobX = px; knobY = py; }
                lastX = px;
                lastY = py;
                i = i + 1;
            }
            ui.disk(knobX, knobY, 12, 0xffff);
            ui.disk(knobX, knobY, 7, color);
            display_sync();
        }

        void setValue(i32 level) {
            i32 next = ui.percent(level);
            if (value == next) { return; }
            value = next;
            this.render();
            if (callback) {
                i32 cb = callback;
                cb(value);
            }
        }

        void handlePointer(PointerEvent* e) {
            if (e->type == ui.Pointer.Up) { dragging = 0; return; }
            if (e->type != ui.Pointer.Down && !dragging) { return; }
            i32 dx = e->x - parent->x - x;
            i32 dy = e->y - parent->y - y;
            // Find the nearest sample on the same curve used to draw.
            i32 nearest = 0;
            i32 best = 10000000;
            i32 i = 0;
            while (i <= 100) {
                i32 a = dx - radius * ui.dialSin(250 + i * 3) / 1000;
                i32 b = dy - radius * ui.dialSin(150 + i * 3) / 1000;
                i32 d = a * a + b * b;
                if (d < best) { nearest = i; best = d; }
                i = i + 1;
            }
            if (e->type == ui.Pointer.Down) { dragging = best <= 576; }
            if (dragging && dx * dx + dy * dy > 100) { this.setValue(nearest); }
        }
    }

    Arc* Arc(Window* win, i32 radius, i32 initial) {
        if (!win || radius < 24 || radius > 340) { return 0; }
        Arc* a = new Arc();
        if (!a) { return 0; }
        a->parent = win;
        a->x = win->w / 2;
        a->y = win->h / 2;
        a->radius = radius;
        a->color = 0x36d5;
        a->background = 0x18e5;
        a->value = ui.percent(initial);
        a->dragging = 0;
        a->callback = 0;
        return a;
    }

    class LED {
        Window* parent;
        i32 x;
        i32 y;
        i32 radius;
        i32 color;
        i32 brightness;
        i32 background;

        void setCenter(i32 cx, i32 cy) { x = cx; y = cy; }
        i32 getBrightness() const { return brightness; }
        void render() {
            i32 cx = parent->x + x;
            i32 cy = parent->y + y;
            i32 size = radius + 6;
            fill_rect(cx - size, cy - size, 2 * size, 2 * size, background);
            i32 r = ((color >> 11) & 31) * brightness / 100;
            i32 g = ((color >> 5) & 63) * brightness / 100;
            i32 b = (color & 31) * brightness / 100;
            ui.disk(cx, cy, radius + 4, 0x4208);
            ui.disk(cx, cy, radius, (r << 11) | (g << 5) | b);
            display_sync();
        }
        void setBrightness(i32 level) {
            i32 next = ui.percent(level);
            if (next == brightness) { return; }
            brightness = next;
            this.render();
        }
    }

    LED* LED(Window* win, i32 radius, i32 color) {
        if (!win || radius < 3 || radius > 340) { return 0; }
        LED* lamp = new LED();
        if (!lamp) { return 0; }
        lamp->parent = win;
        lamp->x = win->w / 2;
        lamp->y = win->h / 2;
        lamp->radius = radius;
        lamp->color = color;
        lamp->brightness = 100;
        lamp->background = 0x18e5;
        return lamp;
    }

    class Spinner {
        Window* parent;
        i32 x;
        i32 y;
        i32 radius;
        i32 phase;
        i32 active;
        i32 background;

        void setCenter(i32 cx, i32 cy) { x = cx; y = cy; }
        void start() { active = 1; }
        void stop() { active = 0; }
        i32 isRunning() const { return active; }
        i32 getPhase() const { return phase; }

        void render() {
            i32 cx = parent->x + x;
            i32 cy = parent->y + y;
            i32 edge = radius + 8;
            fill_rect(cx - edge, cy - edge, 2 * edge, 2 * edge, background);
            i32 i = 0;
            while (i < 16) {
                i32 angle = (phase + i) * 25;
                i32 dx = radius * ui.dialSin(angle) / 1000;
                i32 dy = 0 - radius * ui.dialSin(angle + 100) / 1000;
                i32 ink = graphics.Color(12 + i * 4, 55 + i * 13, 76 + i * 10);
                draw_line(cx + dx * 2 / 3, cy + dy * 2 / 3, cx + dx, cy + dy, ink, 7);
                i = i + 1;
            }
            display_sync();
        }

        void advance() {
            if (!active) { return; }
            phase = (phase + 1) % 16;
            this.render();
        }
    }

    Spinner* Spinner(Window* win, i32 radius) {
        if (!win || radius < 24 || radius > 340) { return 0; }
        Spinner* spin = new Spinner();
        if (!spin) { return 0; }
        spin->parent = win;
        spin->x = win->w / 2;
        spin->y = win->h / 2;
        spin->radius = radius;
        spin->phase = 0;
        spin->active = 1;
        spin->background = 0x18e5;
        return spin;
    }

    class Scale {
        Window* parent;
        i32 x;
        i32 y;
        i32 width;
        i32 value;
        i32 background;

        void setPosition(i32 left, i32 top) { x = left; y = top; }
        i32 getValue() const { return value; }
        void render() {
            i32 left = parent->x + x;
            i32 top = parent->y + y;
            fill_rect(left - 8, top, width + 16, 48, background);
            fill_rect(left, top + 8, width, 3, 0x528c);
            i32 i = 0;
            while (i <= 50) {
                i32 length = 10;
                if (i % 5 == 0) { length = 24; }
                fill_rect(left + i * width / 50, top + 8, 2, length, 0x8c97);
                i = i + 1;
            }
            fill_rect(left + value * width / 100 - 3, top + 2, 7, 38, 0xfda3);
            display_sync();
        }
        void setValue(i32 level) {
            i32 next = ui.percent(level);
            if (next == value) { return; }
            value = next;
            this.render();
        }
    }

    Scale* Scale(Window* win, i32 width) {
        if (!win || width < 100 || width > win->w) { return 0; }
        Scale* scale = new Scale();
        if (!scale) { return 0; }
        scale->parent = win;
        scale->x = 0;
        scale->y = 0;
        scale->width = width;
        scale->value = 0;
        scale->background = 0x18e5;
        return scale;
    }
}
