// Key lock check: grid alignment (onset envelope lag vs dry) and continuity when engaging mid-play
#include "../core/wise_engine.h"
#include <cstdio>
using namespace wise;
#include "wavio.h"
static std::vector<float> env(const std::vector<float>& x) { std::vector<float> e; for (size_t i = 0; i + 256 <= x.size(); i += 64) { double s = 0; for (int k = 0; k < 256; k++) s += x[i + k] * x[i + k]; e.push_back(float(s)); }
    std::vector<float> d(e.size(), 0); for (size_t i = 1; i < e.size(); i++) d[i] = std::max(0.f, std::log(e[i] + 1e-6f) - std::log(e[i - 1] + 1e-6f)); return d; }
static int lag(const std::vector<float>& a, const std::vector<float>& b) { int best = 0; double bv = -1; for (int l = -60; l <= 60; l++) { double s = 0; for (size_t i = 100; i + 100 < a.size(); i++) { long j = long(i) + l; if (j >= 0 && j < long(b.size())) s += a[i] * b[size_t(j)]; } if (s > bv) bv = s, best = l; } return best * 64; }
int main(int argc, char** argv) {
    std::vector<float> L, R; int sr = 48000; readWav(argv[1], L, R, sr);
    Source src; src.L = L; src.R = R; src.origBpm = 123.2; src.beatOffsetSec = .1165; src.gen = 1;
    auto run = [&](std::function<void(Engine&, int)> at, const char* name) { auto e = std::make_unique<Engine>(); e->prepare(sr); e->setSource(&src); e->seek(60.0); e->play();
        int N = sr * 8; std::vector<float> a(N), b(N); for (int i = 0; i < N; i += 256) { at(*e, i); e->process(nullptr, a.data() + i, b.data() + i, 256); } writeWav((std::string("/tmp/kl/") + name + ".wav").c_str(), a, b, sr); return a; };
    auto dry = run([](Engine&, int) {}, "dry");
    auto t2 = run([](Engine& e, int i) { if (i == 0) e.setKeyShift(2); }, "t2_fromstart");
    auto t2m = run([sr](Engine& e, int i) { if (i <= sr * 3 && sr * 3 < i + 256) e.setKeyShift(2); }, "t2_mid");
    auto t2o = run([sr](Engine& e, int i) { if (i <= sr * 3 && sr * 3 < i + 256) e.setKeyShift(2); if (i <= sr * 6 && sr * 6 < i + 256) e.setKeyShift(0); }, "t2_onoff");
    auto ed = env(dry);
    printf("lag +2 from start: %d samples\n", lag(ed, env(t2)));
    std::vector<float> d2(t2m.begin() + sr * 4, t2m.end()), dd(dry.begin() + sr * 4, dry.end());
    printf("lag +2 engaged mid-play: %d samples\n", lag(env(dd), env(d2)));
    std::vector<float> d3(t2o.begin() + sr * 6 + 4800, t2o.end()), dd3(dry.begin() + sr * 6 + 4800, dry.end());
    printf("lag after release: %d samples\n", lag(env(dd3), env(d3)));
    // continuity around the engage point: max sample step
    for (auto* v : {&t2m, &t2o}) { float mx = 0; int at = 0; for (int i = sr * 3 - 2000; i < sr * 6 + 8000 && i + 1 < int(v->size()); i++) { float s = std::abs((*v)[size_t(i + 1)] - (*v)[size_t(i)]); if (s > mx) mx = s, at = i; } float md = 0; for (int i = 1; i < int(dry.size()); i++) md = std::max(md, std::abs(dry[size_t(i)] - dry[size_t(i - 1)])); printf("max step %.3f at %.3fs (dry max %.3f)\n", mx, at / double(sr), md); }
}
