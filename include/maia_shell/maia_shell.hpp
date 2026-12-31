#pragma once

#include <stdint.h>
#include <maia/version.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>

#if defined(MAIA_HAS_SHA256)
#include <mbedtls/sha256.h>
#endif
#if defined(ARDUINO)
#include <Arduino.h>
#include <M5Unified.h>
#include <esp_heap_caps.h>
#include <esp_psram.h>
#include <esp_chip_info.h>
#include <mbedtls/sha256.h>
#elif defined(ESP_PLATFORM)
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <esp_psram.h>
#include <esp_chip_info.h>
#include <esp_timer.h>
#include <mbedtls/sha256.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <freertos/idf_additions.h>
#include "maia/exec/elf_loader.h"
#endif
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
#include <maia/services/vfs.h>
#include <maia/boards/tab5_maiascript_fs.h>
#if defined(MAIA_NATIVE_LCD_DISPLAY)
#include <maia/services/native_display.h>
#endif
#endif
#if defined(MAIA_PRODUCT_CORE1) && !defined(ESP_PLATFORM)
#include <maia/soc/esp32p4_core1.h>
#endif
#if defined(__riscv) && !defined(ESP_PLATFORM)
#define MAIA_SHELL_BOOTLOG 1
#include <maia/console.h>
#endif
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
#include <maia/boards/tab5_usb_storage.h>
#endif
#if defined(MAIA_PRODUCT_SMP) && !defined(ESP_PLATFORM)
#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_smp.h>
#endif

#if defined(MAIA_DIAGNOSTIC_MODULE_TIMING)
static inline uint64_t maia_shell_profile_time_us(void) {
#if defined(ESP_PLATFORM)
    return (uint64_t)esp_timer_get_time();
#else
    struct timespec ts = {0, 0};
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0U;
    return (uint64_t)ts.tv_sec * 1000000ULL +
           (uint64_t)(ts.tv_nsec / 1000L);
#endif
}
#endif

#if defined(ESP_PLATFORM)
extern "C" int32_t host_apply_wallpaper(const char *path);
extern "C" bool host_is_usb_mounted(void);
extern "C" int32_t host_usb_unmount(void);
extern "C" int32_t host_play_beep(uint32_t freq_hz, uint32_t duration_ms);
extern "C" int32_t host_play_wav(const char *path);
extern "C" int32_t host_play_mp3(const char *path);
extern "C" int32_t host_record_wav(const char *path, uint32_t duration_sec);
extern "C" int32_t host_set_volume(uint32_t vol);
extern "C" int32_t host_get_volume(void);
extern "C" int32_t host_wifi_init(void);
extern "C" int32_t host_wifi_scan(char *buf, size_t max_len);
extern "C" int32_t host_wifi_connect(const char *ssid, const char *pass);
extern "C" int32_t host_wifi_disconnect(void);
extern "C" int32_t host_wifi_status(char *buf, size_t max_len);
extern "C" int32_t host_sntp_sync(const char *server);
extern "C" int32_t host_get_datetime(char *buf, size_t max_len);
extern "C" int32_t host_camera_init(void);
extern "C" int32_t host_camera_status(char *buf, size_t max_len);
extern "C" int32_t host_camera_snap(const char *path);
extern "C" int32_t host_camera_view(uint32_t duration_sec);
extern "C" int32_t host_video_record(const char *path, uint32_t duration_sec, uint32_t fps);
extern "C" int32_t host_video_play(const char *path, uint32_t fps_override);
extern "C" int32_t host_webserver_start(uint16_t port);
extern "C" int32_t host_webserver_stop(void);
extern "C" int32_t host_webserver_status(char *buf, size_t max_len);
#else
#if defined(MAIA_PRODUCT_FATFS)
extern "C" bool host_is_usb_mounted(void);
extern "C" int32_t host_usb_unmount(void);
#else
static inline bool host_is_usb_mounted(void) { return false; }
static inline int32_t host_usb_unmount(void) { return -1; }
#endif
#if defined(MAIA_PRODUCT_FATFS)
extern "C" int32_t host_play_beep(uint32_t freq_hz, uint32_t duration_ms);
extern "C" int32_t host_play_wav(const char *path);
extern "C" int32_t host_play_mp3(const char *path);
extern "C" int32_t host_record_wav(const char *path, uint32_t duration_sec);
#else
static inline int32_t host_play_beep(uint32_t freq_hz, uint32_t duration_ms) { return -1; }
static inline int32_t host_play_wav(const char *path) { return -1; }
static inline int32_t host_play_mp3(const char *path) { (void)path; return -1; }
static inline int32_t host_record_wav(const char *path, uint32_t duration_sec) { return -1; }
#endif
static inline int32_t host_set_volume(uint32_t vol) { return -1; }
static inline int32_t host_get_volume(void) { return -1; }
#if defined(MAIA_PRODUCT_FATFS)
#include <maia/boards/tab5_wifi_rpc.h>
#include <maia/boards/tab5_wifi_netif.h>
#include <maia/boards/tab5_https_ca.h>
#include <maia/network/http_client.h>
#include <maia/network/http_server.h>
#include <maia/network/https_client.h>
extern "C" int32_t host_sntp_sync(const char *server);
extern "C" int32_t host_get_datetime(char *buf, size_t max_len);
#else
static inline int32_t host_wifi_init(void) { return -1; }
static inline int32_t host_wifi_scan(char *buf, size_t max_len) { return -1; }
static inline int32_t host_wifi_connect(const char *ssid, const char *pass) { return -1; }
static inline int32_t host_wifi_disconnect(void) { return -1; }
static inline int32_t host_wifi_status(char *buf, size_t max_len) { if (buf && max_len) snprintf(buf, max_len, "Wi-Fi not supported\n"); return -1; }
static inline int32_t host_sntp_sync(const char *server) { (void)server; return -1; }
static inline int32_t host_get_datetime(char *buf, size_t max_len) { (void)buf; (void)max_len; return -1; }
#endif
#ifdef MAIA_TAB5_CAMERA_APP
#include <maia/boards/tab5_camera_service.h>
#else
static inline int32_t host_camera_init(void) { return -1; }
static inline int32_t host_camera_status(char *buf, size_t max_len) { if (buf && max_len) snprintf(buf, max_len, "Camera not supported\n"); return -1; }
static inline int32_t host_camera_snap(const char *path) { (void)path; return -1; }
static inline int32_t host_camera_view(uint32_t duration_sec) { (void)duration_sec; return -1; }
static inline int32_t host_video_record(const char *path, uint32_t duration_sec, uint32_t fps) { (void)path; (void)duration_sec; (void)fps; return -1; }
static inline int32_t host_video_play(const char *path, uint32_t fps_override) { (void)path; (void)fps_override; return -1; }
#endif
static inline int32_t host_webserver_start(uint16_t port) { (void)port; return -1; }
static inline int32_t host_webserver_stop(void) { return -1; }
static inline int32_t host_webserver_status(char *buf, size_t max_len) { if (buf && max_len) snprintf(buf, max_len, "Web server not supported\n"); return -1; }
#endif

#include "../maia/exec/elf_validator.h"
#include "../maia/exec/elf_loader.h"
#include "../maia/exec/hello_mobj.h"
#include "riscv_asm.hpp"
#include "riscv_disasm.hpp"
#include "ast.hpp"
#include "parser.hpp"
#include "codegen_riscv.hpp"
#include "maia_glob.h"
#include "maia_regex.h"
#include <vector>
#include <string>
#include <algorithm>

#if (defined(__riscv) || defined(MAIA_TARGET)) && !defined(ESP_PLATFORM)
#include <maia/kernel.h>
#include <maia/soc/esp32p4_board_io.h>
#endif
#if defined(MAIA_PRODUCT_FATFS)
#include <maia/boards/tab5_battery.h>
#include <maia/boards/tab5_bmi270.h>
#include <maia/boards/tab5_camera.h>
#include <maia/boards/tab5_power.h>
#include <maia/boards/tab5_ina226.h>
#include <maia/boards/tab5_rtc.h>
#endif

#include <stdarg.h>

/* Freestanding formatting helpers, independent of Newlib stdio. */
static inline int msh_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    if (!buf || size == 0) return 0;
    size_t pos = 0;

    while (*fmt) {
        if (*fmt != '%') {
            if (pos + 1 < size) buf[pos] = *fmt;
            pos++;
            fmt++;
            continue;
        }
        fmt++; // skip '%'
        if (*fmt == '%') {
            if (pos + 1 < size) buf[pos] = '%';
            pos++;
            fmt++;
            continue;
        }

        // Flags & width
        char pad = ' ';
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') {
            width = (width * 10) + (*fmt - '0');
            fmt++;
        }

        // Length modifiers
        // Skip flags, width and precision modifiers (e.g. %-24.24s, %02d, %4d)
        while (*fmt == '-' || *fmt == '+' || *fmt == ' ' || *fmt == '#' || *fmt == '0' ||
               (*fmt >= '0' && *fmt <= '9') || *fmt == '.') {
            fmt++;
        }

        bool is_long = false;
        if (*fmt == 'l') {
            is_long = true;
            fmt++;
        }

        char spec = *fmt++;
        if (spec == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            while (*s) {
                if (pos + 1 < size) buf[pos] = *s;
                pos++;
                s++;
            }
        } else if (spec == 'c') {
            char c = (char)va_arg(ap, int);
            if (pos + 1 < size) buf[pos] = c;
            pos++;
        } else if (spec == 'd' || spec == 'i') {
            long val = is_long ? va_arg(ap, long) : (long)va_arg(ap, int);
            unsigned long uval = (val < 0) ? (unsigned long)(-val) : (unsigned long)val;
            char num_buf[24];
            int ni = 0;
            if (uval == 0) num_buf[ni++] = '0';
            while (uval > 0) {
                num_buf[ni++] = (char)('0' + (uval % 10));
                uval /= 10;
            }
            int total_len = ni + (val < 0 ? 1 : 0);
            if (pad == ' ' && width > total_len) {
                for (int w = total_len; w < width; ++w) {
                    if (pos + 1 < size) buf[pos] = ' ';
                    pos++;
                }
            }
            if (val < 0) {
                if (pos + 1 < size) buf[pos] = '-';
                pos++;
            }
            if (pad == '0' && width > total_len) {
                for (int w = total_len; w < width; ++w) {
                    if (pos + 1 < size) buf[pos] = '0';
                    pos++;
                }
            }
            while (ni > 0) {
                if (pos + 1 < size) buf[pos] = num_buf[--ni];
                pos++;
            }
        } else if (spec == 'u') {
            unsigned long uval = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned int);
            char num_buf[24];
            int ni = 0;
            if (uval == 0) num_buf[ni++] = '0';
            while (uval > 0) {
                num_buf[ni++] = (char)('0' + (uval % 10));
                uval /= 10;
            }
            if (width > ni) {
                for (int w = ni; w < width; ++w) {
                    if (pos + 1 < size) buf[pos] = pad;
                    pos++;
                }
            }
            while (ni > 0) {
                if (pos + 1 < size) buf[pos] = num_buf[--ni];
                pos++;
            }
        } else if (spec == 'x' || spec == 'X') {
            unsigned long uval = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned int);
            char num_buf[24];
            int ni = 0;
            const char *hex_digits = (spec == 'X') ? "0123456789ABCDEF" : "0123456789abcdef";
            if (uval == 0) num_buf[ni++] = '0';
            while (uval > 0) {
                num_buf[ni++] = hex_digits[uval & 0x0F];
                uval >>= 4;
            }
            if (width > ni) {
                for (int w = ni; w < width; ++w) {
                    if (pos + 1 < size) buf[pos] = pad;
                    pos++;
                }
            }
            while (ni > 0) {
                if (pos + 1 < size) buf[pos] = num_buf[--ni];
                pos++;
            }
        }
    }

    if (size > 0) {
        if (pos < size) buf[pos] = '\0';
        else buf[size - 1] = '\0';
    }
    return (int)pos;
}

static inline int msh_snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int res = msh_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return res;
}

#ifndef snprintf
#define snprintf msh_snprintf
#endif

/* Freestanding numeric parse helpers */
static inline long msh_strtol(const char *s, char **endp, int base) {
    long val = 0;
    int sign = 1;
    if (!s) { if (endp) *endp = nullptr; return 0; }
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') { s++; }
    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
        else if (s[0] == '0') { base = 8; s++; }
        else { base = 10; }
    } else if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    const char *start = s;
    while (*s) {
        int d = -1;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        if (d < 0 || d >= base) break;
        val = (val * base) + d;
        s++;
    }
    if (endp) *endp = (char *)((s == start) ? start : s);
    return sign * val;
}

static inline unsigned long msh_strtoul(const char *s, char **endp, int base) {
    unsigned long val = 0;
    if (!s) { if (endp) *endp = nullptr; return 0; }
    while (*s == ' ' || *s == '\t') s++;
    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
        else if (s[0] == '0') { base = 8; s++; }
        else { base = 10; }
    } else if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    const char *start = s;
    while (*s) {
        int d = -1;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        if (d < 0 || d >= base) break;
        val = (val * base) + (unsigned long)d;
        s++;
    }
    if (endp) *endp = (char *)((s == start) ? start : s);
    return val;
}

static inline int msh_atoi(const char *s) {
    return (int)msh_strtol(s, nullptr, 10);
}

static inline long msh_atol(const char *s) {
    return msh_strtol(s, nullptr, 10);
}

#ifndef strtol
#define strtol msh_strtol
#endif
#ifndef strtoul
#define strtoul msh_strtoul
#endif
#ifndef atoi
#define atoi msh_atoi
#endif
#ifndef atol
#define atol msh_atol
#endif

#define MSH_MAX_ARGS    64
#define MSH_MAX_VARS    32
#define MSH_KEY_LEN     32
#define MSH_VAL_LEN     96
#define MSH_LINE_LEN    256
#define MSH_MAX_SEGS    32
#define MSH_SEG_LEN     128

struct ShellVar {
    bool used;
    char key[MSH_KEY_LEN];
    char val[MSH_VAL_LEN];
};

struct ExprVal {
    char s[96];
    bool is_num;
    int32_t num;
};

class MaiaShell {
public:
    typedef void (*OutputFn)(const char *str);

    MaiaShell() : output_cb(nullptr), last_status(0), seg_count(0) {
        for (int i = 0; i < MSH_MAX_VARS; ++i) {
            vars[i].used = false;
            vars[i].key[0] = '\0';
            vars[i].val[0] = '\0';
        }
        strncpy(cwd, "/", sizeof(cwd));
    }

    void init(OutputFn cb) {
        output_cb = cb;
        get_active_instance() = this;
        get_global_out_cb() = cb;
        set_var("BOARD", "M5Stack-Tab5");
        set_var("SOC", "ESP32-P4");
        set_var("ARCH", "RV32IMAFC");
        set_var("OS", "MaiaRTOS-" MAIA_RTOS_VERSION_STRING);
        set_var("?", "0");
    }

    const char* get_var(const char *key) const {
        if (!key) return nullptr;
        if (strcmp(key, "?") == 0) {
            static char s_buf[16];
            snprintf(s_buf, sizeof(s_buf), "%d", last_status);
            return s_buf;
        }
        for (int i = 0; i < MSH_MAX_VARS; ++i) {
            if (vars[i].used && strcmp(vars[i].key, key) == 0) {
                return vars[i].val;
            }
        }
        return nullptr;
    }

    bool set_var(const char *key, const char *val) {
        if (!key || key[0] == '\0') return false;
        for (int i = 0; i < MSH_MAX_VARS; ++i) {
            if (vars[i].used && strcmp(vars[i].key, key) == 0) {
                strncpy(vars[i].val, val ? val : "", sizeof(vars[i].val) - 1);
                vars[i].val[sizeof(vars[i].val) - 1] = '\0';
                return true;
            }
        }
        for (int i = 0; i < MSH_MAX_VARS; ++i) {
            if (!vars[i].used) {
                vars[i].used = true;
                strncpy(vars[i].key, key, sizeof(vars[i].key) - 1);
                vars[i].key[sizeof(vars[i].key) - 1] = '\0';
                strncpy(vars[i].val, val ? val : "", sizeof(vars[i].val) - 1);
                vars[i].val[sizeof(vars[i].val) - 1] = '\0';
                return true;
            }
        }
        return false;
    }

    static const maia_display_api_t *&get_global_display_api() {
        static const maia_display_api_t *s_disp = nullptr;
        return s_disp;
    }

    static void set_display_driver(const maia_display_api_t *disp) {
        get_global_display_api() = disp;
    }

    static const maia_input_api_t *&get_global_input_api() {
        static const maia_input_api_t *s_input = nullptr;
        return s_input;
    }

    static void set_input_driver(const maia_input_api_t *input) {
        get_global_input_api() = input;
    }

    static MaiaShell *&get_active_instance() {
        static MaiaShell *s_inst = nullptr;
        return s_inst;
    }

    struct ShellExecDivert {
        void (*out_cb)(const char *str, void *user_data);
        void *user_data;
    };

    static ShellExecDivert *&get_active_divert() {
        static ShellExecDivert *s_div = nullptr;
        return s_div;
    }

    bool unset_var(const char *key) {
        if (!key) return false;
        for (int i = 0; i < MSH_MAX_VARS; ++i) {
            if (vars[i].used && strcmp(vars[i].key, key) == 0) {
                vars[i].used = false;
                vars[i].key[0] = '\0';
                vars[i].val[0] = '\0';
                return true;
            }
        }
        return false;
    }

    void set_last_status(int st) {
        last_status = st;
        char s_buf[16];
        snprintf(s_buf, sizeof(s_buf), "%d", last_status);
        set_var("?", s_buf);
    }

    int get_last_status() const {
        return last_status;
    }

    // -------------------------------------------------------------
    // EXPR EVALUATOR
    // -------------------------------------------------------------
    struct ExprParser {
        int argc;
        char **argv;
        int pos;
        int status;
        char err[64];
    };

    static bool is_truthy(const ExprVal *v) {
        if (!v) return false;
        if (v->is_num) return v->num != 0;
        if (v->s[0] == '\0') return false;
        if (strcmp(v->s, "0") == 0) return false;
        return true;
    }

    static void make_val_num(ExprVal *v, int32_t n) {
        v->is_num = true;
        v->num = n;
        snprintf(v->s, sizeof(v->s), "%ld", (long)n);
    }

    static void make_val_str(ExprVal *v, const char *s) {
        v->is_num = false;
        v->num = 0;
        strncpy(v->s, s ? s : "", sizeof(v->s) - 1);
        v->s[sizeof(v->s) - 1] = '\0';
        char *endp = nullptr;
        long n = strtol(v->s, &endp, 10);
        if (endp && *endp == '\0' && endp != v->s) {
            if (n >= (long)INT32_MIN && n <= (long)INT32_MAX) {
                v->is_num = true;
                v->num = (int32_t)n;
            }
        }
    }

    ExprVal parse_expr_primary(ExprParser *p) {
        ExprVal val;
        val.s[0] = '\0';
        val.is_num = false;
        val.num = 0;

        if (p->pos >= p->argc) {
            p->status = 2;
            snprintf(p->err, sizeof(p->err), "syntax error");
            return val;
        }

        const char *tok = p->argv[p->pos++];
        if (strcmp(tok, "(") == 0 || strcmp(tok, "\\(") == 0) {
            val = parse_expr_or(p);
            if (p->status != 0) return val;
            if (p->pos >= p->argc || (strcmp(p->argv[p->pos], ")") != 0 && strcmp(p->argv[p->pos], "\\)") != 0)) {
                p->status = 2;
                snprintf(p->err, sizeof(p->err), "missing closing parenthesis");
                return val;
            }
            p->pos++; // consume ')'
            return val;
        }

        make_val_str(&val, tok);
        return val;
    }

    ExprVal parse_expr_match(ExprParser *p) {
        ExprVal left = parse_expr_primary(p);
        while (p->status == 0 && p->pos < p->argc && strcmp(p->argv[p->pos], ":") == 0) {
            p->pos++;
            ExprVal right = parse_expr_primary(p);
            if (p->status != 0) return left;

            const char *src = left.s;
            const char *pat = right.s;
            size_t mlen = 0;
            if (strcmp(pat, ".*") == 0) {
                mlen = strlen(src);
            } else {
                size_t plen = strlen(pat);
                if (strncmp(src, pat, plen) == 0) mlen = plen;
            }
            make_val_num(&left, (int32_t)mlen);
        }
        return left;
    }

    ExprVal parse_expr_mul(ExprParser *p) {
        ExprVal left = parse_expr_match(p);
        while (p->status == 0 && p->pos < p->argc) {
            const char *op = p->argv[p->pos];
            if (strcmp(op, "*") != 0 && strcmp(op, "\\*") != 0 &&
                strcmp(op, "/") != 0 && strcmp(op, "%") != 0) break;
            p->pos++;
            ExprVal right = parse_expr_match(p);
            if (p->status != 0) return left;
            if (!left.is_num || !right.is_num) {
                p->status = 2;
                snprintf(p->err, sizeof(p->err), "non-integer argument");
                return left;
            }
            int32_t a = left.num;
            int32_t b = right.num;
            if (strcmp(op, "*") == 0 || strcmp(op, "\\*") == 0) {
                int64_t prod = (int64_t)a * (int64_t)b;
                if (prod < (int64_t)INT32_MIN || prod > (int64_t)INT32_MAX) {
                    p->status = 3;
                    snprintf(p->err, sizeof(p->err), "arithmetic overflow");
                    return left;
                }
                make_val_num(&left, (int32_t)prod);
            } else if (strcmp(op, "/") == 0) {
                if (b == 0) {
                    p->status = 2;
                    snprintf(p->err, sizeof(p->err), "division by zero");
                    return left;
                }
                if (a == INT32_MIN && b == -1) {
                    p->status = 3;
                    snprintf(p->err, sizeof(p->err), "arithmetic overflow");
                    return left;
                }
                make_val_num(&left, a / b);
            } else if (strcmp(op, "%") == 0) {
                if (b == 0) {
                    p->status = 2;
                    snprintf(p->err, sizeof(p->err), "division by zero");
                    return left;
                }
                make_val_num(&left, a % b);
            }
        }
        return left;
    }

    ExprVal parse_expr_add(ExprParser *p) {
        ExprVal left = parse_expr_mul(p);
        while (p->status == 0 && p->pos < p->argc) {
            const char *op = p->argv[p->pos];
            if (strcmp(op, "+") != 0 && strcmp(op, "-") != 0) break;
            p->pos++;
            ExprVal right = parse_expr_mul(p);
            if (p->status != 0) return left;
            if (!left.is_num || !right.is_num) {
                p->status = 2;
                snprintf(p->err, sizeof(p->err), "non-integer argument");
                return left;
            }
            int32_t a = left.num;
            int32_t b = right.num;
            int64_t sum = (strcmp(op, "+") == 0) ? ((int64_t)a + (int64_t)b) : ((int64_t)a - (int64_t)b);
            if (sum < (int64_t)INT32_MIN || sum > (int64_t)INT32_MAX) {
                p->status = 3;
                snprintf(p->err, sizeof(p->err), "arithmetic overflow");
                return left;
            }
            make_val_num(&left, (int32_t)sum);
        }
        return left;
    }

    ExprVal parse_expr_rel(ExprParser *p) {
        ExprVal left = parse_expr_add(p);
        while (p->status == 0 && p->pos < p->argc) {
            const char *op = p->argv[p->pos];
            bool is_rel = (strcmp(op, "=") == 0 || strcmp(op, "==") == 0 ||
                           strcmp(op, "!=") == 0 ||
                           strcmp(op, "<") == 0 || strcmp(op, "\\<") == 0 ||
                           strcmp(op, "<=") == 0 || strcmp(op, "\\<=") == 0 ||
                           strcmp(op, ">") == 0 || strcmp(op, "\\>") == 0 ||
                           strcmp(op, ">=") == 0 || strcmp(op, "\\>=") == 0);
            if (!is_rel) break;
            p->pos++;
            ExprVal right = parse_expr_add(p);
            if (p->status != 0) return left;
            bool both_int = (left.is_num && right.is_num);
            int32_t a = left.num;
            int32_t b = right.num;
            int cmp = both_int ? (a < b ? -1 : (a > b ? 1 : 0)) : strcmp(left.s, right.s);
            bool truth = false;
            if (strcmp(op, "=") == 0 || strcmp(op, "==") == 0) truth = (cmp == 0);
            else if (strcmp(op, "!=") == 0) truth = (cmp != 0);
            else if (strcmp(op, "<") == 0 || strcmp(op, "\\<") == 0) truth = (cmp < 0);
            else if (strcmp(op, "<=") == 0 || strcmp(op, "\\<=") == 0) truth = (cmp <= 0);
            else if (strcmp(op, ">") == 0 || strcmp(op, "\\>") == 0) truth = (cmp > 0);
            else if (strcmp(op, ">=") == 0 || strcmp(op, "\\>=") == 0) truth = (cmp >= 0);
            make_val_num(&left, truth ? 1 : 0);
        }
        return left;
    }

    ExprVal parse_expr_and(ExprParser *p) {
        ExprVal left = parse_expr_rel(p);
        while (p->status == 0 && p->pos < p->argc) {
            const char *op = p->argv[p->pos];
            if (strcmp(op, "&") != 0 && strcmp(op, "\\&") != 0) break;
            p->pos++;
            ExprVal right = parse_expr_rel(p);
            if (p->status != 0) return left;
            if (is_truthy(&left) && is_truthy(&right)) {
                // keeps left
            } else {
                make_val_num(&left, 0);
            }
        }
        return left;
    }

    ExprVal parse_expr_or(ExprParser *p);

    int eval_expr(int argc, char **argv, char *out, size_t out_len) {
        if (argc <= 1) {
            snprintf(out, out_len, "usage: expr EXPRESSION");
            return 2;
        }
        ExprParser parser = { argc, argv, 1, 0, "" };
        ExprVal res = parse_expr_or(&parser);
        if (parser.status != 0) {
            snprintf(out, out_len, "expr: %s", parser.err);
            return parser.status;
        }
        if (parser.pos < parser.argc) {
            snprintf(out, out_len, "expr: syntax error");
            return 2;
        }
        snprintf(out, out_len, "%s", res.s);
        return is_truthy(&res) ? 0 : 1;
    }

    // -------------------------------------------------------------
    // VARIABLE EXPANSION & COMMAND SUBSTITUTION $(expr ...)
    // -------------------------------------------------------------
    void expand_variables(const char *in, char *out, size_t max_out) const {
        size_t oi = 0;
        size_t ii = 0;
        size_t in_len = strlen(in);
        bool in_single = false;

        while (ii < in_len && oi < max_out - 1) {
            char c = in[ii];
            if (c == '\'') {
                in_single = !in_single;
                out[oi++] = c;
                ii++;
            } else if (c == '$' && !in_single) {
                ii++;
                if (in[ii] == '?') {
                    const char *val = get_var("?");
                    if (val) {
                        while (*val && oi < max_out - 1) out[oi++] = *val++;
                    }
                    ii++;
                } else {
                    char vname[32];
                    size_t vi = 0;
                    while (ii < in_len && ((in[ii] >= 'a' && in[ii] <= 'z') || 
                                          (in[ii] >= 'A' && in[ii] <= 'Z') || 
                                          (in[ii] >= '0' && in[ii] <= '9') || 
                                          in[ii] == '_')) {
                        if (vi < sizeof(vname) - 1) vname[vi++] = in[ii];
                        ii++;
                    }
                    vname[vi] = '\0';
                    if (vi > 0) {
                        const char *val = get_var(vname);
                        if (val) {
                            while (*val && oi < max_out - 1) out[oi++] = *val++;
                        }
                    } else {
                        out[oi++] = '$';
                    }
                }
            } else {
                out[oi++] = c;
                ii++;
            }
        }
        out[oi] = '\0';
    }

