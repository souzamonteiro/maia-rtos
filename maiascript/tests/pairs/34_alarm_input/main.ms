extern void test_enable_debug();

i32 main() {
    i32 run = 0;
    while (run < 2) {
        onAdd10s();
        if (g_alarm_armed != 1 || g_alarm_fired != 0) { return 1; }
        g_target_uptime_s = 0;
        onAlarmTick();
        if (g_alarm_armed != 0 || g_alarm_fired != 1) { return 2; }
        onCancelReset();
        if (g_alarm_fired != 0) { return 3; }
        if (run == 0) { test_enable_debug(); }
        run++;
    }
    return 42;
}
