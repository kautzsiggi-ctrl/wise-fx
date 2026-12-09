// WISE FX — CHAOS: an XY-playable synthesizer in the spirit of pocket "Kaoss" synths.
// X picks the note (always in key and scale of the track), Y opens filter / timbre.
// Sound engine: band-limited oscillators (PolyBLEP), 7-voice super saw, scale-aware chords,
// Karplus-Strong plucked string, 2-operator FM bell, sub bass, zero-delay-feedback 4-pole ladder
// filter (TPT) with saturation, exponential glide, tempo-synced gate / arpeggiator and a stereo chorus.
#pragma once
#include "wise_fx.h"

namespace wise {

class ChaosSynth {
public:
    enum Wave { SUPER, SAW, SQUARE, ACID, CHORD, PLUCK, BELL, PAD, SUB, NUM_WAVES };
    bool active = false;
    int wave = SUPER, gateMode = 0;   // gate: 0 LEGATO, 1 1/4, 2 1/8, 3 1/16, 4 ARP
    float noteX = .5f, toneY = .5f, glide = .2f, res = .35f, level = .7f;
    int octave = 1, tonic = 10; bool minor = true;

    void prepare(double s) {
        sr = s; for (auto& f : flt) f.reset(); env = 0; for (auto& v : vc) v = Voice{};
        ks.assign(size_t(s / 20) + 8, 0.f); ksW = 0; cho[0].prepare(int(s * .04)); cho[1].prepare(int(s * .04)); lastStep = -1;
    }

    void process(double beat, float& l, float& r) {
        // ---- gate / step scheduling
        const double stepLen = gateMode == 1 ? 1.0 : gateMode == 2 ? .5 : gateMode >= 3 ? .25 : 0.0;
        bool gateOn = active, trig = false; int arpIdx = 0;
        if (stepLen > 0 && active) {
            const double st = beat / stepLen; const long long si = (long long)std::floor(st); const double phs = st - double(si);
            gateOn = phs < (wave == PLUCK ? .95 : gateMode == 4 ? .55 : .62);
            if (si != lastStep) { lastStep = si; trig = true; accent = (si % 4 == 0) ? 1.f : .55f; }
            arpIdx = int(((si % 4) + 4) % 4);
        } else if (!active) lastStep = -1;
        if (active && !wasActive) trig = true;
        wasActive = active;

        // ---- notes from the scale of the track
        static const int MIN[7] = {0,2,3,5,7,8,10}, MAJ[7] = {0,2,4,5,7,9,11};
        const int* sc = minor ? MIN : MAJ;
        int deg = int(std::floor(noteX * 14.999f));
        if (gateMode == 4) { static const int ARP[4] = {0, 2, 4, 7}; deg += ARP[arpIdx]; }
        auto midiOf = [&](int d) { return 36 + 12 * octave + tonic + 12 * (d / 7) + sc[d % 7]; };
        const int nv = (wave == CHORD || wave == PAD) ? 3 : 1;
        const int degs[3] = {deg, deg + 2, deg + 4};
        if (deg != lastDeg && (wave == PLUCK) && active) trig = true;
        lastDeg = deg;
        const double gk = glide < .01f ? 1.0 : 1 - std::exp(-1.0 / (sr * (.005 + glide * .3)));
        for (int v = 0; v < nv; v++) {
            const double target = 440.0 * std::pow(2.0, (midiOf(degs[v]) - 69) / 12.0);
            if (!active && env < 1e-4f) vc[v].f = target;
            vc[v].f += (target - vc[v].f) * gk;
        }
        if (trig) { envF = 1; if (wave == PLUCK) pluck(vc[0].f); }

        // ---- envelopes
        const float atk = wave == PAD ? .35f : wave == PLUCK ? .001f : .004f, rel = wave == PAD ? .9f : wave == PLUCK ? .4f : .09f;
        const float k = gateOn ? 1 - std::exp(-1.f / float(sr * atk)) : 1 - std::exp(-1.f / float(sr * rel));
        env += ((gateOn ? 1.f : 0.f) - env) * k;
        envF *= std::exp(-1.f / float(sr * (wave == BELL ? .35f : .18f)));
        if (env < 1e-5f && !gateOn && wave != PLUCK) { choRun(0, 0, l, r, false); return; }
        if (wave == PLUCK && !active && ksEnergy < 1e-6f) { choRun(0, 0, l, r, false); return; }

        // ---- oscillators
        float a = 0, b = 0;
        switch (wave) {
            case SUPER: case CHORD: case PAD: {
                static const double DET[7] = {0, -.11002313, .11002313, -.06288439, .06288439, -.01952356, .01952356};
                const int nsaw = wave == SUPER ? 7 : 3; const double spread = wave == PAD ? .5 : wave == CHORD ? .35 : .32;
                for (int v = 0; v < nv; v++) {
                    const double dt = vc[v].f / sr;
                    for (int s = 0; s < nsaw; s++) {
                        const double dv = dt * std::pow(2.0, DET[s] * spread);
                        const float o = saw(vc[v].ph[s], dv) * (s == 0 ? .9f : .5f);
                        if (s == 0) { a += o; b += o; } else if (s & 1) { a += o * .85f; b += o * .3f; } else { a += o * .3f; b += o * .85f; }
                    }
                }
                const float n = wave == SUPER ? .62f : .42f / float(nv) * 2.6f; a *= n; b *= n; break; }   // level-matched to the single saw
            case SAW: case ACID: { const float o = saw(vc[0].ph[0], vc[0].f / sr); a = b = o; break; }
            case SQUARE: { const float o = pulse(vc[0].ph[0], vc[0].f / sr, .5f) * .8f; a = b = o; break; }
            case BELL: {
                const double dt = vc[0].f / sr; fmPh += dt * 3.5; fmPh -= std::floor(fmPh); vc[0].ph[0] += dt; vc[0].ph[0] -= std::floor(vc[0].ph[0]);
                const double idx = (1.5 + 5 * toneY) * (.25 + .75 * envF);
                a = b = float(std::sin(2 * PI * vc[0].ph[0] + idx * std::sin(2 * PI * fmPh))) * .7f; break; }
            case SUB: {
                const double dt = vc[0].f / sr; vc[0].ph[0] += dt; vc[0].ph[0] -= std::floor(vc[0].ph[0]);
                const double p = 2 * PI * vc[0].ph[0];
                a = b = float(std::tanh(1.6 * (std::sin(p) + .18 * std::sin(2 * p)))) * .8f; break; }
            case PLUCK: { const float o = ksRun(vc[0].f) * 1.9f; a = b = o; break; }
        }
        // ---- ladder filter
        double fc = 80 * std::pow(175.0, double(toneY));
        if (wave == ACID) fc *= 1 + 5.0 * envF * accent;
        if (wave == BELL || wave == PLUCK) fc = 18000;
        if (wave == SUB) fc = std::min(fc, 2500.0);
        const float q = wave == ACID ? std::min(.95f, .55f + res * .45f) : res * .85f;
        a = flt[0].run(a, fc, q, sr); b = flt[1].run(b, fc, q, sr);
        const float g = (wave == PLUCK ? 1.f : env) * level * (wave == ACID ? (.7f + .5f * accent) : 1.f);
        choRun(std::tanh(a * 1.3f) * g * .6f, std::tanh(b * 1.3f) * g * .6f, l, r, wave == SUPER || wave == PAD || wave == CHORD || wave == PLUCK);
    }

private:
    struct Voice { double f = 220, ph[7] = {0,0,0,0,0,0,0}; };
    double sr = 48000, fmPh = 0; Voice vc[3]; float env = 0, envF = 0, accent = 1; long long lastStep = -1; bool wasActive = false; int lastDeg = -1;
    // Karplus-Strong string
    std::vector<float> ks; size_t ksW = 0; float ksLp = 0, ksEnergy = 0; Rng rng{};
    // stereo chorus (two modulated delays, 90° apart)
    DelayLine cho[2]; double choPh = 0;