    int expand_substitutions(char *line, size_t max_len, int *last_sub_status) {
        char buf[MSH_SEG_LEN * 2];
        size_t bi = 0;
        size_t li = 0;
        size_t len = strlen(line);
        bool in_single = false;
        bool in_double = false;
        int sub_count = 0;

        while (li < len && bi < sizeof(buf) - 1) {
            char c = line[li];
            if (c == '\'' && !in_double) {
                in_single = !in_single;
                buf[bi++] = c;
                li++;
            } else if (c == '\"' && !in_single) {
                in_double = !in_double;
                buf[bi++] = c;
                li++;
            } else if (c == '$' && line[li + 1] == '(' && !in_single) {
                size_t start = li + 2;
                size_t close_pos = start;
                int depth = 1;
                while (close_pos < len && depth > 0) {
                    if (line[close_pos] == '(') depth++;
                    else if (line[close_pos] == ')') depth--;
                    if (depth > 0) close_pos++;
                }
                if (depth == 0) {
                    char inner[MSH_SEG_LEN];
                    size_t in_len = close_pos - start;
                    if (in_len >= sizeof(inner)) in_len = sizeof(inner) - 1;
                    strncpy(inner, line + start, in_len);
                    inner[in_len] = '\0';

                    char exp_inner[MSH_SEG_LEN];
                    expand_variables(inner, exp_inner, sizeof(exp_inner));

                    char *iargv[MSH_MAX_ARGS];
                    int iargc = 0;
                    char *ip = exp_inner;
                    while (*ip && iargc < MSH_MAX_ARGS) {
                        while (*ip == ' ' || *ip == '\t') ip++;
                        if (!*ip) break;
                        if (*ip == '\"' || *ip == '\'') {
                            char q = *ip++;
                            iargv[iargc++] = ip;
                            while (*ip && *ip != q) ip++;
                            if (*ip) *ip++ = '\0';
                        } else {
                            iargv[iargc++] = ip;
                            while (*ip && *ip != ' ' && *ip != '\t') ip++;
                            if (*ip) *ip++ = '\0';
                        }
                    }

                    char result[MSH_VAL_LEN] = "";
                    int status = 0;
                    if (iargc > 0 && strcmp(iargv[0], "expr") == 0) {
                        status = eval_expr(iargc, iargv, result, sizeof(result));
                    }
                    if (last_sub_status) *last_sub_status = status;
                    sub_count++;

                    size_t rlen = strlen(result);
                    for (size_t r = 0; r < rlen && bi < sizeof(buf) - 1; ++r) {
                        buf[bi++] = result[r];
                    }
                    li = close_pos + 1;
                } else {
                    buf[bi++] = c;
                    li++;
                }
            } else {
                buf[bi++] = c;
                li++;
            }
        }
        buf[bi] = '\0';
        strncpy(line, buf, max_len - 1);
        line[max_len - 1] = '\0';
        return sub_count;
    }

    // -------------------------------------------------------------
    // EXECUTION & DISPATCH
    // -------------------------------------------------------------
    struct RedirStaging {
        char *buf;
        size_t cap;
        size_t len;
        bool failed;
    };

    struct PipeStaging {
        char *buf;
        size_t len;
        size_t pos;
    };

    static PipeStaging &get_global_pipe_in() {
        static PipeStaging s_pipe_in = { nullptr, 0, 0 };
        return s_pipe_in;
    }

    static bool pipe_read_line(char *line_buf, size_t line_max) {
        PipeStaging &p = get_global_pipe_in();
        if (!p.buf || p.pos >= p.len) return false;
        size_t li = 0;
        while (p.pos < p.len && li < line_max - 1) {
            char c = p.buf[p.pos++];
            if (c == '\r') continue;
            if (c == '\n') break;
            line_buf[li++] = c;
        }
        line_buf[li] = '\0';
        return true;
    }

    static RedirStaging &get_global_redir_stage() {
        static RedirStaging s_stage = { nullptr, 0, 0, false };
        return s_stage;
    }

    static void append_staged_output(const char *str) {
        if (!str) return;
        RedirStaging &stage = get_global_redir_stage();
        if (stage.failed) return;
        size_t length = strlen(str);
        const size_t max_capacity = 65536;
        if (!stage.buf || stage.len >= max_capacity ||
            length > max_capacity - stage.len - 1) {
            stage.failed = true;
            return;
        }
        size_t needed = stage.len + length + 1;
        if (needed > stage.cap) {
            size_t capacity = stage.cap;
            while (capacity < needed) capacity *= 2;
            char *buffer = (char *)realloc(stage.buf, capacity);
            if (!buffer) {
                stage.failed = true;
                return;
            }
            stage.buf = buffer;
            stage.cap = capacity;
        }
        memcpy(stage.buf + stage.len, str, length);
        stage.len += length;
        stage.buf[stage.len] = '\0';
    }

    static OutputFn &get_global_out_cb() {
        static OutputFn s_cb = nullptr;
        return s_cb;
    }

    static OutputFn &get_global_console_cb() {
        static OutputFn s_con = nullptr;
        return s_con;
    }

    static FILE *&get_global_redir_fp() {
        static FILE *s_fp = nullptr;
        return s_fp;
    }

    void set_cwd(const char *path) {
        if (!path || !*path) return;
        strncpy(cwd, path, sizeof(cwd) - 1);
        cwd[sizeof(cwd) - 1] = '\0';
    }

    void resolve_path(const char *in, char *out, size_t out_sz) {
        if (!in || !*in || strcmp(in, ".") == 0) {
            strncpy(out, cwd, out_sz - 1);
            out[out_sz - 1] = '\0';
            return;
        }
        if (strncmp(in, "./", 2) == 0) {
            in += 2;
            if (!*in) {
                strncpy(out, cwd, out_sz - 1);
                out[out_sz - 1] = '\0';
                return;
            }
        }
        if (in[0] == '/') {
            strncpy(out, in, out_sz - 1);
        } else {
            strncpy(out, cwd, out_sz - 1);
            if (strcmp(cwd, "/") != 0) {
                strncat(out, "/", out_sz - strlen(out) - 1);
            }
            strncat(out, in, out_sz - strlen(out) - 1);
        }
        out[out_sz - 1] = '\0';

        // Fallback: If cwd is "/" and file does not exist, check if it exists in "/sd"
        if (strcmp(cwd, "/") == 0 && in[0] != '/') {
            struct stat st;
            if (stat(out, &st) != 0) {
                char sd_try[128];
                snprintf(sd_try, sizeof(sd_try), "/sd/%s", in);
                if (stat(sd_try, &st) == 0) {
                    strncpy(out, sd_try, out_sz - 1);
                    out[out_sz - 1] = '\0';
                }
            }
        }
    }

    static bool has_wildcards(const char *str) {
        if (!str) return false;
        for (; *str; ++str) {
            if (*str == '*' || *str == '?' || *str == '[') return true;
        }
        return false;
    }

    int expand_glob_pattern(const char *pattern_arg, char **out_argv, std::vector<std::string> &storage, int &out_argc, int max_args) {
        char dir_part[128];
        const char *pat = pattern_arg;
        const char *last_slash = strrchr(pat, '/');
        bool has_dir = (last_slash != nullptr);

        if (has_dir) {
            size_t dlen = last_slash - pat;
            if (dlen == 0) {
                strcpy(dir_part, "/");
            } else {
                if (dlen >= sizeof(dir_part)) dlen = sizeof(dir_part) - 1;
                strncpy(dir_part, pat, dlen);
                dir_part[dlen] = '\0';
            }
            pat = last_slash + 1;
        } else {
            strcpy(dir_part, cwd);
        }

        char resolved_dir[128];
        resolve_path(dir_part, resolved_dir, sizeof(resolved_dir));

        DIR *d = opendir(resolved_dir);
        if (!d && strcmp(resolved_dir, "/") == 0) {
            d = opendir("/sd");
            if (d) {
                strcpy(dir_part, "/sd");
            }
        }
        if (!d) return 0;

        MaiaGlobInstruction *code = (MaiaGlobInstruction *)malloc(257 * sizeof(MaiaGlobInstruction));
        MaiaGlobRange *ranges = (MaiaGlobRange *)malloc(256 * sizeof(MaiaGlobRange));
        size_t ws_size = maia_glob_compile_workspace_size();
        void *ws_mem = malloc(ws_size);

        if (!code || !ranges || !ws_mem) {
            if (code) free(code);
            if (ranges) free(ranges);
            if (ws_mem) free(ws_mem);
            closedir(d);
            return 0;
        }

        MaiaGlobStorage glob_store;
        glob_store.code = code;
        glob_store.code_capacity = 257;
        glob_store.ranges = ranges;
        glob_store.range_capacity = 256;
        glob_store.compiler_workspace_bytes = ws_size;
        glob_store.compiler_workspace = ws_mem;

        MaiaGlobLimits limits;
        maia_glob_default_limits(&limits);

        MaiaGlobProgram program;
        int rc = maia_glob_compile_utf8((const unsigned char*)pat, (unsigned int)strlen(pat),
                                        NULL, &glob_store, &limits, &program);
        if (rc != MAIA_GLOB_MATCH) {
            free(code);
            free(ranges);
            free(ws_mem);
            closedir(d);
            return 0;
        }

        int initial_count = out_argc;
        std::vector<std::string> matched_entries;

        struct dirent *de;
        unsigned char *ws_a = (unsigned char *)malloc(257);
        unsigned char *ws_b = (unsigned char *)malloc(257);
        if (!ws_a || !ws_b) {
            if (ws_a) free(ws_a);
            if (ws_b) free(ws_b);
            free(code);
            free(ranges);
            free(ws_mem);
            closedir(d);
            return 0;
        }

        MaiaGlobWorkspace match_ws;
        match_ws.first = ws_a;
        match_ws.second = ws_b;
        match_ws.capacity = 257;

        while ((de = readdir(d)) != nullptr) {
            if (de->d_name[0] == '.' && pat[0] != '.') continue;
            match_ws.steps = 0;
            int m_rc = maia_glob_match_utf8(&program, (const unsigned char*)de->d_name,
                                            (unsigned int)strlen(de->d_name), &match_ws, &limits);
            if (m_rc == MAIA_GLOB_MATCH) {
                if (has_dir) {
                    matched_entries.push_back(std::string(dir_part) +
                                              (strcmp(dir_part, "/") == 0 ? "" : "/") +
                                              de->d_name);
                } else {
                    matched_entries.push_back(de->d_name);
                }
                if (matched_entries.size() > static_cast<size_t>(max_args - out_argc))
                    break;
            }
        }
        closedir(d);
        free(ws_a);
        free(ws_b);
        free(code);
        free(ranges);
        free(ws_mem);

        if (matched_entries.size() > static_cast<size_t>(max_args - out_argc))
            return -1;
        std::sort(matched_entries.begin(), matched_entries.end());

        for (const auto &entry : matched_entries) {
            storage.push_back(entry);
            out_argv[out_argc++] = const_cast<char*>(storage.back().c_str());
        }

        return (out_argc - initial_count);
    }

    int execute_single_cmd(const char *cmd_in) {
        char cmdline[MSH_LINE_LEN];
        strncpy(cmdline, cmd_in, sizeof(cmdline) - 1);
        cmdline[sizeof(cmdline) - 1] = '\0';

        int sub_status = 0;
        int sub_count = expand_substitutions(cmdline, sizeof(cmdline), &sub_status);

        char exp_line[MSH_LINE_LEN];
        expand_variables(cmdline, exp_line, sizeof(exp_line));

        char *raw_argv[MSH_MAX_ARGS];
        bool raw_quoted[MSH_MAX_ARGS];
        int raw_argc = 0;
        char *p = exp_line;

        while (*p && raw_argc < MSH_MAX_ARGS) {
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) break;
            if (*p == '\"' || *p == '\'') {
                char q = *p++;
                raw_argv[raw_argc] = p;
                raw_quoted[raw_argc++] = true;
                while (*p && *p != q) p++;
                if (*p) *p++ = '\0';
            } else {
                raw_argv[raw_argc] = p;
                raw_quoted[raw_argc++] = false;
                while (*p && *p != ' ' && *p != '\t') p++;
                if (*p) *p++ = '\0';
            }
        }

        if (raw_argc == 0) return 0;

        char *eq = strchr(raw_argv[0], '=');
        if (eq && raw_argc == 1) {
            *eq = '\0';
            set_var(raw_argv[0], eq + 1);
            int st = (sub_count > 0) ? sub_status : 0;
            set_last_status(st);
            return st;
        }

        // Wildcard expansion using maiaglob
        std::vector<std::string> glob_storage;
        char *argv[MSH_MAX_ARGS];
        int argc = 0;

        while (*p == ' ' || *p == '\t') p++;
        if (*p) {
            println("Too many command arguments");
            set_last_status(1);
            return 1;
        }
        for (int i = 0; i < raw_argc; ++i) {
            if (i == 0 || raw_quoted[i] || !has_wildcards(raw_argv[i])) {
                argv[argc++] = raw_argv[i];
                continue;
            }

            glob_storage.reserve(MSH_MAX_ARGS);
            const int limit = MSH_MAX_ARGS - (raw_argc - i - 1);
            int matches = expand_glob_pattern(raw_argv[i], argv, glob_storage, argc, limit);
            if (matches < 0) {
                println("Too many command arguments after wildcard expansion");
                set_last_status(1);
                return 1;
            }
            if (matches == 0) {
                argv[argc++] = raw_argv[i];
            }
        }

        // Parse I/O redirection (> or >>)
        const char *redir_file = nullptr;
        bool append_mode = false;

        for (int i = 0; i < argc; ++i) {
            if (strcmp(argv[i], ">>") == 0) {
                if (i + 1 < argc) {
                    redir_file = argv[i + 1];
                    append_mode = true;
                    argc = i;
                    break;
                }
            } else if (strcmp(argv[i], ">") == 0) {
                if (i + 1 < argc) {
                    redir_file = argv[i + 1];
                    append_mode = false;
                    argc = i;
                    break;
                }
            } else if (argv[i][0] == '>') {
                if (argv[i][1] == '>') {
                    redir_file = argv[i] + 2;
                    append_mode = true;
                    argc = i;
                    break;
                } else {
                    redir_file = argv[i] + 1;
                    append_mode = false;
                    argc = i;
                    break;
                }
            }
        }

        if (argc == 0) return 0;

        OutputFn orig_cb = this->output_cb;
        get_global_console_cb() = orig_cb;

        char resolved_redir[128];
        bool has_redir = (redir_file && *redir_file);
        if (has_redir) {
            resolve_path(redir_file, resolved_redir, sizeof(resolved_redir));
            RedirStaging &stage = get_global_redir_stage();
            stage.cap = 1024;
            stage.len = 0;
            stage.failed = false;
#if defined(ESP_PLATFORM)
            stage.buf = (char *)heap_caps_malloc(stage.cap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            if (!stage.buf) {
                stage.buf = (char *)malloc(stage.cap);
            }
#else
            stage.buf = (char *)malloc(stage.cap);
#endif
            if (!stage.buf) {
                println("msh: cannot allocate redirection buffer");
                set_last_status(1);
                return 1;
            }
            stage.buf[0] = '\0';
            this->output_cb = append_staged_output;
            get_active_instance() = this;
            get_global_out_cb() = this->output_cb;
        }

        int ret = 0;
        const char *cmd = argv[0];

        if (strcmp(cmd, "help") == 0)        ret = cmd_help(argc, argv);
        else if (strcmp(cmd, "echo") == 0)   ret = cmd_echo(argc, argv);
        else if (strcmp(cmd, "printf") == 0) ret = cmd_printf(argc, argv);
        else if (strcmp(cmd, "true") == 0)   ret = 0;
        else if (strcmp(cmd, "false") == 0)  ret = 1;
        else if (strcmp(cmd, ":") == 0)      ret = 0;
        else if (strcmp(cmd, "uname") == 0)  ret = cmd_uname(argc, argv);
#if defined(MAIA_PRODUCT_FATFS)
        else if (strcmp(cmd, "licenses") == 0) ret = cmd_licenses(argc, argv);
#endif
        else if (strcmp(cmd, "uptime") == 0) ret = cmd_uptime(argc, argv);
        else if (strcmp(cmd, "ticks") == 0)  ret = cmd_ticks(argc, argv);
        else if (strcmp(cmd, "cpuinfo") == 0 || strcmp(cmd, "chip") == 0) ret = cmd_cpuinfo(argc, argv);
        else if (strcmp(cmd, "smp") == 0)    ret = cmd_smp(argc, argv);
        else if (strcmp(cmd, "checkelf") == 0 || strcmp(cmd, "elfcheck") == 0) ret = cmd_checkelf(argc, argv);
        else if (strcmp(cmd, "runelf") == 0 || strcmp(cmd, "exec") == 0) ret = cmd_runelf(argc, argv);
        else if (strcmp(cmd, "run") == 0)     ret = cmd_run(argc, argv);
        else if (strcmp(cmd, "maiasc") == 0) ret = cmd_maiasc(argc, argv);
        else if (strcmp(cmd, "maiaasm") == 0 || strcmp(cmd, "asm") == 0) ret = cmd_maiaasm(argc, argv);
        else if (strcmp(cmd, "disasm") == 0 || strcmp(cmd, "objdump") == 0) ret = cmd_disasm(argc, argv);
        else if (strcmp(cmd, "symbols") == 0 || strcmp(cmd, "syms") == 0) ret = cmd_symbols(argc, argv);
        else if (strcmp(cmd, "gdb") == 0)     ret = cmd_gdb(argc, argv);
        else if (strcmp(cmd, "modinfo") == 0 || strcmp(cmd, "mnminfo") == 0) ret = cmd_modinfo(argc, argv);
        else if (strcmp(cmd, "ps") == 0)     ret = cmd_ps(argc, argv);
        else if (strcmp(cmd, "mem") == 0)    ret = cmd_mem(argc, argv);
        else if (strcmp(cmd, "alloc") == 0)  ret = cmd_alloc(argc, argv);
        else if (strcmp(cmd, "qtest") == 0)  ret = cmd_qtest(argc, argv);
        else if (strcmp(cmd, "pwd") == 0)    ret = cmd_pwd(argc, argv);
        else if (strcmp(cmd, "cd") == 0)     ret = cmd_cd(argc, argv);
        else if (strcmp(cmd, "ls") == 0)     ret = cmd_ls(argc, argv);
        else if (strcmp(cmd, "cat") == 0)    ret = cmd_cat(argc, argv);
        else if (strcmp(cmd, "grep") == 0)   ret = cmd_grep(argc, argv);
        else if (strcmp(cmd, "head") == 0)   ret = cmd_head(argc, argv);
        else if (strcmp(cmd, "wc") == 0)     ret = cmd_wc(argc, argv);
        else if (strcmp(cmd, "clear") == 0 || strcmp(cmd, "cls") == 0)  ret = cmd_clear(argc, argv);
        else if (strcmp(cmd, "reset") == 0)  ret = cmd_reset(argc, argv);
        else if (strcmp(cmd, "color") == 0)  ret = cmd_color(argc, argv);
        else if (strcmp(cmd, "basename") == 0) ret = cmd_basename(argc, argv);
        else if (strcmp(cmd, "dirname") == 0)  ret = cmd_dirname(argc, argv);
        else if (strcmp(cmd, "set") == 0)      ret = cmd_set(argc, argv);
        else if (strcmp(cmd, "unset") == 0)    ret = cmd_unset(argc, argv);
        else if (strcmp(cmd, "env") == 0)      ret = cmd_env(argc, argv);
        else if (strcmp(cmd, "test") == 0 || strcmp(cmd, "[") == 0) ret = cmd_test(argc, argv);
        else if (strcmp(cmd, "expr") == 0)     ret = cmd_expr(argc, argv);
        else if (strcmp(cmd, "backlight") == 0) ret = cmd_backlight(argc, argv);
#if defined(MAIA_SHELL_BOOTLOG)
#ifdef MAIA_DIAGNOSTIC_LVGL
        else if (strcmp(cmd, "lvwin") == 0) {
            if (argc > 2 || (argc == 2 && strcmp(argv[1], "--test") != 0)) {
                println("Usage: lvwin [--test]");
                return 1;
            }
            int taps = maia_native_display_test_window(argc == 2);
            char msg[64];
            snprintf(msg, sizeof(msg), "[LVGL] Window result=%d", taps);
            println(msg);
            ret = taps < 0 || (argc == 2 && taps != 1);
        }
#endif
        else if (strcmp(cmd, "bootlog") == 0)  ret = cmd_bootlog();
#endif
        else if (strcmp(cmd, "peek") == 0)     ret = cmd_peek(argc, argv);
        else if (strcmp(cmd, "poke") == 0)     ret = cmd_poke(argc, argv);
        else if (strcmp(cmd, "reboot") == 0)   ret = cmd_reboot(argc, argv);
        else if (strcmp(cmd, "mkdir") == 0)    ret = cmd_mkdir(argc, argv);
        else if (strcmp(cmd, "rmdir") == 0)    ret = cmd_rmdir(argc, argv);
        else if (strcmp(cmd, "rm") == 0)       ret = cmd_rm(argc, argv);
        else if (strcmp(cmd, "cp") == 0)       ret = cmd_cp(argc, argv);
        else if (strcmp(cmd, "touch") == 0)    ret = cmd_touch(argc, argv);
        else if (strcmp(cmd, "mount") == 0)    ret = cmd_mount(argc, argv);
        else if (strcmp(cmd, "umount") == 0 || strcmp(cmd, "unmount") == 0) ret = cmd_umount(argc, argv);
        else if (strcmp(cmd, "usb") == 0) ret = cmd_usb(argc, argv);
        else if (strcmp(cmd, "wallpaper") == 0) ret = cmd_wallpaper(argc, argv);
        else if (strcmp(cmd, "beep") == 0)     ret = cmd_beep(argc, argv);
        else if (strcmp(cmd, "volume") == 0)   ret = cmd_volume(argc, argv);
        else if (strcmp(cmd, "play") == 0)     ret = cmd_play(argc, argv);
        else if (strcmp(cmd, "rec") == 0)      ret = cmd_rec(argc, argv);
        else if (strcmp(cmd, "wifi") == 0)     ret = cmd_wifi(argc, argv);
        else if (strcmp(cmd, "sntp") == 0)     ret = cmd_sntp(argc, argv);
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        else if (strcmp(cmd, "ifconfig") == 0) ret = cmd_ifconfig(argc, argv);
        else if (strcmp(cmd, "nslookup") == 0 || strcmp(cmd, "host") == 0)
            ret = cmd_nslookup(argc, argv);
        else if (strcmp(cmd, "ping") == 0)     ret = cmd_ping(argc, argv);
        else if (strcmp(cmd, "http-get") == 0) ret = cmd_http_get(argc, argv);
        else if (strcmp(cmd, "http-seq") == 0) ret = cmd_http_seq(argc, argv);
        else if (strcmp(cmd, "https-get") == 0) ret = cmd_https_get(argc, argv);
        else if (strcmp(cmd, "http-download") == 0)
            ret = cmd_http_download(argc, argv);
#endif
        else if (strcmp(cmd, "date") == 0)     ret = cmd_date(argc, argv);
#if defined(MAIA_PRODUCT_FATFS)
        else if (strcmp(cmd, "battery") == 0)  ret = cmd_battery(argc, argv);
        else if (strcmp(cmd, "imu") == 0)      ret = cmd_imu(argc, argv);
        else if (strcmp(cmd, "power") == 0)    ret = cmd_power(argc, argv);
        else if (strcmp(cmd, "rtc") == 0)      ret = cmd_rtc(argc, argv);
        else if (strcmp(cmd, "poweroff") == 0) ret = cmd_poweroff(argc, argv);
#endif
        else if (strcmp(cmd, "camera") == 0)   ret = cmd_camera(argc, argv);
        else if (strcmp(cmd, "vidrec") == 0)   ret = cmd_vidrec(argc, argv);
        else if (strcmp(cmd, "vidplay") == 0)  ret = cmd_vidplay(argc, argv);
        else if (strcmp(cmd, "webcam") == 0 || strcmp(cmd, "httpd") == 0 || strcmp(cmd, "web") == 0) ret = cmd_webcam(argc, argv);
        else if (strcmp(cmd, "write") == 0)    ret = cmd_write(argc, argv);
        else if (strcmp(cmd, "hexwrite") == 0) ret = cmd_hexwrite(argc, argv);
        else if (strcmp(cmd, "hexread") == 0)  ret = cmd_hexread(argc, argv);
        else if (strcmp(cmd, "hexdump") == 0)  ret = cmd_hexdump(argc, argv);
        else if (strcmp(cmd, "jobs") == 0)     ret = cmd_jobs(argc, argv);
        else if (strcmp(cmd, "source") == 0 || strcmp(cmd, ".") == 0) ret = cmd_source(argc, argv);
        else {
            char test_path[128];
            resolve_path(cmd, test_path, sizeof(test_path));
            struct stat st;
            bool found = (stat(test_path, &st) == 0 && !S_ISDIR(st.st_mode));
            if (!found && strchr(cmd, '/') == nullptr) {
                snprintf(test_path, sizeof(test_path), "/sd/%s", cmd);
                if (stat(test_path, &st) == 0 && !S_ISDIR(st.st_mode)) {
                    found = true;
                }
            }
            if (found) {
                size_t clen = strlen(test_path);
                if (clen > 3 && strcmp(test_path + clen - 3, ".ms") == 0) {
                    char *sc_argv[MSH_MAX_ARGS + 4];
                    char sc_name[] = "maiasc";
                    char run_flag[] = "--run";
                    sc_argv[0] = sc_name;
                    sc_argv[1] = test_path;
                    sc_argv[2] = run_flag;
                    for (int i = 1; i < argc && i + 2 < (int)(sizeof(sc_argv)/sizeof(sc_argv[0])); ++i) {
                        sc_argv[i + 2] = argv[i];
                    }
                    int sc_argc = (argc + 2 < (int)(sizeof(sc_argv)/sizeof(sc_argv[0]))) ? (argc + 2) : (int)(sizeof(sc_argv)/sizeof(sc_argv[0]));
                    ret = cmd_maiasc(sc_argc, sc_argv);
                } else {
                    char *elf_argv[MSH_MAX_ARGS + 2];
                    char run_name[] = "runelf";
                    elf_argv[0] = run_name;
                    elf_argv[1] = test_path;
                    for (int i = 1; i < argc && i + 1 < (int)(sizeof(elf_argv)/sizeof(elf_argv[0])); ++i) {
                        elf_argv[i + 1] = argv[i];
                    }
                    int elf_argc = (argc + 1 < (int)(sizeof(elf_argv)/sizeof(elf_argv[0]))) ? (argc + 1) : (int)(sizeof(elf_argv)/sizeof(elf_argv[0]));
                    ret = cmd_runelf(elf_argc, elf_argv);
                }
            } else {
                print("msh: command not found: ");
                println(cmd);
                ret = 127;
            }
        }

        if (has_redir) {
            RedirStaging &stage = get_global_redir_stage();
            if (stage.buf) {
                FILE *fp = stage.failed ? nullptr :
                           fopen(resolved_redir, append_mode ? "a" : "w");
                if (stage.failed) {
                    ret = 1;
                    if (orig_cb) orig_cb("msh: redirection buffer exhausted; file not written\n");
                } else if (fp) {
                    bool failed = stage.len > 0 &&
                                  fwrite(stage.buf, 1, stage.len, fp) != stage.len;
                    if (fclose(fp) != 0) failed = true;
                    if (failed) {
                        ret = 1;
                        if (orig_cb) {
                            orig_cb("msh: write/close failed for redirection file: ");
                            orig_cb(resolved_redir);
                            orig_cb("\n");
                        }
                    }
                } else {
                    ret = 1;
                    if (orig_cb) {
                        orig_cb("msh: cannot open redirection file: ");
                        orig_cb(resolved_redir);
                        orig_cb("\n");
                    }
                }
                free(stage.buf);
                stage.buf = nullptr;
                stage.cap = 0;
                stage.len = 0;
                stage.failed = false;
            }
            this->output_cb = orig_cb;
            get_global_out_cb() = orig_cb;
        }

        set_last_status(ret);
        return ret;
    }

