// WISE FX — DSP building blocks (portable C++17, no dependencies)
#pragma once
#include <cmath>
#include <vector>
#include <complex>
#include <algorithm>
#include <cstdint>
#include <random>
#include <limits>
#include <array>
#include <atomic>

namespace wise {
constexpr double PI = 3.14159265358979323846;
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float dbToGain(float db) { return std::pow(10.f, db / 20.f); }

// One-pole smoother, equivalent to WebAudio setTargetAtTime(value, t, timeConstant)
struct Smooth {
    float v = 0, target = 0, k = 1;
    void setTime(float tc, double sr) { k = tc <= 0 ? 1.f : float(1.0 - std::exp(-1.0 / (tc * sr))); }
    void reset(float x) { v = target = x; }
    inline float next() { v += (target - v) * k; return v; }
};

// Biquad (TDF-II), coefficients follow the Web Audio API spec (LP/HP Q in dB, allpass Q linear)
struct Biquad {
    enum Type { LP, HP, AP, BP };
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = {0, 0}, z2[2] = {0, 0};
    void set(Type t, double f, double q, double sr) {
        f = std::min(std::max(f, 10.0), sr * 0.49);
        double w0 = 2 * PI * f / sr, cw = std::cos(w0), sw = std::sin(w0), alpha;
        if (t == AP || t == BP) alpha = sw / (2 * std::max(q, 1e-4));
        else alpha = sw / (2 * std::pow(10.0, q / 20.0));
        double B0, B1, B2, A0 = 1 + alpha, A1 = -2 * cw, A2 = 1 - alpha;
        if (t == LP) { B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; }
        else if (t == HP) { B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; }
        else if (t == BP) { B0 = alpha; B1 = 0; B2 = -alpha; }
        else { B0 = 1 - alpha; B1 = -2 * cw; B2 = 1 + alpha; }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void bypass() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    inline float run(float x, int c) {
        double y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return float(y);
    }
    // magnitude response for displays
    double mag(double f, double sr) const {
        std::complex<double> z = std::polar(1.0, -2 * PI * f / sr), z2c = z * z;
        return std::abs((b0 + b1 * z + b2 * z2c) / (1.0 + a1 * z + a2 * z2c));
    }
};

// 4-point cubic Hermite on a ring buffer
inline float hermite(const float* b, int mask, double p) {
    double fl = std::floor(p); int i = int(fl); float f = float(p - fl);
    float y0 = b[(i - 1) & mask], y1 = b[i & mask], y2 = b[(i + 1) & mask], y3 = b[(i + 2) & mask];
    float c1 = .5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - .5f * y3, c3 = .5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

// In-place radix-2 complex FFT
struct FFT {
    int n = 0; std::vector<int> rev; std::vector<double> cs, sn;
    void init(int N) {
        n = N; int lg = 0; while ((1 << lg) < n) lg++;
        rev.resize(n); for (int i = 0; i < n; i++) { int r = 0, x = i; for (int b = 0; b < lg; b++) { r = (r << 1) | (x & 1); x >>= 1; } rev[i] = r; }
        cs.resize(n / 2); sn.resize(n / 2);
        for (int i = 0; i < n / 2; i++) { cs[i] = std::cos(-2 * PI * i / n); sn[i] = std::sin(-2 * PI * i / n); }
    }
    void run(double* re, double* im, bool inv) const {
        for (int i = 0; i < n; i++) { int j = rev[i]; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int len = 2; len <= n; len <<= 1) {
            int h = len >> 1, st = n / len;
            for (int i = 0; i < n; i += len) for (int k = 0; k < h; k++) {
                double c = cs[k * st], s = inv ? -sn[k * st] : sn[k * st];
                int p = i + k, q = p + h; double tr = re[q] * c - im[q] * s, ti = re[q] * s + im[q] * c;
                re[q] = re[p] - tr; im[q] = im[p] - ti; re[p] += tr; im[p] += ti;
            }
        }
    }
};

// Windowed-sinc interpolator with anti-aliasing for varispeed playback (32 taps, Blackman-Harris window)
struct SincReader {
    static constexpr int TAPS = 32, HALF = 16, RES = 512;
    std::vector<float> table; // kernel at cutoff 1, oversampled
    SincReader() {
        table.resize(TAPS * RES + 1);
        for (int i = 0; i <= TAPS * RES; i++) {
            double x = double(i) / RES - HALF;
            double s = std::abs(x) < 1e-9 ? 1.0 : std::sin(PI * x) / (PI * x);
            double t = (x + HALF) / TAPS; // 0..1
            double w = 0.35875 - 0.48829 * std::cos(2 * PI * t) + 0.14128 * std::cos(4 * PI * t) - 0.01168 * std::cos(6 * PI * t);
            table[i] = float(s * w);
        }
    }
    inline float k(double x) const { // kernel value at offset x (in samples), cutoff 1
        double p = (x + HALF) * RES; if (p < 0 || p >= TAPS * RES) return 0.f;
        int i = int(p); float f = float(p - i); return table[i] + (table[i + 1] - table[i]) * f;
    }
    // read buffer at fractional position, with cutoff = min(1, 1/|speed|); wrap = true for looping over [0,len)
    template <class Get> inline float read(Get get, double pos, double speed) const {
        double fl = std::floor(pos); double fr = pos - fl; long i0 = long(fl);
        if (fr < 1e-9 && std::abs(speed) <= 1.0 + 1e-9) return get(i0);
        double c = std::min(1.0, 1.0 / std::max(1e-6, std::abs(speed)));
        int half = int(std::ceil(HALF / c)); half = std::min(half, 64);
        double acc = 0, norm = 0;
        for (int j = -half + 1; j <= half; j++) { double x = (j - fr) * c; float w = k(x); acc += w * get(i0 + j); norm += w; }
        return norm > 1e-9 ? float(acc / norm) : 0.f;
    }
};

struct Rng { std::mt19937 g{12345}; float uni() { return std::uniform_real_distribution<float>(0.f, 1.f)(g); } };
} // namespace wise
