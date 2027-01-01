#pragma once

// Borrow NUL-terminated strings for the duration of each call.
extern u32 strlen(string value);
extern i32 strcmp(string left, string right);
extern i32 strncmp(string left, string right, u32 count);

namespace text {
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