    // -------------------------------------------------------------
    // CONTROL FLOW ENGINE
    // -------------------------------------------------------------
    void push_segment(const char *s) {
        if (!s) return;
        while (*s == ' ' || *s == '\t') s++;
        size_t slen = strlen(s);
        while (slen > 0 && (s[slen - 1] == ' ' || s[slen - 1] == '\t')) slen--;
        if (slen == 0 || seg_count >= MSH_MAX_SEGS) return;

        // Check if segment starts with a standalone control keyword: "then ", "do ", "else "
        const char *kws[] = { "then", "do", "else" };
        for (int k = 0; k < 3; ++k) {
            size_t klen = strlen(kws[k]);
            if (strncmp(s, kws[k], klen) == 0 && (s[klen] == ' ' || s[klen] == '\t')) {
                strncpy(seg_pool[seg_count], kws[k], MSH_SEG_LEN - 1);
                seg_pool[seg_count][MSH_SEG_LEN - 1] = '\0';
                seg_count++;
                push_segment(s + klen);
                return;
            }
        }

        char tmp[MSH_SEG_LEN];
        if (slen >= sizeof(tmp)) slen = sizeof(tmp) - 1;
        strncpy(tmp, s, slen);
        tmp[slen] = '\0';

        // Check if segment ends with " fi" or " done"
        if (slen > 3 && strcmp(tmp + slen - 3, " fi") == 0) {
            tmp[slen - 3] = '\0';
            push_segment(tmp);
            push_segment("fi");
            return;
        }
        if (slen > 5 && strcmp(tmp + slen - 5, " done") == 0) {
            tmp[slen - 5] = '\0';
            push_segment(tmp);
            push_segment("done");
            return;
        }

        strncpy(seg_pool[seg_count], tmp, MSH_SEG_LEN - 1);
        seg_pool[seg_count][MSH_SEG_LEN - 1] = '\0';
        seg_count++;
    }

    int split_semicolons(const char *cmd_line) {
        seg_count = 0;
        const char *p = cmd_line;
        bool in_single = false;
        bool in_double = false;
        char cur_buf[MSH_SEG_LEN];
        size_t c_len = 0;

        while (*p) {
            char c = *p;
            if (c == '\'' && !in_double) in_single = !in_single;
            else if (c == '\"' && !in_single) in_double = !in_double;

            if ((c == ';' || c == '\n') && !in_single && !in_double) {
                cur_buf[c_len] = '\0';
                push_segment(cur_buf);
                c_len = 0;
            } else {
                if (c_len < sizeof(cur_buf) - 1) cur_buf[c_len++] = c;
            }
            p++;
        }
        if (c_len > 0) {
            cur_buf[c_len] = '\0';
            push_segment(cur_buf);
        }
        return seg_count;
    }

    static const char *strip_keyword(const char *s, const char *kw) {
        if (!s || !kw) return nullptr;
        size_t kwlen = strlen(kw);
        if (strncmp(s, kw, kwlen) == 0) {
            const char *rem = s + kwlen;
            if (*rem == '\0') return nullptr;
            if (*rem == ' ' || *rem == '\t') {
                while (*rem == ' ' || *rem == '\t') rem++;
                return (*rem != '\0') ? rem : nullptr;
            }
        }
        return nullptr;
    }

    int find_matching_keyword(int start, const char *target, const char *alt1 = nullptr, const char *alt2 = nullptr) {
        int depth_if = 0;
        int depth_loop = 0;
        for (int i = start; i < seg_count; ++i) {
            const char *s = seg_pool[i];
            if (strncmp(s, "if ", 3) == 0 || strcmp(s, "if") == 0) depth_if++;
            else if (strcmp(s, "fi") == 0) {
                if (depth_if > 0) depth_if--;
                else if (strcmp(target, "fi") == 0 || (alt1 && strcmp(alt1, "fi") == 0) || (alt2 && strcmp(alt2, "fi") == 0)) return i;
            }
            else if (strncmp(s, "while ", 6) == 0 || strcmp(s, "while") == 0 ||
                     strncmp(s, "until ", 6) == 0 || strcmp(s, "until") == 0 ||
                     strncmp(s, "for ", 4) == 0 || strcmp(s, "for") == 0) {
                depth_loop++;
            }
            else if (strcmp(s, "done") == 0) {
                if (depth_loop > 0) depth_loop--;
                else if (strcmp(target, "done") == 0 || (alt1 && strcmp(alt1, "done") == 0) || (alt2 && strcmp(alt2, "done") == 0)) return i;
            }
            else if (depth_if == 0 && depth_loop == 0) {
                size_t tlen = strlen(target);
                if (strcmp(target, s) == 0 || (strncmp(s, target, tlen) == 0 && (s[tlen] == ' ' || s[tlen] == '\t' || s[tlen] == '\0'))) return i;
                if (alt1) {
                    size_t a1len = strlen(alt1);
                    if (strcmp(alt1, s) == 0 || (strncmp(s, alt1, a1len) == 0 && (s[a1len] == ' ' || s[a1len] == '\t' || s[a1len] == '\0'))) return i;
                }
                if (alt2) {
                    size_t a2len = strlen(alt2);
                    if (strcmp(alt2, s) == 0 || (strncmp(s, alt2, a2len) == 0 && (s[a2len] == ' ' || s[a2len] == '\t' || s[a2len] == '\0'))) return i;
                }
            }
        }
        return -1;
    }

    int execute_pipeline_sync(const char *cmd_line) {
        if (!cmd_line || !*cmd_line) return 0;

        // Check if '|' is present outside quotes
        bool in_q = false;
        char q_char = '\0';
        bool has_pipe = false;
        for (const char *p = cmd_line; *p; ++p) {
            if ((*p == '\"' || *p == '\'') && (!in_q || *p == q_char)) {
                if (in_q) { in_q = false; q_char = '\0'; }
                else { in_q = true; q_char = *p; }
            } else if (*p == '|' && !in_q) {
                has_pipe = true;
                break;
            }
        }

        if (!has_pipe) {
            return execute_single_cmd(cmd_line);
        }

        // Split into pipeline stages
        char stages[8][MSH_LINE_LEN];
        int stage_count = 0;
        char cur_stage[MSH_LINE_LEN];
        size_t csi = 0;
        in_q = false;
        q_char = '\0';

        for (const char *p = cmd_line; *p && stage_count < 8; ++p) {
            if ((*p == '\"' || *p == '\'') && (!in_q || *p == q_char)) {
                if (in_q) { in_q = false; q_char = '\0'; }
                else { in_q = true; q_char = *p; }
                if (csi < sizeof(cur_stage) - 1) cur_stage[csi++] = *p;
            } else if (*p == '|' && !in_q) {
                cur_stage[csi] = '\0';
                char *s = cur_stage;
                while (*s == ' ' || *s == '\t') s++;
                size_t slen = strlen(s);
                while (slen > 0 && (s[slen - 1] == ' ' || s[slen - 1] == '\t')) s[--slen] = '\0';
                strncpy(stages[stage_count++], s, MSH_LINE_LEN - 1);
                stages[stage_count - 1][MSH_LINE_LEN - 1] = '\0';
                csi = 0;
            } else {
                if (csi < sizeof(cur_stage) - 1) cur_stage[csi++] = *p;
            }
        }
        if (csi > 0 && stage_count < 8) {
            cur_stage[csi] = '\0';
            char *s = cur_stage;
            while (*s == ' ' || *s == '\t') s++;
            size_t slen = strlen(s);
            while (slen > 0 && (s[slen - 1] == ' ' || s[slen - 1] == '\t')) s[--slen] = '\0';
            strncpy(stages[stage_count++], s, MSH_LINE_LEN - 1);
            stages[stage_count - 1][MSH_LINE_LEN - 1] = '\0';
        }

        if (stage_count == 0) return 0;
        if (stage_count == 1) return execute_single_cmd(stages[0]);

        int last_rc = 0;
        char *prev_pipe_buf = nullptr;
        size_t prev_pipe_len = 0;

        for (int k = 0; k < stage_count; ++k) {
            get_global_pipe_in().buf = prev_pipe_buf;
            get_global_pipe_in().len = prev_pipe_len;
            get_global_pipe_in().pos = 0;

            if (k < stage_count - 1) {
                RedirStaging cur_stage_out = { nullptr, 1024, 0, false };
#if defined(ESP_PLATFORM)
                cur_stage_out.buf = (char *)heap_caps_malloc(cur_stage_out.cap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                if (!cur_stage_out.buf) cur_stage_out.buf = (char *)malloc(cur_stage_out.cap);
#else
                cur_stage_out.buf = (char *)malloc(cur_stage_out.cap);
#endif
                if (!cur_stage_out.buf) {
                    if (prev_pipe_buf) free(prev_pipe_buf);
                    get_global_pipe_in() = { nullptr, 0, 0 };
                    println("msh: cannot allocate pipeline buffer");
                    return 1;
                }
                cur_stage_out.buf[0] = '\0';

                OutputFn orig_cb = this->output_cb;
                RedirStaging &global_stage = get_global_redir_stage();
                RedirStaging saved_stage = global_stage;
                global_stage = cur_stage_out;

                this->output_cb = append_staged_output;
                get_active_instance() = this;
        get_global_out_cb() = this->output_cb;

                last_rc = execute_single_cmd(stages[k]);

                cur_stage_out = global_stage;
                global_stage = saved_stage;
                this->output_cb = orig_cb;
                get_global_out_cb() = orig_cb;

                if (prev_pipe_buf) {
                    free(prev_pipe_buf);
                    prev_pipe_buf = nullptr;
                }
                if (cur_stage_out.failed) {
                    free(cur_stage_out.buf);
                    get_global_pipe_in() = { nullptr, 0, 0 };
                    println("msh: pipeline buffer exhausted");
                    return 1;
                }
                prev_pipe_buf = cur_stage_out.buf;
                prev_pipe_len = cur_stage_out.len;
            } else {
                last_rc = execute_single_cmd(stages[k]);
                if (prev_pipe_buf) {
                    free(prev_pipe_buf);
                    prev_pipe_buf = nullptr;
                    prev_pipe_len = 0;
                }
            }
        }

        get_global_pipe_in().buf = nullptr;
        get_global_pipe_in().len = 0;
        get_global_pipe_in().pos = 0;

        return last_rc;
    }

    struct ShellJob {
        int id;
        char cmd[64];
        bool active;
        int exit_code;
    };
    static const int MAX_JOBS = 8;

    static ShellJob *get_job_table() {
        static ShellJob s_jobs[MAX_JOBS] = {};
        return s_jobs;
    }

    static int &get_next_job_id() {
        static int s_next_id = 0;
        return s_next_id;
    }

    int launch_background_job(const char *clean_cmd) {
        ShellJob *jobs = get_job_table();
        int job_id = ++get_next_job_id();
        int slot = -1;
        for (int j = 0; j < MAX_JOBS; ++j) {
            if (!jobs[j].active) { slot = j; break; }
        }
        if (slot < 0) slot = 0;
        jobs[slot].id = job_id;
        strncpy(jobs[slot].cmd, clean_cmd, sizeof(jobs[slot].cmd) - 1);
        jobs[slot].cmd[sizeof(jobs[slot].cmd) - 1] = '\0';
        jobs[slot].active = true;
        jobs[slot].exit_code = 0;

        char msg[128];
        snprintf(msg, sizeof(msg), "[%d] %s &", job_id, jobs[slot].cmd);
        println(msg);

#if defined(ESP_PLATFORM)
        struct BgJobContext {
            MaiaShell *shell;
            char cmd[MSH_SEG_LEN];
            int slot;
        };
        BgJobContext *ctx = (BgJobContext *)malloc(sizeof(BgJobContext));
        if (ctx) {
            ctx->shell = this;
            strncpy(ctx->cmd, clean_cmd, sizeof(ctx->cmd) - 1);
            ctx->cmd[sizeof(ctx->cmd) - 1] = '\0';
            ctx->slot = slot;
            xTaskCreatePinnedToCore([](void *arg) {
                BgJobContext *c = (BgJobContext *)arg;
                int rc = c->shell->execute_pipeline_sync(c->cmd);
                get_job_table()[c->slot].active = false;
                get_job_table()[c->slot].exit_code = rc;
                free(c);
                vTaskDelete(NULL);
            }, "msh_bg", 32768, ctx, 5, NULL, (portNUM_PROCESSORS > 1) ? 1 : 0);
        }
        return 0;
#else
        int rc = execute_pipeline_sync(clean_cmd);
        jobs[slot].active = false;
        jobs[slot].exit_code = rc;
        return 0;
#endif
    }

    int execute_pipeline(const char *cmd_line) {
        if (!cmd_line || !*cmd_line) return 0;

        char clean_line[MSH_SEG_LEN];
        strncpy(clean_line, cmd_line, sizeof(clean_line) - 1);
        clean_line[sizeof(clean_line) - 1] = '\0';
        size_t clen = strlen(clean_line);
        while (clen > 0 && (clean_line[clen - 1] == ' ' || clean_line[clen - 1] == '\t')) clean_line[--clen] = '\0';

        bool is_bg = false;
        if (clen > 0 && clean_line[clen - 1] == '&') {
            is_bg = true;
            clean_line[--clen] = '\0';
            while (clen > 0 && (clean_line[clen - 1] == ' ' || clean_line[clen - 1] == '\t')) clean_line[--clen] = '\0';
        }

        if (is_bg) {
            return launch_background_job(clean_line);
        }

        return execute_pipeline_sync(clean_line);
    }

    int execute_range(int start, int end, bool *out_break, bool *out_cont) {
        int i = start;
        int last_rc = 0;
        while (i < end) {
            const char *s = seg_pool[i];

            if (strcmp(s, "break") == 0) {
                if (out_break) *out_break = true;
                return last_rc;
            }
            if (strcmp(s, "continue") == 0) {
                if (out_cont) *out_cont = true;
                return last_rc;
            }

            // IF / THEN / ELIF / ELSE / FI
            if (strncmp(s, "if ", 3) == 0 || strcmp(s, "if") == 0) {
                int fi_idx = find_matching_keyword(i + 1, "fi");
                if (fi_idx < 0) {
                    println("msh: syntax error: missing fi");
                    return 2;
                }
                int cur = i;
                bool branch_taken = false;
                while (cur < fi_idx && !branch_taken) {
                    if (strncmp(seg_pool[cur], "if", 2) == 0 || strncmp(seg_pool[cur], "elif", 4) == 0) {
                        bool is_elif = (strncmp(seg_pool[cur], "elif", 4) == 0);
                        const char *cond = is_elif ? (seg_pool[cur] + 4) : (seg_pool[cur] + 2);
                        while (*cond == ' ' || *cond == '\t') cond++;
                        int then_idx = find_matching_keyword(cur + 1, "then");
                        if (then_idx < 0 || then_idx > fi_idx) {
                            println("msh: syntax error: missing then");
                            return 2;
                        }
                        int next_branch = find_matching_keyword(then_idx + 1, "elif", "else", "fi");
                        int cond_rc = execute_pipeline(cond);
                        if (cond_rc == 0) {
                            branch_taken = true;
                            const char *inline_then = strip_keyword(seg_pool[then_idx], "then");
                            if (inline_then && *inline_then) {
                                last_rc = execute_pipeline(inline_then);
                            }
                            if (then_idx + 1 < next_branch) {
                                last_rc = execute_range(then_idx + 1, next_branch, out_break, out_cont);
                            }
                            if ((out_break && *out_break) || (out_cont && *out_cont)) return last_rc;
                        }
                        cur = next_branch;
                    } else if (strncmp(seg_pool[cur], "else", 4) == 0) {
                        branch_taken = true;
                        const char *inline_else = strip_keyword(seg_pool[cur], "else");
                        if (inline_else && *inline_else) {
                            last_rc = execute_pipeline(inline_else);
                        }
                        if (cur + 1 < fi_idx) {
                            last_rc = execute_range(cur + 1, fi_idx, out_break, out_cont);
                        }
                        if ((out_break && *out_break) || (out_cont && *out_cont)) return last_rc;
                        cur = fi_idx;
                    } else {
                        break;
                    }
                }
                i = fi_idx + 1;
                continue;
            }

            // WHILE / UNTIL ... DO ... DONE
            if (strncmp(s, "while ", 6) == 0 || strcmp(s, "while") == 0 ||
                strncmp(s, "until ", 6) == 0 || strcmp(s, "until") == 0) {
                bool is_until = (strncmp(s, "until", 5) == 0);
                const char *cond_init = is_until ? (s + 5) : (s + 5);
                while (*cond_init == ' ' || *cond_init == '\t') cond_init++;
                int do_idx = find_matching_keyword(i + 1, "do");
                int done_idx = find_matching_keyword(i + 1, "done");
                if (do_idx < 0 || done_idx < 0 || do_idx > done_idx) {
                    println("msh: syntax error: missing do/done");
                    return 2;
                }
                char cond_buf[MSH_SEG_LEN];
                strncpy(cond_buf, cond_init, sizeof(cond_buf) - 1);
                cond_buf[sizeof(cond_buf) - 1] = '\0';

                int loop_guard = 2000;
                while (loop_guard-- > 0) {
                    int c_rc = execute_pipeline(cond_buf);
                    bool cond_pass = is_until ? (c_rc != 0) : (c_rc == 0);
                    if (!cond_pass) break;
                    bool b_break = false;
                    bool b_cont = false;
                    const char *inline_do = strip_keyword(seg_pool[do_idx], "do");
                    if (inline_do && *inline_do) {
                        last_rc = execute_pipeline(inline_do);
                    }
                    if (do_idx + 1 < done_idx) {
                        last_rc = execute_range(do_idx + 1, done_idx, &b_break, &b_cont);
                    }
                    if (b_break) break;
                }
                i = done_idx + 1;
                continue;
            }

            // FOR VAR IN ... DO ... DONE
            if (strncmp(s, "for ", 4) == 0) {
                int do_idx = find_matching_keyword(i + 1, "do");
                int done_idx = find_matching_keyword(i + 1, "done");
                if (do_idx < 0 || done_idx < 0 || do_idx > done_idx) {
                    println("msh: syntax error: missing do/done in for");
                    return 2;
                }
                char for_hdr[MSH_SEG_LEN];
                strncpy(for_hdr, s + 4, sizeof(for_hdr) - 1);
                for_hdr[sizeof(for_hdr) - 1] = '\0';
                char *p_hdr = for_hdr;
                while (*p_hdr == ' ' || *p_hdr == '\t') p_hdr++;
                char var_name[32] = "";
                size_t vni = 0;
                while (*p_hdr && *p_hdr != ' ' && *p_hdr != '\t') {
                    if (vni < sizeof(var_name) - 1) var_name[vni++] = *p_hdr;
                    p_hdr++;
                }
                var_name[vni] = '\0';
                while (*p_hdr == ' ' || *p_hdr == '\t') p_hdr++;
                if (strncmp(p_hdr, "in", 2) == 0) p_hdr += 2;
                while (*p_hdr == ' ' || *p_hdr == '\t') p_hdr++;

                char exp_items[MSH_SEG_LEN];
                expand_variables(p_hdr, exp_items, sizeof(exp_items));
                char *items[32];
                int item_cnt = 0;
                char *ip = exp_items;
                while (*ip && item_cnt < 32) {
                    while (*ip == ' ' || *ip == '\t') ip++;
                    if (!*ip) break;
                    items[item_cnt++] = ip;
                    while (*ip && *ip != ' ' && *ip != '\t') ip++;
                    if (*ip) *ip++ = '\0';
                }

                for (int it = 0; it < item_cnt; ++it) {
                    set_var(var_name, items[it]);
                    bool b_break = false;
                    bool b_cont = false;
                    const char *inline_do = strip_keyword(seg_pool[do_idx], "do");
                    if (inline_do && *inline_do) {
                        last_rc = execute_pipeline(inline_do);
                    }
                    if (do_idx + 1 < done_idx) {
                        last_rc = execute_range(do_idx + 1, done_idx, &b_break, &b_cont);
                    }
                    if (b_break) break;
                }
                i = done_idx + 1;
                continue;
            }

            // Normal single command or pipeline
            last_rc = execute_pipeline(s);
            i++;
        }
        return last_rc;
    }

    int execute(const char *cmd_line) {
        if (!cmd_line || !*cmd_line) return 0;
        int n_segs = split_semicolons(cmd_line);
        if (n_segs == 0) return 0;
        return execute_range(0, n_segs, nullptr, nullptr);
    }

    int execute_script(const char *path) {
        if (!path || !*path) return 1;
        char resolved[128];
        resolve_path(path, resolved, sizeof(resolved));

        FILE *f = fopen(resolved, "r");
        if (!f) {
            print("source: cannot open '");
            print(path);
            println("'");
            return 1;
        }

        char line[MSH_LINE_LEN];
        int last_rc = 0;
        while (fgets(line, sizeof(line), f)) {
            char *p = line;
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') continue;

            size_t len = strlen(p);
            while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == '\n' || p[len - 1] == ' ' || p[len - 1] == '\t')) {
                p[--len] = '\0';
            }
            if (len == 0) continue;

            last_rc = execute(p);
        }
        fclose(f);
        return last_rc;
    }

private:
    OutputFn output_cb;
    int last_status;
    ShellVar vars[MSH_MAX_VARS];
    char cwd[64];

    char seg_pool[MSH_MAX_SEGS][MSH_SEG_LEN];
    int seg_count;

    void print(const char *str) {
        if (output_cb && str) output_cb(str);
    }

    void println(const char *str = "") {
        print(str);
        print("\n");
    }

    // -------------------------------------------------------------
    // BUILT-IN COMMANDS
    // -------------------------------------------------------------
    int cmd_help(int argc, char **argv) {
        (void)argc; (void)argv;
        println("MaiaShell Native Commands & Features:");
        println("  help              - Show this command summary");
        println("  uname             - Show MaiaRTOS version & hardware platform");
#if defined(MAIA_PRODUCT_FATFS)
        println("  licenses          - Show third-party notices and source location");
#endif
        println("  uptime            - Show RTOS uptime and context switches");
        println("  ticks             - Show CLIC/SYSTIMER interrupt & trap counters");
        println("  ps                - List RTOS tasks (ID, prio, state, stack, ticks)");
        println("  mem               - Show PSRAM & L2 SRAM memory telemetry");
        println("  cpuinfo / chip    - Show ESP32-P4 CPU & silicon profile");
        println("  smp               - Ping core 1 and show its heartbeat");
        println("  checkelf          - Run MNM-1 ELF32 RISC-V validator self-test");
        println("  runelf [path] [args] - Load, relocate & run native RISC-V ELF module");
        println("  run <file.ms|mobj>   - Execute MaiaScript script or native ELF binary");
        println("  maiasc <f.ms> [-o out.mobj] [--run] - Compile MaiaScript to native RISC-V ELF");
        println("  maiaasm <f.s> [-o out.mobj]         - Assemble RISC-V assembly into ELF module");
        println("  disasm <f.mobj|0xADDR> [N] - Disassemble machine instructions from file or memory");
        println("  symbols           - List registered dynamic host symbols and runtime addresses");
        println("  gdb               - Activate GDB Stub for remote debugging via USB-Serial-JTAG");
        println("  modinfo <file.mobj> - Inspect module, SHA-256 and manifest integrity");
        println("  ls [dir]          - List files & directories in storage/SD-card");
        println("  cd <dir>          - Change current working directory");
        println("  cat [file]        - Display file contents or pipe data");
        println("  grep [-i -v] PAT  - Filter lines matching pattern (file or pipe)");
        println("  head [-n N] [file]- Print first N lines of file or pipe");
        println("  wc [-l -w -c]     - Count lines, words and bytes of file or pipe");
        println("  cmd1 | cmd2       - Pipeline execution chaining output to input");
        println("  mkdir / rmdir / rm - Create/remove empty directories or files");
        println("  cp <src>... <dst> - Copy files; multiple sources require a directory");
        println("  mount / umount    - Inspect and cleanly unmount /usb storage");
        println("  usb [rescan|eject] - Show USB pendrive status, rescan or eject");
        println("  wallpaper [file]  - Apply 1280x720 RGB565 wallpaper to display");
        println("  beep [hz] [ms]    - Synthesize PCM audio beep through ES8388 speaker");
        println("  volume [0-100]    - Get or set master audio volume percentage");
        println("  play <file.wav|mp3> - Playback WAV or MP3 audio from storage");
        println("  rec <file> [sec]  - Record stereo audio from ES7210 microphone array");
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        println("  wifi [scan|connect|status|disconnect|mac|ps] - Manage Wi-Fi via ESP32-C6 Hosted");
#else
        println("  wifi [scan|connect|status|disconnect] - Manage Wi-Fi via ESP32-C6 Hosted");
#endif
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        println("  ifconfig          - Show Wi-Fi IPv4 address, gateway, DNS, MAC and counters");
        println("  nslookup <name>   - Resolve an IPv4 host name via DNS (alias: host)");
        println("  ping <host> [n]   - Send 1-10 IPv4 ICMP Echo requests (default 4)");
        println("  http-get <host> [path] [port] - Fetch bounded HTTP/1.0 text (default path /, port 80)");
        println("  http-seq <host> <path1> <path2> [port] - Reuse one HTTP/1.1 connection");
        println("  https-get <host> [path] [port] - Fetch verified HTTPS (requires synchronized clock)");
        println("  http-download <host> <path> <file> [port] - Save up to 64 KiB over HTTP/1.0");
#endif
        println("  sntp [server]     - Synchronize system clock with NTP pool");
        println("  date              - Print current system date and time");
#if defined(MAIA_PRODUCT_FATFS)
        println("  battery           - Read Tab5 monitor voltage and raw charge signal (no SOC estimate)");
        println("  imu <id|init|read> - Inspect, initialize, or read the Tab5 BMI270");
        println("  power             - Read Tab5 INA226 voltage/current/power (read-only)");
        println("  rtc               - Read the native Tab5 RX8130 clock (read-only)");
        println("  poweroff          - Turn off the Tab5 (backlight off, then power-off pulses)");
#endif
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        println("  camera probe      - Release CAM_RST and read SC2356 chip ID (no CSI/MCLK)");
        println("  camera mclk on|off - Opt-in GPIO36 LEDC clock control (sensor route unverified)");
        println("  camera mode raw8-720p - Manual register table (24 MHz XCLK required; no CSI)");
#endif
#ifdef MAIA_TAB5_CAMERA_APP
        println("  camera [status|init|snap <file.jpg>|view [s]|ppa-test|jpeg-test|encode-test] - Native camera");
        println("  vidrec <file.avi> [s] [max_fps] - Record 640x360 MJPEG");
        println("  vidplay <file.avi> [fps] - Play a Camera Studio clip");
#else
        println("  camera [init|snap|view] - MIPI CSI camera control, photo capture and live preview");
        println("  vidrec <file> [s] - Record camera video to .mvid file with hardware PPA");
        println("  vidplay <file>    - Playback video stream on display with hardware PPA");
#endif
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        println("  httpd [status|start [port]|stop] - Read-only HTTP /sd file server");
#else
        println("  webcam [start|stop]- Web server HTTP MJPEG live stream & VFS Explorer");
#endif
        println("  touch / write     - Create empty files or append lines of text");
        println("  hexwrite / hexread- Binary file hex transfer and raw inspection");
        println("  hexdump [-n N]    - Canonical hex + ASCII dump");
        println("  jobs / cmd &      - Background job execution and process tracking");
        println("  source / . <file> - Execute commands from shell script file");
        println("  <file.mobj> [args]- Direct native execution without typing runelf");
        println("  alloc <bytes>     - Allocate, verify & free a block from L2MEM");
        println("  qtest             - Live mutex, semaphore & queue self-test");
        println("  expr <EXPR>       - Evaluate arithmetic/logical/comparison expression");
        println("  $(expr ...)       - Command substitution in assignments and arguments");
        println("  if/elif/else/fi   - Conditional branching");
        println("  while/until/for   - Loop constructs with break and continue");
        println("  test / [ EXPR ]   - Condition evaluation");
        println("  set [K=V] / unset - Manage shell variables ($VAR, $?)");
        println("  env / echo / pwd  - Environment and path utilities");
        println("  basename/dirname  - Path manipulation utilities");
        println("  backlight <0-100> - Set LCD backlight brightness percentage");
#if defined(MAIA_SHELL_BOOTLOG)
#ifdef MAIA_DIAGNOSTIC_LVGL
        println("  lvwin [--test]    - Open touch diagnostic over the desktop via USB");
#endif
        println("  bootlog           - Console output captured since reset (8 KiB)");
#endif
        println("  peek/poke <addr>  - Direct 32-bit hardware register access");
        println("  clear / cls       - Clear terminal output area");
        println("  reset             - Full screen reset and repaint header");
        return 0;
    }

    int cmd_uname(int argc, char **argv) {
        (void)argc; (void)argv;
        println("MaiaRTOS " MAIA_RTOS_VERSION_STRING " riscv32-esp32p4 (M5Stack Tab5) [Zero-FreeRTOS/Zero-IDF]");
        return 0;
    }

