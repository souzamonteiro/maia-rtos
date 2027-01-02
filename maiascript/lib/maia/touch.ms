#pragma once

extern i32 touch_poll();
extern i32 touch_x();
extern i32 touch_y();

namespace touch {
    // 1 pressed, 0 released, -1 unavailable. Read coordinates after polling.
    i32 read() { return touch_poll(); }
    i32 getX() { return touch_x(); }
    i32 getY() { return touch_y(); }
}
