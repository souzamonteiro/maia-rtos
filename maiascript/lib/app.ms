#pragma once

extern void host_app_quit(i32 code);
extern i32 host_app_run();
extern i32 host_has_arg(string arg);

namespace app {
    i32 hasArg(string arg) {
        return host_has_arg(arg);
    }

    void quit(i32 code) {
        host_app_quit(code);
    }

    i32 run() {
        return host_app_run();
    }
}