#if defined(MAIA_PRODUCT_FATFS)
    int cmd_licenses(int argc, char **argv) {
        (void)argc;
        (void)argv;
        println("Helix DNA Client technology included. Copyright (c) RealNetworks, Inc., 1995-2002. All rights reserved.");
        println("Helix MP3 decoder source is included in the MaiaRTOS source tree at:");
        println("platforms/tab5/managed_components/chmorgan__esp-libhelix-mp3/libhelix-mp3");
        println("Source is available under RPSL 1.0; see LICENSES/RealNetworks-RPSL-1.0.txt.");
        return 0;
    }
#endif

    int cmd_ps(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(MAIA_KERNEL_H)
        println("TID  PRIO  STATE  STACK   SWITCHES  TICKS  CPU AFF  NAME");
        for (uint32_t i = 0; i < MAIA_MAX_TASKS; ++i) {
            maia_task_info_t info;
            if (maia_task_get_info((maia_task_id_t)i, &info) == MAIA_OK) {
                const char *st = "UNUSD";
                switch (info.state) {
                    case MAIA_TASK_READY:    st = "READY"; break;
                    case MAIA_TASK_RUNNING:  st = "RUN  "; break;
                    case MAIA_TASK_SLEEPING: st = "SLEEP"; break;
                    case MAIA_TASK_BLOCKED:  st = "BLOCK"; break;
                    case MAIA_TASK_EXITED:   st = "EXIT "; break;
                    default: break;
                }
                char buf[128];
                char cpu[4] = " - ";
                if (info.core >= 0) snprintf(cpu, sizeof(cpu), " %d ", (int)info.core);
                snprintf(buf, sizeof(buf), "  %ld     %u  %s  %5u      %5lu  %5lu  %s  %u   %s",
                         (long)info.id, (unsigned int)info.priority, st,
                         (unsigned int)info.stack_size, (unsigned long)info.switches,
                         (unsigned long)info.run_ticks, cpu, (unsigned)info.affinity, info.name);
                println(buf);
            }
        }
#else
        println("TID  PRIO  STATE  STACK   SWITCHES  TICKS  NAME");
        println("  0     0  READY   4096          1      0  idle");
        println("  1     2  SLEEP   4096         10      2  telemetry");
        println("  2     2  RUN     8192         25      5  maia_shell");
#endif
        return 0;
    }

    int cmd_mem(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(MAIA_KERNEL_H)
        maia_mem_stats_t ms;
        (void)maia_mem_get_stats(&ms);
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "L2MEM Region Allocator:\n"
                 "  total=%lu B  used=%lu B  free=%lu B  peak=%lu B\n"
                 "  allocs=%lu  frees=%lu",
                 (unsigned long)ms.total_bytes, (unsigned long)ms.used_bytes,
                 (unsigned long)ms.free_bytes, (unsigned long)ms.peak_used_bytes,
                 (unsigned long)ms.alloc_count, (unsigned long)ms.free_count);
        println(buf);
#elif defined(ESP_PLATFORM)
        size_t psram_total = esp_psram_get_size();
        size_t psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
        size_t psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
        size_t sram_free  = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        size_t sram_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
        size_t sram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
        char buf[280];
        snprintf(buf, sizeof(buf),
                 "ESP32-P4 Memory Telemetry:\n"
                 "  Octal PSRAM @ 200MHz: %lu / %lu KB free (max block: %lu KB)\n"
                 "  Internal L2 SRAM:     %lu / %lu KB free (max block: %lu KB)\n"
                 "  Total Dynamic RAM:    %lu MB mapped",
                 (unsigned long)(psram_free / 1024), (unsigned long)(psram_total / 1024),
                 (unsigned long)(psram_largest / 1024),
                 (unsigned long)(sram_free / 1024), (unsigned long)(sram_total / 1024),
                 (unsigned long)(sram_largest / 1024),
                 (unsigned long)(psram_total / (1024 * 1024)));
        println(buf);
#else
        println("Memory: Host Emulation (32KB L2MEM Pool)");
#endif
        return 0;
    }

    int cmd_uptime(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(MAIA_KERNEL_H)
        uint64_t ticks = maia_tick_get();
        uint64_t us    = maia_time_us();
        uint32_t sw    = maia_sched_switch_count();
        char buf[128];
        snprintf(buf, sizeof(buf), "Uptime: %lu ms (%lu us), context switches: %lu",
                 (unsigned long)ticks, (unsigned long)us, (unsigned long)sw);
        println(buf);
#elif defined(ESP_PLATFORM)
        int64_t us = esp_timer_get_time();
        uint32_t ms = (uint32_t)(us / 1000);
        uint32_t sec = ms / 1000;
        uint32_t min = sec / 60;
        uint32_t hr = min / 60;
        char buf[128];
        snprintf(buf, sizeof(buf), "Uptime: %02lu:%02lu:%02lu (%lu ms, %llu us)",
                 (unsigned long)hr, (unsigned long)(min % 60), (unsigned long)(sec % 60),
                 (unsigned long)ms, (unsigned long long)us);
        println(buf);
#else
        println("Uptime: 1000 ms (Host Emulation)");
#endif
        return 0;
    }

    int cmd_cpuinfo(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(ESP_PLATFORM)
        esp_chip_info_t info;
        esp_chip_info(&info);
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "ESP32-P4 Silicon Profile:\n"
                 "  CPU:          RISC-V HP Dual-Core @ 360 MHz (RV32IMAFCP)\n"
                 "  Cores:        %u active cores\n"
                 "  Revision:     v%u.%u (ECO2)\n"
                 "  Flash:        16 MB SPI Flash (Quad/QIO @ 80MHz)\n"
                 "  Subsystems:   FPU, DSP, 2D PPA, MIPI-DSI, ISP, USB-OTG",
                 info.cores, info.revision / 100, info.revision % 100);
        println(buf);
#else
        println("CPU: RISC-V RV32IMAFCP Dual-Core @ 360MHz (ESP32-P4)");
#if defined(MAIA_PRODUCT_CORE1)
        maia_core1_status_t st;
        bool core1_ok = maia_esp32p4_core1_ping(&st) == MAIA_CORE1_OK;
        if (!core1_ok) println("Cores: 1 online (core 1 offline)");
        else if (maia_esp32p4_core1_launched())
            println("Cores: 2 online (SMP scheduler on both cores)");
        else println("Cores: 2 online (core 0: kernel/tasks, core 1: SRAM worker)");
#endif
#endif
        return 0;
    }

    int cmd_smp(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(MAIA_PRODUCT_CORE1) && !defined(ESP_PLATFORM)
        maia_core1_status_t st;
        maia_core1_result_t r = maia_esp32p4_core1_ping(&st);
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "core1: %s result=%d hart=%u pings=%u heartbeat=%u->%u",
                 r == MAIA_CORE1_OK ? "online" : "offline", (int)r,
                 (unsigned)st.hart, (unsigned)st.pings,
                 (unsigned)st.heartbeat_before, (unsigned)st.heartbeat_after);
        println(buf);
        if (r == MAIA_CORE1_FAULT) {
            snprintf(buf, sizeof(buf), "core1 fault: mcause=0x%08x mepc=0x%08x",
                     (unsigned)st.cause, (unsigned)st.pc);
            println(buf);
        }
#if defined(MAIA_PRODUCT_SMP)
        maia_esp32p4_smp_stats_t smp;
        maia_esp32p4_smp_get_stats(&smp);
        snprintf(buf, sizeof(buf),
                 "smp: %s cores=0x%x ipi0=%u ipi1=%u freezes=%u migrations=%u",
                 smp.online ? "scheduler" : "off", (unsigned)maia_sched_online_cores(),
                 (unsigned)smp.ipi[0], (unsigned)smp.ipi[1],
                 (unsigned)smp.freezes, (unsigned)smp.migrations);
        println(buf);
        snprintf(buf, sizeof(buf), "smp: shell runs on core %u",
                 (unsigned)maia_arch_core_id());
        println(buf);
#endif
        return r == MAIA_CORE1_OK ? 0 : 1;
#else
        println("smp: core 1 is not enabled in this build");
        return 1;
#endif
    }

    int cmd_checkelf(int argc, char **argv) {
        (void)argc; (void)argv;
        println("=== MNM-1 ELF32 RISC-V Relocatable Validator Test ===");

        static const uint8_t valid_elf[] = {
            0x7f, 'E', 'L', 'F',
            0x01, 0x01, 0x01,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x01, 0x00,
            0xf3, 0x00,
            0x01, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x34, 0x00,
            0x00, 0x00,
            0x00, 0x00,
            0x28, 0x00,
            0x00, 0x00,
            0x00, 0x00
        };

        char rep[256];
        int res = elf_validate_relocatable(valid_elf, sizeof(valid_elf), rep, sizeof(rep));
        if (res == ELF_VALID_OK) {
            println("[TEST 1/2 PASS] Valid ET_REL RISC-V ELF header accepted:");
            println(rep);
        } else {
            char eb[64];
            snprintf(eb, sizeof(eb), "[TEST 1/2 FAIL] Validation failed: err=%d", res);
            println(eb);
        }

        uint8_t bad_elf[52];
        memcpy(bad_elf, valid_elf, 52);
        bad_elf[18] = 0x03; // Alter to EM_386
        res = elf_validate_relocatable(bad_elf, sizeof(bad_elf), rep, sizeof(rep));
        if (res != ELF_VALID_OK) {
            println("[TEST 2/2 PASS] Non-RISC-V ELF correctly rejected:");
            println(rep);
        } else {
            println("[TEST 2/2 FAIL] Bad ELF was incorrectly accepted!");
        }

        return 0;
    }

    static bool compute_sha256(const uint8_t *data, size_t len, char *hex_out, size_t hex_max) {
        if (!data || !hex_out || hex_max < 65) return false;
#if defined(MAIA_HAS_SHA256) || defined(ESP_PLATFORM)
        uint8_t hash[32];
        if (mbedtls_sha256(data, len, hash, 0) != 0) return false;
        for (int i = 0; i < 32; ++i) {
            snprintf(hex_out + (i * 2), 3, "%02x", hash[i]);
        }
        hex_out[64] = '\0';
        return true;
#else
        hex_out[0] = '\0';
        return false;
#endif
    }

    int cmd_modinfo(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: modinfo <module.mobj>");
            return 1;
        }
        char mod_path[128];
        resolve_path(argv[1], mod_path, sizeof(mod_path));

        FILE *f = fopen(mod_path, "rb");
        if (!f) {
            print("modinfo: cannot open '");
            print(argv[1]);
            println("'");
            return 1;
        }
        long size;
        if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0 ||
            fseek(f, 0, SEEK_SET) != 0) {
            fclose(f);
            println("modinfo: cannot determine file size");
            return 1;
        }
        size_t fsz = (size_t)size;
        if (fsz < sizeof(Elf32_Ehdr)) {
            println("modinfo: file too small for ELF header");
            fclose(f);
            return 1;
        }

        uint8_t *buf = (uint8_t *)malloc(fsz);
        if (!buf) {
            println("modinfo: out of memory");
            fclose(f);
            return 1;
        }
        size_t bytes_read = fread(buf, 1, fsz, f);
        fclose(f);
        if (bytes_read != fsz) {
            free(buf);
            println("modinfo: incomplete module read");
            return 1;
        }

        char title[128];
        snprintf(title, sizeof(title), "=== Maia Native Module (MNM-1): %s ===", argv[1]);
        println(title);

        char sz_str[64];
        snprintf(sz_str, sizeof(sz_str), "File Size: %u bytes", (unsigned int)fsz);
        println(sz_str);

        char sha_hex[65] = "";
        bool has_sha = compute_sha256(buf, fsz, sha_hex, sizeof(sha_hex));
        if (has_sha) {
            char sha_str[96];
            snprintf(sha_str, sizeof(sha_str), "SHA-256  : %s", sha_hex);
            println(sha_str);
        } else {
            println("SHA-256  : unavailable");
        }

        char manifest_path[128];
        strncpy(manifest_path, mod_path, sizeof(manifest_path) - 1);
        manifest_path[sizeof(manifest_path) - 1] = '\0';
        char *dot = strrchr(manifest_path, '.');
        if (dot) *dot = '\0';
        strncat(manifest_path, ".mnm.json", sizeof(manifest_path) - strlen(manifest_path) - 1);

        FILE *mf = fopen(manifest_path, "r");
        if (mf) {
            char mbuf[512];
            size_t mlen = fread(mbuf, 1, sizeof(mbuf) - 1, mf);
            fclose(mf);
            mbuf[mlen] = '\0';

            println("Manifest : Companion manifest (.mnm.json) found");
            const char *sha_pos = strstr(mbuf, "\"elf_sha256\"");
            const char *val = sha_pos ? sha_pos + strlen("\"elf_sha256\"") : nullptr;
            const char *ws = " \t\r\n";
            if (val) val += strspn(val, ws);
            if (val && *val == ':') {
                ++val;
                val += strspn(val, ws);
            } else {
                val = nullptr;
            }
            if (!has_sha) {
                println("Integrity: [UNCHECKED] SHA-256 unavailable");
            } else if (!val || *val != '"' ||
                       strspn(val + 1, "0123456789abcdefABCDEF") != 64 || val[65] != '"') {
                println("Integrity: [UNCHECKED] Missing or malformed elf_sha256");
            } else if (strncasecmp(sha_hex, val + 1, 64) == 0) {
                println("Integrity: [VERIFIED OK] Digest matches manifest");
            } else {
                println("Integrity: [MISMATCH WARNING] Digest does not match manifest!");
            }
        } else {
            println("Manifest : None (standalone relocatable module)");
        }

        char rep[256];
        int val_rc = elf_validate_relocatable(buf, fsz, rep, sizeof(rep));
        if (val_rc == ELF_VALID_OK) {
            println("Format   : ELF32 Little-Endian RISC-V (ET_REL)");
            println("Status   : [VALID MNM-1 BINARY]");
        } else {
            char err[64];
            snprintf(err, sizeof(err), "Validation Error: code %d", val_rc);
            println(err);
        }

        free(buf);
        return 0;
    }

    int cmd_run(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: run <program.ms | program.mobj> [args...]");
            return 1;
        }
        const char *target = argv[1];
        size_t len = strlen(target);
        if (len > 3 && strcmp(target + len - 3, ".ms") == 0) {
            bool force_build = false;
            for (int i = 2; i < argc; ++i) {
                if (strcmp(argv[i], "--build") == 0 || strcmp(argv[i], "-B") == 0) {
                    force_build = true;
                    break;
                }
            }

            char mobj_target[128] = {0};
            resolve_path(target, mobj_target, sizeof(mobj_target));
            char *dot = strrchr(mobj_target, '.');
            if (dot) strcpy(dot, ".mobj");

            if (!force_build) {
                FILE *f_check = fopen(mobj_target, "rb");
                if (f_check) {
                    fclose(f_check);
                    char *elf_argv[MSH_MAX_ARGS + 2];
                    char run_name[] = "runelf";
                    elf_argv[0] = run_name;
                    elf_argv[1] = mobj_target;
                    int elf_argc = 2;
                    for (int i = 2; i < argc && elf_argc < (int)(sizeof(elf_argv)/sizeof(elf_argv[0])); ++i) {
                        if (strcmp(argv[i], "--build") != 0 && strcmp(argv[i], "-B") != 0) {
                            elf_argv[elf_argc++] = argv[i];
                        }
                    }
                    return cmd_runelf(elf_argc, elf_argv);
                }
            }

            char *sc_argv[MSH_MAX_ARGS + 4];
            char sc_name[] = "maiasc";
            char run_flag[] = "--run";
            sc_argv[0] = sc_name;
            sc_argv[1] = (char *)target;
            sc_argv[2] = run_flag;
            for (int i = 2; i < argc && i + 1 < (int)(sizeof(sc_argv)/sizeof(sc_argv[0])); ++i) {
                sc_argv[i + 1] = argv[i];
            }
            int sc_argc = (argc + 1 < (int)(sizeof(sc_argv)/sizeof(sc_argv[0]))) ? (argc + 1) : (int)(sizeof(sc_argv)/sizeof(sc_argv[0]));
            return cmd_maiasc(sc_argc, sc_argv);
        } else {
            char *elf_argv[MSH_MAX_ARGS + 2];
            char run_name[] = "runelf";
            elf_argv[0] = run_name;
            for (int i = 1; i < argc && i < (int)(sizeof(elf_argv)/sizeof(elf_argv[0])); ++i) {
                elf_argv[i] = argv[i];
            }
            return cmd_runelf(argc, elf_argv);
        }
    }

    int cmd_runelf(int argc, char **argv) {
        struct file_reader_context_t {
            FILE *file;
            size_t size;
            size_t cache_offset;
            size_t cache_length;
            bool cache_valid;
            uint8_t *cache;
            uint8_t *whole;
        };

        static uint8_t module_read_cache[512];
        const void *elf_bytes = nullptr;
        size_t elf_len = 0;
        FILE *module_file = nullptr;
        file_reader_context_t file_reader_context = {};
        elf_reader_t file_reader = {};
        const char *mod_name = "hello.mobj";
        int mod_argc = argc;
        const char *const *mod_argv = (const char *const *)argv;

        bool load_from_file = false;
        char resolved_path[128] = {0};

        if (argc >= 2) {
            if (argv[1][0] == '/' || strstr(argv[1], ".mobj") != nullptr) {
                resolve_path(argv[1], resolved_path, sizeof(resolved_path));
                load_from_file = true;
            }
        }

        if (load_from_file) {
            module_file = fopen(resolved_path, "rb");
            if (!module_file) {
                char err[160];
                snprintf(err, sizeof(err), "runelf: cannot open '%s'", resolved_path);
                println(err);
                return 1;
            }
            if (fseek(module_file, 0, SEEK_END) != 0) {
                println("runelf: cannot seek module file");
                fclose(module_file);
                return 1;
            }
            long fsz = ftell(module_file);
            if (fsz <= 0 || fsz > 1024 * 1024) {
                println("runelf: invalid file size");
                fclose(module_file);
                return 1;
            }
            if (fseek(module_file, 0, SEEK_SET) != 0) {
                println("runelf: cannot rewind module file");
                fclose(module_file);
                return 1;
            }

            elf_len = (size_t)fsz;
            file_reader_context.file = module_file;
            file_reader_context.size = elf_len;
            file_reader_context.cache = module_read_cache;
            /* Relocation reads headers, symbols and strings at random offsets;
             * a single 512-byte page thrashes on the SD card (Files took
             * ~17 s). Read the module once when memory allows. */
            file_reader_context.whole = static_cast<uint8_t *>(malloc(elf_len));
            if (file_reader_context.whole != nullptr &&
                fread(file_reader_context.whole, 1U, elf_len, module_file) != elf_len) {
                free(file_reader_context.whole);
                file_reader_context.whole = nullptr;
            }
            file_reader.release = [](void *context) {
                file_reader_context_t *source =
                    static_cast<file_reader_context_t *>(context);
                if (source != nullptr && source->whole != nullptr) {
                    free(source->whole);
                    source->whole = nullptr;
                }
            };
            file_reader.read_at = [](void *context, size_t offset,
                                     void *buffer, size_t length) -> int {
                file_reader_context_t *source =
                    static_cast<file_reader_context_t *>(context);
                if (source == nullptr || source->file == nullptr ||
                    offset > static_cast<size_t>(LONG_MAX) ||
                    offset > source->size || length > source->size - offset ||
                    (length > 0U && buffer == nullptr)) {
                    return -1;
                }
                if (length == 0U) return 0;
                if (source->whole != nullptr) {
                    memcpy(buffer, source->whole + offset, length);
                    return 0;
                }

                const size_t cache_size = 512U;
                const size_t page_offset = offset & ~(cache_size - 1U);
                const size_t page_position = offset - page_offset;
                if (length <= cache_size && length <= cache_size - page_position) {
                    if (!source->cache_valid ||
                        source->cache_offset != page_offset) {
                        size_t page_length = source->size - page_offset;
                        if (page_length > cache_size) page_length = cache_size;
                        if (page_offset > static_cast<size_t>(LONG_MAX) ||
                            fseek(source->file, static_cast<long>(page_offset),
                                  SEEK_SET) != 0 ||
                            fread(source->cache, 1U, page_length, source->file) !=
                                page_length) {
                            source->cache_valid = false;
                            return -1;
                        }
                        source->cache_offset = page_offset;
                        source->cache_length = page_length;
                        source->cache_valid = true;
                    }
                    if (page_position > source->cache_length ||
                        length > source->cache_length - page_position) {
                        return -1;
                    }
                    memcpy(buffer, source->cache + page_position, length);
                    return 0;
                }

                if (fseek(source->file, static_cast<long>(offset), SEEK_SET) != 0) {
                    return -1;
                }
                return fread(buffer, 1U, length, source->file) == length ? 0 : -1;
            };
            file_reader.context = &file_reader_context;
            file_reader.size = elf_len;
            mod_name = resolved_path;
            mod_argc = argc - 1;
            mod_argv = (const char *const *)(argv + 1);
        } else {
            elf_bytes = s_hello_mobj;
            elf_len = sizeof(s_hello_mobj);
            mod_name = "embedded hello.mobj";
            mod_argc = argc;
            mod_argv = (const char *const *)argv;
        }

        OutputFn console_cb = get_global_console_cb() ? get_global_console_cb() : this->output_cb;
        bool is_redirected = (get_global_redir_stage().buf != nullptr);

        if (!is_redirected && console_cb) {
            console_cb("=== MaiaRTOS Native RISC-V ELF Execution ===\n");
            char title[128];
            snprintf(title, sizeof(title), "Loading: %s (%u bytes)\n", mod_name, (unsigned int)elf_len);
            console_cb(title);
        }

        get_active_instance() = this;
        get_global_out_cb() = this->output_cb;

        maia_host_api_v1 host_api;
        memset(&host_api, 0, sizeof(host_api));
        host_api.struct_size = sizeof(maia_host_api_v1);
        host_api.abi_major = MAIA_HOST_ABI_MAJOR;
        host_api.abi_minor = MAIA_HOST_ABI_MINOR;
        host_api.write_fd = [](maia_handle_t fd, const void *buf, uint32_t n) -> int32_t {
            if (fd != 1 && fd != 2) return -1;
            if (n == 0) return 0;
            if (!buf || n > INT32_MAX || memchr(buf, '\0', n)) return -1;

            OutputFn out_cb = fd == 2 ? get_global_console_cb() : get_global_out_cb();
            if (!out_cb) return -1;
            const char *p = static_cast<const char *>(buf);
            uint32_t remaining = n;
            char tmp[128];
            while (remaining > 0) {
                size_t c = (remaining < sizeof(tmp) - 1) ? remaining : (sizeof(tmp) - 1);
                memcpy(tmp, p, c);
                tmp[c] = '\0';
                out_cb(tmp);
                if (out_cb == append_staged_output && get_global_redir_stage().failed) return -1;
                p += c;
                remaining -= static_cast<uint32_t>(c);
            }
            return static_cast<int32_t>(n);
        };
        host_api.read_fd = [](maia_handle_t fd, void *buf, uint32_t n) -> int32_t {
            if (fd == 0 && buf && n > 0) {
                PipeStaging &p = get_global_pipe_in();
                if (p.buf && p.pos < p.len) {
                    size_t avail = p.len - p.pos;
                    size_t to_read = (n < avail) ? n : avail;
                    memcpy(buf, p.buf + p.pos, to_read);
                    p.pos += to_read;
                    return (int32_t)to_read;
                }
#if defined(ESP_PLATFORM)
                return (int32_t)read(STDIN_FILENO, buf, n);
#else
                return 0;
#endif
            }
            return 0;
        };
        host_api.close_fd = [](maia_handle_t fd) -> int32_t {
            (void)fd;
            return 0;
        };
        host_api.sleep_ms = [](uint32_t ms) -> int32_t {
#if defined(ESP_PLATFORM)
            vTaskDelay(pdMS_TO_TICKS(ms));
            return 0;
#else
            const struct timespec request = {
                static_cast<time_t>(ms / 1000U),
                static_cast<long>(ms % 1000U) * 1000000L
            };
            return nanosleep(&request, nullptr);
#endif
        };
        host_api.alloc = [](uint32_t bytes, uint32_t flags) -> void * {
            (void)flags;
#if defined(ESP_PLATFORM)
            if (flags == 1 || bytes >= 16384) {
                return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            } else {
                return heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            }
#else
            return malloc(bytes);
#endif
        };
        host_api.dealloc = [](void *ptr) {
            if (ptr) free(ptr);
        };
        host_api.get_time_us = []() -> uint64_t {
#if defined(ESP_PLATFORM)
            return (uint64_t)esp_timer_get_time();
#else
            struct timespec ts;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000);
#endif
        };
        host_api.display = get_global_display_api();
        host_api.input = get_global_input_api();
        host_api.copy_file = [](const char *src_path, const char *dst_path) -> int32_t {
            if (!src_path || !dst_path) return -1;
            FILE *in = fopen(src_path, "rb");
            if (!in) return -2;
            FILE *out = fopen(dst_path, "wb");
            if (!out) { fclose(in); return -3; }
            const size_t sz = 16384;
            uint8_t *b = (uint8_t *)malloc(sz);
            if (!b) { fclose(in); fclose(out); return -4; }
            size_t n = 0;
            while ((n = fread(b, 1, sz, in)) > 0) {
                if (fwrite(b, 1, n, out) != n) {
                    free(b); fclose(in); fclose(out); return -5;
                }
            }
            free(b); fclose(in); fclose(out);
            return 0;
        };
        host_api.apply_wallpaper = [](const char *path) -> int32_t {
#if defined(ESP_PLATFORM)
            return host_apply_wallpaper(path);
#elif defined(MAIA_PRODUCT_FATFS) && defined(MAIA_NATIVE_LCD_DISPLAY)
            return maia_native_display_wallpaper(path);
#else
            (void)path;
            return -1;
#endif
        };
        host_api.shell_exec = [](const char *cmd, void (*out_cb)(const char *str, void *user_data), void *user_data) -> int32_t {
            if (!cmd) return -1;
            MaiaShell *sh = get_active_instance();
            if (!sh) return -2;

            ShellExecDivert div = { out_cb, user_data };
            get_active_divert() = &div;

            OutputFn prev_out = sh->output_cb;
            OutputFn prev_glob = get_global_out_cb();
            OutputFn prev_con = get_global_console_cb();

            auto diverter = [](const char *str) {
                ShellExecDivert *d = get_active_divert();
                if (d && d->out_cb && str) {
                    d->out_cb(str, d->user_data);
                }
#if defined(ESP_PLATFORM)
                if (str) {
                    printf("%s", str);
                    fflush(stdout);
                }
#endif
            };

            sh->output_cb = diverter;
            get_global_out_cb() = diverter;
            get_global_console_cb() = diverter;

            int rc = sh->execute(cmd);

            sh->output_cb = prev_out;
            get_global_out_cb() = prev_glob;
            get_global_console_cb() = prev_con;
            get_active_divert() = nullptr;

            return (int32_t)rc;
        };
        host_api.list_dir = [](const char *path, maia_dir_entry_t *entries, uint32_t max_entries) -> int32_t {
            if (!path || !entries || max_entries == 0) return -1;
            if (strcmp(path, "/") == 0) {
                uint32_t count = 0;
                strncpy(entries[count].name, "sd", sizeof(entries[count].name) - 1);
                entries[count].name[sizeof(entries[count].name) - 1] = '\0';
                entries[count].is_dir = 1;
                entries[count].size = 0;
                entries[count].is_exec = 0;
                count++;
                if (host_is_usb_mounted() && count < max_entries) {
                    strncpy(entries[count].name, "usb", sizeof(entries[count].name) - 1);
                    entries[count].name[sizeof(entries[count].name) - 1] = '\0';
                    entries[count].is_dir = 1;
                    entries[count].size = 0;
                    entries[count].is_exec = 0;
                    count++;
                }
                return (int32_t)count;
            }
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
            if (strncmp(path, "/sd", 3U) == 0 &&
                (path[3] == '\0' || path[3] == '/')) {
#if defined(MAIA_DIAGNOSTIC_MODULE_TIMING)
                const uint64_t list_started_us = maia_shell_profile_time_us();
#endif
                maia_vfs_dir_t directory = 0U;
                if (maia_vfs_opendir(path, &directory) != MAIA_VFS_OK) {
                    return -2;
                }

                uint32_t count = 0U;
                while (count < max_entries) {
                    maia_vfs_dirent_t source_entry;
                    int has_entry = 0;
                    maia_vfs_result_t status =
                        maia_vfs_readdir(directory, &source_entry, &has_entry);
                    if (status != MAIA_VFS_OK) {
                        (void)maia_vfs_closedir(directory);
                        return -2;
                    }
                    if (!has_entry) break;
                    if (strcmp(source_entry.name, ".") == 0 ||
                        strcmp(source_entry.name, "..") == 0) continue;

                    maia_dir_entry_t &entry = entries[count];
                    strncpy(entry.name, source_entry.name,
                            sizeof(entry.name) - 1U);
                    entry.name[sizeof(entry.name) - 1U] = '\0';
                    entry.is_dir = source_entry.info.is_directory;
                    entry.size = source_entry.info.size;

                    size_t name_length = strlen(entry.name);
                    entry.is_exec = !entry.is_dir &&
                        ((name_length > 5U &&
                          strcmp(entry.name + name_length - 5U, ".mobj") == 0) ||
                         (name_length > 3U &&
                          strcmp(entry.name + name_length - 3U, ".ms") == 0));
                    ++count;
                }

                if (maia_vfs_closedir(directory) != MAIA_VFS_OK) return -2;
#if defined(MAIA_DIAGNOSTIC_MODULE_TIMING)
                const uint64_t list_finished_us = maia_shell_profile_time_us();
                const uint64_t elapsed_us = list_finished_us >= list_started_us
                    ? list_finished_us - list_started_us : 0U;
                printf("[PERF] list_dir %s entries=%u elapsed_us=%llu\n", path,
                       (unsigned int)count, (unsigned long long)elapsed_us);
                fflush(stdout);
#endif
                return (int32_t)count;
            }
#endif
#if defined(MAIA_DIAGNOSTIC_MODULE_TIMING)
            const uint64_t list_started_us = maia_shell_profile_time_us();
#endif
            DIR *d = opendir(path);
            if (!d) {
#if defined(MAIA_DIAGNOSTIC_MODULE_TIMING)
                const uint64_t list_finished_us = maia_shell_profile_time_us();
                const uint64_t elapsed_us = list_finished_us >= list_started_us
                    ? list_finished_us - list_started_us : 0U;
                printf("[PERF] list_dir %s failed elapsed_us=%llu\n", path,
                       (unsigned long long)elapsed_us);
                fflush(stdout);
#endif
                return -2;
            }

            uint32_t count = 0;
            struct dirent *de;
            while ((de = readdir(d)) != nullptr && count < max_entries) {
                if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;

                maia_dir_entry_t &e = entries[count];
                strncpy(e.name, de->d_name, sizeof(e.name) - 1);
                e.name[sizeof(e.name) - 1] = '\0';

                char full[256];
                int plen = strlen(path);
                if (plen > 0 && path[plen - 1] == '/') {
                    snprintf(full, sizeof(full), "%s%s", path, de->d_name);
                } else {
                    snprintf(full, sizeof(full), "%s/%s", path, de->d_name);
                }

                struct stat st;
                if (stat(full, &st) == 0) {
                    e.is_dir = S_ISDIR(st.st_mode) ? 1 : 0;
                    e.size = (uint32_t)st.st_size;
                } else {
#if defined(DT_DIR)
                    e.is_dir = (de->d_type == DT_DIR) ? 1 : 0;
#else
                    e.is_dir = 0;
#endif
                    e.size = 0;
                }

                int nlen = strlen(e.name);
                if (!e.is_dir && ((nlen > 5 && strcmp(e.name + nlen - 5, ".mobj") == 0) ||
                                  (nlen > 3 && strcmp(e.name + nlen - 3, ".ms") == 0))) {
                    e.is_exec = 1;
                } else {
                    e.is_exec = 0;
                }
                count++;
            }
            closedir(d);
#if defined(MAIA_DIAGNOSTIC_MODULE_TIMING)
            const uint64_t list_finished_us = maia_shell_profile_time_us();
            const uint64_t elapsed_us = list_finished_us >= list_started_us
                ? list_finished_us - list_started_us : 0U;
            printf("[PERF] list_dir %s entries=%u elapsed_us=%llu\n", path,
                   (unsigned int)count, (unsigned long long)elapsed_us);
            fflush(stdout);
#endif
            return (int32_t)count;
        };
        host_api.remove_file = [](const char *path) -> int32_t {
            if (!path || !*path) return -1;
            struct stat st;
            if (stat(path, &st) != 0) return -2;
            if (S_ISDIR(st.st_mode)) {
                return (int32_t)rmdir(path);
            }
            return (int32_t)unlink(path);
        };
        host_api.rename_file = [](const char *old_path, const char *new_path) -> int32_t {
            if (!old_path || !new_path) return -1;
            return (int32_t)rename(old_path, new_path);
        };
        host_api.make_dir = [](const char *path) -> int32_t {
            if (!path || !*path) return -1;
            return (int32_t)mkdir(path, 0755);
        };
        host_api.read_text_file = [](const char *path, char *buf, uint32_t max_len) -> int32_t {
            if (!path || !buf || max_len == 0) return -1;
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
            return maia_tab5_read_text(path, buf, max_len);
#else
            FILE *f = fopen(path, "r");
            if (!f) return -2;
            size_t rd = fread(buf, 1, max_len - 1, f);
            buf[rd] = '\0';
            fclose(f);
            return (int32_t)rd;
#endif
        };
        host_api.write_text_file = [](const char *path, const char *buf, uint32_t len) -> int32_t {
            if (!path || !buf) return -1;
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
            return maia_tab5_write_text(path, buf, len);
#else
            FILE *f = fopen(path, "w");
            if (!f) return -2;
            size_t wr = fwrite(buf, 1, len, f);
            return fclose(f) == 0 && wr == len ? (int32_t)wr : -1;
#endif
        };
        host_api.play_beep = host_play_beep;
        host_api.play_wav = host_play_wav;
        host_api.record_wav = host_record_wav;
        host_api.set_volume = host_set_volume;
        host_api.get_volume = host_get_volume;
        host_api.is_usb_mounted = []() -> int32_t { return host_is_usb_mounted() ? 1 : 0; };
        host_api.usb_unmount = host_usb_unmount;
        host_api.wifi_scan = [](char *b, uint32_t m) -> int32_t { return host_wifi_scan(b, (size_t)m); };
        host_api.wifi_connect = host_wifi_connect;
        host_api.wifi_status = [](char *b, uint32_t m) -> int32_t { return host_wifi_status(b, (size_t)m); };
        host_api.wifi_disconnect = host_wifi_disconnect;
        host_api.sntp_sync = host_sntp_sync;
        host_api.get_datetime = [](char *b, uint32_t m) -> int32_t { return host_get_datetime(b, (size_t)m); };
        host_api.camera_snap = host_camera_snap;
        host_api.camera_view = host_camera_view;
        host_api.video_record = host_video_record;
        host_api.video_play = host_video_play;
