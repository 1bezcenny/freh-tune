#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// Realtime TD-PSOLA: pitch and formants move independently. YIN pitch tracking.
struct Engine {
    static constexpr int N = 1 << 15, M = N - 1;
    std::vector<float> in, out, win, frame;
    double sr = 48000, ts = 0, am = 0;
    long long n = 0;
    int maxP = 600, L = 1800;
    float period = 240, corr = 0;
    bool voiced = false;

    void prepare(double s) {
        sr = s; maxP = std::min(int(s / 80.0), 2400); L = 3 * maxP;
        in.assign(N, 0); out.assign(N, 0); win.assign(N, 0); frame.assign(2 * maxP, 0);
        n = 0; ts = 0; am = 0; period = float(s / 200); corr = 0; voiced = false;
    }
    float at(long long i) const { return i < 0 ? 0.f : in[size_t(i & M)]; }

    void detect(float lowHz, float highHz) {
        const int W = maxP, lo = int(sr / highHz), hi = std::min(maxP - 2, int(sr / lowHz));
        float energy = 0;
        for (int i = 0; i < 2 * W; ++i) { frame[i] = at(n - 2 * W + i); energy += frame[i] * frame[i]; }
        voiced = false;
        if (energy / (2 * W) < 1e-6f) return;
        float d[2402]; double sum = 0; d[0] = 1;
        for (int t = 1; t <= hi + 1; ++t) {
            float acc = 0;
            for (int i = 0; i < W; ++i) { float x = frame[i] - frame[i + t]; acc += x * x; }
            sum += acc; d[t] = sum > 0 ? float(acc * t / sum) : 1.f;
        }
        for (int t = std::max(lo, 2); t <= hi; ++t)
            if (d[t] < 0.18f) {
                while (t < hi && d[t + 1] < d[t]) ++t;
                float den = d[t - 1] - 2 * d[t] + d[t + 1];
                period = t + (std::abs(den) > 1e-9f ? 0.5f * (d[t - 1] - d[t + 1]) / den : 0.f);
                voiced = true; return;
            }
    }

    // nearest allowed note; scale: 0 chromatic, 1 major, 2 minor
    static float snap(float midi, int key, int scale) {
        static const int masks[3] = { 0xFFF, 0xAB5, 0x5AD };
        float best = midi, dist = 100;
        for (int k = int(midi) - 2; k <= int(midi) + 3; ++k)
            if ((masks[scale] >> (((k - key) % 12 + 12) % 12)) & 1)
                if (std::abs(k - midi) < dist) { dist = std::abs(k - midi); best = float(k); }
        return best;
    }

    // returns the wet sample, delayed by L; dry gets the matching unprocessed one
    float process(float x, float semis, float formant, float tune, float speedMs,
                  int key, int scale, float lowHz, float highHz, float& dry) {
        in[size_t(n & M)] = x;
        if ((n & 255) == 0) detect(lowHz, highHz);
        const long long o = n - L;
        const float f = formant;
        for (;;) {
            const float T = voiced ? period : float(sr / 200);
            if (ts > double(o) + T / f) break;
            float ratio = 1;
            if (voiced) {
                const float base = std::pow(2.f, semis / 12);
                const float midi = 69 + 12 * std::log2(float(sr) / T * base / 440);
                const float want = (snap(midi, key, scale) - midi) * tune;
                const float a = speedMs < 1 ? 1.f : 1 - std::exp(-T / float(speedMs * 0.001 * sr));
                corr += (want - corr) * a;
                ratio = base * std::pow(2.f, corr / 12);
            }
            if (ts - am > 4 * maxP) am = ts - T;
            while (am + T <= ts) {               // next pitch mark, locked to a waveform peak
                long long c = (long long)(am + T), best = c;
                if (voiced) for (long long i = c - (long long)(T / 8); i <= c + (long long)(T / 8); ++i)
                    if (at(i) > at(best)) best = i;
                am = double(best);
            }
            const float H = T / f;
            for (long long i = (long long)std::ceil(ts - H); i <= (long long)(ts + H); ++i) {
                if (i < o || i < 0) continue;
                const float rel = float(i - ts), w = 0.5f + 0.5f * std::cos(3.14159265f * rel / H);
                const double r = am + rel * f;
                const long long r0 = (long long)std::floor(r);
                const float frac = float(r - r0);
                out[size_t(i & M)] += w * (at(r0) * (1 - frac) + at(r0 + 1) * frac);
                win[size_t(i & M)] += w;
            }
            ts += T / ratio;
        }
        float y = 0; dry = at(o);
        if (o >= 0) {
            const size_t k = size_t(o & M);
            y = out[k] / std::max(win[k], 0.7f);
            out[k] = 0; win[k] = 0;
        }
        ++n; return y;
    }
};
