#include "../core/wise_analysis.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
using namespace wise;
#include "wavio.h"
int main(int c, char** v) { for (int a = 1; a < c; a++) { std::vector<float> L, R; int sr; if (!readWav(v[a], L, R, sr)) continue; auto t = detectTempo(L, R, sr); auto k = detectKey(L, R, sr);
    printf("%s\n  tempo %.1f BPM (raw %.3f) (first beat %.3f s)   key %s%s  %d%s  tuning %+d ct\n", v[a], t.bpm, rawBpm, t.offsetSec, keyName(k.tonic), k.minor ? "m" : "", camelot(k.tonic, k.minor), k.minor ? "A" : "B", k.tuneCents); } }