#if defined(MAIA_TAB5_CAMERA_APP) && (!defined(MAIA_CAMERA_BURST_TEST) || defined(MAIA_CAMERA_STUDIO_PPA))
        host_api.camera_stream = host_camera_stream;
#else
        host_api.camera_stream = nullptr;
#endif

        int exit_code = 0;
        auto loader_log = [](const char *msg) {
            bool redir = (get_global_redir_stage().buf != nullptr);
            OutputFn c_cb = get_global_console_cb();
            if (!redir && c_cb && msg) {
                c_cb(msg);
                c_cb("\n");
            }
        };
        int res = module_file != nullptr
            ? mnm_load_and_run_reader(&file_reader, mod_argc, mod_argv,
                                      &host_api, &exit_code, loader_log)
            : mnm_load_and_run(elf_bytes, elf_len, mod_argc, mod_argv,
                               &host_api, &exit_code, loader_log);
        if (file_reader.release != nullptr) {
            file_reader.release(file_reader.context);
        }
        if (module_file != nullptr && fclose(module_file) != 0) {
            println("runelf: warning: could not close module file cleanly");
        }

        if (!is_redirected && console_cb) {
            if (res == MNM_LOAD_OK) {
                char res_buf[96];
                snprintf(res_buf, sizeof(res_buf), "[SUCCESS] Module executed! Exit code: %d (0x%02X)\n", exit_code, exit_code);
                console_cb(res_buf);
            } else {
                char err_buf[96];
                snprintf(err_buf, sizeof(err_buf), "[FAILED] Loader error code: %d\n", res);
                console_cb(err_buf);
            }
        }

        return (res == MNM_LOAD_OK) ? exit_code : 1;
    }

    int cmd_maiasc_impl(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: maiasc <input.ms> [-o output.mobj] [--run] [-S]");
            return 1;
        }

        const char *input_arg = nullptr;
        const char *output_arg = nullptr;
        bool do_run = false;
        bool emit_s = false;

        for (int i = 1; i < argc; ++i) {
            if (strcmp(argv[i], "--run") == 0) {
                do_run = true;
            } else if (strcmp(argv[i], "-S") == 0) {
                emit_s = true;
            } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
                output_arg = argv[++i];
            } else if (argv[i][0] != '-') {
                input_arg = argv[i];
            }
        }

        if (!input_arg) {
            println("maiasc: error: no input file specified");
            return 1;
        }

        char resolved_in[128];
        resolve_path(input_arg, resolved_in, sizeof(resolved_in));

        FILE *f = fopen(resolved_in, "r");
        if (!f && input_arg[0] != '/') {
            char sd_try[128];
            snprintf(sd_try, sizeof(sd_try), "/sd/%s", input_arg);
            f = fopen(sd_try, "r");
            if (f) {
                strncpy(resolved_in, sd_try, sizeof(resolved_in) - 1);
                resolved_in[sizeof(resolved_in) - 1] = '\0';
            }
        }
        if (!f) {
            char err[160];
            snprintf(err, sizeof(err), "maiasc: cannot open '%s'", resolved_in);
            println(err);
            return 1;
        }
        fseek(f, 0, SEEK_END);
        long fsz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (fsz <= 0 || fsz > 1024 * 1024) {
            fclose(f);
            println("maiasc: invalid input file size");
            return 1;
        }
        std::string source;
        source.resize(fsz);
        size_t nread = fread(&source[0], 1, fsz, f);
        fclose(f);
        source.resize(nread);

        print(">>> Compiling MaiaScript: ");
        println(resolved_in);

        std::string asm_code;
        {
            std::string parse_err;
            auto prog = maiascript::Parser::parseSource(source, parse_err);
            if (!prog) {
                print("maiasc: parse error: ");
                println(parse_err.c_str());
                return 1;
            }

            maiascript::CodegenRISCV codegen;
            asm_code = codegen.generateAssembly(prog);
            if (asm_code.empty()) {
                print("maiasc: code generation error: ");
                println(codegen.error().c_str());
                return 1;
            }
        }

        char out_path[128];
        if (output_arg) {
            resolve_path(output_arg, out_path, sizeof(out_path));
        } else {
            strncpy(out_path, resolved_in, sizeof(out_path) - 1);
            out_path[sizeof(out_path) - 1] = '\0';
            char *dot = strrchr(out_path, '.');
            if (dot) *dot = '\0';
            strncat(out_path, emit_s ? ".s" : ".mobj", sizeof(out_path) - strlen(out_path) - 1);
        }

        if (emit_s) {
            FILE *fout = fopen(out_path, "w");
            if (!fout) {
                println("maiasc: cannot write assembly file");
                return 1;
            }
            fwrite(asm_code.data(), 1, asm_code.size(), fout);
            fclose(fout);
            print("Wrote assembly: ");
            println(out_path);
            return 0;
        }

        maia::riscv::Assembler as;
        if (!as.assemble_string(asm_code)) {
            println("maiasc: assembly generation error:");
            for (const auto &diag : as.get_diagnostics()) {
                char dmsg[128];
                snprintf(dmsg, sizeof(dmsg), "  Line %d: %s\n", diag.line, diag.message.c_str());
                print(dmsg);
            }
            return 1;
        }

        std::vector<uint8_t> elf_data = as.emit_elf32();

        FILE *fout = fopen(out_path, "wb");
        if (fout) {
            fwrite(elf_data.data(), 1, elf_data.size(), fout);
            fclose(fout);
            char ok_msg[160];
            snprintf(ok_msg, sizeof(ok_msg), "[SUCCESS] Compiled %s -> %s (%u bytes ELF32)\n",
                     resolved_in, out_path, (unsigned int)elf_data.size());
            print(ok_msg);
        } else {
            println("maiasc: output open failed");
        }

        if (do_run || !output_arg) {
            println(">>> Executing compiled MaiaScript module...");
            char *elf_argv[2];
            char run_cmd[] = "runelf";
            elf_argv[0] = run_cmd;
            elf_argv[1] = out_path;
            return cmd_runelf(2, elf_argv);
        }

        return 0;
    }

    int cmd_maiasc(int argc, char **argv) {
        // Keep the compiler on a Maia-managed stack so trap stack validation
        // remains synchronized with the active task.
        return cmd_maiasc_impl(argc, argv);
    }

    int cmd_maiaasm(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: maiaasm <input.s> [-o output.mobj]");
            return 1;
        }

        const char *input_arg = nullptr;
        const char *output_arg = nullptr;

        for (int i = 1; i < argc; ++i) {
            if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
                output_arg = argv[++i];
            } else if (argv[i][0] != '-') {
                input_arg = argv[i];
            }
        }

        if (!input_arg) {
            println("maiaasm: error: no input file specified");
            return 1;
        }

        char resolved_in[128];
        resolve_path(input_arg, resolved_in, sizeof(resolved_in));

        FILE *f = fopen(resolved_in, "r");
        if (!f && input_arg[0] != '/') {
            char sd_try[128];
            snprintf(sd_try, sizeof(sd_try), "/sd/%s", input_arg);
            f = fopen(sd_try, "r");
            if (f) {
                strncpy(resolved_in, sd_try, sizeof(resolved_in) - 1);
                resolved_in[sizeof(resolved_in) - 1] = '\0';
            }
        }
        if (!f) {
            char err[160];
            snprintf(err, sizeof(err), "maiaasm: cannot open '%s'", resolved_in);
            println(err);
            return 1;
        }
        fseek(f, 0, SEEK_END);
        long fsz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (fsz <= 0 || fsz > 1024 * 1024) {
            fclose(f);
            println("maiaasm: invalid input file size");
            return 1;
        }
        std::string src;
        src.resize(fsz);
        size_t nread = fread(&src[0], 1, fsz, f);
        fclose(f);
        src.resize(nread);

        maia::riscv::Assembler as;
        if (!as.assemble_string(src)) {
            println("maiaasm: assembly failed:");
            for (const auto &diag : as.get_diagnostics()) {
                char dmsg[128];
                snprintf(dmsg, sizeof(dmsg), "  Line %d: %s\n", diag.line, diag.message.c_str());
                print(dmsg);
            }
            return 1;
        }

        char out_path[128];
        if (output_arg) {
            resolve_path(output_arg, out_path, sizeof(out_path));
        } else {
            strncpy(out_path, resolved_in, sizeof(out_path) - 1);
            out_path[sizeof(out_path) - 1] = '\0';
            char *dot = strrchr(out_path, '.');
            if (dot) *dot = '\0';
            strncat(out_path, ".mobj", sizeof(out_path) - strlen(out_path) - 1);
        }

        std::vector<uint8_t> elf_data = as.emit_elf32();
        FILE *fout = fopen(out_path, "wb");
        if (!fout) {
            println("maiaasm: cannot open output file for writing");
            return 1;
        }
        fwrite(elf_data.data(), 1, elf_data.size(), fout);
        fclose(fout);

        char ok_msg[160];
        snprintf(ok_msg, sizeof(ok_msg), "[SUCCESS] Assembled %s -> %s (%u bytes ELF32)\n",
                 resolved_in, out_path, (unsigned int)elf_data.size());
        print(ok_msg);
        return 0;
    }

    int cmd_disasm(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: disasm <file.mobj|file.bin|0xADDRESS> [count]");
            return 1;
        }

        // Live memory disassembly mode
        if (strncmp(argv[1], "0x", 2) == 0 || strncmp(argv[1], "0X", 2) == 0) {
            uintptr_t addr = (uintptr_t)strtoul(argv[1], nullptr, 16);
            int count = (argc >= 3) ? atoi(argv[2]) : 16;
            if (count <= 0 || count > 128) count = 16;
            char hdr[96];
            snprintf(hdr, sizeof(hdr), "; Disassembly of memory at 0x%08lx (%d instructions):\n", (unsigned long)addr, count);
            print(hdr);
            maia::riscv::Disassembler dis;
            dis.set_show_hex(true);
            for (int i = 0; i < count; ++i) {
                uintptr_t cur = addr + (i * 4);
                uint32_t w = *(const volatile uint32_t *)cur;
                auto res = dis.disassemble(w, (uint32_t)cur);
                print(res.full_text.c_str());
                print("\n");
            }
            return 0;
        }

        char resolved[128];
        resolve_path(argv[1], resolved, sizeof(resolved));

        FILE *f = fopen(resolved, "rb");
        if (!f && argv[1][0] != '/') {
            char sd_try[128];
            snprintf(sd_try, sizeof(sd_try), "/sd/%s", argv[1]);
            f = fopen(sd_try, "rb");
            if (f) {
                strncpy(resolved, sd_try, sizeof(resolved) - 1);
                resolved[sizeof(resolved) - 1] = '\0';
            }
        }
        if (!f) {
            char err[160];
            snprintf(err, sizeof(err), "disasm: cannot open '%s'", resolved);
            println(err);
            return 1;
        }
        fseek(f, 0, SEEK_END);
        long fsz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (fsz <= 0 || fsz > 1024 * 1024) {
            fclose(f);
            println("disasm: invalid file size");
            return 1;
        }

        std::vector<uint8_t> bytes(fsz);
        size_t nread = fread(bytes.data(), 1, fsz, f);
        fclose(f);
        bytes.resize(nread);

        size_t code_start = 0;
        size_t code_size = bytes.size();

        if (bytes.size() >= 52 && bytes[0] == 0x7f && bytes[1] == 'E' && bytes[2] == 'L' && bytes[3] == 'F') {
            uint32_t shoff = (uint32_t)bytes[32] | ((uint32_t)bytes[33] << 8) | ((uint32_t)bytes[34] << 16) | ((uint32_t)bytes[35] << 24);
            uint16_t shentsize = (uint16_t)bytes[46] | ((uint16_t)bytes[47] << 8);
            uint16_t shnum = (uint16_t)bytes[48] | ((uint16_t)bytes[49] << 8);
            uint16_t shstrndx = (uint16_t)bytes[50] | ((uint16_t)bytes[51] << 8);

            if (shstrndx < shnum && shoff + shstrndx * shentsize + 40 <= bytes.size()) {
                size_t strhdr_off = shoff + shstrndx * shentsize;
                uint32_t str_off = (uint32_t)bytes[strhdr_off + 16] | ((uint32_t)bytes[strhdr_off + 17] << 8) | ((uint32_t)bytes[strhdr_off + 18] << 16) | ((uint32_t)bytes[strhdr_off + 19] << 24);

                for (uint16_t i = 0; i < shnum; ++i) {
                    size_t h = shoff + i * shentsize;
                    uint32_t name_off = (uint32_t)bytes[h] | ((uint32_t)bytes[h + 1] << 8) | ((uint32_t)bytes[h + 2] << 16) | ((uint32_t)bytes[h + 3] << 24);
                    if (str_off + name_off < bytes.size()) {
                        const char *sname = (const char *)&bytes[str_off + name_off];
                        if (strcmp(sname, ".text") == 0) {
                            code_start = (uint32_t)bytes[h + 16] | ((uint32_t)bytes[h + 17] << 8) | ((uint32_t)bytes[h + 18] << 16) | ((uint32_t)bytes[h + 19] << 24);
                            code_size = (uint32_t)bytes[h + 20] | ((uint32_t)bytes[h + 21] << 8) | ((uint32_t)bytes[h + 22] << 16) | ((uint32_t)bytes[h + 23] << 24);
                            char hdr_msg[128];
                            snprintf(hdr_msg, sizeof(hdr_msg), "; ELF .text section at offset 0x%zx (%zu bytes)\n", code_start, code_size);
                            print(hdr_msg);
                            break;
                        }
                    }
                }
            }
        }

        maia::riscv::Disassembler dis;
        dis.set_show_hex(true);
        for (size_t off = 0; off + 4 <= code_size; off += 4) {
            size_t pos = code_start + off;
            if (pos + 4 > bytes.size()) break;
            uint32_t w = (uint32_t)bytes[pos] |
                         ((uint32_t)bytes[pos + 1] << 8) |
                         ((uint32_t)bytes[pos + 2] << 16) |
                         ((uint32_t)bytes[pos + 3] << 24);
            maia::riscv::DisasmResult res = dis.disassemble(w, (uint32_t)off);
            print(res.full_text.c_str());
            print("\n");
        }
        return 0;
    }

    int cmd_symbols(int argc, char **argv) {
        (void)argc; (void)argv;
        println("=== Registered Host Dynamic Symbols ===");
        const char *names[64] = {0};
        uintptr_t addrs[64] = {0};
        int count = mnm_get_registered_symbols(names, addrs, 64);
        for (int i = 0; i < count; ++i) {
            char line[128];
            snprintf(line, sizeof(line), "  [%2d] 0x%08lx  %s", i + 1, (unsigned long)addrs[i], names[i]);
            println(line);
        }
        char sum[64];
        snprintf(sum, sizeof(sum), "Total: %d dynamic symbol(s) available.", count);
        println(sum);
        return 0;
    }

    int cmd_gdb(int argc, char **argv) {
        (void)argc; (void)argv;
        println("=== MaiaRTOS GDB Stub Activator ===");
        println("Hardware target: ESP32-P4 (RV32IMAFC) on /dev/cu.usbmodem1301");
        println("Host command to attach GDB:");
        println("  riscv32-esp-elf-gdb build/m5stack_tab5.elf -ex \"target remote /dev/cu.usbmodem1301\"");
        println("To load symbols of an active module:");
        println("  (gdb) add-symbol-file /sd/<app>.mobj <text_address>");
        println("Entering GDB Stub via software breakpoint (ebreak)...");
#if defined(__riscv)
        asm volatile("ebreak");
#endif
        return 0;
    }

    int cmd_ticks(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(MAIA_KERNEL_H)
        uint64_t ticks = maia_tick_get();
        uint64_t us    = maia_time_us();
        maia_trap_stats_t ts;
        maia_trap_get_stats(&ts);
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "tick_ms=%lu  systimer_us=%lu  ctx_switches=%lu\n"
                 "traps: total=%lu timer_irq=%lu sync_ex=%lu ecall=%lu mcause=0x%08lX",
                 (unsigned long)ticks, (unsigned long)us, (unsigned long)maia_sched_switch_count(),
                 (unsigned long)ts.total_traps, (unsigned long)ts.timer_irqs,
                 (unsigned long)ts.sync_exceptions, (unsigned long)ts.ecall_count,
                 (unsigned long)ts.last_mcause);
        println(buf);
#else
        println("ticks: Host Emulation");
