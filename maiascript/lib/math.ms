/**
 * @file math.ms
 * @brief Math Library with Scientific, Arithmetic and Trigonometric Functions for MaiaScript Native.
 * @author Roberto & MaiaOS Team
 */

#pragma once

extern f32 powf(f32 base, f32 exponent);

namespace math {
    f32 power(f32 base, f32 exponent) {
        return powf(base, exponent);
    }

    /**
     * @brief Returns the absolute value of an integer.
     * @param {i32} v - Input value.
     * @return {i32} Corresponding positive value.
     */
    i32 abs(i32 v) {
        if (v < 0) {
            return -v;
        }
        return v;
    }

    /**
     * @brief Returns the absolute value of a floating-point number.
     * @param {f32} v - Input value.
     * @return {f32} Corresponding positive value.
     */
    f32 fabs(f32 v) {
        if (v < 0.0) {
            return -v;
        }
        return v;
    }

    /**
     * @brief Returns the smaller of two integers.
     * @param {i32} a - First value.
     * @param {i32} b - Second value.
     * @return {i32} The smaller value.
     */
    i32 min(i32 a, i32 b) {
        if (a < b) {
            return a;
        }
        return b;
    }

    /**
     * @brief Returns the larger of two integers.
     * @param {i32} a - First value.
     * @param {i32} b - Second value.
     * @return {i32} The larger value.
     */
    i32 max(i32 a, i32 b) {
        if (a > b) {
            return a;
        }
        return b;
    }

    /**
     * @brief Clamps an integer value to a bounded range [lo, hi].
     * @param {i32} v - Input value.
     * @param {i32} lo - Lower bound.
     * @param {i32} hi - Upper bound.
     * @return {i32} Value clamped to the range.
     */
    i32 clamp(i32 v, i32 lo, i32 hi) {
        if (v < lo) {
            return lo;
        }
        if (v > hi) {
            return hi;
        }
        return v;
    }

    /**
     * @brief Clamps a floating-point value to the range [lo, hi].
     * @param {f32} v - Input value.
     * @param {f32} lo - Lower bound.
     * @param {f32} hi - Upper bound.
     * @return {f32} Value clamped to the range.
     */
    f32 fclamp(f32 v, f32 lo, f32 hi) {
        if (v < lo) {
            return lo;
        }
        if (v > hi) {
            return hi;
        }
        return v;
    }

    /**
     * @brief Computes the approximate square root of a floating-point number using the Newton-Raphson method.
     * @param {f32} x - Input value (must be >= 0.0).
     * @return {f32} Square root of x.
     */
    f32 sqrt(f32 x) {
        if (x <= 0.0) {
            return 0.0;
        }
        f32 guess = x / 2.0;
        for (i32 i = 0; i < 12; i++) {
            guess = (guess + x / guess) / 2.0;
        }
        return guess;
    }

    /**
     * @brief Raises an integer base to a non-negative integer power.
     * @param {i32} base - Integer base.
     * @param {i32} exp - Exponent.
     * @return {i32} Result of base^exp.
     */
    i32 pow(i32 base, i32 exp) {
        i32 res = 1;
        for (i32 i = 0; i < exp; i++) {
            res = res * base;
        }
        return res;
    }

    /**
     * @brief Raises a floating-point base to an integer exponent.
     * @param {f32} base - Floating-point base.
     * @param {i32} exp - Integer exponent.
     * @return {f32} Result of base^exp.
     */
    f32 fpow(f32 base, i32 exp) {
        f32 res = 1.0;
        i32 e = exp;
        if (e < 0) {
            e = 0 - e;
        }
        for (i32 i = 0; i < e; i++) {
            res = res * base;
        }
        if (exp < 0 && res != 0.0) {
            return 1.0 / res;
        }
        return res;
    }

    /**
     * @brief Returns the value of the mathematical constant Pi (3.14159265).
     * @return {f32} Value of Pi in single precision.
     */
    f32 pi() {
        return 3.14159265;
    }

