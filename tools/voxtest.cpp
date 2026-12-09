#include "../core/wise_vox.h"
#include <cstdio>
using namespace wise;
// measures how far the voice sits from the nearest Bb-minor scale note, before and after HARD TUNE
static double devCents(const std::vector<float>& x, double sr) {
    Vox probe; probe.prepare(sr); probe.on = false; probe.key = 10; probe.scale = 2; std::vector<float> a(128), b(128); double sum = 0; int n = 0;
    const int sc[7] = {0,2,3,5,7,8,10};
    for (size_t i = 0; i + 128 <= x.size(); i += 128) { std::fill(a.begin(), a.end(), 0.f); std::fill(b.begin(), b.end(), 0.f); probe.process(&x[i], a.data(), b.data(), 128);
        if (i % 512 == 0 && probe.voiced) { double m = probe.midiIn; double best = 1e9; for (int o = -1; o <= 10; o++) for (int s : sc) best = std::min(best, std::abs(m - (o * 12 + 10 + s))); sum += best * 100; n++; } }
    return n ? sum / n : -1; }
int main() { double sr = 48000; auto v = renderTestVoice(123.5, 10, sr); Vox vx; vx.prepare(sr); vx.retune = 0; vx.amount = 1; vx.key = 10; vx.scale = 2; vx.oct = 1;
    std::vector<float> L(v.size(), 0), R(v.size(), 0); for (size_t i = 0; i + 128 <= v.size(); i += 128) vx.process(&v[i], &L[i], &R[i], 128);
    printf("test voice: mean distance to scale %.1f cents\nafter HARD TUNE: %.1f cents\n", devCents(v, sr), devCents(L, sr)); }