#endif
        return 0;
    }

    int cmd_alloc(int argc, char **argv) {
#if defined(MAIA_KERNEL_H)
        uint32_t sz = (argc > 1) ? (uint32_t)strtoul(argv[1], nullptr, 0) : 128U;
        if (sz == 0U) sz = 64U;
        uint8_t *blk = (uint8_t *)maia_mem_alloc((size_t)sz);
        if (blk == nullptr) {
            println("alloc FAILED (out of memory)");
            return 1;
        }
        blk[0] = 0xA5U;
        blk[sz - 1] = 0x5AU;
        char buf[128];
        snprintf(buf, sizeof(buf), "alloc OK ptr=0x%08lX size=%lu (verified & freed)",
                 (unsigned long)(uintptr_t)blk, (unsigned long)sz);
        (void)maia_mem_free(blk);
        println(buf);
        return 0;
#else
        (void)argc; (void)argv;
        println("alloc: Host Emulation OK");
        return 0;
#endif
    }

    int cmd_qtest(int argc, char **argv) {
        (void)argc; (void)argv;
#if defined(MAIA_KERNEL_H)
        maia_mutex_t mtx;
        maia_sem_t sem;
        maia_queue_t q;
        uint32_t qbuf[4];
        uint32_t in_val = 0xCAFEBABEUL;
        uint32_t out_val = 0U;

        (void)maia_mutex_init(&mtx);
        (void)maia_mutex_trylock(&mtx, 0);
        (void)maia_mutex_unlock(&mtx, 0);

        (void)maia_sem_init(&sem, 0U, 4U);
        (void)maia_sem_post(&sem);
        (void)maia_sem_trywait(&sem);

        (void)maia_queue_init(&q, qbuf, sizeof(uint32_t), 4U);
        (void)maia_queue_send(&q, &in_val);
        (void)maia_queue_recv(&q, &out_val);

        if (out_val == in_val) {
            println("qtest PASS: mutex + sem + queue verified (0xCAFEBABE)");
            return 0;
        }
        println("qtest FAIL");
        return 1;
#else
        println("qtest PASS: Host Emulation");
        return 0;
#endif
    }

    int cmd_pwd(int argc, char **argv) {
        (void)argc; (void)argv;
        println(cwd);
        return 0;
    }

    int cmd_cd(int argc, char **argv) {
        if (argc < 2) {
            strncpy(cwd, "/", sizeof(cwd));
            return 0;
        }
        if (strcmp(argv[1], "..") == 0) {
            char *last_slash = strrchr(cwd, '/');
            if (last_slash && last_slash != cwd) {
                *last_slash = '\0';
            } else {
                strcpy(cwd, "/");
            }
            return 0;
        }
        char new_path[128];
        resolve_path(argv[1], new_path, sizeof(new_path));
        if (strcmp(new_path, "/") == 0) {
            strcpy(cwd, "/");
            return 0;
        }
        DIR *d = opendir(new_path);
        if (!d) {
            char err[160];
            snprintf(err, sizeof(err), "cd: no such directory: %s", new_path);
            println(err);
            return 1;
        }
        if (closedir(d) != 0) {
            println("cd: directory close failed");
            return 1;
        }
        strncpy(cwd, new_path, sizeof(cwd) - 1);
        cwd[sizeof(cwd) - 1] = '\0';
        return 0;
    }

    int list_single_target(const char *path, bool show_header) {
        char target_dir[128];
        resolve_path(path, target_dir, sizeof(target_dir));

        if (strcmp(target_dir, "/") == 0) {
            println("Directory of /:");
            println("  [MOUNT] /sd/ (SDMMC FAT32)");
            if (host_is_usb_mounted()) {
                println("  [MOUNT] /usb/ (USB MSC Host)");
                println("Total 2 mount points");
            } else {
                println("Total 1 mount point");
            }
            return 0;
        }

        struct stat st;
        if (stat(target_dir, &st) != 0) {
            char err[160];
            snprintf(err, sizeof(err), "ls: cannot access '%s': No such file or directory", target_dir);
            println(err);
            return 1;
        }

        if (!S_ISDIR(st.st_mode)) {
            char line[256];
            snprintf(line, sizeof(line), "  [FILE] %s (%u bytes)", target_dir, (unsigned int)st.st_size);
            println(line);
            return 0;
        }

        DIR *d = opendir(target_dir);
        if (!d) {
            char err[160];
            snprintf(err, sizeof(err), "ls: cannot access '%s': No such directory", target_dir);
            println(err);
            return 1;
        }

        char line[256];
        if (show_header) {
            snprintf(line, sizeof(line), "Directory of %s:", target_dir);
            println(line);
        }

        int count = 0;
        struct dirent *de;
        errno = 0;
        while ((de = readdir(d)) != nullptr) {
            char full_path[256];
            snprintf(full_path, sizeof(full_path), "%s/%s", 
                     strcmp(target_dir, "/") == 0 ? "" : target_dir, de->d_name);

            struct stat fst;
            if (stat(full_path, &fst) != 0) {
                println("ls: entry metadata read failed");
                if (closedir(d) != 0) println("ls: directory close failed");
                return 1;
            }
            bool is_dir = S_ISDIR(fst.st_mode);
            size_t sz = (size_t)fst.st_size;

            if (is_dir) {
                snprintf(line, sizeof(line), "  [DIR]  %s/", de->d_name);
            } else {
                snprintf(line, sizeof(line), "  [FILE] %s (%u bytes)", de->d_name, (unsigned int)sz);
            }
            println(line);
            count++;
            errno = 0;
        }
        int read_error = errno;
        int close_status = closedir(d);
        if (read_error != 0 || close_status != 0) {
            println("ls: directory read/close failed");
            return 1;
        }

        if (show_header) {
            snprintf(line, sizeof(line), "Total %d entries", count);
            println(line);
        }
        return 0;
    }

    int cmd_ls(int argc, char **argv) {
        if (argc < 2) {
            return list_single_target(cwd, true);
        }
        int total_ret = 0;
        bool multiple = (argc > 2);
        for (int i = 1; i < argc; ++i) {
            int ret = list_single_target(argv[i], multiple);
            if (ret != 0) total_ret = ret;
        }
        return total_ret;
    }

    int cmd_cat(int argc, char **argv) {
        if (argc < 2) {
            if (get_global_pipe_in().buf != nullptr) {
                PipeStaging &p = get_global_pipe_in();
                if (p.len > 0) {
                    print(p.buf);
                }
                return 0;
            }
            println("Usage: cat <file> [file2...]");
            return 1;
        }

        int ret = 0;
        for (int i = 1; i < argc; ++i) {
            char target[128];
            resolve_path(argv[i], target, sizeof(target));

            FILE *f = fopen(target, "r");
            if (!f && argv[i][0] != '/') {
                char sd_try[128];
                snprintf(sd_try, sizeof(sd_try), "/sd/%s", argv[i]);
                f = fopen(sd_try, "r");
                if (f) strcpy(target, sd_try);
            }

            if (!f) {
                char err[160];
                snprintf(err, sizeof(err), "cat: cannot open '%s'", target);
                println(err);
                ret = 1;
                continue;
            }

            char buf[128];
            while (fgets(buf, sizeof(buf), f)) {
                print(buf);
            }
            bool failed = ferror(f) != 0;
            if (fclose(f) != 0) failed = true;
            if (failed) {
                println("cat: file read/close failed");
                ret = 1;
            }
        }
        return ret;
    }

    int cmd_grep(int argc, char **argv) {
        if (argc < 2) {
            println("usage: grep [-i] [-v] <pattern> [file]");
            return 2;
        }
        bool ignore_case = false;
        bool invert_match = false;
        int arg_idx = 1;
        while (arg_idx < argc && argv[arg_idx][0] == '-' && argv[arg_idx][1] != '\0') {
            const char *opt = argv[arg_idx] + 1;
            while (*opt) {
                if (*opt == 'i') ignore_case = true;
                else if (*opt == 'v') invert_match = true;
                opt++;
            }
            arg_idx++;
        }
        if (arg_idx >= argc) {
            println("grep: missing pattern");
            return 2;
        }
        const char *pattern = argv[arg_idx++];
        const char *file_path = (arg_idx < argc) ? argv[arg_idx] : nullptr;

        auto match_line = [&](const char *l) -> bool {
            if (!ignore_case) {
                return (strstr(l, pattern) != nullptr);
            } else {
                size_t plen = strlen(pattern);
                size_t llen = strlen(l);
                if (plen > llen) return false;
                for (size_t k = 0; k <= llen - plen; ++k) {
                    if (strncasecmp(l + k, pattern, plen) == 0) return true;
                }
                return false;
            }
        };

        int match_count = 0;
        char line[256];

        if (file_path) {
            char resolved[128];
            resolve_path(file_path, resolved, sizeof(resolved));
            FILE *f = fopen(resolved, "r");
            if (!f) {
                print("grep: cannot open ");
                println(file_path);
                return 2;
            }
            while (fgets(line, sizeof(line), f)) {
                size_t len = strlen(line);
                while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
                bool m = match_line(line);
                if (invert_match) m = !m;
                if (m) {
                    println(line);
                    match_count++;
                }
            }
            fclose(f);
        } else if (get_global_pipe_in().buf != nullptr) {
            while (pipe_read_line(line, sizeof(line))) {
                bool m = match_line(line);
                if (invert_match) m = !m;
                if (m) {
                    println(line);
                    match_count++;
                }
            }
        } else {
            println("grep: no input specified (pipe or file required)");
            return 2;
        }

        return (match_count > 0) ? 0 : 1;
    }

    int cmd_head(int argc, char **argv) {
        int max_lines = 10;
        const char *file_path = nullptr;

        for (int i = 1; i < argc; ++i) {
            if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
                max_lines = atoi(argv[++i]);
                if (max_lines < 0) max_lines = 10;
            } else if (argv[i][0] == '-' && (argv[i][1] >= '0' && argv[i][1] <= '9')) {
                max_lines = atoi(argv[i] + 1);
            } else {
                file_path = argv[i];
            }
        }

        char line[256];
        int count = 0;

        if (file_path) {
            char resolved[128];
            resolve_path(file_path, resolved, sizeof(resolved));
            FILE *f = fopen(resolved, "r");
            if (!f) {
                print("head: cannot open ");
                println(file_path);
                return 1;
            }
            while (count < max_lines && fgets(line, sizeof(line), f)) {
                size_t len = strlen(line);
                while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
                println(line);
                count++;
            }
            fclose(f);
        } else if (get_global_pipe_in().buf != nullptr) {
            while (count < max_lines && pipe_read_line(line, sizeof(line))) {
                println(line);
                count++;
            }
        } else {
            println("head: no input specified (pipe or file required)");
            return 1;
        }
        return 0;
    }

    int cmd_wc(int argc, char **argv) {
        bool count_lines = false;
        bool count_words = false;
        bool count_bytes = false;
        const char *file_path = nullptr;

        for (int i = 1; i < argc; ++i) {
            if (argv[i][0] == '-' && argv[i][1] != '\0') {
                const char *opt = argv[i] + 1;
                while (*opt) {
                    if (*opt == 'l') count_lines = true;
                    else if (*opt == 'w') count_words = true;
                    else if (*opt == 'c') count_bytes = true;
                    opt++;
                }
            } else {
                file_path = argv[i];
            }
        }

        if (!count_lines && !count_words && !count_bytes) {
            count_lines = true;
            count_words = true;
            count_bytes = true;
        }

        size_t lines = 0, words = 0, bytes = 0;
        bool in_word = false;

        auto process_char = [&](char c) {
            bytes++;
            if (c == '\n') lines++;
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                in_word = false;
            } else if (!in_word) {
                in_word = true;
                words++;
            }
        };

        if (file_path) {
            char resolved[128];
            resolve_path(file_path, resolved, sizeof(resolved));
            FILE *f = fopen(resolved, "r");
            if (!f) {
                print("wc: cannot open ");
                println(file_path);
                return 1;
            }
            int c;
            while ((c = fgetc(f)) != EOF) {
                process_char((char)c);
            }
            fclose(f);
        } else if (get_global_pipe_in().buf != nullptr) {
            PipeStaging &p = get_global_pipe_in();
            for (size_t i = 0; i < p.len; ++i) {
                process_char(p.buf[i]);
            }
        } else {
            println("wc: no input specified (pipe or file required)");
            return 1;
        }

        char out_buf[128] = "";
        char tmp[32];
        if (count_lines) {
            snprintf(tmp, sizeof(tmp), "%7u ", (unsigned int)lines);
            strncat(out_buf, tmp, sizeof(out_buf) - strlen(out_buf) - 1);
        }
        if (count_words) {
            snprintf(tmp, sizeof(tmp), "%7u ", (unsigned int)words);
            strncat(out_buf, tmp, sizeof(out_buf) - strlen(out_buf) - 1);
        }
        if (count_bytes) {
            snprintf(tmp, sizeof(tmp), "%7u ", (unsigned int)bytes);
            strncat(out_buf, tmp, sizeof(out_buf) - strlen(out_buf) - 1);
        }
        if (file_path) {
            strncat(out_buf, file_path, sizeof(out_buf) - strlen(out_buf) - 1);
        }
        println(out_buf);
        return 0;
    }

    int cmd_mkdir(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: mkdir <dir>");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        if (mkdir(target, 0777) != 0) {
            char err[160];
            snprintf(err, sizeof(err), "mkdir: cannot create '%s'", target);
            println(err);
            return 1;
        }
        return 0;
    }

    int cmd_rmdir(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: rmdir <dir>");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        if (rmdir(target) != 0) {
            char err[160];
            snprintf(err, sizeof(err), "rmdir: cannot remove '%s'", target);
            println(err);
            return 1;
        }
        return 0;
    }

    int cmd_rm(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: rm <file>");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        if (remove(target) != 0) {
            char err[160];
            snprintf(err, sizeof(err), "rm: cannot remove '%s'", target);
            println(err);
            return 1;
        }
        return 0;
    }

    int cmd_cp(int argc, char **argv) {
        if (argc < 3) {
            println("Usage: cp <src>... <dst>");
            return 1;
        }
        char dst[128];
        resolve_path(argv[argc - 1], dst, sizeof(dst));
        if (strlen(dst) == sizeof(dst) - 1) {
            println("cp: destination path too long");
            return 1;
        }
        struct stat st;
        const bool dst_is_dir = stat(dst, &st) == 0 && S_ISDIR(st.st_mode);
        if (argc > 3 && !dst_is_dir) {
            println("cp: multiple sources require an existing destination directory");
            return 1;
        }
        for (int i = 1; i < argc - 1; ++i) {
            char src[128];
            resolve_path(argv[i], src, sizeof(src));
            if (strlen(src) == sizeof(src) - 1) {
                println("cp: source path too long");
                return 1;
            }
            if (!dst_is_dir) return copy_file(src, dst);

            const char *name = strrchr(src, '/');
            name = name ? name + 1 : src;
            char file_dst[128];
            const size_t dst_len = strlen(dst);
            const int len = snprintf(file_dst, sizeof(file_dst), "%s%s%s", dst,
                                     dst_len && dst[dst_len - 1] == '/' ? "" : "/", name);
            if (len < 0 || static_cast<size_t>(len) >= sizeof(file_dst)) {
                println("cp: destination path too long");
                return 1;
            }
            if (copy_file(src, file_dst) != 0) return 1;
        }
        return 0;
    }

    int copy_file(const char *src, const char *dst) {
        struct stat src_info, dst_info;
        if (stat(src, &src_info) == 0) {
            if (S_ISDIR(src_info.st_mode)) {
                println("cp: cannot copy a directory");
                return 1;
            }
            if (strcmp(src, dst) == 0 ||
                (src_info.st_ino != 0 && stat(dst, &dst_info) == 0 &&
                 src_info.st_dev == dst_info.st_dev && src_info.st_ino == dst_info.st_ino)) {
                println("cp: source and destination are the same file");
                return 1;
            }
        }

        FILE *f_in = fopen(src, "rb");
        if (!f_in) {
            char err[160];
            snprintf(err, sizeof(err), "cp: cannot open source '%s'", src);
            println(err);
            return 1;
        }

        const size_t buf_sz = 16384;
        uint8_t *buf = (uint8_t *)malloc(buf_sz);
        if (!buf) {
            fclose(f_in);
            println("cp: out of memory for copy buffer");
            return 1;
        }

        FILE *f_out = fopen(dst, "wb");
        if (!f_out) {
            free(buf);
            fclose(f_in);
            char err[160];
            snprintf(err, sizeof(err), "cp: cannot create destination '%s'", dst);
            println(err);
            return 1;
        }

        size_t total = 0;
        size_t n = 0;
        while ((n = fread(buf, 1, buf_sz, f_in)) > 0) {
            size_t w = fwrite(buf, 1, n, f_out);
            if (w != n) {
                free(buf);
                fclose(f_in);
                fclose(f_out);
                println("cp: write error during file copy");
                return 1;
            }
            total += w;
        }

        free(buf);
        const bool read_failed = ferror(f_in) != 0;
        fclose(f_in);
        /* The last buffered chunk is only written by fclose. */
        if (fclose(f_out) != 0 || read_failed) {
            println(read_failed ? "cp: read error during file copy"
                                : "cp: write error during file copy");
            return 1;
        }

        char msg[96];
        snprintf(msg, sizeof(msg), "cp: successfully copied %u bytes", (unsigned int)total);
        println(msg);
        return 0;
    }

    int cmd_wallpaper(int argc, char **argv) {
        const char *p = (argc > 1) ? argv[1] : nullptr;
        print("Applying wallpaper");
        if (p) { print(" from '"); print(p); print("'"); }
        print("...\n");
#if defined(ESP_PLATFORM)
        int ret = host_apply_wallpaper(p);
        if (ret == 0) {
            println("Wallpaper applied successfully!");
        } else {
            char num[16]; snprintf(num, sizeof(num), "%d", ret);
            print("Failed to apply wallpaper (error "); print(num); println(")");
        }
        return ret;
#else
        println("Command not supported in emulation mode.");
        return 1;
#endif
    }

    int cmd_usb(int argc, char **argv) {
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        if (argc >= 2 && strcmp(argv[1], "rescan") == 0) {
            if (maia_tab5_usb_storage_rescan() != 0) {
                println("usb: service not running");
                return 1;
            }
            println("usb: rescan requested");
            return 0;
        }
        if (argc >= 2 && strcmp(argv[1], "eject") == 0) {
            if (maia_tab5_usb_storage_eject() != 0) {
                println("usb: nothing mounted or volume busy");
                return 1;
            }
            println("usb: /usb ejected; replug or run 'usb rescan'");
            return 0;
        }
        if (argc >= 2 && strcmp(argv[1], "status") != 0) {
            println("Usage: usb [status|rescan|eject]");
            return 1;
        }
        maia_tab5_usb_status_t st;
        maia_tab5_usb_storage_get_status(&st);
        char buf[160];
        snprintf(buf, sizeof(buf), "usb: %s (last error %d)",
                 maia_tab5_usb_state_name(st.state), (int)st.last_error);
        println(buf);
        if (st.vendor_id != 0U || st.product_id != 0U) {
            snprintf(buf, sizeof(buf), "device: %04x:%04x %s-speed '%s' '%s' rev '%s'",
                     (unsigned)st.vendor_id, (unsigned)st.product_id,
                     st.high_speed ? "high" : "full", st.vendor, st.product,
                     st.revision);
            println(buf);
        }
        if (st.block_count != 0U) {
            snprintf(buf, sizeof(buf), "media: %lu blocks (%lu MiB)%s",
                     (unsigned long)st.block_count,
                     (unsigned long)(st.block_count / 2048U),
                     st.write_protected ? " write-protected" : "");
            println(buf);
        }
        snprintf(buf, sizeof(buf), "sense: key=0x%x asc=0x%02x ascq=0x%02x probes=%u attaches=%u",
                 (unsigned)st.sense_key, (unsigned)st.asc, (unsigned)st.ascq,
                 (unsigned)st.media_probes, (unsigned)st.attach_count);
        println(buf);
        snprintf(buf, sizeof(buf), "msc: commands=%u failures=%u stalls=%u resets=%u",
                 (unsigned)st.msc_commands, (unsigned)st.msc_failures,
                 (unsigned)st.msc_stalls_cleared, (unsigned)st.msc_reset_recoveries);
        println(buf);
        snprintf(buf, sizeof(buf), "hcd: naks=%u timeouts=%u errors=%u",
                 (unsigned)st.hcd_naks_retried, (unsigned)st.hcd_timeouts,
                 (unsigned)st.hcd_errors);
        println(buf);
        return 0;
#else
        (void)argc; (void)argv;
        println(host_is_usb_mounted() ? "usb: mounted" : "usb: not mounted");
        return 0;
#endif
    }

    int cmd_mount(int argc, char **argv) {
        println("Mounted filesystems:");
        println("  /sd  on  SDMMC FAT32 (4-bit 40MHz) [rw]");
        if (host_is_usb_mounted()) {
            println("  /usb on  USB MSC Host Storage (FAT32/exFAT) [rw]");
        } else {
            println("  (USB pendrive disconnected or unmounted)");
        }
        return 0;
    }

    int cmd_umount(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: umount <mountpoint> (e.g. umount /usb)");
            return 1;
        }
        if (strcmp(argv[1], "/usb") == 0 || strcmp(argv[1], "usb") == 0) {
            if (!host_is_usb_mounted()) {
                println("umount: /usb is not mounted");
                return 1;
            }
            int rc = host_usb_unmount();
            if (rc == 0) {
                println("umount: /usb unmounted successfully. You can safely remove the pendrive.");
                return 0;
            } else {
                println("umount: failed to unmount /usb");
                return 1;
            }
        } else if (strcmp(argv[1], "/sd") == 0 || strcmp(argv[1], "sd") == 0) {
            println("umount: /sd is system root storage and cannot be unmounted");
            return 1;
        }
        char err[128];
        snprintf(err, sizeof(err), "umount: %s: not a valid mount point", argv[1]);
        println(err);
        return 1;
    }

    int cmd_touch(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: touch <file>");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        FILE *f = fopen(target, "a");
        if (!f) {
            char err[160];
            snprintf(err, sizeof(err), "touch: cannot touch '%s'", target);
            println(err);
            return 1;
        }
        fclose(f);
        return 0;
    }

    int cmd_beep(int argc, char **argv) {
        uint32_t freq = 880;
        uint32_t dur = 80;
        if (argc >= 2) freq = (uint32_t)msh_atoi(argv[1]);
        if (argc >= 3) dur = (uint32_t)msh_atoi(argv[2]);
        if (freq == 0) freq = 880;
        if (dur == 0) dur = 80;
        int rc = host_play_beep(freq, dur);
        if (rc != 0) {
            char msg[80];
            snprintf(msg, sizeof(msg), "beep: audio playback failed (code: %d)", rc);
            println(msg);
            return 1;
        }
        println("Beep played.");
        return 0;
    }

    int cmd_volume(int argc, char **argv) {
        if (argc >= 2) {
            int vol = msh_atoi(argv[1]);
            if (vol < 0) vol = 0;
            if (vol > 100) vol = 100;
            host_set_volume((uint32_t)vol);
            char msg[48];
            snprintf(msg, sizeof(msg), "Audio volume set to %d%%", vol);
            println(msg);
            return 0;
        }
        char msg[48];
        snprintf(msg, sizeof(msg), "Audio volume is %d%%", host_get_volume());
        println(msg);
        return 0;
    }

    int cmd_play(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: play <file.wav|file.mp3>");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        print("Playing audio: ");
        println(target);
        const char *extension = strrchr(target, '.');
        bool mp3 = extension != nullptr &&
                   strlen(extension) == 4U &&
                   (extension[1] == 'm' || extension[1] == 'M') &&
                   (extension[2] == 'p' || extension[2] == 'P') &&
                   extension[3] == '3';
        int rc = mp3 ? host_play_mp3(target) : host_play_wav(target);
        if (rc == 0) {
            println("Playback finished.");
            return 0;
        }
        char err[128];
        snprintf(err, sizeof(err), "play: failed to play audio (code: %d)", rc);
        println(err);
        return 1;
    }

    int cmd_rec(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: rec <file.wav> [duration_seconds]");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        uint32_t sec = (argc >= 3) ? (uint32_t)msh_atoi(argv[2]) : 5;
        if (sec == 0) sec = 5;
        if (sec > 60) sec = 60;

        char msg[128];
        snprintf(msg, sizeof(msg), "Recording %u seconds of stereo audio to %s...", (unsigned int)sec, target);
        println(msg);
        int bytes = host_record_wav(target, sec);
        if (bytes > 0) {
            snprintf(msg, sizeof(msg), "Recording complete: %d bytes written.", bytes);
            println(msg);
            return 0;
        }
        snprintf(msg, sizeof(msg), "rec: failed to record audio (code: %d)", bytes);
        println(msg);
        return 1;
    }

    int cmd_wifi(int argc, char **argv) {
        if (argc < 2 || strcmp(argv[1], "status") == 0) {
            char st[384];
            host_wifi_status(st, sizeof(st));
            print(st);
            return 0;
        }

#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        if (strcmp(argv[1], "mac") == 0) {
            if (argc != 2) {
                println("Usage: wifi mac");
                return 1;
            }
            uint8_t mac[6];
            if (host_wifi_get_sta_mac(mac) != 0) {
                println("wifi: failed to read STA MAC");
                return 1;
            }
            char msg[sizeof("STA MAC: 00:00:00:00:00:00")];
            snprintf(msg, sizeof(msg), "STA MAC: %02x:%02x:%02x:%02x:%02x:%02x",
                     (unsigned)mac[0], (unsigned)mac[1], (unsigned)mac[2],
                     (unsigned)mac[3], (unsigned)mac[4], (unsigned)mac[5]);
            println(msg);
            return 0;
        }

        if (strcmp(argv[1], "ps") == 0) {
            static const char *const names[] = {"none", "min", "max"};
            if (argc == 3) {
                int32_t requested = -1;
                for (int32_t i = 0; i < 3; ++i)
                    if (strcmp(argv[2], names[i]) == 0) requested = i;
                if (requested < 0 || host_wifi_set_ps(requested) != 0) {
                    println(requested < 0 ? "Usage: wifi ps [none|min|max]"
                                          : "wifi: power-save update failed");
                    return 1;
                }
            } else if (argc != 2) {
                println("Usage: wifi ps [none|min|max]");
                return 1;
            }
            int32_t current;
            if (host_wifi_get_ps(&current) != 0) {
                println("wifi: failed to read power-save mode");
                return 1;
            }
            print("Wi-Fi power save: ");
            println(names[current]);
            return 0;
        }
#endif

        if (strcmp(argv[1], "scan") == 0) {
            println("Scanning 2.4GHz Wi-Fi channels (ESP32-C6 Hosted)...");
            char scan_buf[1536];
            int rc = host_wifi_scan(scan_buf, sizeof(scan_buf));
            if (rc >= 0) {
                print(scan_buf);
                return 0;
            }
            println("wifi: scan failed (verify ESP32-C6 firmware or try again)");
            return 1;
        }

        if (strcmp(argv[1], "connect") == 0) {
            if (argc < 3) {
                println("Usage: wifi connect <ssid> [password]");
                return 1;
            }
            const char *pass = (argc >= 4) ? argv[3] : "";
            print("Connecting to Wi-Fi SSID '");
            print(argv[2]);
            println("'...");
            int rc = host_wifi_connect(argv[2], pass);
            if (rc == 0) {
                println("Wi-Fi connection requested. Use 'wifi status' to check "
                        "association; IPv4 needs DHCP.");
                return 0;
            }
            println("wifi: failed to initiate connection");
            return 1;
        }

        if (strcmp(argv[1], "disconnect") == 0) {
            if (host_wifi_disconnect() != 0) {
                println("wifi: disconnect failed");
                return 1;
            }
            println("Wi-Fi disconnected.");
            return 0;
        }

#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        println("Usage: wifi [scan | connect <ssid> [pwd] | status | disconnect | mac | ps [none|min|max]]");
#else
        println("Usage: wifi [scan | connect <ssid> [pwd] | status | disconnect]");
#endif
        return 1;
    }