    static float blep(double t, double dt) {
        if (t < dt) { t /= dt; return float(t + t - t * t - 1); }
        if (t > 1 - dt) { t = (t - 1) / dt; return float(t * t + t + t + 1); }
        return 0.f;
    }
    static float saw(double& p, double dt) { p += dt; p -= std::floor(p); return float(2 * p - 1) - blep(p, dt); }
    static float pulse(double& p, double dt, float pw) { p += dt; p -= std::floor(p); double p2 = p + pw; p2 -= std::floor(p2); return (p < pw ? 1.f : -1.f) + blep(p, dt) - blep(p2, dt); }

    void pluck(double f) {   // excite the string with a burst of filtered noise (brightness from Y)
        const size_t n = std::min(ks.size() - 4, size_t(sr / std::max(30.0, f)) + 2); float lp = 0; const float br = .15f + .8f * toneY;
        for (size_t i = 0; i < n; i++) { lp += br * ((rng.uni() * 2 - 1) - lp); ks[(ksW + ks.size() - n + i) % ks.size()] += lp * .9f; }
        ksEnergy = 1;
    }
    float ksRun(double f) {
        const double D = sr / std::max(30.0, f) - .5;            // fractional length, linear interpolation
        const size_t N = ks.size(); const double rp = double(ksW) + double(N) - D; const size_t i0 = size_t(std::floor(rp)) % N, i1 = (i0 + 1) % N;
        const float fr = float(rp - std::floor(rp)), y = ks[i0] + (ks[i1] - ks[i0]) * fr;
        const float damp = .35f + .6f * toneY; ksLp += damp * (y - ksLp);
        const float decay = active ? .9985f : .985f;
        ks[ksW] = ksLp * decay; ksW = (ksW + 1) % N; ksEnergy = ksEnergy * .9999f + std::abs(y) * .0001f;
        return y;
    }
    void choRun(float a, float b, float& l, float& r, bool wide) {
        cho[0].push(a); cho[1].push(b);
        choPh += .45 / sr; choPh -= std::floor(choPh);
        if (!wide) { l += a; r += b; return; }
        const double d0 = (.012 + .0035 * std::sin(2 * PI * choPh)) * sr, d1 = (.012 + .0035 * std::cos(2 * PI * choPh)) * sr;
        l += a * .78f + cho[1].read(d1) * .45f; r += b * .78f + cho[0].read(d0) * .45f;
    }
    // 4-pole ZDF ladder (TPT one-poles, delay-free feedback), tanh input stage
    struct Ladder {
        float s[4] = {0,0,0,0};
        void reset() { for (auto& v : s) v = 0; }
        float run(float x, double fc, float res, double sr) {
            fc = std::min(fc, sr * .45);
            const float g = float(std::tan(PI * fc / sr)), G = g / (1 + g), k = res * 4.f, G4 = G * G * G * G, ig = 1 / (1 + g);
            const float sig = (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]) * ig;
            const float u = (std::tanh(x * (1 + res)) - k * sig) / (1 + k * G4);
            float y = u;
            for (int i = 0; i < 4; i++) { const float v = (y - s[i]) * G; const float o = v + s[i]; s[i] = o + v; y = o; }
            return y * (1 + k * .5f);
        }
    } flt[2];
};
} // namespace wise
