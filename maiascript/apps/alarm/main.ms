/**
 * @file main.ms
 * @brief Maia Alarm Clock - Digital Clock, Graphical Timer and ES8388 Acoustic Alarm.
 * @author Roberto & MaiaOS Team
 */

import maia.app;
import maia.ui;
import maia.sys;

extern i32 host_has_arg(string arg);
extern void play_beep(i32 freq, i32 ms);
extern void host_bind_tick(i32 cb);

i32 g_alarm_armed = 0;
i32 g_alarm_fired = 0;
i32 g_target_uptime_s = 0;
i32 g_alarm_duration_s = 10;
string g_clock_buf = 0;
string g_timer_buf = 0;
string g_state_msg = "STATUS: READY (CHOOSE THE TIME)";

/**
 * @brief Writes two decimal digits (00..99) into the buffer at the given position.
 */
void write2Digits(string b, i32 pos, i32 val) {
    if (val < 0) { val = 0; }
    b[pos] = 48 + ((val / 10) % 10);
    b[pos + 1] = 48 + (val % 10);
}

/**
 * @brief Plays the 4-tone acoustic alarm melody on the ES8388 stereo speaker.
 */
void playAlarmMelody() {
    play_beep(1046, 110); // C6
    play_beep(1318, 110); // E6
    play_beep(1567, 110); // G6
    play_beep(2093, 220); // C7
}

/**
 * @brief Renders the graphical panel with the digital clock, countdown and progress bar.
 */
void renderClockDashboard() {
    if (g_clock_buf == 0) {
        g_clock_buf = malloc(64);
    }
    if (g_timer_buf == 0) {
        g_timer_buf = malloc(64);
    }

    i32 cur_s = sys.uptimeSeconds();
    i32 hh = (cur_s / 3600) % 24;
    i32 mm = (cur_s / 60) % 60;
    i32 ss = cur_s % 60;

    // Build "RUNTIME: HH:MM:SS" (uptime clock)
    g_clock_buf[0] = 82;  // R
    g_clock_buf[1] = 85;  // U
    g_clock_buf[2] = 78;  // N
    g_clock_buf[3] = 84;  // T
    g_clock_buf[4] = 73;  // I
    g_clock_buf[5] = 77;  // M
    g_clock_buf[6] = 69;  // E
    g_clock_buf[7] = 58;  // :
    g_clock_buf[8] = 32;  // ' '
    write2Digits(g_clock_buf, 9, hh);
    g_clock_buf[11] = 58; // :
    write2Digits(g_clock_buf, 12, mm);
    g_clock_buf[14] = 58; // :
    write2Digits(g_clock_buf, 15, ss);
    g_clock_buf[17] = 0;

    i32 rem_s = 0;
    if (g_alarm_armed != 0) {
        rem_s = g_target_uptime_s - cur_s;
        if (rem_s < 0) { rem_s = 0; }
    }

    i32 r_mm = (rem_s / 60) % 60;
    i32 r_ss = rem_s % 60;

    // Build remaining time "TIMER: MM:SS"
    g_timer_buf[0] = 84;  // T
    g_timer_buf[1] = 73;  // I
    g_timer_buf[2] = 77;  // M
    g_timer_buf[3] = 69;  // E
    g_timer_buf[4] = 82;  // R
    g_timer_buf[5] = 58;  // :
    g_timer_buf[6] = 32;  // ' '
    write2Digits(g_timer_buf, 7, r_mm);
    g_timer_buf[9] = 58;  // :
    write2Digits(g_timer_buf, 10, r_ss);
    g_timer_buf[12] = 0;

    i32 bg_col = 0x0861;
    i32 border_col = 0x07ff;
    i32 bar_col = 0x07ff;

    if (g_alarm_fired != 0) {
        bg_col = 0x4000;
        border_col = 0xf800;
        bar_col = 0xffe0;
    } else if (g_alarm_armed != 0) {
        border_col = 0x07e0;
        bar_col = 0x07e0;
    }

    // Main Graphical Clock Panel (x=306, y=161, w=668, h=126)
    fill_rect(306, 161, 668, 126, bg_col);
    draw_rect(306, 161, 668, 126, border_col);
    draw_rect(308, 163, 664, 122, 0x2169);

    draw_text(324, 169, g_clock_buf, 0xffff, bg_col);
    draw_text(660, 169, g_timer_buf, 0xffe0, bg_col);
    draw_text(324, 205, g_state_msg, 0x07ff, bg_col);

    // Graphical Timer Progress Bar (x=324, y=248, w=632, h=24)
    fill_rect(324, 248, 632, 24, 0x1082);
    draw_rect(324, 248, 632, 24, 0x4208);

    if (g_alarm_fired != 0) {
        fill_rect(326, 250, 628, 20, 0xf800);
    } else if (g_alarm_armed != 0 && g_alarm_duration_s > 0) {
        i32 elapsed = g_alarm_duration_s - rem_s;
        if (elapsed < 0) { elapsed = 0; }
        if (elapsed > g_alarm_duration_s) { elapsed = g_alarm_duration_s; }
        i32 fill_w = (628 * elapsed) / g_alarm_duration_s;
        if (fill_w > 0) {
            fill_rect(326, 250, fill_w, 20, bar_col);
        }
    }

    display_sync();
}