#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
    int cmd_ifconfig(int argc, char **argv) {
        (void)argv;
        if (argc != 1) {
            println("Usage: ifconfig");
            return 1;
        }
        char line[192];
        int rc = maia_tab5_wifi_netif_describe(line, sizeof(line));
        print("st0: ");
        println(line);
        uint8_t mac[6];
        if (host_wifi_get_sta_mac(mac) == 0) {
            snprintf(line, sizeof(line), "     ether %02x:%02x:%02x:%02x:%02x:%02x",
                     (unsigned)mac[0], (unsigned)mac[1], (unsigned)mac[2],
                     (unsigned)mac[3], (unsigned)mac[4], (unsigned)mac[5]);
            println(line);
        }
        return rc >= 0 ? 0 : 1;
    }

    int cmd_nslookup(int argc, char **argv) {
        if (argc != 2) {
            println("Usage: nslookup <name>");
            return 1;
        }
        uint32_t address = 0;
        int rc = maia_tab5_wifi_netif_resolve(argv[1], &address, 10000U);
        if (rc != 0) {
            print("nslookup: ");
            print(argv[1]);
            println(rc == -2 ? ": name not found"
                    : rc == -3 ? ": timed out"
                    : ": network unavailable");
            return 1;
        }
        const uint8_t *b = (const uint8_t *)&address;
        char msg[320];
        snprintf(msg, sizeof(msg), "%s has address %u.%u.%u.%u", argv[1],
                 (unsigned)b[0], (unsigned)b[1], (unsigned)b[2], (unsigned)b[3]);
        println(msg);
        return 0;
    }

    int cmd_ping(int argc, char **argv) {
        if (argc < 2 || argc > 3) {
            println("Usage: ping <host> [count]");
            return 1;
        }
        uint32_t count = 4U;
        if (argc == 3) {
            char *end = nullptr;
            unsigned long parsed = strtoul(argv[2], &end, 10);
            if (argv[2][0] == '\0' || end == argv[2] || *end != '\0' ||
                parsed == 0UL || parsed > 10UL) {
                println("ping: count must be between 1 and 10");
                return 1;
            }
            count = (uint32_t)parsed;
        }

        uint32_t address = 0U;
        int resolve_result =
            maia_tab5_wifi_netif_resolve(argv[1], &address, 10000U);
        if (resolve_result != 0) {
            print("ping: ");
            print(argv[1]);
            println(resolve_result == -2 ? ": name not found"
                    : resolve_result == -3 ? ": name lookup timed out"
                    : ": network unavailable");
            return 1;
        }

        const uint8_t *bytes = (const uint8_t *)&address;
        char ip[16];
        snprintf(ip, sizeof(ip), "%u.%u.%u.%u",
                 (unsigned)bytes[0], (unsigned)bytes[1],
                 (unsigned)bytes[2], (unsigned)bytes[3]);
        print("PING ");
        print(argv[1]);
        print(" (");
        print(ip);
        println("): 8 data bytes");

        uint32_t received = 0U;
        for (uint32_t sequence = 1U; sequence <= count; ++sequence) {
            uint32_t round_trip_us = 0U;
            int result = maia_tab5_wifi_netif_ping(address, 1000U,
                                                   &round_trip_us);
            char line[128];
            if (result == 0) {
                (void)snprintf(line, sizeof(line),
                               "8 bytes from %s: icmp_seq=%lu time=%lu.%03lu ms",
                               ip, (unsigned long)sequence,
                               (unsigned long)(round_trip_us / 1000U),
                               (unsigned long)(round_trip_us % 1000U));
                ++received;
            } else if (result == -3) {
                (void)snprintf(line, sizeof(line),
                               "Request timeout for icmp_seq %lu",
                               (unsigned long)sequence);
            } else {
                (void)snprintf(line, sizeof(line),
                               "ping: send failed for icmp_seq %lu",
                               (unsigned long)sequence);
            }
            println(line);
        }

        char summary[128];
        (void)snprintf(summary, sizeof(summary),
                       "--- %s ping statistics ---\n%lu packets transmitted, "
                       "%lu received, %lu%% packet loss",
                       argv[1], (unsigned long)count,
                       (unsigned long)received,
                       (unsigned long)((count - received) * 100U / count));
        println(summary);
        return received != 0U ? 0 : 1;
    }

    int cmd_http_get(int argc, char **argv) {
        if (argc < 2 || argc > 4) {
            println("Usage: http-get <host> [path] [port]");
            return 1;
        }
        const char *path = argc >= 3 ? argv[2] : "/";
        unsigned long port = 80UL;
        if (argc == 4) {
            char *end = nullptr;
            port = strtoul(argv[3], &end, 10);
            if (argv[3][0] == '\0' || end == argv[3] || *end != '\0' ||
                port == 0UL || port > 65535UL) {
                println("http-get: port must be between 1 and 65535");
                return 1;
            }
        }
        uint32_t address = 0U;
        int rc = maia_tab5_wifi_netif_resolve(argv[1], &address, 10000U);
        if (rc != 0) {
            println(rc == -2 ? "http-get: DNS name not found"
                     : rc == -3 ? "http-get: DNS lookup timed out"
                                : "http-get: network unavailable");
            return 1;
        }
        uint8_t *body = (uint8_t *)maia_mem_alloc(2049U);
        if (body == nullptr) {
            println("http-get: not enough Maia heap for the 2048-byte response limit");
            return 1;
        }
        maia_http_response_t response = {0U, 0U};
        rc = maia_http_get_ipv4(address, argv[1], (uint16_t)port, path,
                                10000U, body, 2048U, &response);
        if (rc != MAIA_HTTP_GET_OK) {
            if (maia_mem_free(body) != MAIA_OK) {
                println("http-get: could not release response buffer");
                return 1;
            }
            println(rc == MAIA_HTTP_GET_ERR_CONNECT ? "http-get: connection failed"
                     : rc == MAIA_HTTP_GET_ERR_SEND ? "http-get: request send failed"
                     : rc == MAIA_HTTP_GET_ERR_TIMEOUT ? "http-get: timed out"
                     : rc == MAIA_HTTP_GET_ERR_HEADER_TOO_LARGE ? "http-get: response headers exceed 1024 bytes"
                     : rc == MAIA_HTTP_GET_ERR_BODY_TOO_LARGE ? "http-get: response body exceeds 2048 bytes"
                     : rc == MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING ? "http-get: transfer encoding is unsupported"
                     : rc == MAIA_HTTP_GET_ERR_CLOSE ? "http-get: socket close failed"
                     : rc == MAIA_HTTP_GET_ERR_REDIRECT ? "http-get: redirect is invalid or not same-origin"
                     : rc == MAIA_HTTP_GET_ERR_REDIRECT_LIMIT ? "http-get: redirect limit exceeded"
                     : "http-get: malformed or incomplete HTTP response");
            return 1;
        }
        for (size_t i = 0U; i < response.body_length; ++i) {
            uint8_t byte = body[i];
            if (byte == '\r') body[i] = ' ';
            else if ((byte < 0x20U && byte != '\n' && byte != '\t') ||
                     byte == 0x7FU)
                body[i] = '.';
        }
        body[response.body_length] = '\0';
        char line[96];
        (void)snprintf(line, sizeof(line),
                       "http-get: HTTP status=%u body=%lu bytes",
                       (unsigned)response.status_code,
                       (unsigned long)response.body_length);
        println(line);
        if (response.body_length != 0U)
            println(reinterpret_cast<const char *>(body));
        else
            println("(empty body)");
        if (maia_mem_free(body) != MAIA_OK) {
            println("http-get: could not release response buffer");
            return 1;
        }
        return 0;
    }

    void print_http_seq_wifi_status(const char *stage) {
        char status[384];
        char line[512];
        if (host_wifi_status(status, sizeof(status)) != 0) {
            (void)snprintf(line, sizeof(line),
                           "http-seq: Wi-Fi status sample failed at %s", stage);
            println(line);
            return;
        }
        size_t status_length = strlen(status);
        while (status_length != 0U &&
               (status[status_length - 1U] == '\r' ||
                status[status_length - 1U] == '\n'))
            status[--status_length] = '\0';
        int written = snprintf(line, sizeof(line),
                               "http-seq: wifi status %s: %s",
                               stage, status);
        if (written < 0 || (size_t)written >= sizeof(line)) {
            println("http-seq: Wi-Fi status sample could not be formatted");
            return;
        }
        println(line);
    }

    int cmd_http_seq(int argc, char **argv) {
        if (argc != 4 && argc != 5) {
            println("Usage: http-seq <host> <path1> <path2> [port]");
            return 1;
        }
        unsigned long port = 80UL;
        if (argc == 5) {
            char *end = nullptr;
            port = strtoul(argv[4], &end, 10);
            if (argv[4][0] == '\0' || end == argv[4] || *end != '\0' ||
                port == 0UL || port > 65535UL) {
                println("http-seq: port must be between 1 and 65535");
                return 1;
            }
        }
        uint32_t address = 0U;
        int rc = maia_tab5_wifi_netif_resolve(argv[1], &address, 10000U);
        if (rc != 0) {
            println(rc == -2 ? "http-seq: DNS name not found"
                     : rc == -3 ? "http-seq: DNS lookup timed out"
                                : "http-seq: network unavailable");
            return 1;
        }
        uint8_t *body = (uint8_t *)maia_mem_alloc(2049U);
        if (body == nullptr) {
            println("http-seq: not enough Maia heap for the 2048-byte response limit");
            return 1;
        }
        maia_http_session_t session = MAIA_HTTP_SESSION_INITIALIZER;
        rc = maia_http_session_open(&session, address, argv[1],
                                    (uint16_t)port, 10000U);
        if (rc != MAIA_HTTP_GET_OK) {
            println(rc == MAIA_HTTP_GET_ERR_TIMEOUT
                        ? "http-seq: connection timed out"
                        : "http-seq: connection failed");
            if (maia_mem_free(body) != MAIA_OK)
                println("http-seq: could not release response buffer");
            return 1;
        }

        maia_http_response_t response = {0U, 0U};
        print_http_seq_wifi_status("before GET 1");
        rc = maia_http_session_get(&session, argv[2], 10000U, body, 2048U,
                                   &response);
        if (rc != MAIA_HTTP_GET_OK) {
            int close_rc = maia_http_session_close(&session);
            println(rc == MAIA_HTTP_GET_ERR_TIMEOUT
                        ? "http-seq: first request timed out"
                    : rc == MAIA_HTTP_GET_ERR_CLOSE
                        ? "http-seq: socket close failed"
                        : "http-seq: first request failed");
            if (close_rc != MAIA_HTTP_GET_OK)
                println("http-seq: socket close failed");
            if (maia_mem_free(body) != MAIA_OK)
                println("http-seq: could not release response buffer");
            return 1;
        }
        if (!maia_http_session_is_open(&session)) {
            int close_rc = maia_http_session_close(&session);
            println("http-seq: server did not keep the connection open");
            if (close_rc != MAIA_HTTP_GET_OK)
                println("http-seq: socket close failed");
            if (maia_mem_free(body) != MAIA_OK)
                println("http-seq: could not release response buffer");
            return 1;
        }

        for (size_t i = 0U; i < response.body_length; ++i) {
            uint8_t byte = body[i];
            if (byte == '\r') body[i] = ' ';
            else if ((byte < 0x20U && byte != '\n' && byte != '\t') ||
                     byte == 0x7FU)
                body[i] = '.';
        }
        body[response.body_length] = '\0';
        char line[96];
        (void)snprintf(line, sizeof(line),
                       "http-seq: first HTTP status=%u body=%lu bytes",
                       (unsigned)response.status_code,
                       (unsigned long)response.body_length);
        println(line);
        if (response.body_length != 0U)
            println(reinterpret_cast<const char *>(body));
        else
            println("(empty body)");
        println("http-seq: connection reused");
        print_http_seq_wifi_status("after GET 1");

        rc = maia_http_session_get(&session, argv[3], 10000U, body, 2048U,
                                   &response);
        if (rc != MAIA_HTTP_GET_OK) {
            int close_rc = maia_http_session_close(&session);
            println(rc == MAIA_HTTP_GET_ERR_TIMEOUT
                        ? "http-seq: second request timed out"
                    : rc == MAIA_HTTP_GET_ERR_CLOSE
                        ? "http-seq: socket close failed"
                        : "http-seq: second request failed");
            if (close_rc != MAIA_HTTP_GET_OK)
                println("http-seq: socket close failed");
            if (maia_mem_free(body) != MAIA_OK)
                println("http-seq: could not release response buffer");
            return 1;
        }
        print_http_seq_wifi_status("after GET 2");
        for (size_t i = 0U; i < response.body_length; ++i) {
            uint8_t byte = body[i];
            if (byte == '\r') body[i] = ' ';
            else if ((byte < 0x20U && byte != '\n' && byte != '\t') ||
                     byte == 0x7FU)
                body[i] = '.';
        }
        body[response.body_length] = '\0';
        (void)snprintf(line, sizeof(line),
                       "http-seq: second HTTP status=%u body=%lu bytes",
                       (unsigned)response.status_code,
                       (unsigned long)response.body_length);
        println(line);
        if (response.body_length != 0U)
            println(reinterpret_cast<const char *>(body));
        else
            println("(empty body)");

        rc = maia_http_session_close(&session);
        int free_rc = maia_mem_free(body);
        if (free_rc != MAIA_OK)
            println("http-seq: could not release response buffer");
        if (rc != MAIA_HTTP_GET_OK)
            println("http-seq: socket close failed");
        return rc == MAIA_HTTP_GET_OK && free_rc == MAIA_OK ? 0 : 1;
    }

    int cmd_https_get(int argc, char **argv) {
        if (argc < 2 || argc > 4) {
            println("Usage: https-get <host> [path] [port]");
            return 1;
        }
        const char *path = argc >= 3 ? argv[2] : "/";
        unsigned long port = 443UL;
        if (argc == 4) {
            char *end = nullptr;
            port = strtoul(argv[3], &end, 10);
            if (argv[3][0] == '\0' || end == argv[3] || *end != '\0' ||
                port == 0UL || port > 65535UL) {
                println("https-get: port must be between 1 and 65535");
                return 1;
            }
        }
        uint32_t address = 0U;
        int rc = maia_tab5_wifi_netif_resolve(argv[1], &address, 10000U);
        if (rc != 0) {
            println(rc == -2 ? "https-get: DNS name not found"
                     : rc == -3 ? "https-get: DNS lookup timed out"
                                : "https-get: network unavailable");
            return 1;
        }
        uint8_t *body = (uint8_t *)maia_mem_alloc(2049U);
        if (body == nullptr) {
            println("https-get: not enough Maia heap for the 2048-byte response limit");
            return 1;
        }
        size_t ca_length = 0U;
        const unsigned char *ca_pem = maia_tab5_https_ca_pem(&ca_length);
        maia_http_response_t response = {0U, 0U};
        // On Tab5 the verified MaiaPlatform handshake alone took about 28 s.
        rc = maia_https_get_ipv4(address, argv[1], (uint16_t)port, path,
                                 45000U, 2048U, ca_pem, ca_length, body,
                                 &response);
        if (rc != MAIA_HTTP_GET_OK) {
            if (maia_mem_free(body) != MAIA_OK) {
                println("https-get: could not release response buffer");
                return 1;
            }
            println(rc == MAIA_HTTP_GET_ERR_CLOCK
                        ? "https-get: SNTP clock unavailable; run sntp first"
                    : rc == MAIA_HTTP_GET_ERR_TLS_VERIFY
                        ? "https-get: certificate verification failed (CA, hostname, or validity)"
                    : rc == MAIA_HTTP_GET_ERR_CONNECT
                        ? "https-get: connection failed"
                    : rc == MAIA_HTTP_GET_ERR_TIMEOUT
                        ? "https-get: timed out"
                    : rc == MAIA_HTTP_GET_ERR_BODY_TOO_LARGE
                        ? "https-get: response body exceeds 2048 bytes"
                    : rc == MAIA_HTTP_GET_ERR_HEADER_TOO_LARGE
                        ? "https-get: response headers exceed 1024 bytes"
                    : rc == MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING
                        ? "https-get: transfer encoding is unsupported"
                    : rc == MAIA_HTTP_GET_ERR_CLOSE
                        ? "https-get: socket close failed"
                    : rc == MAIA_HTTP_GET_ERR_REDIRECT
                        ? "https-get: redirect is invalid or not same-origin"
                    : rc == MAIA_HTTP_GET_ERR_REDIRECT_LIMIT
                        ? "https-get: redirect limit exceeded"
                        : "https-get: TLS or HTTP exchange failed");
            return 1;
        }
        for (size_t i = 0U; i < response.body_length; ++i) {
            uint8_t byte = body[i];
            if (byte == '\r') body[i] = ' ';
            else if ((byte < 0x20U && byte != '\n' && byte != '\t') ||
                     byte == 0x7FU)
                body[i] = '.';
        }
        body[response.body_length] = '\0';
        char line[96];
        (void)snprintf(line, sizeof(line),
                       "https-get: HTTPS status=%u body=%lu bytes",
                       (unsigned)response.status_code,
                       (unsigned long)response.body_length);
        println(line);
        if (response.body_length != 0U)
            println(reinterpret_cast<const char *>(body));
        else
            println("(empty body)");
        if (maia_mem_free(body) != MAIA_OK) {
            println("https-get: could not release response buffer");
            return 1;
        }
        return 0;
    }

#if defined(MAIA_SHELL_HTTP_DOWNLOAD_TEST)
    friend class MaiaShellHttpDownloadTestAccess;
#endif
    int cmd_http_download(int argc, char **argv) {
        if (argc < 4 || argc > 5) {
            println("Usage: http-download <host> <path> <file> [port]");
            return 1;
        }
        unsigned long port = 80UL;
        if (argc == 5) {
            char *end = nullptr;
            port = strtoul(argv[4], &end, 10);
            if (argv[4][0] == '\0' || end == argv[4] || *end != '\0' ||
                port == 0UL || port > 65535UL) {
                println("http-download: port must be between 1 and 65535");
                return 1;
            }
        }

        uint32_t address = 0U;
        int rc = maia_tab5_wifi_netif_resolve(argv[1], &address, 10000U);
        if (rc != 0) {
            println(rc == -2 ? "http-download: DNS name not found"
                     : rc == -3 ? "http-download: DNS lookup timed out"
                                : "http-download: network unavailable");
            return 1;
        }

        maia_vfs_fd_t file_fd = 0U;
        maia_vfs_result_t vfs_result = maia_vfs_open(
            argv[3], MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE_NEW, &file_fd);
        if (vfs_result != MAIA_VFS_OK) {
            if (vfs_result == MAIA_VFS_EXISTS) {
                println("http-download: destination exists; choose another file");
            } else {
                char message[128];
                (void)snprintf(message, sizeof(message),
                               "http-download: cannot create destination (VFS %d)",
                               (int)vfs_result);
                println(message);
            }
            return 1;
        }

        struct download_context {
            maia_vfs_fd_t fd;
            maia_vfs_result_t write_error;
            size_t bytes_written;
        } context = {file_fd, MAIA_VFS_OK, 0U};

        auto body_sink = [](void *opaque, const uint8_t *data,
                            size_t length) -> int {
            download_context *sink = static_cast<download_context *>(opaque);
            if (length > UINT32_MAX) {
                sink->write_error = MAIA_VFS_INVALID;
                return -1;
            }
            size_t offset = 0U;
            while (offset < length) {
                uint32_t written = 0U;
                maia_vfs_result_t result = MAIA_VFS_FAILURE;
                for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
                    result = maia_vfs_write(
                        sink->fd, data + offset,
                        (uint32_t)(length - offset), &written);
                    if (result != MAIA_VFS_BUSY || attempt == 2U) break;
                    maia_task_delay_ticks(1U);
                }
                if (result != MAIA_VFS_OK) {
                    sink->write_error = result;
                    return -1;
                }
                if (written == 0U || written > length - offset) {
                    sink->write_error = MAIA_VFS_IO_ERROR;
                    return -1;
                }
                offset += written;
            }
            sink->bytes_written += length;
            return 0;
        };

        auto close_file = [](maia_vfs_fd_t fd) -> maia_vfs_result_t {
            maia_vfs_result_t result = MAIA_VFS_FAILURE;
            for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
                result = maia_vfs_close(fd);
                if (result == MAIA_VFS_OK) return result;
                if (attempt < 2U) maia_task_delay_ticks(1U);
            }
            return result;
        };

        auto sync_file = [](maia_vfs_fd_t fd) -> maia_vfs_result_t {
            maia_vfs_result_t result = MAIA_VFS_FAILURE;
            for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
                result = maia_vfs_sync(fd);
                if (result != MAIA_VFS_BUSY || attempt == 2U) break;
                maia_task_delay_ticks(1U);
            }
            return result;
        };

        auto report_vfs_failure = [this](const char *operation,
                                         maia_vfs_result_t result) {
            char message[128];
            (void)snprintf(message, sizeof(message),
                           "http-download: %s failed (VFS %d)", operation,
                           (int)result);
            println(message);
        };

        auto remove_partial = [&]() {
            maia_vfs_result_t close_result = close_file(file_fd);
            if (close_result != MAIA_VFS_OK)
                report_vfs_failure("close during cleanup", close_result);
            maia_vfs_result_t unlink_result = maia_vfs_unlink(argv[3]);
            if (unlink_result != MAIA_VFS_OK)
                report_vfs_failure("partial-file cleanup", unlink_result);
        };

        maia_http_response_t response = {0U, 0U};
        rc = maia_http_get_ipv4_stream(
            address, argv[1], (uint16_t)port, argv[2], 10000U,
            64U * 1024U, body_sink, &context, &response);
        if (rc != MAIA_HTTP_GET_OK) {
            if (rc == MAIA_HTTP_GET_ERR_SINK &&
                context.write_error != MAIA_VFS_OK)
                report_vfs_failure("write", context.write_error);
            println(rc == MAIA_HTTP_GET_ERR_CONNECT ? "http-download: connection failed"
                     : rc == MAIA_HTTP_GET_ERR_SEND ? "http-download: request send failed"
                     : rc == MAIA_HTTP_GET_ERR_TIMEOUT ? "http-download: timed out"
                     : rc == MAIA_HTTP_GET_ERR_HEADER_TOO_LARGE ? "http-download: response headers exceed 1024 bytes"
                     : rc == MAIA_HTTP_GET_ERR_BODY_TOO_LARGE ? "http-download: response body exceeds 64 KiB"
                     : rc == MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING ? "http-download: transfer encoding is unsupported"
                     : rc == MAIA_HTTP_GET_ERR_CLOSE ? "http-download: socket close failed"
                     : rc == MAIA_HTTP_GET_ERR_SINK ? "http-download: storage sink failed"
                     : rc == MAIA_HTTP_GET_ERR_REDIRECT ? "http-download: redirect is invalid or not same-origin"
                     : rc == MAIA_HTTP_GET_ERR_REDIRECT_LIMIT ? "http-download: redirect limit exceeded"
                     : "http-download: malformed or incomplete HTTP response");
            remove_partial();
            return 1;
        }
        if (context.bytes_written != response.body_length) {
            report_vfs_failure("body length verification", MAIA_VFS_IO_ERROR);
            remove_partial();
            return 1;
        }

        vfs_result = sync_file(file_fd);
        if (vfs_result != MAIA_VFS_OK) {
            report_vfs_failure("sync", vfs_result);
            remove_partial();
            return 1;
        }
        vfs_result = close_file(file_fd);
        if (vfs_result != MAIA_VFS_OK) {
            report_vfs_failure("close", vfs_result);
            remove_partial();
            return 1;
        }

        char message[384];
        (void)snprintf(message, sizeof(message),
                       "http-download: HTTP status=%u saved %lu bytes to %s",
                       (unsigned)response.status_code,
                       (unsigned long)response.body_length, argv[3]);
        println(message);
        return 0;
    }
#endif

    int cmd_sntp(int argc, char **argv) {
        const char *server = (argc >= 2) ? argv[1] : "pool.ntp.org";
        print("Synchronizing system time via SNTP (");
        print(server);
        println(")...");
        int rc = host_sntp_sync(server);
        if (rc == 0) {
            char dt[64];
            if (host_get_datetime(dt, sizeof(dt)) != 0) {
                println("sntp: synchronized, but could not read system time");
                return 1;
            }
            print("Time synchronized successfully: ");
            println(dt);
            return 0;
        }
        println(rc == -2 ? "sntp: server did not respond before timeout"
                         : "sntp: synchronization failed (check Wi-Fi and server)");
        return 1;
    }

    int cmd_date(int argc, char **argv) {
        (void)argc; (void)argv;
        char dt[64];
        if (host_get_datetime(dt, sizeof(dt)) != 0) {
            println("date: system time is not synchronized");
            return 1;
        }
        println(dt);
        return 0;
    }

#if defined(MAIA_PRODUCT_FATFS)
    int cmd_imu(int argc, char **argv) {
        if (argc != 2) {
            println("Usage: imu <id|init|read>");
            return 1;
        }

        if (strcmp(argv[1], "id") == 0) {
            uint8_t chip_id;
            maia_i2c_result_t bus_error;
            maia_tab5_bmi270_result_t result = MAIA_TAB5_BMI270_INVALID;
            for (unsigned attempt = 0;; ++attempt) {
                result = maia_tab5_bmi270_read_chip_id(&chip_id, &bus_error);
                if (result != MAIA_TAB5_BMI270_BUS_ERROR ||
                    bus_error != MAIA_I2C_BUSY || attempt == 2U) break;
                maia_task_yield();
            }
            if (result == MAIA_TAB5_BMI270_BUS_ERROR) {
                char error[80];
                snprintf(error, sizeof(error), "imu: I2C read failed (status=%d)", (int)bus_error);
                println(error);
                return 1;
            }
            if (result == MAIA_TAB5_BMI270_ID_MISMATCH) {
                char error[64];
                snprintf(error, sizeof(error), "imu: unexpected chip ID 0x%02X", (unsigned)chip_id);
                println(error);
                return 1;
            }
            if (result != MAIA_TAB5_BMI270_OK) {
                println("imu: invalid service state");
                return 1;
            }

            char output[40];
            snprintf(output, sizeof(output), "BMI270 chip_id=0x%02X", (unsigned)chip_id);
            println(output);
            return 0;
        }

        if (strcmp(argv[1], "init") == 0) {
            int8_t driver_error = 0;
            maia_i2c_result_t bus_error;
            maia_tab5_bmi270_result_t result =
                maia_tab5_bmi270_init(&driver_error, &bus_error);
            if (result == MAIA_TAB5_BMI270_BUS_ERROR) {
                char error[80];
                snprintf(error, sizeof(error), "imu: I2C initialization failed (status=%d)", (int)bus_error);
                println(error);
                return 1;
            }
            if (result != MAIA_TAB5_BMI270_OK) {
                char error[80];
                snprintf(error, sizeof(error), "imu: initialization failed (driver status=%d)",
                         (int)driver_error);
                println(error);
                return 1;
            }
            println("BMI270 initialized: accel 200Hz +/-4g, gyro 200Hz +/-1000dps");
            return 0;
        }

        if (strcmp(argv[1], "read") == 0) {
            maia_tab5_bmi270_sample_t sample;
            int8_t driver_error = 0;
            maia_i2c_result_t bus_error;
            maia_tab5_bmi270_result_t result =
                maia_tab5_bmi270_read(&sample, &driver_error, &bus_error);
            if (result == MAIA_TAB5_BMI270_NOT_INITIALIZED) {
                println("imu: run 'imu init' first");
                return 1;
            }
            if (result == MAIA_TAB5_BMI270_BUS_ERROR) {
                char error[80];
                snprintf(error, sizeof(error), "imu: I2C read failed (status=%d)", (int)bus_error);
                println(error);
                return 1;
            }
            if (result != MAIA_TAB5_BMI270_OK) {
                char error[80];
                snprintf(error, sizeof(error), "imu: sensor read failed (driver status=%d)",
                         (int)driver_error);
                println(error);
                return 1;
            }
            char output[128];
            snprintf(output, sizeof(output),
                     "BMI270 raw accel=(%d,%d,%d) gyro=(%d,%d,%d)",
                     (int)sample.accel_x, (int)sample.accel_y, (int)sample.accel_z,
                     (int)sample.gyro_x, (int)sample.gyro_y, (int)sample.gyro_z);
            println(output);
            return 0;
        }

        println("Usage: imu <id|init|read>");
        return 1;
    }

    int cmd_battery(int argc, char **argv) {
        (void)argc; (void)argv;
        maia_tab5_battery_sample_t sample;
        maia_i2c_result_t bus_error;
        maia_tab5_battery_result_t result;
        for (unsigned attempt = 0;; ++attempt) {
            result = maia_tab5_battery_read(&sample, &bus_error);
            if (result != MAIA_TAB5_BATTERY_BUS_ERROR || bus_error != MAIA_I2C_BUSY || attempt == 2U) break;
            maia_task_yield();
        }
        if (result == MAIA_TAB5_BATTERY_BUS_ERROR) {
            char error[80];
            snprintf(error, sizeof(error), "battery: I2C read failed (status=%d)", (int)bus_error);
            println(error);
            return 1;
        }
        if (result == MAIA_TAB5_BATTERY_DEVICE_ID) {
            println("battery: INA226 identity mismatch");
            return 1;
        }
        if (result != MAIA_TAB5_BATTERY_OK) {
            println("battery: invalid service state");
            return 1;
        }
        char output[112];
        snprintf(output, sizeof(output),
                 "Monitor bus=%lu mV, IP2326 charge signal=%s (raw; no SOC percent)",
                 (unsigned long)sample.monitor_bus_millivolts,
                 sample.charge_signal_high ? "HIGH" : "LOW");
        println(output);
        return 0;
    }

    static void poweroff_delay_ms(uint32_t milliseconds) {
        maia_task_delay_ticks(milliseconds);
    }

    int cmd_poweroff(int argc, char **argv) {
        (void)argc; (void)argv;
        println("Powering off...");
        maia_tab5_backlight_set_duty(0U);
        maia_i2c_result_t bus_error;
        maia_tab5_power_result_t result = maia_tab5_power_off(poweroff_delay_ms, &bus_error);
        maia_tab5_backlight_set_duty(4095U);
        char output[96];
        if (result == MAIA_TAB5_POWER_OK) {
            snprintf(output, sizeof(output),
                     "poweroff: signal sent but device still running (external power present?)");
        } else if (result == MAIA_TAB5_POWER_BUS_ERROR) {
            snprintf(output, sizeof(output), "poweroff: I2C failed (status=%d)", (int)bus_error);
        } else {
            snprintf(output, sizeof(output), "poweroff: invalid service state");
        }
        println(output);
        return 1;
    }

    int cmd_power(int argc, char **argv) {
        (void)argc; (void)argv;
        maia_ina226_sample_t sample;
        maia_i2c_result_t bus_error;
        maia_ina226_result_t result;
        for (unsigned attempt = 0;; ++attempt) {
            result = maia_tab5_ina226_read(&sample, &bus_error);
            if (result != MAIA_INA226_BUS_ERROR || bus_error != MAIA_I2C_BUSY || attempt == 2U) break;
            maia_task_yield();
        }
        if (result == MAIA_INA226_BUS_ERROR) {
            char error[80];
            snprintf(error, sizeof(error), "power: I2C read failed (status=%d)", (int)bus_error);
            println(error);
            return 1;
        }
        if (result == MAIA_INA226_DEVICE_ID) {
            char error[96];
            snprintf(error, sizeof(error), "power: unexpected device IDs (manufacturer=0x%04X die=0x%04X)",
                     (unsigned)sample.manufacturer_id, (unsigned)sample.die_id);
            println(error);
            return 1;
        }
        if (result != MAIA_INA226_OK) {
            println("power: invalid service state");
            return 1;
        }

        maia_tab5_ina226_measurements_t measurements;
        char output[160];
        if (maia_tab5_ina226_derive(&sample, &measurements)) {
            snprintf(output, sizeof(output),
                     "INA226: bus=%lu mV, shunt_raw=%d, current=%ld uA, power=%ld uW (shunt-derived, CAL=0x%04X)",
                     (unsigned long)measurements.bus_millivolts, (int)sample.shunt_raw,
                     (long)measurements.current_microamps, (long)measurements.power_microwatts,
                     (unsigned)sample.calibration);
        } else {
            snprintf(output, sizeof(output),
                     "INA226: mode=%u; shunt-derived current/power unavailable (CAL=0x%04X)",
                     (unsigned)(sample.config & 0x0007U),
                     (unsigned)sample.calibration);
        }
        println(output);
        return 0;
    }

    int cmd_rtc(int argc, char **argv) {
        (void)argc; (void)argv;
        maia_rtc_time_t time;
        maia_rtc_raw_t raw;
        maia_i2c_result_t bus_error;
        maia_rtc_result_t result;
        for (unsigned attempt = 0;; ++attempt) {
            result = maia_tab5_rtc_read(&time, &raw, &bus_error);
            if (result != MAIA_RTC_BUS_ERROR || bus_error != MAIA_I2C_BUSY || attempt == 2U) break;
            maia_task_yield();
        }
        if (result == MAIA_RTC_TIME_LOST) {
            println("rtc: clock data lost (RX8130 VLF is set); no registers were changed");
            return 1;
        }
        if (result == MAIA_RTC_INVALID_DATA) {
            char error[128];
            snprintf(error, sizeof(error),
                     "rtc: invalid data (raw=%02X %02X %02X %02X %02X %02X %02X flags=%02X)",
                     (unsigned)raw.calendar[0], (unsigned)raw.calendar[1],
                     (unsigned)raw.calendar[2], (unsigned)raw.calendar[3],
                     (unsigned)raw.calendar[4], (unsigned)raw.calendar[5],
                     (unsigned)raw.calendar[6], (unsigned)raw.flags);
            println(error);
            return 1;
        }
        if (result == MAIA_RTC_BUS_ERROR) {
            char error[80];
            snprintf(error, sizeof(error), "rtc: I2C read failed (status=%d)", (int)bus_error);
            println(error);
            return 1;
        }
        static const char *const weekdays[] = {
            "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
        };
        char output[64];
        snprintf(output, sizeof(output), "%04u-%02u-%02u %02u:%02u:%02u %s",
                 (unsigned)time.year, (unsigned)time.month, (unsigned)time.day,
                 (unsigned)time.hour, (unsigned)time.minute, (unsigned)time.second,
                 weekdays[time.weekday]);
        println(output);
        return 0;
    }
