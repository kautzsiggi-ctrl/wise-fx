// Pad state test for FILTER and GATE: tap on/off, hold, fast double taps, with SYNC on and off
#include "../core/wise_engine.h"
#include "wavio.h"
#include <cstdio>
#include <memory>
using namespace wise;
int main(int, char** argv) {
    std::vector<float> L, R; int sr; readWav(argv[1], L, R, sr);
    Source s; s.L = L; s.R = R; s.origBpm = 123.2; s.beatOffsetSec = .1165; s.gen = 1;
    int fails = 0;
    for (int fx : {FILTER, GATE, CRUSH, PHASER, REPEAT, GLITCH, REVERSE, TAPE, CHAOS, FREEZE, RISER, PUMP, DUCK}) for (int sync = 1; sync >= 0; --sync) {
        auto e = std::make_unique<Engine>(); e->prepare(sr); e->setSource(&s); e->setSync(sync); e->seek(30); e->play();
        auto ref = std::make_unique<Engine>(); ref->prepare(sr); ref->setSource(&s); ref->setSync(sync); ref->seek(30); ref->play();
        if (fx == FILTER) { e->set("filter.cut", -.6f); ref->set("filter.cut", -.6f); }
        std::vector<float> a(256), b(256), c(256), d(256); double t = 0;
        auto run = [&](double sec) { for (int i = 0; i < int(sec * sr / 256); i++) { e->process(nullptr, a.data(), b.data(), 256); ref->process(nullptr, c.data(), d.data(), 256); t += 256.0 / sr; } };
        bool wantOn = false;
        auto down = [&](bool& was) { was = e->pendingA[fx] > 0 ? wantOn : e->onA[fx].load(); e->padEvent(fx, 1, -1, true); };
        auto up = [&](bool was, bool tap) { if (tap) wantOn = !was; e->padEvent(fx, -1, tap ? (was ? 0 : 1) : -1, true); };
        auto check = [&](const char* what, bool expect) { run(.4); bool act = e->activeUI(fx); int p = e->pendingA[fx]; printf("  %-7s sync=%d %-34s active=%d held=%d pending=%d %s\n", fxName(fx), sync, what, act, e->heldA[fx].load(), p, act == expect && p == 0 ? "OK" : "FEHLER"); if (act != expect || p) fails++; };
        bool was; run(.5);
        down(was); run(.1); up(was, true); check("antippen -> an", true);
        down(was); run(.1); up(was, true); check("antippen -> aus", false);
        down(was); run(1.0); up(was, false); check("halten 1 s, loslassen -> aus", false);
        down(was); run(.03); up(was, true); run(.02); down(was); run(.03); up(was, true); check("schneller Doppel-Tipp -> aus", false);
        down(was); run(.05); up(was, true); check("an", true); e->stop(); run(.1); e->play(); down(was); run(.05); up(was, true); check("nach Stop/Start antippen -> aus", false);
        // after switching off, output must equal the untouched reference (no stuck filter/gate)
        e->seek(40); ref->seek(40); run(1.0); double err = 0, sig = 0; for (int i = 0; i < 20; i++) { e->process(nullptr, a.data(), b.data(), 256); ref->process(nullptr, c.data(), d.data(), 256); for (int k = 0; k < 256; k++) { err += (a[k] - c[k]) * (a[k] - c[k]); sig += c[k] * c[k]; } }
        double db = 10 * log10(sig / (err + 1e-20)); printf("  %-7s sync=%d Klang nach dem Ausschalten = unbearbeitet: %.0f dB %s\n", fxName(fx), sync, db, db > 60 ? "OK" : "FEHLER"); if (db <= 60) fails++;
    }
    printf("%s\n", fails ? "FEHLER GEFUNDEN" : "alles OK"); return fails;
}
