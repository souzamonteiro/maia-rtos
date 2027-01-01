#pragma once

// Raw loader imports. Prefer the capacity-checked wrappers below.
extern u8* memcpy(u8* dst, u8* src, u32 count);
extern u8* memmove(u8* dst, u8* src, u32 count);
extern u8* memset(u8* dst, i32 value, u32 count);
extern i32 memcmp(u8* left, u8* right, u32 count);

namespace buffer {
    i32 fits(u8* data, i32 capacity, i32 count) {
        if (count < 0 || capacity < count) { return 0; }
        return count == 0 || data != 0;
    }

    i32 fill(u8* dst, i32 capacity, i32 value, i32 count) {
        if (!fits(dst, capacity, count)) { return 0; }
        if (count > 0) { memset(dst, value, count); }
        return 1;
    }

    i32 copy(u8* dst, i32 space, u8* src, i32 available, i32 count) {
        if (!fits(dst, space, count) || !fits(src, available, count)) { return 0; }
        if (count == 0) { return 1; }
        // RV32 byte distance avoids forming either one-past-end address.
        i32 distance = dst - src;
        if (distance > -count && distance < count) { return 0; }
        memcpy(dst, src, count);
        return 1;
    }

    i32 move(u8* dst, i32 space, u8* src, i32 available, i32 count) {
        if (!fits(dst, space, count) || !fits(src, available, count)) { return 0; }
        if (count > 0) { memmove(dst, src, count); }
        return 1;
    }

    i32 equal(u8* left, i32 leftSize, u8* right, i32 rightSize) {
        if (leftSize != rightSize) { return 0; }
        if (!fits(left, leftSize, leftSize) || !fits(right, rightSize, rightSize)) { return 0; }
        if (leftSize == 0) { return 1; }
        return memcmp(left, right, leftSize) == 0;
    }
}
