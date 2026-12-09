// VST3 live mode: the track is fed in as host input block by block
#include "../core/wise_engine.h"
#include "wavio.h"
#include <cstdio>
#include <memory>
using namespace wise;
int main(int, char** argv) {
    std::vector<float> L, R; int sr; readWav(argv[1], L, R, sr);
    const double bpm = 123.2, spb = 60.0 / bpm * sr, first = .1165 * sr; const long long off = (long long)(60 * sr);
    const int fxs[] = {-1, REPEAT, GLITCH, REVERSE, TAPE, FILTER, GATE, DELAY, VERB, CHAOS, FREEZE, CRUSH, PHASER, RISER, PUMP, BACKSPIN, DUCK};
    for (int fx : fxs) {
        auto e = std::make_unique<Engine>(); e->setLive(true); e->prepare(sr);
        const int N = sr * 8, blk = 512; std::vector<float> oL(N), oR(N);
        for (int i = 0; i < N; i += blk) {
            const double ppq = (off + i - first) / spb;                 // host position in beats
            e->setHost(bpm, true, ppq);
            if (fx >= 0 && i <= sr * 2 && i + blk > sr * 2) e->padEvent(fx, 1, -1);          // hold from 2 s ...
            if (fx >= 0 && i <= sr * 5 && i + blk > sr * 5) e->padEvent(fx, -1, -1);         // ... to 5 s
            std::vector<float> a(L.begin() + off + i, L.begin() + off + i + blk), b(R.begin() + off + i, R.begin() + off + i + blk);
            e->process(nullptr, a.data(), b.data(), blk, a.data(), b.data());       // in-place like a plugin buffer
            std::copy(a.begin(), a.end(), oL.begin() + i); std::copy(b.begin(), b.end(), oR.begin() + i);
        }
        const int la = int(e->latencySamples()); double err = 0, sig = 0, err2 = 0;
        for (int i = sr; i < 2 * sr; i++) { double d = oL[i] - L[off + i - la]; err += d * d; sig += L[off + i - la] * L[off + i - la]; }
        for (int i = int(6.5 * sr); i < N; i++) { double d = oL[i] - L[off + i - la]; err2 += d * d; }
        float pk = 0; double rms = 0; for (int i = 2 * sr; i < 5 * sr; i++) { pk = std::max(pk, std::abs(oL[i])); rms += oL[i] * oL[i]; }
        printf("%-8s vorher %5.0f dB  aktiv: peak %6.1f dB rms %6.1f dB  danach %5.0f dB (Latenz %d)\n", fx < 0 ? "DRY" : fxName(fx),
               10 * log10(sig / (err + 1e-20)), 20 * log10(pk + 1e-9), 10 * log10(rms / (3 * sr) + 1e-12), 10 * log10(sig / (err2 + 1e-20)), la);
        char fn[256]; snprintf(fn, sizeof fn, "%s/live_%s.wav", argv[2], fx < 0 ? "dry" : fxName(fx)); writeWav(fn, oL, oR, sr);
    }
}
