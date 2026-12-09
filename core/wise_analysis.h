// WISE FX — tempo and key detection (port of the web app's detectTempo / detectKey)
#pragma once
#include "wise_dsp.h"
#include <numeric>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

namespace wise {
struct TempoResult { double bpm = 120, offsetSec = 0; };
struct KeyResult { int tonic = -1; bool minor = false; double conf = 0; int tuneCents = 0; };
inline const char* keyName(int pc) { static const char* n[] = {"C","Db","D","Eb","E","F","F#","G","Ab","A","Bb","B"}; return n[((pc % 12) + 12) % 12]; }
inline int camelot(int pc, bool minor) { static const int mi[] = {5,12,7,2,9,4,11,6,1,8,3,10}, ma[] = {8,3,10,5,12,7,2,9,4,11,6,1}; pc = ((pc % 12) + 12) % 12; return minor ? mi[pc] : ma[pc]; }

inline double rawBpm = 0;
inline TempoResult detectTempo(const std::vector<float>& c0, const std::vector<float>& c1, double sr) {
    int ds = std::max(1, int(std::lround(sr / 11025))), hop = 64; double fps = sr / ds / hop;
    int N = int(std::min<double>(c0.size(), sr * 600) / ds / hop), NA = std::min(N, int(90 * fps)); std::vector<float> env(N), sm(N);
    double last = 0, pa = 0;
    for (int f = 0; f < N; f++) { double e = 0; for (int i = 0; i < hop; i++) { size_t k = size_t(f * hop + i) * ds; double x = (c0[k] + c1[k]) * .5, d = x - last; last = x; e += d * d; } double a = std::sqrt(e / hop); env[f] = float(std::max(0.0, a - pa)); pa = a; }
    int M = int(std::lround(fps * .4)); double acc = 0;
    for (int f = 0; f < N; f++) { acc += env[f]; if (f >= M) acc -= env[f - M]; sm[f] = float(std::max(0.0, env[f] - acc / std::min(f + 1, M) * 1.1)); }
    int maxL = int(std::ceil(fps * 8)) + 2; std::vector<double> ac(maxL + 1, 0);
    for (int l = 1; l <= maxL; l++) { double q = 0; for (int f = 0; f + l < NA; f++) q += sm[f] * sm[f + l]; ac[l] = q / std::max(1, NA - l); }
    auto at = [&](double x) { int i = int(std::floor(x)); double fr = x - i; return (i >= 0 && i + 1 <= maxL) ? ac[i] + (ac[i + 1] - ac[i]) * fr : 0.0; };
    double best = 120, bs = -1;
    for (double bp = 60; bp <= 200; bp += .05) { double lag = fps * 60 / bp; double sc = (at(lag) + .5 * at(2 * lag) + .25 * at(4 * lag) + .25 * at(lag / 2)) * std::exp(-.5 * std::pow(std::log2(bp / 122) / .8, 2)); if (sc > bs) { bs = sc; best = bp; } }
    auto raw = [&](double bp) { double lag = fps * 60 / bp; return at(lag) + .6 * at(2 * lag) + .5 * at(4 * lag) + .4 * at(8 * lag); };
    double fb = best, fsc = -1; for (double bp = best - 3; bp <= best + 3; bp += .01) { double q = raw(bp); if (q > fsc) { fsc = q; fb = bp; } } best = fb;
    // fine refinement: beat-grid comb over the whole track (long span = sub-0.05 BPM precision)
    { std::vector<float> g(N); for (int f = 0; f < N; f++) { double a = 0; for (int k = -2; k <= 2; k++) { int j = f + k; if (j >= 0 && j < N) a += sm[j] * (3 - std::abs(k)); } g[f] = float(a); }
      auto comb = [&](double bp, double& phOut) { double per = fps * 60 / bp, bq = -1; for (double p = 0; p < per; p += .25) { double q = 0; for (double x = p; x < N - 1; x += per) { int i = int(x); double fr = x - i; q += g[i] + (g[i + 1] - g[i]) * fr; } if (q > bq) { bq = q; phOut = p; } } return bq; };
      double bb = best, bq = -1, tmp; for (double bp = best - .6; bp <= best + .6; bp += .02) { double q = comb(bp, tmp); if (q > bq) { bq = q; bb = bp; } } best = bb; }
    // precision stage (to a few hundredths of a BPM)
    double fitOffset = -1;
    {
        const double fsr = sr / ds; const int H2 = 16; const double fps2 = fsr / H2;
        const int n2 = int(std::min<double>(c0.size(), sr * 600) / ds);
        // low band (< ~120 Hz, kick and bass) envelope, then positive slope
        const double a = 1 - std::exp(-2 * PI * 120 / fsr); double l1 = 0, l2 = 0; const int M2 = n2 / H2;
        std::vector<float> ev(M2, 0.f), d2(M2, 0.f);
        for (int f = 0; f < M2; f++) { float m = 0; for (int i = 0; i < H2; i++) { size_t k = size_t(f * H2 + i) * ds; double x = (c0[k] + c1[k]) * .5; l1 += a * (x - l1); l2 += a * (l1 - l2); m = std::max(m, float(std::abs(l2))); } ev[f] = m; }
        for (int f = 1; f < M2; f++) d2[f] = std::max(0.f, ev[f] - ev[f - 1]);
        // local beat period from the autocorrelation of the whole track at 4, 8 and 16 beats.
        // (Long lags are avoided on purpose: many productions drift slightly between sections,
        //  DJs need the tempo of the bars, not a long-term average.)
        double mean = 0; for (float v : d2) mean += v; mean /= std::max(1, M2);
        int NF = 1; while (NF < 2 * M2) NF <<= 1;
        FFT big; big.init(NF); std::vector<double> re(size_t(NF), 0.0), im(size_t(NF), 0.0);
        for (int i = 0; i < M2; i++) re[size_t(i)] = d2[size_t(i)] - mean;
        big.run(re.data(), im.data(), false);
        for (int i = 0; i < NF; i++) { re[size_t(i)] = re[size_t(i)] * re[size_t(i)] + im[size_t(i)] * im[size_t(i)]; im[size_t(i)] = 0; }
        big.run(re.data(), im.data(), true);
        std::vector<double> est;
        for (int nb : {4, 8, 16}) {
            const double lagC = nb * 60.0 / best * fps2; const int lo = int(lagC * (1 - .006)), hi = int(lagC * (1 + .006)) + 1;
            if (hi + 1 >= M2) continue;
            int bi = lo; for (int i = lo; i <= hi; i++) if (re[size_t(i)] > re[size_t(bi)]) bi = i;
            if (bi == lo || bi == hi) continue;                     // no clear peak inside the window
            const double y0 = re[size_t(bi - 1)], y1 = re[size_t(bi)], y2 = re[size_t(bi + 1)], den = y0 - 2 * y1 + y2;
            const double lag = bi + (den < 0 ? .5 * (y0 - y2) / den : 0);
            est.push_back(nb * 60.0 / (lag / fps2)); if (getenv("WISE_DEBUG")) fprintf(stderr, "   %d beats -> %.3f\n", nb, est.back());
        }
        // median: a single lag that locked onto a side peak cannot pull the result away
        if (!est.empty()) { std::sort(est.begin(), est.end()); const double nbpm = est.size() == 2 ? (est[0] + est[1]) / 2 : est[est.size() / 2]; if (std::abs(nbpm - best) < 1.0) best = nbpm; }
    }
    rawBpm = best;
    if (std::abs(best - std::round(best)) < .05) best = std::round(best); else if (std::abs(best * 2 - std::round(best * 2)) < .1) best = std::round(best * 2) / 2; else best = std::round(best * 10) / 10;
    double per = fps * 60 / best, bp2 = 0, ph = 0;
    for (double p = 0; p < per; p += .5) { double q = 0; for (double x = p; x < N - 1; x += per) { int i = int(x); double fr = x - i; q += sm[i] + (sm[i + 1] - sm[i]) * fr; } if (q > bp2) { bp2 = q; ph = p; } }
    return {best, fitOffset >= 0 ? fitOffset : ph / fps};
}

inline KeyResult detectKey(const std::vector<float>& c0, const std::vector<float>& c1, double sr) {
    int ds = std::max(1, int(std::lround(sr / 11025))); double fs = sr / ds; int n = int(std::min<double>(c0.size(), sr * 240) / ds);
    std::vector<double> x(n); for (int i = 0; i < n; i++) { double a = 0; for (int k = 0; k < ds; k++) { size_t j = size_t(i) * ds + k; a += c0[j] + c1[j]; } x[i] = a / (2 * ds); }
    const int N = 8192, H = 4096; FFT fft; fft.init(N); std::vector<double> win(N), re(N), im(N); for (int i = 0; i < N; i++) win[i] = .5 - .5 * std::cos(2 * PI * i / (N - 1));
    double bf = fs / N; int K = int(2000 / bf); std::vector<double> mg(K + 2, 0);
    std::vector<int> frames; for (int st = 0; st + N <= n; st += H) frames.push_back(st); if (frames.empty()) return {};
    auto spec = [&](int st) { for (int i = 0; i < N; i++) { re[i] = x[st + i] * win[i]; im[i] = 0; } fft.run(re.data(), im.data(), false); for (int k = 1; k <= K + 1; k++) mg[k] = std::sqrt(re[k] * re[k] + im[k] * im[k]); };
    int step = std::max(1, int(frames.size() / 60)); double hist[50] = {};
    for (size_t fi = 0; fi < frames.size(); fi += step) { spec(frames[fi]); for (int k = int(std::ceil(100 / bf)); k < K; k++) if (mg[k] > mg[k - 1] && mg[k] >= mg[k + 1]) { double a = mg[k - 1], c = mg[k], d = mg[k + 1], den = a - 2 * c + d; double off = .5 * (a - d) / (den != 0 ? den : 1), cents = 1200 * std::log2((k + off) * bf / 440), dv = std::fmod(std::fmod(cents, 100) + 150, 100) - 50; hist[std::min(49, std::max(0, int(std::floor((dv + 50) / 2))))] += c; } }
    int hb = 0; for (int i = 1; i < 50; i++) if (hist[i] > hist[hb]) hb = i; std::vector<double> hs(hist, hist + 50); std::sort(hs.begin(), hs.end());
    double prom = hist[hb] / (hs[25] != 0 ? hs[25] : 1); int tune = hb * 2 - 49; if (prom < 1.8 || std::abs(tune) > 30) tune = 0;
    double cb[12] = {}, cf[12] = {}, cr[12] = {}; std::vector<double> mid(K + 1); for (int k = 1; k <= K; k++) mid[k] = 69 + 12 * std::log2(k * bf / 440) - tune / 100.0;
    for (int st : frames) { spec(st); double fb[12] = {}, ff[12] = {};
        for (int k = 1; k <= K; k++) { double f = k * bf; if (f < 40) continue; double r = std::round(mid[k]), dv = std::abs(mid[k] - r), w = mg[k] * std::max(0.0, 1 - 2 * dv); int pc = ((int(r) % 12) + 12) % 12; if (f < 400) fb[pc] += w; if (f >= 55) ff[pc] += w; }
        double mb = 0, mf = 0; for (int i = 0; i < 12; i++) { mb = std::max(mb, fb[i]); mf = std::max(mf, ff[i]); }
        for (int i = 0; i < 12; i++) { if (mb) cb[i] += fb[i] / mb; if (mf) cf[i] += ff[i] / mf; cr[i] += ff[i]; } }
    auto nz = [](const double* p) { std::array<double, 12> o; double m = 0; for (int i = 0; i < 12; i++) m += p[i]; m /= 12; double s = 0; for (int i = 0; i < 12; i++) s += (p[i] - m) * (p[i] - m); s = std::sqrt(s); if (s == 0) s = 1; for (int i = 0; i < 12; i++) o[i] = (p[i] - m) / s; return o; };
    const double KM[] = {6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88}, Km[] = {6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17},
        TM[] = {.748,.06,.488,.082,.67,.46,.096,.715,.104,.366,.057,.4}, Tm[] = {.712,.084,.474,.618,.049,.46,.105,.747,.404,.067,.133,.33},
        SM[] = {7.24,3.50,3.58,2.85,5.82,4.56,2.45,7.00,3.39,4.55,4.07,4.46}, Sm[] = {7.01,3.14,4.36,5.43,3.13,4.36,4.79,6.39,4.21,4.03,5.36,3.60};
    auto B = nz(cb), F = nz(cf), a1 = nz(KM), a2 = nz(TM), b1 = nz(Km), b2 = nz(Tm), PBM = nz(SM), PBm = nz(Sm); std::array<double, 12> PFM, PFm; for (int i = 0; i < 12; i++) { PFM[i] = a1[i] + a2[i]; PFm[i] = b1[i] + b2[i]; }
    auto dot = [](const std::array<double, 12>& c, const std::array<double, 12>& p, int t) { double q = 0; for (int i = 0; i < 12; i++) q += c[(i + t) % 12] * p[i]; return q; };
    int best = 0; double bs = -1e9, second = -1e9;
    for (int t = 0; t < 12; t++) { double q = std::max(dot(B, PBM, t) + .5 * dot(F, PFM, t), dot(B, PBm, t) + .5 * dot(F, PFm, t)); if (q > bs) { second = bs; bs = q; best = t; } else if (q > second) second = q; }
    { int sub = (best + 5) % 12; if (cb[sub] > cb[best] * 1.08) best = sub; }
    bool minor = cr[(best + 3) % 12] + .5 * cr[(best + 8) % 12] > cr[(best + 4) % 12] + .5 * cr[(best + 9) % 12];
    if (!minor) { int r = (best + 9) % 12; if (cb[r] >= cb[best] * .9) { best = r; minor = true; } } else { int r = (best + 3) % 12; if (cb[r] > cb[best] * 1.15) { best = r; minor = false; } }
    return {best, minor, (bs - second) / std::abs(bs != 0 ? bs : 1), tune};
}
} // namespace wise
