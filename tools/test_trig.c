/* The angle functions (src/engine/math/trig.c): the same bits on every
 * machine, and beside an x86 processor's own FPU. No game data. From the root:
 * cc -O2 -ffp-contract=off -Wall -Wextra tools/test_trig.c src/engine/math/trig.c \
 *    -lm -o /tmp/test_trig && /tmp/test_trig */
#include <float.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/engine/math/trig.h"

static uint64_t bits(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }
static double number(uint64_t u) { double d; memcpy(&d, &u, 8); return d; }

static uint64_t seed = 0x9E3779B97F4A7C15ull;
static uint64_t next(void) {                       /* xorshift64* */
    seed ^= seed >> 12, seed ^= seed << 25, seed ^= seed >> 27;
    return seed * 0x2545F4914F6CDD1Dull;
}
/* An angle: most within a few turns, some tiny, some far too great. */
static double angle(void) {
    uint64_t r = next();
    int span = (int)(r & 15), e = span < 12 ? -3 + (int)(r >> 4 & 7) : span < 14 ? -60 + (int)(r >> 4 & 63) : (int)(r >> 4 & 63);
    if (e > 62) e = 62;
    return number((r >> 63) << 63 | (uint64_t)(1023 + e) << 52 | next() >> 12);
}

#if (defined(__i386__) || defined(__x86_64__)) && defined(__GNUC__)
#define FPU 1
static double fpu(int f, double x, double y) {     /* rounded to double, as the lift keeps it */
    volatile double out;
    if (f == 0) { __asm__ volatile("fldl %1; fsin; fstpl %0" : "=m"(out) : "m"(x) : "st"); }
    else if (f == 1) { __asm__ volatile("fldl %1; fcos; fstpl %0" : "=m"(out) : "m"(x) : "st"); }
    else { __asm__ volatile("fldl %1; fldl %2; fpatan; fstpl %0" : "=m"(out) : "m"(x), "m"(y) : "st", "st(1)"); }
    return out;
}
#endif

/* One value: into the sum, and against the FPU where there is one. */
static struct { uint64_t sum; long n, near_, far_; } run[3];
static void check(int f, double x, double y) {
    double v = f == 0 ? ohb_fsin(x) : f == 1 ? ohb_fcos(x) : ohb_fpatan(x, y);
    run[f].sum = (run[f].sum ^ bits(v)) * 1099511628211ull;
    run[f].n++;
#ifdef FPU
    double w = fpu(f, x, y);
    if (bits(v) == bits(w)) return;
    uint64_t d = bits(v) > bits(w) ? bits(v) - bits(w) : bits(w) - bits(v);
    if (d == 1) { run[f].near_++; return; }
    run[f].far_++;
    printf("%s(%a, %a) = %a, but %a from this FPU\n", f == 0 ? "fsin" : f == 1 ? "fcos" : "fpatan", x, y, v, w);
#endif
}

int main(void) {
    static const double corner[] = {
        0, DBL_MIN / 4503599627370496.0, 3e-320, 1e-310, DBL_MIN, 1e-300, 1e-160, 1e-20, 0x1p-70, 0x1p-64, 0x1p-54, 0x1p-40,
        0x1p-34, 0x1p-33, 0x1p-32, 0x1p-28, 0x1p-27, 1e-5, 0.4375, 0.5, 0.6875, 0.7853981633974483, 0.785398163397448, 1,
        1.1875, 1.5707963267948966, 2.4375, 3.141592653589793, 3.14159265358979, 6.283185307179586, 100, 0x1p+19, 0x1p+20,
        0x1.fffffffffffffp+19, 1048577, 1e9, 1e15, 1e18, 9.2e18, 1e20, 1e160, 1e300, DBL_MAX, INFINITY
    };
    enum { CORNERS = sizeof corner / sizeof *corner };
    /* What every machine and compiler has to come to. */
    static const uint64_t want[3] = { 0x1bab31d6ff43f0e6ull, 0xba33361823f43b95ull, 0xa5babf6703080e33ull };
    static const char *const name[3] = { "fsin", "fcos", "fpatan" };
    int bad = 0;
    for (int f = 0; f < 3; f++) {
        run[f].sum = 14695981039346656037ull;
        for (int i = 0; i < 2 * CORNERS; i++) {
            double x = i & 1 ? -corner[i / 2] : corner[i / 2];
            if (f < 2 && fabs(x) < 0x1p+63) check(f, x, 0);
            for (int k = 0; f == 2 && k < 2 * CORNERS; k++) check(f, x, k & 1 ? -corner[k / 2] : corner[k / 2]);
        }
        for (long i = 0; i < 200000; i++) {
            double x = angle();
            check(f, x, f == 2 ? angle() : 0);
        }
        printf("%-6s %016" PRIx64 "%s", name[f], run[f].sum, run[f].sum == want[f] ? "" : "  NOT the known value");
#ifdef FPU
        printf("; of %ld, this FPU has %ld a last place away and %ld further", run[f].n, run[f].near_, run[f].far_);
#endif
        printf("\n");
        if (run[f].sum != want[f] || run[f].far_ || run[f].near_ > 100) bad = 1;
    }
    return bad;
}
