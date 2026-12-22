/*
 * trig.c - fsin, fcos and fpatan in plain doubles (trig.h).
 *
 * The FPU works these out to 64 bits, whatever precision it is set to, and
 * the lift then keeps a double. So does this: sums of two doubles carry the
 * result past 64 bits, and it is rounded twice, as the FPU's is.
 *
 * The FPU also reduces an angle with pi cut to 66 bits, and that shows: the
 * sine of the double nearest pi is 1.22460635e-16 there, 1.22464680e-16 in
 * truth. So the reduction here has those 66 bits.
 *
 * tools/test_trig.c sets it beside a processor's own. Only +, -, * and / of
 * doubles, in the order written: compile without fused multiply-adds
 * (-ffp-contract=off), and in 32 bits with SSE's arithmetic.
 */
#include <stdint.h>
#include "trig.h"

/* ---- a number as the sum of two doubles, the second under half the first's last place ---- */

typedef struct { double hi, lo; } two;

static two join(double a, double b) {                /* |a| >= |b|, or a is 0 */
    double s = a + b;
    two r = { s, b - (s - a) };
    return r;
}
static two sum(double a, double b) {
    double s = a + b, t = s - a;
    two r = { s, (a - (s - t)) + (b - t) };
    return r;
}
static two product(double a, double b) {             /* Dekker's: each factor in two halves of 26 bits */
    double p = a * b, t = 0x1.000002p+27 * a, ah = t - (t - a), al = a - ah;
    t = 0x1.000002p+27 * b;
    double bh = t - (t - b), bl = b - bh;
    two r = { p, ((ah * bh - p) + ah * bl + al * bh) + al * bl };
    return r;
}
static two add(two a, two b) {
    two s = sum(a.hi, b.hi), t = sum(a.lo, b.lo);
    s = join(s.hi, s.lo + t.hi);
    return join(s.hi, s.lo + t.lo);
}
static two multiply(two a, two b) {
    two p = product(a.hi, b.hi);
    return join(p.hi, p.lo + (a.hi * b.lo + a.lo * b.hi));
}
static two negative(two a) { two r = { -a.hi, -a.lo }; return r; }
static two divide(two a, two b) {
    double q = a.hi / b.hi;
    two part = { q, 0 };
    two rest = add(a, negative(multiply(b, part)));
    two more = join(q, rest.hi / b.hi);
    rest = add(a, negative(multiply(b, more)));
    return join(more.hi, more.lo + rest.hi / b.hi);
}

/* As the FPU leaves it: rounded to 64 bits, then to the double the lift keeps. */
static double rounded(two v) {
    int e;
    v = join(v.hi, v.lo);
    double m = frexp(v.hi, &e);
    if (fabs(m) == 0.5 && (m < 0) == (v.lo > 0)) e--;    /* just under a power of two the last place is half as wide */
    if (v.hi == 0 || e < -900) return v.hi + v.lo;
    double place = ldexp(1.0, e - 64), n = v.lo / place;  /* |n| <= 1024: to the nearest whole, ties to even */
    n = (n + 0x1.8p+52) - 0x1.8p+52;
    return v.hi + n * place;
}

/* x + c[0] x z + c[1] x z^2 ..., with z = x^2 (or its first factor left out: x is 1). */
static two series(two x, two z, const two *c, int n) {
    two s = c[n - 1];
    for (int k = n - 2; k >= 0; k--) s = add(multiply(s, z), c[k]);
    return add(x, multiply(multiply(x, z), s));
}

/* ---- sine and cosine -------------------------------------------------------- */

