// WISE FX — MIC: real-time pitch correction (YIN pitch tracking + PSOLA resynthesis), port of the web WiseVox worklet.
// Standalone app only: the VST3 has no microphone path.
#pragma once
#include "wise_dsp.h"
#include <atomic>
#include <array>

namespace wise {

struct VoxScale { const char* name; std::vector<int> st; };
inline const std::vector<VoxScale>& voxScales() {
    static const std::vector<VoxScale> s = {
        {"CHROMATIC", {0,1,2,3,4,5,6,7,8,9,10,11}}, {"MAJOR", {0,2,4,5,7,9,11}}, {"MINOR", {0,2,3,5,7,8,10}}, {"HARM MIN", {0,2,3,5,7,8,11}},
        {"DORIAN", {0,2,3,5,7,9,10}}, {"PHRYGIAN", {0,1,3,5,7,8,10}}, {"MIN PENTA", {0,3,5,7,10}}, {"MAJ PENTA", {0,2,4,7,9}}, {"BLUES", {0,3,5,6,7,10}}};
    return s;
}
// Style presets: retune ms, amount, formant st, octave index (0:-12 1:0 2:+12), harmony index
struct VoxStyle { const char* name; float retune, amount, formant, oct, harm; };
inline const std::vector<VoxStyle>& voxStyles() {
    static const std::vector<VoxStyle> s = {{"NATURAL", 70, .85f, 0, 1, 0}, {"HARD TUNE", 0, 1, 0, 1, 0}, {"ROBOT", 0, 1, -3, 1, 5},
                                            {"HARMONY", 12, 1, 0, 1, 1}, {"CHOIR", 18, 1, 1, 1, 3}, {"DEEP", 25, 1, -3, 0, 0}};
    return s;
}

class Vox {
public:
    // settings (written by the engine's control thread before each block)
    bool on = true; float retune = 20, amount = 1; int formant = 0, oct = 0; int harmMode = 0; float mix = 1, gateDb = -50; int key = 10; int scale = 2;
    // read-outs for the UI
    std::atomic<bool> voiced{false}; std::atomic<float> midiIn{0}, midiOut{0}, level{0};
    struct Hist { float mi, mo; bool v; };
    static constexpr int HN = 512; std::array<Hist, HN> hist{}; std::atomic<int> histW{0};

    void prepare(double s) {
        sr = s; L = int(std::lround(sr * .045)); TM = std::min(420, int(sr / 2 / 60));
        dec.assign(DW + TM + 2, 0); yd.assign(TM + 2, 0); ib.fill(0); ob.fill(0); oh[0].fill(0); oh[1].fill(0);
        w = 0; per = sr / 200; wasOn = false; voicedI = false; tgt = -1000; cur = 0; cnt = 0;
    }
    void reset() { wasOn = false; voicedI = false; ratio = 1; hr[0] = hr[1] = 0; }

    // in: mono input (already gain-scaled). Adds the corrected voice to outL/outR.
    void process(const float* in, float* outL, float* outR, int n) {
        int off = 0;
        while (off < n) { int m = std::min(128, n - off); block(in + off, outL + off, outR + off, m); off += m; }
    }

private:
    double sr = 48000; static constexpr int MB = 32767, DW = 480; int L = 2160, TM = 400;
    std::array<float, 32768> ib{}, ob{}; std::array<float, 32768> oh[2];
    std::vector<float> dec, yd; long long w = 0; double per = 240, ratio = 1, hr[2] = {0, 0}; bool voicedI = false, wasOn = false;
    float pd[3] = {0, 0, 0}; struct St { double ts = 0, ta = 0; } S1, SH[2]; int cnt = 0; int tgt = -1000; double cur = 0, frm = 1; float lvl = 0;

