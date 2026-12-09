// WISE FX — effect modules (port of the FINAL 0412 web engine, upgraded where noted)
#pragma once
#include "wise_dsp.h"

namespace wise {

// Phase-locked phase vocoder pitch shifter (identity phase locking + transient phase reset), stereo
class PVShifter {
public:
    void prepare(int N = 4096, int Hs = 1024) {
        this->N = N; this->Hs = Hs; R = 1 << 17; RM = R - 1; fft.init(N);
        for (int c = 0; c < 2; c++) { inb[c].assign(R, 0.f); osb[c].assign(R, 0.f); ph[c].assign(N / 2 + 1, 0); pph[c].assign(N / 2 + 1, 0); sph[c].assign(N / 2 + 1, 0); }
        win.resize(N); for (int i = 0; i < N; i++) win[i] = .5 - .5 * std::cos(2 * PI * i / N);
        re.resize(N); im.resize(N); mag.resize(N / 2 + 1); prevMag.assign(N / 2 + 1, 0); owner.resize(N / 2 + 1);
        norm = 0; for (double v : win) norm += v * v; norm /= Hs; w = 0; qs = 0; reset();
    }
    void reset() { for (int c = 0; c < 2; c++) std::fill(osb[c].begin(), osb[c].end(), 0.f); std::fill(prevMag.begin(), prevMag.end(), 0); first = true; ta = double(w) - N / 2 - 4 * Hs; ps = (long long)std::floor(qs); }
    inline void push(float a, float b) { inb[0][w & RM] = a; inb[1][w & RM] = b; w++; }
    inline void run(float a, float b, double r, float& oL, float& oR) {
        push(a, b);
        while (ta + N / 2 <= double(w) && double(ps) < qs + N * 2) frame(Hs / r);
        long long f0 = (long long)std::floor(qs); float f = float(qs - f0);
        auto rd = [&](const std::vector<float>& o) { float y0 = o[(f0 - 1) & RM], y1 = o[f0 & RM], y2 = o[(f0 + 1) & RM], y3 = o[(f0 + 2) & RM];
            float c1 = .5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - .5f * y3, c3 = .5f * (y3 - y0) + 1.5f * (y1 - y2); return ((c3 * f + c2) * f + c1) * f + y1; };
        oL = rd(osb[0]); oR = rd(osb[1]); long long cl = (f0 - 4) & RM; osb[0][cl] = 0; osb[1][cl] = 0; qs += r;
    }
private:
    int N = 4096, Hs = 1024, R = 0, RM = 0; FFT fft; std::vector<float> inb[2], osb[2];
    std::vector<double> win, re, im, mag, prevMag, ph[2], pph[2], sph[2]; std::vector<int> owner;
    long long w = 0, ps = 0; double ta = 0, qs = 0, norm = 1; bool first = true;
    void frame(double Ha) {
        const int K = N / 2; long long t0 = (long long)std::llround(ta);
        for (int c = 0; c < 2; c++) {
            for (int i = 0; i < N; i++) { re[i] = inb[c][(t0 - N / 2 + i) & RM] * win[i]; im[i] = 0; }
            fft.run(re.data(), im.data(), false);
            for (int k = 0; k <= K; k++) { double m = std::hypot(re[k], im[k]); if (c == 0) mag[k] = m; else mag[k] += m; ph[c][k] = std::atan2(im[k], re[k]); }
        }
        double fl = 0, tot = 0; for (int k = 1; k <= K; k++) { double d = mag[k] - prevMag[k]; if (d > 0) fl += d; tot += mag[k]; }
        bool trans = !first && fl > .55 * tot && tot > 1e-3; prevMag = mag;
        std::vector<int> peaks; for (int k = 2; k < K - 1; k++) if (mag[k] > mag[k - 1] && mag[k] >= mag[k + 1] && mag[k] > mag[k - 2] && mag[k] >= mag[k + 2]) peaks.push_back(k);
        { size_t pi = 0; for (int k = 0; k <= K; k++) { while (pi + 1 < peaks.size() && std::abs(peaks[pi + 1] - k) < std::abs(peaks[pi] - k)) pi++; owner[k] = peaks.empty() ? k : peaks[pi]; } }
        for (int c = 0; c < 2; c++) {
            auto& P = ph[c]; auto& PP = pph[c]; auto& SP = sph[c];
            auto adv = [&](int k) { double dp = P[k] - PP[k] - 2 * PI * k * Ha / N; dp -= 2 * PI * std::round(dp / (2 * PI)); SP[k] += (2 * PI * k / N + dp / Ha) * Hs; };
            if (first || trans) SP = P;
            else if (peaks.empty()) for (int k = 0; k <= K; k++) adv(k);
            else { for (int k : peaks) adv(k); for (int k = 0; k <= K; k++) { int p = owner[k]; if (p != k) SP[k] = SP[p] + (P[k] - P[p]); } }
            PP = P;
            for (int i = 0; i < N; i++) { re[i] = inb[c][(t0 - N / 2 + i) & RM] * win[i]; im[i] = 0; }
            fft.run(re.data(), im.data(), false);
            for (int k = 0; k <= K; k++) { double m = std::hypot(re[k], im[k]); re[k] = m * std::cos(SP[k]); im[k] = m * std::sin(SP[k]); if (k > 0 && k < K) { re[N - k] = re[k]; im[N - k] = -im[k]; } }
            fft.run(re.data(), im.data(), true);
            double sc = 1.0 / (N * norm); for (int i = 0; i < N; i++) osb[c][(ps + i) & RM] += float(re[i] * win[i] * sc);
        }
        first = false; ps += Hs; ta += Ha;
    }
};

// FREEZE (granular), PITCH (PV), CRUSH and PHASER — same signal order as the web engine
struct DspBlock {
    double sr = 48000;
    bool fOn = false, pOn = false, cOn = false, phOn = false;
    float fsize = 5000, spread = .3f, fmix = 1, fr = 1, ratio = 1, pmix = 1, bits = 16, rate = 1, cmix = 1;
    float pinc = 0, pdepth = .8f, pfb = 0, pmx = 1; int pst = 8;
    void prepare(double s) {
        sr = s; fr0.assign(65536, 0); fr1.assign(65536, 0); fz0.assign(FZ, 0); fz1.assign(FZ, 0);
    }
    inline void process(float& x0, float& x1) {
        fr0[fw] = x0; fr1[fw] = x1; fw = (fw + 1) & 65535;
        // FREEZE: 4 overlapping grains (75 % overlap) with power-complementary sine windows: the frozen
        // cloud keeps a constant loudness (no pulsing between grains), cubic (Hermite) interpolation
        if (fOn && !fzOn) { for (int i = 0; i < FZ; i++) { int j = (fw - FZ + i) & 65535; fz0[i] = fr0[j]; fz1[i] = fr1[j]; } gl = std::max(64, int(fsize)); for (int k = 0; k < 4; k++) { gp[k] = gl * k / 4; gs[k] = newG(); } fzLvl = 0; }
        fzOn = fOn;
        if (fzOn) {
            float y0 = 0, y1 = 0;
            for (int k = 0; k < 4; k++) {
                const float w = std::sin(float(PI) * gp[k] / gl);
                const double r = std::min(double(FZ - 4), gs[k] + gp[k] * double(fr)); const int i = std::max(1, int(r)); const float f = float(r - i);
                y0 += w * h4(fz0[size_t(i - 1)], fz0[size_t(i)], fz0[size_t(i + 1)], fz0[size_t(i + 2)], f);
                y1 += w * h4(fz1[size_t(i - 1)], fz1[size_t(i)], fz1[size_t(i + 1)], fz1[size_t(i + 2)], f);
                if (++gp[k] >= gl) { gp[k] = 0; if (k == 0) gl = std::max(64, int(fsize)); gs[k] = newG(); }
            }
            fzLvl += (1 - fzLvl) * .004f;   // short fade-in, no click when the freeze starts
            const float m = fzLvl * fmix; x0 += (y0 * .7071f - x0) * m; x1 += (y1 * .7071f - x1) * m;
        }
        if (cOn) { float q = std::pow(2.f, bits - 1); if (++cph >= int(rate)) { cph = 0; h0 = std::round(x0 * q) / q; h1 = std::round(x1 * q) / q; } x0 += (h0 - x0) * cmix; x1 += (h1 - x1) * cmix; }
        // PHASER: 4/8/12 first-order all-pass stages, swept exponentially around 700 Hz. DEPTH opens the
        // sweep from a static colour (0) to 60 Hz … 8 kHz (1); FEEDBACK gives the singing resonance (soft-
        // clipped, so it never runs away); left and right sweep 90 degrees apart for width.
        // Coefficients glide per sample, so even fast rates and full depth stay free of zipper noise.
        if (phOn || phLvl > 1e-4f) {
            phLvl += ((phOn ? 1.f : 0.f) - phLvl) * .003f;
            if ((cnt++ & 7) == 0) {
                plp += pinc * 8; if (plp >= 1) plp -= 1;
                const double oct = .25 + pdepth * 3.5;    // half-range of the sweep in octaves
                auto fq = [&](float ph) { return 700.0 * std::pow(2.0, oct * (2 * sw(ph) - 1)); };
                pt0 = apc(fq(plp)); pt1 = apc(fq(std::fmod(plp + .25f, 1.f)));
            }
            pa0 += (pt0 - pa0) * .08; pa1 += (pt1 - pa1) * .08;
            double v0 = x0 + std::tanh(pfb * pl0), v1 = x1 + std::tanh(pfb * pl1);
            for (int k = 0; k < pst; k++) { double y = pa0 * v0 + az0[k]; az0[k] = v0 - pa0 * y; v0 = y; y = pa1 * v1 + az1[k]; az1[k] = v1 - pa1 * y; v1 = y; }
            pl0 = v0; pl1 = v1; const float m = pmx * .5f * phLvl, comp = 1 + .4f * m;
            x0 = float((x0 + (v0 - x0) * m) * comp); x1 = float((x1 + (v1 - x1) * m) * comp);
        }
    }
private:
    static constexpr int FZ = 48000; std::vector<float> fr0, fr1, fz0, fz1; int fw = 0, gp[4] = {}, gs[4] = {}, gl = 5000, cph = 0; float fzLvl = 0; bool fzOn = false;
    float h0 = 0, h1 = 0, plp = 0; double pa0 = 0, pa1 = 0, pt0 = 0, pt1 = 0, pl0 = 0, pl1 = 0, az0[12] = {}, az1[12] = {}; float phLvl = 0; unsigned cnt = 0; Rng rng;
    static float tri(float p) { return p < .5f ? p * 2 : 2 - p * 2; }
    static double sw(float p) { return .5 - .5 * std::cos(2 * PI * p); }   // smooth sine sweep 0..1
    static inline float h4(float xm1, float x0, float x1, float x2, float t) { const float c1 = .5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2 * x1 - .5f * x2, c3 = .5f * (x2 - xm1) + 1.5f * (x0 - x1); return ((c3 * t + c2) * t + c1) * t + x0; }
    double apc(double f) const { double t = std::tan(PI * std::min(f, 16000.0) / sr); return (t - 1) / (t + 1); }
    int newG() { int L = std::max(1, FZ - int(std::ceil(gl * fr)) - 6); return std::min(L, std::max(0, int(std::floor(L - rng.uni() * spread * L)))); }
};

// Fractional delay line
struct DelayLine {
    std::vector<float> b; int mask = 0, w = 0;
    void prepare(int maxSamples) { int n = 1; while (n < maxSamples + 4) n <<= 1; b.assign(n, 0.f); mask = n - 1; w = 0; }
    inline void push(float x) { b[w] = x; w = (w + 1) & mask; }
    inline float read(double d) const { return hermite(b.data(), mask, double(w) - 1 - d); }
};

// FLANGER (phaser block's alternate mode in the web engine)
struct Flanger {
    double sr = 48000; DelayLine d0, d1; float fb0 = 0, fb1 = 0, ph = 0;
    void prepare(double s) { sr = s; d0.prepare(int(s * .05)); d1.prepare(int(s * .05)); }
    inline void process(float& x0, float& x1, bool on, float mix, float fb, float depth, float lfoHz) {
        ph += float(lfoHz / sr); if (ph >= 1) ph -= 1; float tri = ph < .5f ? ph * 4 - 1 : 3 - ph * 4;
        double del = (.0045 + (.0004 + depth * .0036) * tri) * sr;
        d0.push(x0 + fb0 * (on ? fb : 0)); d1.push(x1 + fb1 * (on ? fb : 0));
        float y0 = d0.read(del), y1 = d1.read(del); fb0 = y0; fb1 = y1;
        if (on) { float dw = 1 - .5f * mix, ww = .55f * mix; x0 = x0 * dw + y0 * ww; x1 = x1 * dw + y1 * ww; }
    }
};

// DELAY: ping-pong tape delay with tone, input high-pass, saturation in the loop and flutter
struct PingPongDelay {
    double sr = 48000; DelayLine L, R; Biquad hp, tl, tr; float flPh = 0, lastTone = -1;
    void prepare(double s) { sr = s; L.prepare(int(s * 4.2)); R.prepare(int(s * 4.2)); hp.set(Biquad::HP, 120, 0, s); }
    inline void process(float in0, float in1, float send, float timeS, float fb, float toneHz, float width, float drive, float& o0, float& o1) {
        if (std::abs(toneHz - lastTone) > .5f) { tl.set(Biquad::LP, toneHz, 0, sr); tr.b0 = tl.b0; tr.b1 = tl.b1; tr.b2 = tl.b2; tr.a1 = tl.a1; tr.a2 = tl.a2; lastTone = toneHz; }
        flPh += float(.6 / sr); if (flPh >= 1) flPh -= 1;
        double d = (timeS + .00035 * std::sin(2 * PI * flPh)) * sr;
        float yl = tl.run(L.read(d), 0), yr = tr.run(R.read(d), 1);
        float k = 1 + drive * 5; auto sat = [&](float v) { return std::tanh(k * v) / k; };
        float in = hp.run((in0 + in1) * .5f * send, 0);
        L.push(in + sat(yr) * fb); R.push(sat(yl) * fb);
        float pl = (1 - width) * .5f + .5f, pr = 1 - pl; // equal-ish pan
        o0 = yl * pl + yr * pr; o1 = yl * pr + yr * pl;
    }
};

// VERB: 8-line feedback delay network with frequency-dependent decay, input diffusion, pre-delay, damping and shimmer
struct FdnReverb {
    double sr = 48000; static constexpr int NL = 8; DelayLine line[NL], pre; double len[NL] = {}; float lp[NL] = {}, g[NL] = {}, damp = .5f; float apz[4][2] = {}; DelayLine ap[4];
    Biquad inHp, outLp[2]; PVShifter shimPV; float shimL = 0, shimR = 0; float modPh = 0; double rtSet = -1, dampSet = -1;
    void prepare(double s) {
        sr = s; const double ms[NL] = {37.1, 43.7, 53.3, 61.9, 71.3, 79.7, 89.9, 97.3};
        for (int i = 0; i < NL; i++) { line[i].prepare(int(s * .25)); len[i] = ms[i]; }
        pre.prepare(int(s * .2)); const int apMs[4] = {5, 7, 11, 13}; for (int i = 0; i < 4; i++) ap[i].prepare(int(s * apMs[i] / 1000.0) + 2);
        inHp.set(Biquad::HP, 180, -6, s); shimPV.prepare();
    }
    void setDecay(double rt60, double size) {
        double scale = .6 + size * 1.6;
        for (int i = 0; i < NL; i++) { double L = len[i] * scale / 1000.0; g[i] = float(std::pow(10.0, -3.0 * L / rt60)); }
        lenScale = scale;
    }
    double lenScale = 1; float lastDamp = -1;
    inline void process(float in0, float in1, float send, float rt60, float size, float preMs, float dampHz, float shim, float& o0, float& o1) {
        if (std::abs(rt60 - rtSet) > 1e-3 || std::abs(size - dampSet) > 1e-4) { setDecay(rt60, size); rtSet = rt60; dampSet = size; }
        if (std::abs(dampHz - lastDamp) > .5f) { outLp[0].set(Biquad::LP, dampHz, -3, sr); for (int c = 0; c < 2; c++) { outLp[1].b0 = outLp[0].b0; outLp[1].b1 = outLp[0].b1; outLp[1].b2 = outLp[0].b2; outLp[1].a1 = outLp[0].a1; outLp[1].a2 = outLp[0].a2; } lastDamp = dampHz; }
        float x = inHp.run((in0 + in1) * .5f * send + (shimL + shimR) * .5f * shim * .5f, 0);
        pre.push(x); float y = pre.read(preMs * .001 * sr);
        const int apMs[4] = {5, 7, 11, 13}; // input diffusion (Schroeder allpasses)
        for (int i = 0; i < 4; i++) { float d = ap[i].read(apMs[i] * .001 * sr * (.7 + .3 * size)); float v = y + .62f * d; ap[i].push(v); y = d - .62f * v; }
        modPh += float(.3 / sr); if (modPh >= 1) modPh -= 1; float mod = std::sin(float(2 * PI) * modPh) * .0012f * float(sr);
        float out[NL];
        for (int i = 0; i < NL; i++) { double d = len[i] * lenScale * .001 * sr + (i == 1 ? mod : i == 5 ? -mod : 0); out[i] = line[i].read(d); }
        // damping: high frequencies decay faster (one-pole low-pass inside the loop)
        const float dk = .55f; for (int i = 0; i < NL; i++) { lp[i] += (out[i] - lp[i]) * dk; out[i] = lp[i]; }
        float sum = 0; for (int i = 0; i < NL; i++) sum += out[i]; sum *= 2.f / NL; // Householder
        for (int i = 0; i < NL; i++) line[i].push((out[i] - sum) * g[i] + y * ((i & 1) ? .5f : -.5f));
        float l = (out[0] - out[2] + out[4] - out[6] + out[1] * .5f), r = (out[1] - out[3] + out[5] - out[7] + out[0] * .5f);
        l = outLp[0].run(l * .6f, 0); r = outLp[1].run(r * .6f, 1);
        if (shim > 0.001f) shimPV.run(l, r, 2.0, shimL, shimR); else { shimPV.push(l, r); shimL = shimR = 0; }
        o0 = l; o1 = r;
    }
};

// Gentle feed-forward compressor ("glue") for the FX returns
struct Glue {
    double sr = 48000; float env = 0, thr = -20, ratio = 2.5f, knee = 10, att = .02f, rel = .25f;
    void prepare(double s) { sr = s; }
    inline float gain(float x0, float x1) {
        float lvl = std::max(std::abs(x0), std::abs(x1)); float a = lvl > env ? float(1 - std::exp(-1 / (att * sr))) : float(1 - std::exp(-1 / (rel * sr)));
        env += (lvl - env) * a; float db = 20 * std::log10(env + 1e-9f), over = db - thr, red = 0;
        if (over > knee / 2) red = over * (1 - 1 / ratio); else if (over > -knee / 2) { float t = over + knee / 2; red = (1 - 1 / ratio) * t * t / (2 * knee); }
        return dbToGain(-red);
    }
};

// True look-ahead brick-wall limiter (1.5 ms), ceiling −0.8 dBFS
struct Limiter {
    double sr = 48000; int la = 72; std::vector<float> b0, b1, pk; int w = 0; float gr = 1, ceil = dbToGain(-.8f), rel = 0, att = 0;
    void prepare(double s) { sr = s; la = int(s * .0015); b0.assign(la + 1, 0); b1.assign(la + 1, 0); pk.assign(la + 1, 0); rel = float(1 - std::exp(-1 / (.12 * s))); att = float(1 - std::exp(-1 / (la * .22))); }
    inline void process(float& x0, float& x1) {
        b0[w] = x0; b1[w] = x1; pk[w] = std::max(std::abs(x0), std::abs(x1));
        float m = 0; for (float p : pk) m = std::max(m, p);
        float target = m > ceil ? ceil / m : 1.f;
        gr += (target - gr) * (target < gr ? att : rel);
        int r = (w + 1) % (la + 1); x0 = clampf(b0[r] * gr, -ceil, ceil); x1 = clampf(b1[r] * gr, -ceil, ceil); w = r;
    }
};
} // namespace wise