/**
 * @brief Adds seconds to the alarm timer and arms the countdown.
 * @param {i32} add_s - Seconds to add.
 * @param {string} msg - Status message.
 */
void scheduleAlarm(i32 add_s, string msg) {
    i32 cur_s = sys.uptimeSeconds();
    if (g_alarm_armed != 0 && g_target_uptime_s > cur_s) {
        g_target_uptime_s = g_target_uptime_s + add_s;
        g_alarm_duration_s = g_target_uptime_s - cur_s;
    } else {
        g_target_uptime_s = cur_s + add_s;
        g_alarm_duration_s = add_s;
    }
    if (host_has_arg("--debug-usb")) { printf("[Alarm] armed for %d s\n", add_s); }
    g_alarm_armed = 1;
    g_alarm_fired = 0;
    g_state_msg = msg;
    play_beep(1760, 50);
    renderClockDashboard();
}

void onAdd10s() { scheduleAlarm(10, "ALARM ARMED (+10 SECONDS)"); }
void onAdd30s() { scheduleAlarm(30, "ALARM ARMED (+30 SECONDS)"); }
void onAdd1m()  { scheduleAlarm(60, "ALARM ARMED (+1 MINUTE)"); }
void onAdd5m()  { scheduleAlarm(300, "ALARM ARMED (+5 MINUTES)"); }

void onTestMelody() {
    g_state_msg = "PLAYING ES8388 TEST MELODY...";
    renderClockDashboard();
    playAlarmMelody();
}

void onShortBeep() {
    g_state_msg = "TIME SIGNAL: BEEP 1760Hz";
    play_beep(1760, 80);
    renderClockDashboard();
}

void onTogglePause() {
    if (g_alarm_armed != 0) {
        g_alarm_armed = 0;
        g_alarm_fired = 0;
        g_state_msg = "ALARM PAUSED BY USER";
        play_beep(880, 40);
    } else {
        scheduleAlarm(15, "QUICK ALARM ARMED (15s)");
        return;
    }
    renderClockDashboard();
}

void onCancelReset() {
    if (host_has_arg("--debug-usb")) { printf("[Alarm] cancelled\n"); }
    g_alarm_armed = 0;
    g_alarm_fired = 0;
    g_target_uptime_s = 0;
    g_state_msg = "ALARM DISARMED AND RESET";
    play_beep(660, 50);
    renderClockDashboard();
}

/**
 * @brief Periodic callback (~500ms) to update the digital clock and fire the alarm.
 */