    double yin() {
        int n = DW + TM; double e = 0;
        for (int i = 0; i < n; i++) { long long j = (w - 2 * (n - i)) & MB; float v = (ib[size_t(j)] + ib[size_t((j + 1) & MB)]) * .5f; dec[i] = v; e += v * v; }
        double rms = std::sqrt(e / n); lvl = float(rms); if (rms < std::pow(10.0, gateDb / 20)) return 0;
        double run = 0; yd[0] = 1; int tmin = std::max(2, int(sr / 2 / 1100));
        for (int t = 1; t <= TM; t++) { double q = 0; for (int i = 0; i < DW; i++) { double d = dec[i] - dec[i + t]; q += d * d; } run += q; yd[t] = float(run ? q * t / run : 1); }
        int tau = -1; for (int t = tmin; t < TM; t++) if (yd[t] < .14f) { while (t + 1 < TM && yd[t + 1] < yd[t]) t++; tau = t; break; }
        if (tau < 0) return 0; double a = yd[tau - 1], b = yd[tau], c = yd[tau + 1], den = a - 2 * b + c;
        return sr / 2 / (tau + (den != 0 ? .5 * (a - c) / den : 0));
    }
    std::vector<int> notes() const { std::vector<int> o; const auto& sc = voxScales()[size_t(scale)].st; for (int oc = -1; oc <= 10; oc++) for (int s : sc) o.push_back(oc * 12 + key + s); std::sort(o.begin(), o.end()); return o; }
    void analyze() {
        double f0 = yin(); double mi = 0, mo = 0;
        if (f0 > 60 && f0 < 1100) {
            pd[0] = pd[1]; pd[1] = pd[2]; pd[2] = float(f0); float s3[3] = {pd[0], pd[1], pd[2]}; std::sort(s3, s3 + 3); double f = s3[1] > 0 ? s3[1] : f0;
            mi = 69 + 12 * std::log2(f / 440); auto ns = notes(); int bi = 0; double bd = 1e9;
            for (int i = 0; i < int(ns.size()); i++) { double d = std::abs(ns[i] - mi); if (d < bd) { bd = d; bi = i; } }
            int best = ns[size_t(bi)];
            auto it = std::find(ns.begin(), ns.end(), tgt); if (it != ns.end() && std::abs(mi - tgt) < .62) { best = tgt; bi = int(it - ns.begin()); }
            tgt = best; double tau = retune / 1000.0, k = tau < .001 ? 1 : 1 - std::exp(-(DW * 2 / sr) / tau);
            if (!voicedI) cur = mi; cur += (best - cur) * k; mo = mi + (cur - mi) * amount;
            int octSt = oct == 0 ? -12 : oct == 2 ? 12 : 0; ratio = std::pow(2.0, (mo - mi + octSt) / 12); per = sr / f; voicedI = true;
            // harmony: 0 OFF, 1 +3RD, 2 +5TH, 3 3RD+5TH, 4 +OCT, 5 -OCT  (scale degrees for 3rd/5th)
            for (int h = 0; h < 2; h++) {
                double hn = std::nan(""); bool use = false;
                if ((harmMode == 1 || harmMode == 3) && h == 0) { int idx = bi + 2; if (idx < int(ns.size())) { hn = ns[size_t(idx)] + (mo - best); use = true; } }
                if ((harmMode == 2 && h == 0) || (harmMode == 3 && h == 1)) { int idx = bi + 4; if (idx < int(ns.size())) { hn = ns[size_t(idx)] + (mo - best); use = true; } }
                if (harmMode == 4 && h == 0) { hn = mo + 12; use = true; }
                if (harmMode == 5 && h == 0) { hn = mo - 12; use = true; }
                hr[h] = use && !std::isnan(hn) ? std::pow(2.0, (hn - mi + octSt) / 12) : 0;
            }
        } else { voicedI = false; ratio = 1; hr[0] = hr[1] = 0; per = std::round(sr / 200); tgt = -1000; }
        voiced = voicedI; midiIn = float(mi); int octSt = oct == 0 ? -12 : oct == 2 ? 12 : 0; midiOut = float(mo + octSt); level = lvl;
        int hw = histW.load(std::memory_order_relaxed); hist[size_t(hw % HN)] = {float(mi), float(mo + octSt), voicedI}; histW.store(hw + 1, std::memory_order_release);
    }
    void run(St& st, double rt, std::array<float, 32768>& out, double amp, long long end) {
        double Pin = per; int hp = std::max(16, int(std::lround(Pin))); double Pout = Pin / rt, g = amp / rt; double lim = double(w - (long long)std::ceil(hp * frm) - 3); int guard = 0;
        while (st.ts <= end + hp && guard++ < 80) {
            while (st.ta + Pin <= st.ts) st.ta += Pin; double ta = st.ts - st.ta > Pin / 2 ? st.ta + Pin : st.ta; if (ta > lim) ta = lim;
            long long c0 = std::llround(st.ts);
            for (int j = -hp; j <= hp; j++) { double wv = .5 + .5 * std::cos(PI * j / hp), pos = ta + j * frm; long long p0 = (long long)std::floor(pos); double fr = pos - p0; float a = ib[size_t(p0 & MB)];
                out[size_t((c0 + j) & MB)] += float((a + (ib[size_t((p0 + 1) & MB)] - a) * fr) * wv * g); }
            st.ts += Pout;
        }
    }
    void block(const float* x, float* o0, float* o1, int n) {
        for (int i = 0; i < n; i++) ib[size_t((w + i) & MB)] = x[i];
        w += n; cnt += n; if (cnt >= 512) { cnt -= 512; analyze(); }
        if (!on) { for (int i = 0; i < n; i++) { o0[i] += x[i]; o1[i] += x[i]; } wasOn = false; return; }
        long long end = w - L;
        if (!wasOn) { S1.ts = S1.ta = double(end - n); for (auto& s : SH) s.ts = s.ta = double(end - n); ob.fill(0); oh[0].fill(0); oh[1].fill(0); wasOn = true; }
        frm = std::pow(2.0, formant / 12.0); run(S1, ratio, ob, 1, end);
        for (int h = 0; h < 2; h++) { if (hr[h] > 0) run(SH[h], hr[h], oh[h], 1, end); else { SH[h].ts = S1.ts; SH[h].ta = S1.ta; } }
        for (int i = 0; i < n; i++) { size_t id = size_t((end - n + i) & MB); float d = ib[id], y = ob[id] * mix + d * (1 - mix), h0 = oh[0][id] * .55f, h1 = oh[1][id] * .55f;
            o0[i] += y + h0 * .85f + h1 * .35f; o1[i] += y + h0 * .35f + h1 * .85f; ob[id] = 0; oh[0][id] = 0; oh[1][id] = 0; }
    }
};

// TEST voice: a deliberately out-of-tune synthetic singer over 32 beats (port of the web renderVoice)
inline std::vector<float> renderTestVoice(double bpm, int key, double sr) {
    double sp = 60 / bpm, len = 32 * sp; size_t N = size_t(std::ceil(sr * len)); std::vector<float> out(N, 0.f);
    const int sc[7] = {0,2,3,5,7,8,10}; int root = 48 + key + (key > 6 ? -12 : 0);
    auto deg = [&](int d) { int oc = int(std::floor(d / 7.0)), i = ((d % 7) + 7) % 7; return root + 12 + oc * 12 + sc[i]; };
    const double MEL[][3] = {{0,1.5,4},{1.5,.5,3},{2,2,2},{4,1,0},{5,1,2},{6,2,3},{8,1.5,4},{9.5,.5,5},{10,2,4},{12,3.5,2},{16,1.5,4},{17.5,.5,3},{18,2,2},{20,1,0},{21,1,-1},{22,2,0},{24,2,2},{26,2,3},{28,3.5,4}};
    const double VOW[3][3] = {{800,1150,2900},{450,800,2830},{400,1700,2600}};
    Rng rng;
    for (int ni = 0; ni < 19; ni++) {
        double t = MEL[ni][0] * sp, d = MEL[ni][1] * sp - .03; int m = deg(int(MEL[ni][2])) - 12;
        double sv = std::sin(ni * 12.9898) * 43758.5453, off = std::fmod(sv, 1.0) * 55;   // same pseudo-random detune as the web version
        double f = 440 * std::pow(2.0, (m - 69) / 12.0);
        Biquad lp; lp.set(Biquad::LP, 3800, 0, sr); Biquad bp[3], nf; double fg[3] = {1, .55, .3};
        for (int k = 0; k < 3; k++) bp[k].set(Biquad::BP, VOW[ni % 3][k], VOW[ni % 3][k] / 90, sr);
        nf.set(Biquad::BP, 3000, .8, sr);
        double ph = 0; size_t i0 = size_t(t * sr), i1 = std::min(N, size_t((t + d + .02) * sr));
        for (size_t i = i0; i < i1; i++) {
            double tt = i / sr - t;
            double cents = tt < .13 ? (off - 130) + 130 * (tt / .13) : off;   // exponential frequency ramp = linear in cents
            double vib = std::min(1.0, tt / std::min(d, .6)) * f * .022 * std::sin(2 * PI * 5.4 * tt);
            double freq = f * std::pow(2.0, cents / 1200) + vib; ph += freq / sr; ph -= std::floor(ph);
            float saw = float(2 * ph - 1), s = lp.run(saw, 0), v = 0;
            for (int k = 0; k < 3; k++) v += bp[k].run(s, 0) * float(fg[k] * 3);
            v += nf.run(rng.uni() * 2 - 1, 0) * .05f;
            double a = tt < .05 ? tt / .05 * .32 : tt < d - .09 ? .32 : tt < d ? .32 * (d - tt) / .09 : 0;
            out[i] += float(v * a * .9);
        }
    }
    float pk = 0; for (float v : out) pk = std::max(pk, std::abs(v)); if (pk > 0) for (float& v : out) v *= .7f / pk;
    return out;
}
} // namespace wise
