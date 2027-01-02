#pragma once

// Borrow NUL-terminated strings for the duration of each call.
extern u8* strncpy(u8* dst, string src, u32 count);
extern u32 strlen(string value);
extern i32 strcmp(string left, string right);
extern i32 strncmp(string left, string right, u32 count);

namespace text {
    // Copy the entire string including its terminator, or leave dst unchanged.
    i32 copy(u8* dst, i32 capacity, string src) {
        if (dst == 0 || src == 0 || capacity <= 0) { return 0; }
        i32 length = strlen(src);
        if (length >= capacity) { return 0; }
        if (dst == src) { return 1; }
        i32 distance = dst - src;
        if (distance >= -length && distance <= length) { return 0; }
        strncpy(dst, src, length + 1);
        return 1;
    }

    u32 byteLength(string value) {
        if (value == 0) { return 0; }
        return strlen(value);
    }

    i32 compare(string left, string right) {
        if (left == right) { return 0; }
        if (left == 0) { return -1; }
        if (right == 0) { return 1; }
        return strcmp(left, right);
    }

    i32 startsWith(string value, string prefix) {
        if (value == 0 || prefix == 0) { return 0; }
        return strncmp(value, prefix, strlen(prefix)) == 0;
    }
}
