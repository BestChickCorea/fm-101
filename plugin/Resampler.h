// SPDX-License-Identifier: MPL-2.0
// The FM-1's 44,117.647 Hz to the host's rate: a 64-point Kaiser-windowed sinc, its phase interpolated.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

class Resampler {
    static constexpr int TAPS = 64, PHASES = 256, PULL = 32, KEEP = 1024;
    std::vector<float> h, l, r;
    double step = 1, at = 0, rate = 48000;
    int have = 0;
    bool same = true;
    static double i0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) s += t *= x * x / (4.0 * k * k); return s; }
public:
    void prepare(double from, double to)
    {
        step = from / to;
        rate = to;
        same = std::fabs(step - 1.0) < 1e-6;
        const double cut = std::min(1.0, to / from) * 0.5, pi = 3.14159265358979323846, beta = 8.0;
        h.assign((size_t)((PHASES + 1) * TAPS), 0.0f);
        for (int p = 0; p <= PHASES; p++) {
            double sum = 0;
            for (int k = 0; k < TAPS; k++) {
                const double x = k - (TAPS / 2 - 1) - (double)p / PHASES, w = 1.0 - x * x / (TAPS / 2.0 * TAPS / 2.0);
                const double s = std::fabs(x) < 1e-9 ? 2 * cut : std::sin(2 * pi * cut * x) / (pi * x);
                const double v = w <= 0 ? 0 : s * i0(beta * std::sqrt(w)) / i0(beta);
                h[(size_t)(p * TAPS + k)] = (float)v;
                sum += v;
            }
            for (int k = 0; k < TAPS; k++) h[(size_t)(p * TAPS + k)] /= (float)sum;
        }
        l.assign(KEEP + PULL, 0.0f);
        r.assign(KEEP + PULL, 0.0f);
        at = 0;
        have = TAPS / 2 - 1;                     // silence before the first sample, so the filter's middle is on time
    }
    /* A note waits for what was asked of the FM-1 ahead of it, then for its next block, as on an FM-1: 0.8 to 3.6 ms
     * (measured: tests/plugin_test.cpp). The host is told the least of that, so nothing comes early. */
    int latency() const { return (int)(0.0007 * rate); }
    template <class Pull> void process(float* outL, float* outR, int n, Pull pull)       // pull(l, r, count)
    {
        if (same) { pull(outL, outR, n); return; }
        for (int i = 0; i < n; i++) {
            const int k0 = (int)at;
            while (have < k0 + TAPS) {
                if (have + PULL > KEEP + PULL) break;
                pull(&l[(size_t)have], &r[(size_t)have], PULL);
                have += PULL;
            }
            const double f = (at - k0) * PHASES;
            const int p = (int)f;
            const float u = (float)(f - p), *a = &h[(size_t)(p * TAPS)], *b = a + TAPS;
            float x = 0, y = 0;
            for (int k = 0; k < TAPS; k++) {
                const float c = a[k] + u * (b[k] - a[k]);
                x += c * l[(size_t)(k0 + k)];
                y += c * r[(size_t)(k0 + k)];
            }
            outL[i] = x; outR[i] = y;
            at += step;
            if (at >= KEEP - TAPS - PULL - 8) {
                const int d = (int)at;
                std::copy(l.begin() + d, l.begin() + have, l.begin());
                std::copy(r.begin() + d, r.begin() + have, r.begin());
                have -= d; at -= d;
            }
        }
    }
};