/* The sine and cosine of |x| <= pi/4: (-1)^k / (2k+1)! and (-1)^k / (2k)! from k = 1. */
static two sine(two x) {
    static const two c[] = {
        { -0x1.5555555555555p-3, -0x1.5555555555555p-57 }, { 0x1.1111111111111p-7, 0x1.1111111111111p-63 },
        { -0x1.a01a01a01a01ap-13, -0x1.a01a01a01a01ap-73 }, { 0x1.71de3a556c734p-19, -0x1.c154f8ddc6c00p-73 },
        { -0x1.ae64567f544e4p-26, 0x1.c062e06d1f209p-80 }, { 0x1.6124613a86d09p-33, 0x1.f28e0cc748ebep-87 },
        { -0x1.ae7f3e733b81fp-41, -0x1.1d8656b0ee8cbp-97 }, { 0x1.952c77030ad4ap-49, 0x1.ac981465ddc6cp-103 },
        { -0x1.2f49b46814157p-57, -0x1.2650f61dbdcb4p-112 }, { 0x1.71b8ef6dcf572p-66, -0x1.d043ae40c4647p-120 },
        { -0x1.761b41316381ap-75, 0x1.3423c7d91404fp-130 }
    };
    return series(x, multiply(x, x), c, (int)(sizeof c / sizeof *c));
}
static two cosine(two x) {
    static const two c[] = {
        { -0x1.0000000000000p-1, 0 }, { 0x1.5555555555555p-5, 0x1.5555555555555p-59 },
        { -0x1.6c16c16c16c17p-10, 0x1.f49f49f49f49fp-65 }, { 0x1.a01a01a01a01ap-16, 0x1.a01a01a01a01ap-76 },
        { -0x1.27e4fb7789f5cp-22, -0x1.cbbc05b4fa99ap-76 }, { 0x1.1eed8eff8d898p-29, -0x1.2aec959e14c06p-83 },
        { -0x1.93974a8c07c9dp-37, -0x1.05d6f8a2efd1fp-92 }, { 0x1.ae7f3e733b81fp-45, 0x1.1d8656b0ee8cbp-101 },
        { -0x1.6827863b97d97p-53, -0x1.eec01221a8b0bp-107 }, { 0x1.e542ba4020225p-62, 0x1.ea72b4afe3c2fp-120 },
        { -0x1.0ce396db7f853p-70, 0x1.aebcdbd20331cp-124 }, { 0x1.f2cf01972f578p-80, -0x1.9ada5fcc1ab14p-135 }
    };
    static const two one = { 1.0, 0 };
    return series(one, multiply(x, x), c, (int)(sizeof c / sizeof *c));
}

/* x = n * pi/2 + rest, with the FPU's pi and |rest| <= pi/4, exactly; the last two bits of n. */
#define HALF_PI_HI 0x1.921fb544p+0                   /* the first 33 bits, and the other 33 */
#define HALF_PI_LO 0x1.0b4611a6p-34
static unsigned reduce(double x, two *rest) {
    double m = fabs(x), n;
    if (m < 0x1p+20) {                               /* n times either half is exact */
        n = (double)(int32_t)(m * 0x1.45f306dc9c883p-1 + 0.5);
        *rest = sum(m - n * HALF_PI_HI, -(n * HALF_PI_LO));
    } else {
        /* Further than any angle the game turns through: the same by long
         * division, m = f * 2^e, in units of 2^-65 (pi/2 is then the 66-bit
         * integer 3:243F6A8885A308D3). Two bits of quotient are enough. */
        int e;
        uint64_t f = (uint64_t)(frexp(m, &e) * 0x1p+53), hi = 0, lo = 0;
        unsigned q = 0;
        for (int bit = 52 + (e + 12); bit >= 0; bit--) {
            uint64_t next = bit >= e + 12 ? f >> (bit - (e + 12)) & 1u : 0;
            hi = hi << 1 | lo >> 63, lo = lo << 1 | next, q <<= 1;
            if (hi > 3u || (hi == 3u && lo >= 0x243F6A8885A308D3ull)) {
                hi -= 3u + (lo < 0x243F6A8885A308D3ull), lo -= 0x243F6A8885A308D3ull, q |= 1u;
            }
        }
        /* What is left, 0 to pi/2, in two exact doubles; past pi/4 it counts back from the next quarter. */
        double a = (double)hi * 0x1p-1 + (double)(lo >> 32) * 0x1p-33, b = (double)(lo & 0xFFFFFFFFu) * 0x1p-65;
        n = (double)(q & 3u);
        if (a > 0x1.921fb54442d18p-1) a -= HALF_PI_HI, b -= HALF_PI_LO, n += 1.0;
        *rest = sum(a, b);
    }
    unsigned quarter = (unsigned)n & 3u;
    if (x < 0) *rest = negative(*rest), quarter = (0u - quarter) & 3u;
    return quarter;
}

double ohb_fsin(double x) {
    two r;
    if (!(fabs(x) < 0x1p+63)) return x - x;          /* not a number; the FPU leaves a greater angle alone, and the lift sees to that */
    if (fabs(x) < 0x1p-33) return x;                 /* and zero keeps its sign */
    unsigned quarter = reduce(x, &r);
    r = quarter & 1u ? cosine(r) : sine(r);
    return rounded(quarter & 2u ? negative(r) : r);
}
double ohb_fcos(double x) {
    two r;
    if (!(fabs(x) < 0x1p+63)) return x - x;
    unsigned quarter = reduce(x, &r) + 1u;           /* the sine a quarter turn on */
    r = quarter & 1u ? cosine(r) : sine(r);
    return rounded(quarter & 2u ? negative(r) : r);
}

/* ---- the angle of a point ---------------------------------------------------- */

