// WISE FX — the four performance effects of the 4th pad row:
// RISER (noise build-up), PUMP (tempo-synced sidechain), SPIRAL (pitch-climbing echo), DUCK (signal-keyed ducker)
#pragma once
#include "wise_fx.h"

namespace wise {

// ---- state-variable filter (Zavalishin TPT), used for noise shaping and the build-up high-pass
struct Svf {
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    // returns low, band, high
    inline void run(float x, float g, float k, float& lp, float& bp, float& hp) {
        const float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    static float G(double fc, double sr) { return float(std::tan(PI * std::min(fc, sr * .45) / sr)); }
};

// RISER: stereo noise through a rising band-pass, the music is high-passed along with it (DJ build-up)
struct Riser {
    double sr = 48000; Svf nf[2], nh[2], mh[2][2]; Rng rng{}; float env = 0, b0 = 0, b1 = 0, pk[2] = {0, 0};
    void prepare(double s) { sr = s; for (auto& f : nf) f.reset(); for (auto& f : nh) f.reset(); for (auto& a : mh) for (auto& f : a) f.reset(); env = 0; }
    // s = sweep 0..1, amount = noise level, hpf = how far the music is thinned out, color = noise brightness
    inline void process(float& x0, float& x1, bool on, float s, float amount, float hpf, float color) {
        env += ((on ? 1.f : 0.f) - env) * (on ? .0015f : .0008f);
        if (env < 1e-5f) { return; }
        // music: 2-pole high-pass rising to ~900 Hz, crossfaded in with the envelope
        const double mf = 20 * std::pow(45.0, double(s * hpf));
        const float gm = Svf::G(mf, sr); float lp, bp, hp;
        float m[2] = {x0, x1};
        for (int c = 0; c < 2; c++) { mh[c][0].run(m[c], gm, 1.2f, lp, bp, hp); float y = hp; mh[c][1].run(y, gm, 1.2f, lp, bp, hp); m[c] = m[c] + (hp - m[c]) * env; }
        // noise: two decorrelated white sources -> band-pass sweeping 250 Hz .. 13 kHz (+ a little high-pass air)
        const double nfq = 250 * std::pow(52.0, double(s));
        const float gn = Svf::G(nfq, sr), gh = Svf::G(std::min(16000.0, nfq * 1.8), sr);
        const float lvl = amount * env * (.15f + .85f * std::pow(s, 1.4f));
        float n[2] = {rng.uni() * 2 - 1, rng.uni() * 2 - 1};
        for (int c = 0; c < 2; c++) {
            float l2, b2, h2; nf[c].run(n[c], gn, .7f, lp, bp, hp); nh[c].run(n[c], gh, 1.4f, l2, b2, h2);
            n[c] = (bp * (1 - color * .5f) + h2 * color * .6f) * lvl * .9f;
        }
        x0 = m[0] + n[0]; x1 = m[1] + n[1];
    }
};

// PUMP: tempo-synced ducking like a kick sidechain; optional "bass only" (ducks below ~150 Hz)
struct Pump {
    double sr = 48000; float g = 1, bassX[2][2] = {{0,0},{0,0}};
    void prepare(double s) { sr = s; g = 1; }
    // phase = position inside the pump step (0..1)
    inline void process(float& x0, float& x1, bool on, double phase, float depth, float shape, float bassOnly) {
        float target = 1;
        if (on) {
            const double rel = .08 + shape * .85;               // fraction of the step until fully back
            const double t = phase < rel ? phase / rel : 1.0;
            target = float(1 - depth * std::pow(1 - t, 2.2));  // instant duck, smooth exponential-like return
        }
        g += (target - g) * (target < g ? .25f : .02f);         // ~0.1 ms attack / ~1 ms smoothing: no clicks
        if (g > .99999f && !on) return;
        if (bassOnly <= .001f) { x0 *= g; x1 *= g; return; }
        // split at ~150 Hz (2x one-pole), duck the lows fully and the highs by (1 - bassOnly)
        const float a = float(1 - std::exp(-2 * PI * 150 / sr));
        float* xs[2] = {&x0, &x1};
        for (int c = 0; c < 2; c++) {
            bassX[c][0] += a * (*xs[c] - bassX[c][0]); bassX[c][1] += a * (bassX[c][0] - bassX[c][1]);
            const float lo = bassX[c][1], hi = *xs[c] - lo;
            *xs[c] = lo * g + hi * (1 - (1 - g) * (1 - bassOnly));
        }
    }
};

// SPIRAL: feedback echo whose every repeat is shifted in pitch (rising or falling spiral)
// The pitch shifter is a two-grain delay-line shifter with Hann crossfades: low latency, smooth in feedback.
struct GrainShifter {
    DelayLine d; double ph = 0; int win = 2400;
    void prepare(double sr) { d.prepare(int(sr * .2)); win = int(sr * .05); }
    inline float run(float x, double ratio) {
        d.push(x);
        ph += (1 - ratio) / win; ph -= std::floor(ph);       // read pointer drifts relative to the write pointer
        const double p2 = ph + .5 - std::floor(ph + .5);
        const float a = float(.5 - .5 * std::cos(2 * PI * ph)), b = float(.5 - .5 * std::cos(2 * PI * p2));
        return d.read(4 + ph * win) * a + d.read(4 + p2 * win) * b;
    }
};
struct Spiral {
    double sr = 48000; DelayLine dl[2]; GrainShifter ps[2]; float fb[2] = {0, 0}; Biquad lp[2], hp; float smT = 0;
    void prepare(double s) { sr = s; for (auto& d : dl) d.prepare(int(s * 2.2)); for (auto& p : ps) p.prepare(s); fb[0] = fb[1] = 0; smT = 0;
        lp[0].set(Biquad::LP, 7000, 0, s); lp[1].set(Biquad::LP, 7000, 0, s); hp.set(Biquad::HP, 150, 0, s); }
    // send: input level, timeS: echo time, feedback, semis per repeat, returns wet stereo
    inline void process(float in0, float in1, float send, float timeS, float feedback, float semis, float& o0, float& o1) {
        if (smT == 0) smT = timeS; smT += (timeS - smT) * .0005f;
        const double ratio = std::pow(2.0, semis / 12.0), D = std::max(10.0, double(smT) * sr);
        const float x = hp.run((in0 + in1) * .5f * send, 0);
        // ping-pong: left feeds right, right feeds left, each repeat pitch-shifted
        const float r0 = dl[0].read(D), r1 = dl[1].read(D);
        const float s0 = lp[0].run(ps[0].run(r1, ratio), 0), s1 = lp[1].run(ps[1].run(r0, ratio), 1);
        dl[0].push(x + std::tanh(s0 * feedback * 1.05f));
        dl[1].push(std::tanh(s1 * feedback * 1.05f));
        o0 = r0; o1 = r1;
    }
};

// (LoFi is no longer on a pad; kept for reference) worn tape / vinyl — wow & flutter, saturation, narrowed bandwidth, hiss and crackle
struct LoFi {
    double sr = 48000; DelayLine d[2]; Biquad lp[2], hp; double wph = 0, fph = 0; float drift = 0, crack[2] = {0, 0}, crackV[2] = {0, 0}, hiss[2] = {0, 0}; Rng rng{}; float lpSet = -1;
    void prepare(double s) { sr = s; for (auto& x : d) x.prepare(int(s * .06)); hp.set(Biquad::HP, 70, 0, s); lpSet = -1; }
    inline void process(float& x0, float& x1, bool on, float age, float wobble, float crackle, float drive, float mix) {
        if (!on) { d[0].push(x0); d[1].push(x1); return; }
        // band-limit: an old record / cassette (12 kHz .. 3 kHz with AGE)
        const float lc = float(12000 * std::pow(.25, double(age)));
        if (std::abs(lc - lpSet) > 20) { lp[0].set(Biquad::LP, lc, 1.5, sr); lp[1].set(Biquad::LP, lc, 1.5, sr); lpSet = lc; }
        // wow (0.55 Hz) + flutter (7.5 Hz) + slow random drift -> modulated delay = pitch wobble
        wph += .55 / sr; fph += 7.5 / sr; wph -= std::floor(wph); fph -= std::floor(fph);
        drift += (rng.uni() * 2 - 1) * .002f; drift *= .9995f;
        const double mod = wobble * (std::sin(2 * PI * wph) * 2.2 + std::sin(2 * PI * fph) * .18 + drift * 6) * 1e-3 * sr;
        const double D = .012 * sr + mod;
        float in[2] = {x0, x1}, out[2];
        for (int c = 0; c < 2; c++) {
            d[c].push(in[c]); float v = d[c].read(D);
            // asymmetric tape saturation (adds 2nd and 3rd harmonics), level compensated
            const float k = 1 + drive * 4, bias = .15f * drive;
            const float tb = std::tanh(bias);
            v = (std::tanh(k * v + bias) - tb) / (k * (1 - tb * tb));    // unity gain for small signals
            v = lp[c].run(v, c);
            // hiss (soft, pinkish) and crackle (sparse clicks with a short ring)
            hiss[c] += .08f * ((rng.uni() * 2 - 1) - hiss[c]);
            if (rng.uni() < crackle * crackle * .0009f) crackV[c] = (rng.uni() * 2 - 1) * (.3f + .7f * rng.uni());
            crack[c] = crack[c] * .6f + crackV[c]; crackV[c] *= .35f;
            out[c] = v + hiss[c] * .006f * age + crack[c] * .5f * crackle;
        }
        // slight narrowing like a mono-ish record
        const float mid = (out[0] + out[1]) * .5f, side = (out[0] - out[1]) * .5f * (1 - .5f * age);
        float y0 = hp.run(mid + side, 0), y1 = hp.run(mid - side, 1);
        x0 = x0 * (1 - mix) + y0 * mix; x1 = x1 * (1 - mix) + y1 * mix;
    }
};

// DUCK: a real sidechain ducker keyed by the signal itself (not by the clock like PUMP).
//  KICK : every kick of the track ducks everything above ~150 Hz plus all echo / reverb / spiral returns:
//         punchy kick, breathing mix, "ducked echoes" that bloom in the gaps.
//  MIC  : talkover. The voice ducks the whole track and the returns; it comes back after you stop talking.
//  AUTO : MIC while the microphone is on and you are speaking, otherwise KICK.
// Detector: low-band (or voice) envelope against its own slow average, so it follows any track level.
// Gain computer: soft knee, program-dependent smoothing (fast attack, musical release), hold for the voice.
struct Ducker {
    double sr = 48000; Svf xo[2], kd; float kEnv = 0, kSlow = 1e-4f, vEnv = 0, gr = 0, hold = 0, amt = 0; bool voice = false;
    float aK, rK, aS, aV, rV, aG, gK = .01f, gX = .01f;
    void prepare(double s) { sr = s; for (auto& f : xo) f.reset(); kd.reset(); kEnv = vEnv = gr = hold = amt = 0; kSlow = 1e-4f;
        auto c = [s](double ms) { return float(1 - std::exp(-1000.0 / (ms * s))); };
        gK = Svf::G(100, s); gX = Svf::G(150, s); aK = c(1.5); rK = c(45); aS = c(1800); aV = c(6); rV = c(160); aG = c(2.5); }
    // per sample: key = mono deck signal, micL/R = processed microphone (0 if none). Returns the duck gain.
    inline float gain(float key, float mic, bool on, int source, float depth, float release, float thresh) {
        amt += ((on ? depth : 0.f) - amt) * .0008f;
        // kick detector: 2-pole low-pass at 100 Hz, peak envelope vs. slow mean
        float lp, bp, hp; kd.run(key, gK, 1.2f, lp, bp, hp);
        const float a = std::abs(lp); kEnv += (a - kEnv) * (a > kEnv ? aK : rK); kSlow += (kEnv - kSlow) * aS;
        const float kx = kEnv / (kSlow * (1.1f + thresh * 1.6f) + 1e-6f), kr = clampf((kx - 1) * 1.6f, 0, 1);
        // voice detector with hold (talkover)
        const float m = std::abs(mic); vEnv += (m - vEnv) * (m > vEnv ? aV : rV);
        const float thrV = dbToGain(-54 + thresh * 30); if (vEnv > thrV) hold = float(.25 * sr); else if (hold > 0) hold--;
        voice = hold > 0;
        const bool useMic = source == 1 || (source == 0 && voice);
        const float target = useMic ? (voice ? 1.f : 0.f) : kr;
        // release: 40 ms … 1.2 s (kick), voice comes back slower (150 ms … 2.4 s)
        const double relMs = useMic ? 150 * std::pow(16.0, release) : 40 * std::pow(30.0, release);
        const float rG = float(1 - std::exp(-1000.0 / (relMs * sr)));
        gr += (target - gr) * (target > gr ? aG : rG);
        mode = useMic ? 1 : 0;
        return dbToGain(-32 * amt * gr * gr * (3 - 2 * gr));
    }
    int mode = 0;   // 0 = kick (split band), 1 = voice (full band)
    // kick mode: keep the low band (the kick itself), duck the rest
    inline void split(float& x0, float& x1, float g) {
        float l0, b0, h0, l1, b1, h1; const float G = gX;
        xo[0].run(x0, G, 1.41421f, l0, b0, h0); xo[1].run(x1, G, 1.41421f, l1, b1, h1);
        x0 = l0 + (x0 - l0) * g; x1 = l1 + (x1 - l1) * g;
    }
};
} // namespace wise
