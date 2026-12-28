/* resample.c - see resample.h */
#include "resample.h"

#include <math.h>

void ohb_filter_begin(OhbFilter *f) {
    const double pi = 3.14159265358979323846, cutoff = 0.94;
    for (int p = 0; p <= OHB_PHASES; p++) {
        double sum = 0;
        for (int j = 0; j < OHB_TAPS; j++) {
            const double x = j - (OHB_TAPS / 2 - 1) - (double)p / OHB_PHASES;
            const double a = pi * x / (OHB_TAPS / 2);
            const double window = 0.42 + 0.50 * cos(a) + 0.08 * cos(2 * a);  /* Blackman */
            const double tap = window * (x == 0 ? cutoff : sin(pi * cutoff * x) / (pi * x));
            sum += tap, f->tap[p][j] = (float)tap;
        }
        for (int j = 0; j < OHB_TAPS; j++) f->tap[p][j] /= (float)sum;
    }
}

float ohb_filtered(const OhbFilter *f, const int16_t *wave, const int8_t *note, double at, int n, int loop, int wrapped) {
    const int k = (int)at, first = k - (OHB_TAPS / 2 - 1);
    const double phase = (at - k) * OHB_PHASES;
    const int p = (int)phase;
    const float part = (float)(phase - p);
    const float *a = f->tap[p], *b = f->tap[p + 1];
    float sum = 0;
    /* Most samples need no boundary checks. At a loop seam, look through
     * it in both directions, even for a loop shorter than the filter. */
    if (first >= (wrapped ? n - loop : 0) && first <= n - OHB_TAPS) {
        for (int j = 0; j < OHB_TAPS; j++) {
            float x = wave ? (float)wave[first + j] : (float)note[first + j];
            sum += x * (a[j] + part * (b[j] - a[j]));
        }
    } else {
        for (int j = 0; j < OHB_TAPS; j++) {
            int i = first + j;
            if (loop && (i >= n || (wrapped && i < n - loop))) {
                i = (i - (n - loop)) % loop;
                i += i < 0 ? n : n - loop;
            }
            if (i < 0 || i >= n) continue;
            float x = wave ? (float)wave[i] : (float)note[i];
            sum += x * (a[j] + part * (b[j] - a[j]));
        }
    }
    return sum / (wave ? 32768.0f : 128.0f);
}