/* The arctangent of 0 <= t <= 1: from the nearest sixteenth's, and the rest,
 * which is under a 32nd: (-1)^k / (2k+1) from k = 1. */
static two arctangent(two t) {
    static const two at[17] = {
        { 0, 0 }, { 0x1.ff55bb72cfdeap-5, -0x1.c934d86d23f1dp-60 },
        { 0x1.fd5ba9aac2f6ep-4, -0x1.cd37686760c17p-59 }, { 0x1.7b97b4bce5b02p-3, 0x1.347b0b4f881cap-58 },
        { 0x1.f5b75f92c80ddp-3, 0x1.8ab6e3cf7afbdp-57 }, { 0x1.362773707ebccp-2, -0x1.963a544b672d8p-57 },
        { 0x1.6f61941e4def1p-2, -0x1.c63aae6f6e918p-56 }, { 0x1.a64eec3cc23fdp-2, -0x1.24dec1b50b7ffp-56 },
        { 0x1.dac670561bb4fp-2, 0x1.a2b7f222f65e2p-56 }, { 0x1.0657e94db30d0p-1, -0x1.d5b495f6349e6p-56 },
        { 0x1.1e00babdefeb4p-1, -0x1.928df287a668fp-58 }, { 0x1.345f01cce37bbp-1, 0x1.1021137c71102p-55 },
        { 0x1.4978fa3269ee1p-1, 0x1.2419a87f2a458p-56 }, { 0x1.5d58987169b18p-1, 0x1.0028e4bc5e7cap-57 },
        { 0x1.700a7c5784634p-1, -0x1.8c34d25aadef6p-56 }, { 0x1.819d0b7158a4dp-1, -0x1.bf76229d3b917p-56 },
        { 0x1.921fb54442d18p-1, 0x1.1a62633145c07p-55 }
    };
    static const two c[] = {
        { -0x1.5555555555555p-2, -0x1.5555555555555p-56 }, { 0x1.999999999999ap-3, -0x1.999999999999ap-57 },
        { -0x1.2492492492492p-3, -0x1.2492492492492p-57 }, { 0x1.c71c71c71c71cp-4, 0x1.c71c71c71c71cp-58 },
        { -0x1.745d1745d1746p-4, 0x1.745d1745d1746p-59 }, { 0x1.3b13b13b13b14p-4, -0x1.3b13b13b13b14p-58 },
        { -0x1.1111111111111p-4, -0x1.1111111111111p-60 }, { 0x1.e1e1e1e1e1e1ep-5, 0x1.e1e1e1e1e1e1ep-61 },
        { -0x1.af286bca1af28p-5, -0x1.af286bca1af28p-59 }
    };
    int k = (int)(t.hi * 16.0 + 0.5);
    if (k) {                                         /* tan(a - b) = (tan a - tan b) / (1 + tan a tan b) */
        two from = { -k / 16.0, 0 }, one = { 1.0, 0 };
        t = divide(add(t, from), add(one, negative(multiply(t, from))));
    }
    return add(at[k], series(t, multiply(t, t), c, (int)(sizeof c / sizeof *c)));
}

double ohb_fpatan(double y, double x) {
    static const two half = { 0x1.921fb54442d18p+0, 0x1.1a62633145c07p-54 }, whole = { 0x1.921fb54442d18p+1, 0x1.1a62633145c07p-53 };
    static const two none = { 0, 0 };
    if (isnan(x) || isnan(y)) return x + y;
    double ax = fabs(x), ay = fabs(y);
    two a, t = none;
    if (isinf(ax) && isinf(ay)) ax = ay = 1.0;       /* halfway */
    if (ay == 0 || isinf(ax)) a = none;
    else if (ax == 0 || isinf(ay)) a = half;
    else {
        int ex, ey, steep = ay > ax;
        two nx = { frexp(ax, &ex), 0 }, ny = { frexp(ay, &ey), 0 };   /* apart from their exponents: nothing overflows */
        int less = steep ? ey - ex : ex - ey;
        if (!steep && less > 70 && !signbit(x)) {    /* its own tangent, all but */
            t = ny.hi == 0 ? none : divide(ny, nx);
            double v = less > 1020 ? ay / ax : ldexp(rounded(t), -less);
            return signbit(y) ? -v : v;
        }
        if (less <= 70) {
            t = steep ? divide(nx, ny) : divide(ny, nx);
            t.hi = ldexp(t.hi, -less), t.lo = ldexp(t.lo, -less);
            t = arctangent(t);
        }
        a = steep ? add(half, negative(t)) : t;
    }
    if (signbit(x)) a = add(whole, negative(a));
    double v = rounded(a);
    return signbit(y) ? -v : v;
}