void onAlarmTick() {
    i32 cur_s = sys.uptimeSeconds();
    if (g_alarm_armed != 0 && cur_s >= g_target_uptime_s) {
        g_alarm_armed = 0;
        g_alarm_fired = 1;
        g_state_msg = "ALARM FIRED! TAP RESET";
        renderClockDashboard();
        if (host_has_arg("--debug-usb")) { printf("[Alarm] fired\n"); }
        playAlarmMelody();
        return;
    }
    if (g_alarm_fired != 0) {
        play_beep(2093, 90);
    }
    renderClockDashboard();
}

/**
 * @brief Physical keyboard shortcuts for the Maia Alarm Clock.
 * @param {i32} k - ASCII code of the key.
 */
void onAlarmKey(i32 k) {
    if (k == 49) {
        onAdd10s();
    } else if (k == 50) {
        onAdd30s();
    } else if (k == 51) {
        onAdd1m();
    } else if (k == 52) {
        onAdd5m();
    } else if (k == 116 || k == 84) {
        onTestMelody();
    } else if (k == 98 || k == 66) {
        onShortBeep();
    } else if (k == 99 || k == 67 || k == 32 || k == 13) {
        onCancelReset();
    }
}

/**
 * @brief Entry point of the Maia Alarm Clock.
 * @return {i32} Exit code.
 */
i32 main() {
    ui.Window* win = ui.Window("Maia Alarm Clock", 740, 520);
    win->show();

    ui.Column* layout = ui.Column(win);
    layout->setPadding(16);
    layout->setGap(10);

    // Reserve space for the Digital Clock Graphical Panel (126px)
    layout->allocHeight(126);

    // Row 1: Quick Timers (4 buttons of 155px, gap 16px = 668px)
    ui.Row* r1 = ui.Row(layout);
    r1->setItemWidth(155);
    r1->setGap(16);
    ui.Button* b10s = ui.Button(r1, "+10 SEC");
    b10s->onClick(onAdd10s);
    ui.Button* b30s = ui.Button(r1, "+30 SEC");
    b30s->onClick(onAdd30s);
    ui.Button* b1m = ui.Button(r1, "+1 MIN");
    b1m->onClick(onAdd1m);
    ui.Button* b5m = ui.Button(r1, "+5 MIN");
    b5m->onClick(onAdd5m);

    // Row 2: Sound and State Controls
    ui.Row* r2 = ui.Row(layout);
    r2->setItemWidth(155);
    r2->setGap(16);
    ui.Button* bTest = ui.Button(r2, "PLAY ALARM");
    bTest->onClick(onTestMelody);
    ui.Button* bBeep = ui.Button(r2, "TIME BEEP");
    bBeep->onClick(onShortBeep);
    ui.Button* bPause = ui.Button(r2, "PAUSE/+15s");
    bPause->onClick(onTogglePause);
    ui.Button* bReset = ui.Button(r2, "RESET (STOP)");
    bReset->onClick(onCancelReset);

    // Lower Graphical Hardware & Shortcuts Panel (x=306, y=405, w=668, h=176)
    fill_rect(306, 405, 668, 176, 0x1082);
    draw_rect(306, 405, 668, 176, 0x4208);
    draw_text(320, 415, "Acoustic Synthesizer ES8388 I2S\nAudio: 44.1kHz Stereo (C6-E6-G6-C7)\nTouch: +10s +30s +1m +5m\nKeys: [1..4] [T]Sound [Space]Reset", 0xffff, 0x1082);

    host_bind_key(onAlarmKey);
    host_bind_tick(onAlarmTick);
    g_alarm_armed = 0;
    g_alarm_fired = 0;
    g_target_uptime_s = 0;
    g_alarm_duration_s = 10;
    g_clock_buf = 0;
    g_timer_buf = 0;
    g_state_msg = "STATUS: READY (CHOOSE THE TIME)";
    renderClockDashboard();
    play_beep(1567, 70);
    return app.run();
}