    /**
     * @brief Returns the value of Euler's constant (2.71828182).
     * @return {f32} Value of E in single precision.
     */
    f32 e() {
        return 2.71828182;
    }

    /**
     * @brief Reduces an angle in radians to the range [-PI, PI].
     * @param {f32} rad - Angle in radians.
     * @return {f32} Reduced angle.
     */
    f32 wrapAngle(f32 rad) {
        f32 two_pi = 6.2831853;
        while (rad > 3.14159265) {
            rad = rad - two_pi;
        }
        while (rad < -3.14159265) {
            rad = rad + two_pi;
        }
        return rad;
    }

    /**
     * @brief Computes the sine of an angle in radians by Taylor Series expansion.
     * @param {f32} rad - Angle in radians.
     * @return {f32} Sine of the angle.
     */
    f32 sin(f32 rad) {
        f32 x = wrapAngle(rad);
        f32 x2 = x * x;
        f32 x3 = x * x2;
        f32 x5 = x3 * x2;
        f32 x7 = x5 * x2;
        f32 x9 = x7 * x2;
        // x - x^3/6 + x^5/120 - x^7/5040 + x^9/362880
        return x - (x3 / 6.0) + (x5 / 120.0) - (x7 / 5040.0) + (x9 / 362880.0);
    }

    /**
     * @brief Computes the cosine of an angle in radians by Taylor Series expansion.
     * @param {f32} rad - Angle in radians.
     * @return {f32} Cosine of the angle.
     */
    f32 cos(f32 rad) {
        f32 x = wrapAngle(rad);
        f32 x2 = x * x;
        f32 x4 = x2 * x2;
        f32 x6 = x4 * x2;
        f32 x8 = x6 * x2;
        // 1 - x^2/2 + x^4/24 - x^6/720 + x^8/40320
        return 1.0 - (x2 / 2.0) + (x4 / 24.0) - (x6 / 720.0) + (x8 / 40320.0);
    }

    /**
     * @brief Computes the tangent of an angle in radians (sin/cos).
     * @param {f32} rad - Angle in radians.
     * @return {f32} Tangent of the angle.
     */
    f32 tan(f32 rad) {
        f32 c = cos(rad);
        if (fabs(c) < 0.00001) {
            return 999999.0;
        }
        return sin(rad) / c;
    }

    /**
     * @brief Computes the exponential function e^x by Taylor Series expansion.
     * @param {f32} x - Exponent.
     * @return {f32} Value of e^x.
     */
    f32 exp(f32 x) {
        if (x > 15.0) {
            x = 15.0;
        }
        if (x < -15.0) {
            return 0.0;
        }
        f32 term = 1.0;
        f32 sum = 1.0;
        for (i32 i = 1; i <= 14; i++) {
            term = term * (x / (i + 0.0));
            sum = sum + term;
        }
        return sum;
    }

    /**
     * @brief Computes the natural logarithm ln(x) for x > 0.
     * @param {f32} x - Positive value.
     * @return {f32} Natural logarithm of x.
     */
    f32 ln(f32 x) {
        if (x <= 0.0) {
            return -999999.0;
        }
        f32 k = 0.0;
        while (x > 2.0) {
            x = x / 2.71828182;
            k = k + 1.0;
        }
        while (x < 0.5) {
            x = x * 2.71828182;
            k = k - 1.0;
        }
        f32 y = (x - 1.0) / (x + 1.0);
        f32 y2 = y * y;
        f32 term = y;
        f32 sum = y;
        i32 i = 3;
        while (i <= 13) {
            term = term * y2;
            sum = sum + (term / (i + 0.0));
            i = i + 2;
        }
        return (2.0 * sum) + k;
    }

    /**
     * @brief Computes the base-10 logarithm of x.
     * @param {f32} x - Positive value.
     * @return {f32} log10(x).
     */
    f32 log10(f32 x) {
        return ln(x) / 2.30258509;
    }
}
