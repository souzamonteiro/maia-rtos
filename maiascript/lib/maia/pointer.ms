#pragma once
#include "../ui.ms"

// Optional host extension. Keep older maia.ui programs loadable without it.
extern void host_bind_pointer(i32 callback);

ui.Window* pointerWindow;

void dispatchPointer(i32 phase, i32 x, i32 y) {
    if (pointerWindow) {
        pointerWindow->triggerPointer(phase, x, y);
    }
}

namespace pointer {
    void bind(ui.Window* win) {
        pointerWindow = win;
        host_bind_pointer(dispatchPointer);
    }

    void unbind() {
        host_bind_pointer(0);
        pointerWindow = 0;
    }
}
