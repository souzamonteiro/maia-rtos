#pragma once

extern void host_app_quit(i32 code);
extern i32 host_app_run();
extern void host_bind_tick(i32 callback);
extern void host_bind_interval(i32 callback, i32 periodMs);
extern i32 host_has_arg(string arg);

namespace app {
    i32 hasArg(string arg) {
        return host_has_arg(arg);
    }

    // Both registrations share the application's single timer slot.
    void onTick(i32 callback) {
        host_bind_tick(callback);
    }

    void onInterval(i32 callback, i32 periodMs) {
        host_bind_interval(callback, periodMs);
    }

    void quit(i32 code) {
        host_app_quit(code);
    }

    i32 run() {
        return host_app_run();
    }
}

