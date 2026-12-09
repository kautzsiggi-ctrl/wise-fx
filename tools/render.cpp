// Offline test: render the template track through every effect and write WAV files
#include "../core/wise_engine.h"
#include <cstdio>
#include <cstring>
#include <chrono>
#include <functional>
using namespace wise;
#include "wavio.h"
int main(int argc, char** argv) {
    if (argc < 3) { printf("render <in.wav> <outdir>\n"); return 1; }
    std::vector<float> L, R; int sr = 48000; if (!readWav(argv[1], L, R, sr)) { printf("cannot read\n"); return 1; }
    Source srcObj; srcObj.L = L; srcObj.R = R; srcObj.origBpm = 123.2; srcObj.beatOffsetSec = .1165; srcObj.gen = 1;
    struct Sc { const char* name; int fx; std::function<void(Engine&)> cfg; };
    std::vector<Sc> sc = {{"00_dry", -1, nullptr}};
    for (int f = 0; f < NUM_FX; f++) sc.push_back({fxName(f), f, nullptr});
    sc.push_back({"keylock_128bpm", -1, [](Engine& e) { e.setBpm(128); }});
    sc.push_back({"transpose_+2", -1, [](Engine& e) { e.setKeyShift(2); }});
    sc.push_back({"varispeed_key+7_syncoff", -1, [](Engine& e) { e.setSync(false); e.setBpm(123.2 * std::pow(2.0, 7 / 12.0)); }});
    sc.push_back({"mic_test_voice", -1, nullptr});
    std::vector<float> tv = renderTestVoice(123.2, 10, sr);
    for (auto& s : sc) {
        auto e = std::make_unique<Engine>(); e->prepare(sr); e->setSource(&srcObj); if (s.cfg) s.cfg(*e); e->seek(60.0); e->play();
        bool mic = !strcmp(s.name, "mic_test_voice"); if (mic) { e->setTestVoice(&tv); e->setMicMode(2); }
        int secs = 8, N = sr * secs, blk = 256; std::vector<float> oL(N), oR(N);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; i += blk) { if (s.fx >= 0 && i == sr * 2) e->padEvent(s.fx, 0, 1); e->process(nullptr, oL.data() + i, oR.data() + i, std::min(blk, N - i)); }
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        float pk = 0; double rms = 0; for (int i = 0; i < N; i++) { pk = std::max(pk, std::max(std::abs(oL[i]), std::abs(oR[i]))); rms += oL[i] * oL[i]; }
        printf("%-28s peak %6.2f dB  rms %6.2f dB  CPU %5.1f%% of realtime\n", s.name, 20 * log10(pk + 1e-9), 10 * log10(rms / N + 1e-12), ms / (secs * 10.0));
        writeWav((std::string(argv[2]) + "/" + s.name + ".wav").c_str(), oL, oR, sr);
        if (!strcmp(s.name, "00_dry")) { double e2 = 0, t = 0; long long off = (long long)(60.0 * sr); int la = int(e->latencySamples()); for (int i = 2000; i < N; i++) { double d = oL[i] - L[off + i - la]; e2 += d * d; t += L[off + i - la] * L[off + i - la]; } printf("   null test vs source: %.1f dB (latency %d samples)\n", 10 * log10(t / (e2 + 1e-20)), la); }
    }
}