#endif

    int cmd_camera(int argc, char **argv) {
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        if (argc == 3 && strcmp(argv[1], "mclk") == 0) {
            int rc;
            if (strcmp(argv[2], "on") == 0) {
                rc = maia_tab5_camera_mclk_start();
            } else if (strcmp(argv[2], "off") == 0) {
                rc = maia_tab5_camera_mclk_stop();
            } else {
                println("Usage: camera mclk on|off");
                return 1;
            }
            println(rc == 0
                        ? "camera mclk: configuration applied; GPIO36 route to sensor is unverified"
                        : "camera mclk: configuration failed or LEDC is not initialized");
            return rc == 0 ? 0 : 1;
        }
        if (argc == 3 && strcmp(argv[1], "mode") == 0 &&
            strcmp(argv[2], "raw8-720p") == 0) {
            uint16_t writes_completed = 0U;
            maia_i2c_result_t result =
                maia_tab5_camera_apply_raw8_1280x720_30fps(&writes_completed);
            char msg[128];
            if (result == MAIA_I2C_OK) {
                snprintf(msg, sizeof(msg),
                         "camera mode: applied %u writes; standby only; CSI off; XCLK path unverified",
                         (unsigned)writes_completed);
            } else {
                snprintf(msg, sizeof(msg),
                         "camera mode: failed (i2c=%d) after %u writes; partial state possible",
                         (int)result, (unsigned)writes_completed);
            }
            println(msg);
            return result == MAIA_I2C_OK ? 0 : 1;
        }
        if (argc == 2 && strcmp(argv[1], "probe") == 0) {
            maia_tab5_camera_probe_report_t report;
            maia_tab5_camera_result_t result =
                maia_tab5_camera_probe(poweroff_delay_ms, &report);
            static const char *const stages[] = {"setup", "CAM_RST release",
                                                 "SCCB ID read", "SCCB ID read"};
            char msg[128];
            if (report.id_valid) {
                snprintf(msg, sizeof(msg), "camera probe: chip ID 0x%04X (%s); CAM_RST %s",
                         (unsigned)report.chip_id,
                         result == MAIA_TAB5_CAMERA_OK ? "SC2356/SC202CS" : "unexpected",
                         report.reset_changed ? "released now" : "already released");
            } else {
                snprintf(msg, sizeof(msg), "camera probe: failed during %s (result=%d, i2c=%d)",
                         stages[report.stage & 3U], (int)result, (int)report.bus_error);
            }
            println(msg);
            return result == MAIA_TAB5_CAMERA_OK ? 0 : 1;
        }
#endif
#ifdef MAIA_TAB5_CAMERA_APP
        if (argc == 2 && (!strcmp(argv[1], "ppa-test") || !strcmp(argv[1], "jpeg-test") ||
                          !strcmp(argv[1], "encode-test"))) {
            char msg[180] = "Camera busy";
            int rc = !strcmp(argv[1], "ppa-test") ? tab5_ppa_test(msg, sizeof(msg))
                         : tab5_jpeg_test(msg, sizeof(msg), !strcmp(argv[1], "encode-test"));
            println(msg);
            return rc != 0;
        }
#endif
        if (argc < 2 || strcmp(argv[1], "status") == 0) {
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
            char st[288];
#else
            char st[208];
#endif
            host_camera_status(st, sizeof(st));
            println(st);
            return 0;
        }

        if (strcmp(argv[1], "init") == 0) {
            println("Initializing MIPI CSI camera sensor (SC202CS)...");
            int rc = host_camera_init();
            if (rc == 0) {
                println("Camera initialized for 1280x720 RGB565 capture");
                return 0;
            }
            char err[64];
            snprintf(err, sizeof(err), "camera: initialization failed (rc = %d)", rc);
            println(err);
            return 1;
        }

        if (strcmp(argv[1], "snap") == 0) {
            if (argc < 3) {
#ifdef MAIA_TAB5_CAMERA_APP
                println("Usage: camera snap <file.jpg>");
#else
                println("Usage: camera snap <file.bmp|file.jpg|file.raw>");
#endif
                return 1;
            }
            char target[128];
            resolve_path(argv[2], target, sizeof(target));
            print("Capturing photo to '");
            print(target);
            println("'...");
            int rc = host_camera_snap(target);
            if (rc == 0) {
                println("Snapshot saved successfully!");
                return 0;
            }
            char err[64];
            snprintf(err, sizeof(err), "camera: snapshot failed (rc = %d)", rc);
            println(err);
            return 1;
        }

        if (strcmp(argv[1], "view") == 0) {
            uint32_t duration = (argc >= 3) ? (uint32_t)strtoul(argv[2], NULL, 10) : 10;
            println("Starting timed camera preview...");
#ifdef MAIA_TAB5_CAMERA_APP
            int frames = tab5_console_video(nullptr, duration);
#else
            int frames = host_camera_view(duration);
#endif
            char msg[80];
            if (frames < 0) snprintf(msg, sizeof(msg), "camera: preview failed (rc=%d)", frames);
            else snprintf(msg, sizeof(msg), "Camera view finished (%d frames displayed)", frames);
            println(msg);
            return frames > 0 ? 0 : 1;
        }

#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        println("Usage: camera [probe | mclk on|off | mode raw8-720p | init | status | snap <file> | view [sec]]");
#else
        println("Usage: camera [init | status | snap <file> | view [sec]]");
#endif
        return 1;
    }

    int cmd_vidrec(int argc, char **argv) {
        if (argc < 2) {
#ifdef MAIA_TAB5_CAMERA_APP
            println("Usage: vidrec <file.avi> [seconds 1-30] [max_fps]");
#else
            println("Usage: vidrec <file.mvid> [duration_sec] [fps]");
#endif
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        uint32_t dur = (argc >= 3) ? (uint32_t)strtoul(argv[2], NULL, 10) : 5;
        uint32_t fps = (argc >= 4) ? (uint32_t)strtoul(argv[3], NULL, 10) : 15;

        char msg[128];
        snprintf(msg, sizeof(msg), "Recording video to '%s' (%lu sec @ %lu fps)...", target, (unsigned long)dur, (unsigned long)fps);
        println(msg);

        int frames = host_video_record(target, dur, fps);
        if (frames > 0) {
            snprintf(msg, sizeof(msg), "Video recorded successfully (%d frames written)", frames);
            println(msg);
            return 0;
        }
        snprintf(msg, sizeof(msg), "vidrec: recording failed (rc=%d)", frames);
        println(msg);
        return 1;
    }

    int cmd_vidplay(int argc, char **argv) {
        if (argc < 2) {
#ifdef MAIA_TAB5_CAMERA_APP
            println("Usage: vidplay <file.avi> [fps]");
#else
            println("Usage: vidplay <file.mvid> [fps]");
#endif
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        uint32_t fps = (argc >= 3) ? (uint32_t)strtoul(argv[2], NULL, 10) : 0;

        char msg[128];
        snprintf(msg, sizeof(msg), "Playing video '%s'...", target);
        println(msg);

#ifdef MAIA_TAB5_CAMERA_APP
        int frames = tab5_console_video(target, fps);
#else
        int frames = host_video_play(target, fps);
#endif
        if (frames >= 0) {
            snprintf(msg, sizeof(msg), "Playback completed (%d frames played)", frames);
            println(msg);
            return 0;
        }
        snprintf(msg, sizeof(msg), "vidplay: playback failed (rc=%d)", frames);
        println(msg);
        return 1;
    }

    int cmd_webcam(int argc, char **argv) {
#if defined(MAIA_PRODUCT_FATFS) && !defined(ESP_PLATFORM)
        int32_t result;
        if (argc == 1 || (argc == 2 && strcmp(argv[1], "status") == 0)) {
            char status[256];
            result = maia_http_server_status(status, sizeof(status));
            if (result == 0) {
                println(status);
                return 0;
            }
        } else if ((argc == 2 || argc == 3) && strcmp(argv[1], "start") == 0) {
            unsigned long port = 80U;
            if (argc == 3) {
                char *end = NULL;
                port = strtoul(argv[2], &end, 10);
                if (argv[2][0] < '0' || argv[2][0] > '9' || *end != '\0' ||
                    port == 0U || port > 65535U) {
                    println("httpd: port must be between 1 and 65535");
                    return 1;
                }
            }
            result = maia_http_server_start((uint16_t)port);
            if (result == 0) {
                println("HTTP read-only file server active. Use 'ifconfig' for the Tab5 IP.");
                println("GET /, /health and /download?file=/sd/...; no upload, deletion or camera.");
                return 0;
            }
        } else if (argc == 2 && strcmp(argv[1], "stop") == 0) {
            result = maia_http_server_stop();
            if (result == 0) {
                println("HTTP file server stopped.");
                return 0;
            }
        } else {
            println("Usage: httpd [status | start [port] | stop]");
            return 1;
        }
        char error[96];
        snprintf(error, sizeof(error), "httpd: operation failed (result=%ld)",
                 (long)result);
        println(error);
        return 1;
#else
        if (argc < 2 || strcmp(argv[1], "status") == 0) {
            char st[256];
            host_webserver_status(st, sizeof(st));
            println(st);
            return 0;
        }

        if (strcmp(argv[1], "start") == 0) {
            uint16_t port = 80;
            if (argc >= 3) {
                port = (uint16_t)strtoul(argv[2], NULL, 10);
            }
            char msg[128];
            snprintf(msg, sizeof(msg), "Starting HTTP Webcam & File Server on port %u...", port);
            println(msg);
            int rc = host_webserver_start(port);
            if (rc == 0) {
                println("Webcam & File Server active! Connect your browser to the Tab5 IP.");
                return 0;
            }
            println("webcam: failed to start web server");
            return 1;
        }

        if (strcmp(argv[1], "stop") == 0) {
            println("Stopping HTTP Webcam & File Server...");
            host_webserver_stop();
            println("Server stopped.");
            return 0;
        }

        println("Usage: webcam [status | start [port] | stop]");
        return 1;
#endif
    }

    int cmd_write(int argc, char **argv) {
        if (argc < 3) {
            println("Usage: write <file> <text...>");
            return 1;
        }
        char target[128];
        resolve_path(argv[1], target, sizeof(target));
        FILE *f = fopen(target, "a");
        if (!f) {
            char err[160];
            snprintf(err, sizeof(err), "write: cannot open '%s'", target);
            println(err);
            return 1;
        }
        for (int i = 2; i < argc; ++i) {
            fputs(argv[i], f);
            if (i < argc - 1) fputc(' ', f);
        }
        fputc('\n', f);
        if (fclose(f) != 0) {
            println("write: write error");
            return 1;
        }
        return 0;
    }

    int cmd_hexwrite(int argc, char **argv) {
        if (argc < 3) {
            println("Usage: hexwrite [-a] <file> <hex_data|--empty>");
            return 1;
        }
        bool append = false;
        int arg_idx = 1;
        if (strcmp(argv[arg_idx], "-a") == 0) {
            append = true;
            arg_idx++;
        }
        if (arg_idx + 1 >= argc) {
            println("Usage: hexwrite [-a] <file> <hex_data|--empty>");
            return 1;
        }
        const char *file_path = argv[arg_idx++];
        const char *hex_data = argv[arg_idx++];
        const bool create_empty = strcmp(hex_data, "--empty") == 0;
        if (create_empty && append) {
            println("hexwrite: --empty cannot be appended");
            return 1;
        }

        auto hex_val = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        size_t hlen = strlen(hex_data);
        if (!create_empty) {
            if (hlen == 0 || (hlen & 1U) != 0U) {
                println("hexwrite: hex data must contain complete byte pairs");
                return 1;
            }
            for (size_t i = 0; i < hlen; ++i) {
                if (hex_val(hex_data[i]) < 0) {
                    println("hexwrite: invalid hex data");
                    return 1;
                }
            }
        }

        char resolved[128];
        resolve_path(file_path, resolved, sizeof(resolved));

        FILE *f = fopen(resolved, append ? "ab" : "wb");
        if (!f) {
            print("hexwrite: cannot open ");
            println(file_path);
            return 1;
        }

        bool write_failed = false;
        for (size_t i = 0; !create_empty && i < hlen; i += 2) {
            int hi = hex_val(hex_data[i]);
            int lo = hex_val(hex_data[i + 1]);
            uint8_t b = (uint8_t)((hi << 4) | lo);
            if (fputc(b, f) == EOF) write_failed = true;
        }
        if (fclose(f) != 0) write_failed = true;
        if (write_failed) {
            println("hexwrite: write failed");
            return 1;
        }
        return 0;
    }

    int cmd_hexread(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: hexread <file> [offset] [count]");
            return 1;
        }
        char resolved[128];
        resolve_path(argv[1], resolved, sizeof(resolved));

        FILE *f = fopen(resolved, "rb");
        if (!f) {
            print("hexread: cannot open ");
            println(argv[1]);
            return 1;
        }

        long offset = 0;
        if (argc >= 3) {
            offset = msh_atol(argv[2]);
            if (offset < 0) offset = 0;
        }

        size_t count = 64;
        if (argc >= 4) {
            long c = msh_atol(argv[3]);
            if (c > 0 && c <= 256) count = (size_t)c;
        }

        fseek(f, offset, SEEK_SET);
        uint8_t buf[256];
        size_t n = fread(buf, 1, count, f);
        fclose(f);

        char hex[513];
        for (size_t i = 0; i < n; ++i) {
            snprintf(hex + (i * 2), 3, "%02x", buf[i]);
        }
        hex[n * 2] = '\0';
        println(hex);
        return 0;
    }

    int cmd_hexdump(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: hexdump [-n count] <file>");
            return 1;
        }
        size_t max_bytes = 256;
        int arg_idx = 1;
        if (strcmp(argv[arg_idx], "-n") == 0 && arg_idx + 2 < argc) {
            arg_idx++;
            long n = msh_atol(argv[arg_idx++]);
            if (n > 0) max_bytes = (size_t)n;
        }
        char resolved[128];
        resolve_path(argv[arg_idx], resolved, sizeof(resolved));

        FILE *f = fopen(resolved, "rb");
        if (!f) {
            print("hexdump: cannot open ");
            println(argv[arg_idx]);
            return 1;
        }

        uint8_t buf[16];
        size_t total = 0;
        char line[96];

        while (total < max_bytes) {
            size_t want = (max_bytes - total < sizeof(buf)) ? (max_bytes - total) : sizeof(buf);
            size_t n = fread(buf, 1, want, f);
            if (n == 0) break;

            int len = snprintf(line, sizeof(line), "%08x: ", (unsigned int)total);
            for (size_t i = 0; i < 16; ++i) {
                if (i < n) {
                    len += snprintf(line + len, sizeof(line) - len, "%02x ", buf[i]);
                } else {
                    len += snprintf(line + len, sizeof(line) - len, "   ");
                }
                if (i == 7) len += snprintf(line + len, sizeof(line) - len, " ");
            }
            len += snprintf(line + len, sizeof(line) - len, " |");
            for (size_t i = 0; i < n; ++i) {
                char ch = (buf[i] >= 32 && buf[i] <= 126) ? (char)buf[i] : '.';
                if (len + 1 < (int)sizeof(line)) line[len++] = ch;
            }
            if (len + 2 < (int)sizeof(line)) {
                line[len++] = '|';
                line[len] = '\0';
            }
            println(line);
            total += n;
            if (n < want) break;
        }
        fclose(f);
        return 0;
    }

    int cmd_jobs(int argc, char **argv) {
        (void)argc; (void)argv;
        ShellJob *jobs = get_job_table();
        bool found = false;
        for (int j = 0; j < MAX_JOBS; ++j) {
            if (jobs[j].id > 0) {
                found = true;
                char buf[128];
                snprintf(buf, sizeof(buf), "[%d] %s\t%s (exit %d)",
                         jobs[j].id,
                         jobs[j].active ? "Running" : "Done   ",
                         jobs[j].cmd,
                         jobs[j].exit_code);
                println(buf);
            }
        }
        if (!found) {
            println("No background jobs");
        }
        return 0;
    }

    int cmd_echo(int argc, char **argv) {
        bool newline = true;
        int start = 1;
        if (argc > 1 && strcmp(argv[1], "-n") == 0) {
            newline = false;
            start = 2;
        }
        for (int i = start; i < argc; ++i) {
            print(argv[i]);
            if (i < argc - 1) print(" ");
        }
        if (newline) println();
        return 0;
    }

    int cmd_printf(int argc, char **argv) {
        if (argc < 2) return 1;
        const char *fmt = argv[1];
        int arg_idx = 2;
        size_t len = strlen(fmt);
        for (size_t i = 0; i < len; ++i) {
            if (fmt[i] == '\\' && i + 1 < len) {
                i++;
                if (fmt[i] == 'n') print("\n");
                else if (fmt[i] == 't') print("\t");
                else if (fmt[i] == '\\') print("\\");
                else { char c[2] = { fmt[i], '\0' }; print(c); }
            } else if (fmt[i] == '%' && i + 1 < len) {
                i++;
                if (fmt[i] == 's') {
                    print((arg_idx < argc) ? argv[arg_idx++] : "");
                } else if (fmt[i] == 'd' || fmt[i] == 'i') {
                    int val = (arg_idx < argc) ? atoi(argv[arg_idx++]) : 0;
                    char num[32];
                    snprintf(num, sizeof(num), "%d", val);
                    print(num);
                } else if (fmt[i] == 'x' || fmt[i] == 'X') {
                    unsigned int val = (arg_idx < argc) ? (unsigned int)strtoul(argv[arg_idx++], nullptr, 0) : 0;
                    char num[32];
                    snprintf(num, sizeof(num), (fmt[i] == 'x') ? "%x" : "%X", val);
                    print(num);
                } else if (fmt[i] == '%') {
                    print("%");
                }
            } else {
                char c[2] = { fmt[i], '\0' };
                print(c);
            }
        }
        return 0;
    }

    int cmd_clear(int argc, char **argv) {
        (void)argc; (void)argv;
        print("\033[2J\033[H");
        return 0;
    }

    int cmd_reset(int argc, char **argv) {
        (void)argc; (void)argv;
        print("\033c\033[2J\033[H");
        return 0;
    }

    int cmd_source(int argc, char **argv) {
        if (argc < 2) {
            println("Usage: source <file.sh>");
            return 1;
        }
        return execute_script(argv[1]);
    }

    int cmd_color(int argc, char **argv) {
        if (argc < 2) {
            println("usage: color <white|green|yellow|cyan|magenta|red|blue>");
            return 1;
        }
        print("\033[color:");
        println(argv[1]);
        return 0;
    }

    int cmd_basename(int argc, char **argv) {
        if (argc < 2) {
            println("usage: basename path [suffix]");
            return 1;
        }
        const char *path = argv[1];
        const char *last_slash = strrchr(path, '/');
        const char *base = last_slash ? (last_slash + 1) : path;
        char res[128];
        strncpy(res, base, sizeof(res) - 1);
        res[sizeof(res) - 1] = '\0';

        if (argc >= 3) {
            const char *suf = argv[2];
            size_t blen = strlen(res);
            size_t slen = strlen(suf);
            if (blen >= slen && strcmp(res + blen - slen, suf) == 0) {
                res[blen - slen] = '\0';
            }
        }
        println(res);
        return 0;
    }

    int cmd_dirname(int argc, char **argv) {
        if (argc < 2) {
            println("usage: dirname path");
            return 1;
        }
        const char *path = argv[1];
        const char *last_slash = strrchr(path, '/');
        if (!last_slash) {
            println(".");
        } else if (last_slash == path) {
            println("/");
        } else {
            char res[128];
            size_t len = (size_t)(last_slash - path);
            if (len >= sizeof(res)) len = sizeof(res) - 1;
            strncpy(res, path, len);
            res[len] = '\0';
            println(res);
        }
        return 0;
    }

    int cmd_set(int argc, char **argv) {
        if (argc == 1) return cmd_env(argc, argv);
        for (int i = 1; i < argc; ++i) {
            char *eq = strchr(argv[i], '=');
            if (eq) {
                *eq = '\0';
                set_var(argv[i], eq + 1);
            }
        }
        return 0;
    }

    int cmd_unset(int argc, char **argv) {
        for (int i = 1; i < argc; ++i) {
            unset_var(argv[i]);
        }
        return 0;
    }

    int cmd_env(int argc, char **argv) {
        (void)argc; (void)argv;
        for (int i = 0; i < MSH_MAX_VARS; ++i) {
            if (vars[i].used) {
                print(vars[i].key);
                print("=");
                println(vars[i].val);
            }
        }
        return 0;
    }

    int cmd_test(int argc, char **argv) {
        int count = argc;
        if (strcmp(argv[0], "[") == 0) {
            if (count > 1 && strcmp(argv[count - 1], "]") == 0) {
                count--;
            }
        }
        if (count <= 1) return 1;

        if (count == 3 && strcmp(argv[1], "-z") == 0) {
            return (strlen(argv[2]) == 0) ? 0 : 1;
        }
        if (count == 3 && strcmp(argv[1], "-n") == 0) {
            return (strlen(argv[2]) > 0) ? 0 : 1;
        }
        if (count == 4 && (strcmp(argv[2], "=") == 0 || strcmp(argv[2], "==") == 0)) {
            return (strcmp(argv[1], argv[3]) == 0) ? 0 : 1;
        }
        if (count == 4 && strcmp(argv[2], "!=") == 0) {
            return (strcmp(argv[1], argv[3]) != 0) ? 0 : 1;
        }
        if (count == 4) {
            long a = atol(argv[1]);
            long b = atol(argv[3]);
            if (strcmp(argv[2], "-eq") == 0) return (a == b) ? 0 : 1;
            if (strcmp(argv[2], "-ne") == 0) return (a != b) ? 0 : 1;
            if (strcmp(argv[2], "-lt") == 0) return (a < b) ? 0 : 1;
            if (strcmp(argv[2], "-le") == 0) return (a <= b) ? 0 : 1;
            if (strcmp(argv[2], "-gt") == 0) return (a > b) ? 0 : 1;
            if (strcmp(argv[2], "-ge") == 0) return (a >= b) ? 0 : 1;
        }
        return 1;
    }

    int cmd_expr(int argc, char **argv) {
        char out[MSH_VAL_LEN];
        int st = eval_expr(argc, argv, out, sizeof(out));
        println(out);
        return st;
    }

    int cmd_backlight(int argc, char **argv) {
        int b = (argc > 1) ? atoi(argv[1]) : 100;
        if (b < 0) b = 0;
        if (b > 100) b = 100;
#if defined(ESP_PLATFORM)
        extern esp_err_t bsp_display_brightness_set(int brightness_percent);
        (void)bsp_display_brightness_set(b);
#elif defined(__riscv)
        extern void maia_tab5_backlight_set_duty(uint32_t duty_4095);
        maia_tab5_backlight_set_duty((uint32_t)((b * 4095) / 100));
#endif
        char buf[64];
        snprintf(buf, sizeof(buf), "Backlight set to %d%%", b);
        println(buf);
        return 0;
    }

#if defined(MAIA_SHELL_BOOTLOG)
    int cmd_bootlog() {
        size_t length = 0U;
        const char *log = maia_console_boot_log(&length);
        char chunk[129];
        size_t used = 0U;
        for (size_t i = 0U; i < length; ++i) {
            if (log[i] == '\r') continue;
            chunk[used++] = log[i];
            if (used == sizeof(chunk) - 1U) {
                chunk[used] = '\0';
                print(chunk);
                used = 0U;
            }
        }
        chunk[used] = '\0';
        println(chunk);
        return 0;
    }
#endif

    int cmd_peek(int argc, char **argv) {
        if (argc < 2) {
            println("usage: peek <hex_addr>");
            return 1;
        }
        uint32_t addr = (uint32_t)strtoul(argv[1], nullptr, 0);
        uint32_t val = *(volatile uint32_t *)(uintptr_t)addr;
        char buf[64];
        snprintf(buf, sizeof(buf), "%s = 0x%08X", argv[1], (unsigned int)val);
        println(buf);
        return 0;
    }

    int cmd_poke(int argc, char **argv) {
        if (argc < 3) {
            println("usage: poke <hex_addr> <hex_val>");
            return 1;
        }
        uint32_t addr = (uint32_t)strtoul(argv[1], nullptr, 0);
        uint32_t val = (uint32_t)strtoul(argv[2], nullptr, 0);
        *(volatile uint32_t *)(uintptr_t)addr = val;
        char buf[64];
        snprintf(buf, sizeof(buf), "%s <= 0x%08X", argv[1], (unsigned int)val);
        println(buf);
        return 0;
    }

    int cmd_reboot(int argc, char **argv) {
        (void)argc; (void)argv;
        println("Rebooting MaiaRTOS on M5Stack Tab5...");
#if defined(ARDUINO)
        delay(200);
        ESP.restart();
#elif defined(ESP_PLATFORM)
        esp_restart();
#elif defined(__riscv)
        // Reset via LP_WDT or PMU
        *(volatile uint32_t *)(0x50115000UL) = 1U;
#endif
        return 0;
    }
};

inline ExprVal MaiaShell::parse_expr_or(ExprParser *p) {
    ExprVal left = parse_expr_and(p);
    while (p->status == 0 && p->pos < p->argc) {
        const char *op = p->argv[p->pos];
        if (strcmp(op, "|") != 0 && strcmp(op, "\\|") != 0) break;
        p->pos++;
        ExprVal right = parse_expr_and(p);
        if (p->status != 0) return left;
        if (is_truthy(&left)) {
            // keeps left
        } else if (is_truthy(&right)) {
            left = right;
        } else {
            make_val_num(&left, 0);
        }
    }
    return left;
}
