// WISE FX — engine: parameters, deck (sinc varispeed + slip), source effects, FX chain, master.
// Threading: the UI thread only touches atomics (parameters, pad state) and pushes commands into
// lock-free queues; everything else runs on the audio thread inside process().
#pragma once
#include "wise_fx.h"
#include "wise_vox.h"
#include "wise_synth.h"
#include "wise_fx2.h"
#include "wise_keylock.h"
#include <string>
#include <map>
#include <array>
#include <atomic>
#include <memory>

namespace wise {

struct ParamDef { std::string id, label; float min, max, def; bool step; std::vector<std::string> choices; bool bip; };

enum Fx { FILTER, GATE, CRUSH, PHASER, REPEAT, GLITCH, REVERSE, TAPE, DELAY, VERB, CHAOS, FREEZE, RISER, PUMP, BACKSPIN, DUCK, NUM_FX };
inline const char* fxId(int f) { static const char* n[] = {"filter","gate","crush","phaser","repeat","glitch","reverse","tape","echo","verb","chaos","freeze","riser","pump","backspin","duck"}; return n[f]; }
inline const char* fxName(int f) { static const char* n[] = {"FILTER","GATE","CRUSH","PHASER","REPEAT","GLITCH","REVERSE","TAPE","DELAY","VERB","CHAOS","FREEZE","RISER","PUMP","BACKSPIN","DUCK"}; return n[f]; }

inline const std::vector<ParamDef>& paramDefs() {
    auto C = [](std::string id, std::string l, std::vector<std::string> ch, float d) { return ParamDef{id, l, 0.f, float(ch.size() - 1), d, true, ch, false}; };
    auto N = [](std::string id, std::string l, float a, float b, float d, bool st = false, bool bip = false) { return ParamDef{id, l, a, b, d, st, {}, bip}; };
    static const std::vector<ParamDef> defs = {
        N("mix","MIX",0,1,1), N("out","OUT",0,1.2f,1),
        N("filter.cut","CUTOFF",-1,1,0), N("filter.res","RESO",0,1,.3f), N("filter.drive","DRIVE",0,1,0), C("filter.type","TYPE",{"DJ","LP 24","HP 24","BP 12"},0),
        C("gate.rate","RATE",{"1/4","1/8","1/16","1/32"},2), N("gate.depth","DEPTH",0,1,.9f), N("gate.len","LENGTH",.05f,1,.5f), N("gate.smooth","SMOOTH",0,1,.15f),
        N("crush.bits","BITS",1,16,8,true), N("crush.rate","RATE",1,32,4,true), N("crush.mix","MIX",0,1,1),
        N("phaser.depth","DEPTH",0,1,.8f), N("phaser.fb","FEEDBACK",0,.95f,.65f), C("phaser.rate","RATE",{"1/16","1/8","1/4","1/2","1 BAR","2 BARS","4 BARS"},4), N("phaser.mix","MIX",0,1,1), C("phaser.mode","MODE",{"PHASER","FLANGER"},0), C("phaser.stages","STAGES",{"4","8","12"},1),
        C("repeat.len","LENGTH",{"1/2","1/4","1/8","1/16","1/32"},2), N("repeat.pitch","PITCH",-12,12,0,true,true), N("repeat.decay","DECAY",0,1,0), N("repeat.glide","DROP",0,1,0),
        C("glitch.size","SIZE",{"1/4","1/8","1/16","1/32"},2), N("glitch.chance","CHANCE",0,1,.6f), N("glitch.spread","SPREAD",0,1,.3f), N("glitch.rev","REVERSE",0,1,.25f),
        C("reverse.len","LENGTH",{"FREE","1 BAR","1/2","1/4"},0), N("reverse.speed","SPEED",.5f,2,1),
        C("tape.time","STOP",{"1/4","1/2","1 BAR","2 BARS","4 BARS","8 BARS"},3), N("tape.release","RELEASE",0,2,.5f),
        C("echo.time","TIME",{"1/16","1/8","1/8D","1/4","1/4D","1/2"},3), N("echo.fb","FEEDBACK",0,1.1f,.5f), N("echo.tone","TONE",0,1,.6f), N("echo.width","WIDTH",0,1,.8f), N("echo.drive","DRIVE",0,1,.35f), N("echo.mix","MIX",0,1,.4f),
        N("verb.damp","DAMP",0,1,.35f), N("verb.mix","MIX",0,1,.35f), N("verb.size","SIZE",0,1,.55f), N("verb.pre","PRE-DELAY",0,120,15), N("verb.shim","SHIMMER",0,1,0),
        N("chaos.note","NOTE",0,1,.35f), N("chaos.tone","TONE",0,1,.55f), C("chaos.wave","WAVE",{"SUPER","SAW","SQUARE","ACID","CHORD","PLUCK","BELL","PAD","SUB"},0), C("chaos.gate","GATE",{"LEGATO","1/4","1/8","1/16","ARP"},0),
        C("chaos.oct","OCTAVE",{"\xe2\x88\x92" "2","\xe2\x88\x92" "1","0","+1"},1), N("chaos.glide","GLIDE",0,1,.25f), N("chaos.res","RESO",0,1,.35f), N("chaos.mix","LEVEL",0,1,.7f),
        N("riser.sweep","SWEEP",0,1,0), N("riser.amount","AMOUNT",0,1,.7f), C("riser.len","LENGTH",{"MANUAL","2 BARS","4 BARS","8 BARS","16 BARS"},2), N("riser.hpf","THIN OUT",0,1,.75f), N("riser.color","COLOR",0,1,.5f),
        N("pump.depth","DEPTH",0,1,.75f), N("pump.shape","RELEASE",0,1,.45f), C("pump.rate","RATE",{"1/2","1/4","1/8","1/16"},1), N("pump.bass","BASS ONLY",0,1,0),
        C("backspin.len","LENGTH",{"1/4","1/2","1 BAR","2 BARS"},1), N("backspin.speed","SPEED",1.5f,6,3.5f), N("backspin.drag","DRAG",0,1,.5f), C("backspin.drop","DROP",{"AUTO","HOLD"},0),
        N("duck.depth","DEPTH",0,1,.7f), N("duck.release","RELEASE",0,1,.4f), N("duck.thresh","SENS",0,1,.4f), C("duck.source","SOURCE",{"AUTO","MIC","KICK"},0),
        N("freeze.size","SIZE",30,400,120), N("freeze.spread","SPREAD",0,1,.3f), N("freeze.mix","MIX",0,1,1), N("freeze.pitch","PITCH",-12,12,0,true,true),
        N("vox.retune","RETUNE",0,400,20), N("vox.amount","AMOUNT",0,1,1), N("vox.formant","FORMANT",-12,12,0,true,true), C("vox.oct","OCTAVE",{"\xe2\x88\x92" "12","0","+12"},1),
        C("vox.harm","HARMONY",{"OFF","+3RD","+5TH","3RD+5TH","+OCT","\xe2\x88\x92OCT"},0), N("vox.mix","MIX",0,1,1), N("vox.gain","INPUT",0,4,1), N("vox.gate","GATE",-80,-20,-50),
    };
    return defs;
}
inline int pid(const std::string& id) { const auto& d = paramDefs(); for (size_t i = 0; i < d.size(); i++) if (d[i].id == id) return int(i); return -1; }
inline double beatsOf(const std::string& s) {
    static const std::map<std::string, double> m{{"1/32",.125},{"1/16",.25},{"1/8",.5},{"1/8D",.75},{"1/4",1},{"1/4D",1.5},{"1/2",2},{"1 BAR",4},{"2 BARS",8},{"4 BARS",16},{"FREE",0}};
    auto it = m.find(s); return it == m.end() ? 1 : it->second;
}

// single-producer / single-consumer lock-free queue
template <typename T, int N> struct Fifo {
    std::array<T, N> buf{}; std::atomic<int> r{0}, w{0};
    bool push(const T& v) { int wi = w.load(std::memory_order_relaxed), nx = (wi + 1) % N; if (nx == r.load(std::memory_order_acquire)) return false; buf[size_t(wi)] = v; w.store(nx, std::memory_order_release); return true; }
    bool pop(T& v) { int ri = r.load(std::memory_order_relaxed); if (ri == w.load(std::memory_order_acquire)) return false; v = buf[size_t(ri)]; r.store((ri + 1) % N, std::memory_order_release); return true; }
};

// an audio file in memory (buffer-time = file samples, resampled to the device rate on load)
struct Source { std::vector<float> L, R; double origBpm = 120, beatOffsetSec = 0; int gen = 0; };

class Engine {
public:
    Engine() : pv(new std::atomic<float>[paramDefs().size()]) { const auto& d = paramDefs(); for (size_t i = 0; i < d.size(); i++) pv[i] = d[i].def; for (auto& o : onA) o = false; for (auto& h : heldA) h = 0; for (auto& p : pendingA) p = 0; const float BLV[16] = {1,.55f,1,.3f,1,.55f,0,1,1,.55f,1,.3f,1,0,.85f,.5f}; for (int i = 0; i < 16; i++) lv[size_t(i)] = BLV[i]; }

    // ================= UI thread API (thread-safe) =================
    const std::vector<ParamDef>& params() const { return paramDefs(); }
    void setParam(int i, float v) { if (i < 0) return; const auto& d = paramDefs()[size_t(i)]; v = clampf(v, d.min, d.max); if (d.step) v = std::round(v); pv[size_t(i)].store(v, std::memory_order_relaxed); }
    float param(int i) const { return i < 0 ? 0 : pv[size_t(i)].load(std::memory_order_relaxed); }
    void set(const std::string& id, float v) { setParam(pid(id), v); }
    float get(const std::string& id) const { return param(pid(id)); }
    std::array<std::atomic<float>, 16> lv;                       // gate step levels

    enum CmdType { C_PLAY, C_STOP, C_SEEK, C_BPM, C_ORIG, C_SYNC, C_KEY, C_SOURCE, C_PAD, C_MICMODE, C_TESTVOICE, C_RESETGRID };
    struct Cmd { CmdType t; double a = 0, b = 0; int i = 0, j = 0; Source* src = nullptr; std::vector<float>* test = nullptr; };
    void play() { cmd({C_PLAY}); }
    void stop() { cmd({C_STOP}); }
    void seek(double sec) { cmd({C_SEEK, sec}); }
    void setBpm(double userBpm) { cmd({C_BPM, userBpm}); }
    void setSync(bool on) { syncA = on; cmd({C_SYNC, 0, 0, on ? 1 : 0}); }
    void setKeyShift(int st) { keyShiftA = std::max(-12, std::min(12, st)); }
    void setSource(Source* s) { cmd({C_SOURCE, 0, 0, 0, 0, s}); }                     // ownership stays with the caller
    // pads: hold delta and/or latch, applied on the next 1/16 when SYNC is on and the deck runs
    void padEvent(int fx, int holdDelta, int setOn, bool quantize = true) { pendingA[size_t(fx)]++; if (!q.push({C_PAD, double(setOn), quantize ? 1.0 : 0.0, fx, holdDelta})) pendingA[size_t(fx)]--; }
    // mic: 0 off, 1 live input, 2 test voice
    void setMicMode(int m) { cmd({C_MICMODE, 0, 0, m}); }
    void setTestVoice(std::vector<float>* v) { cmd({C_TESTVOICE, 0, 0, 0, 0, nullptr, v}); }
    std::atomic<bool> micTune{true}; std::atomic<int> micKey{-1}, micScale{2};          // -1 = AUTO (follows the track key)
    std::atomic<int> trackTonic{10}; std::atomic<bool> trackMinor{true};
    ChaosSynth synth;

    // read-outs for the UI
    std::atomic<bool> playingA{false}, syncA{true}; std::atomic<int> keyShiftA{0};
    std::atomic<double> posA{0}, durA{0}, bpmA{120}, origBpmA{120}, trA{1}, bOffA{0}, beatA{0};
    std::atomic<float> duckGrA{0}, bsProgA{-1}; std::atomic<bool> duckTalkA{false}, duckVoiceA{false};
    std::atomic<bool> onA[NUM_FX], loopVis{false}; std::atomic<int> heldA[NUM_FX], pendingA[NUM_FX]; std::atomic<double> loopLs{0}, loopL{0};
    std::atomic<int> gateStep{-1}, repN{0}, srcGen{-1}, micModeA{0}; std::atomic<double> tapeU{-1}; std::atomic<bool> glitchSlice{false};
    std::atomic<float> peakL{0}, peakR{0};
    static constexpr int SCOPE = 8192; std::array<float, SCOPE> scL{}, scR{}; std::atomic<int> scW{0};
    Vox vox;
    bool activeUI(int fx) const { return onA[fx].load() || heldA[fx].load() > 0; }
    double samplesPerBeatUI() const { return 60.0 / bpmA.load() * sr; }
    double sampleRate() const { return sr; }

    // ================= audio thread =================
    void prepare(double sampleRate) {
        sr = sampleRate; dsp.prepare(sr); flanger.prepare(sr); delay.prepare(sr); verb.prepare(sr); glue.prepare(sr); lim.prepare(sr); keyLock.prepare(sr); klLat = keyLock.latencySamples(); SEAM = .004 * sr; vox.prepare(sr); synth.prepare(sr); riser.prepare(sr); pump.prepare(sr); duck.prepare(sr);
        for (auto* s : {&sMix, &sOut, &sDelaySend, &sVerbSend, &sDelayFb}) s->setTime(.02f, sr);
        sMix.reset(param(I_MIX)); sOut.reset(param(I_OUT)); sGate.setTime(.004f, sr); sGate.reset(1); sFlt[0].setTime(.012f, sr); sFlt[1].setTime(.012f, sr); sFlt[0].reset(22000); sFlt[1].reset(10);
        tapeCut = 20000; micBuf.assign(8192, 0); micOutL.assign(8192, 0); micOutR.assign(8192, 0);
        if (live) {
            ringL.assign(RING, 0.f); ringR.assign(RING, 0.f); bL = ringL.data(); bR = ringR.data(); len = 1LL << 40;
            startT = LIVE_D; TR = 1; if (userBpm <= 0) userBpm = 120; origBpm = bpm = userBpm; playing = true; curKey = ""; voices[0] = Voice(); voices[1] = Voice(); updSrc(true);
        }
    }
    // in: optional mono microphone input (standalone). out: stereo.
    void process(const float* micIn, float* outL, float* outR, int n, const float* inL = nullptr, const float* inR = nullptr) {
        Cmd c; while (q.pop(c)) apply(c);
        // microphone (standalone): pitch-corrected voice joins the source bus
        bool micRun = (micMode == 1 && micIn) || (micMode == 2 && testV && playing);
        if (micRun) {
            float g = param(I_VGAIN); prepVox();
            for (int i = 0; i < n; i++) { float x = 0; if (micMode == 1) x = micIn[i]; else { long long k = (long long)std::floor(double(now + i) - startT); size_t L = testV->size(); x = (*testV)[size_t(((k % (long long)L) + (long long)L) % (long long)L)]; } micBuf[size_t(i)] = x * g; micOutL[size_t(i)] = micOutR[size_t(i)] = 0; }
            vox.process(micBuf.data(), micOutL.data(), micOutR.data(), n);
        }
        for (int i = 0; i < n; i++, now++) {
            if ((now & 31) == 0) control();
            float x0 = 0, x1 = 0;
            if (live) { const size_t w = size_t(now & RMASK); ringL[w] = inL ? inL[i] : 0.f; ringR[w] = inR ? inR[i] : (inL ? inL[i] : 0.f); }
            if (len && (playing || voices[0].active || voices[1].active)) deck(x0, x1);
            // key lock / transposition (Signalsmith Stretch). The stretcher always runs on the deck signal,
            // so it is ready the moment it is needed. While it is engaged the deck reads `klLat` samples
            // ahead, which exactly cancels the stretcher's latency: beats stay on the grid.
            {
                const double klr = std::pow(2.0, keyShift / 12.0) * (sync ? 1.0 / TR : 1.0);
                const bool use = (klEngaged && playing) || (live && std::abs(klr - 1) >= 1e-4);
                if (use || klMix > 1e-4f) {
                    float a = x0, b = x1; keyLock.run(a, b, klr);
                    klMix += ((use ? 1.f : 0.f) - klMix) * .01f;
                    if (klMix > 1e-4f) { x0 = x0 * (1 - klMix) + a * klMix; x1 = x1 * (1 - klMix) + b * klMix; }
                } else klMix = 0;
            }
            // DUCK: detector on the track (kick) and the microphone (talkover)
            float duckG = 1; bool duckRun = duckOn || duck.amt > 1e-4f;
            if (duckRun) { duckG = duck.gain((x0 + x1) * .5f, micRun ? (micOutL[size_t(i)] + micOutR[size_t(i)]) * .5f : 0.f, duckOn, dkSrc, dkD, dkR, dkT);
                if (duck.mode == 1) { x0 *= duckG; x1 *= duckG; duckRun = false; } }
            const float duckRet = duckG; dkMinG = std::min(dkMinG, duckG);
            if (micRun) { x0 += micOutL[size_t(i)]; x1 += micOutR[size_t(i)]; }
            // tape low-pass (shared by dry and FX path, as in the web engine)
            if (tapeCut < 19500) { if ((now & 7) == 0) tapeLP.set(Biquad::LP, tapeCut, 0, sr); x0 = tapeLP.run(x0, 0); x1 = tapeLP.run(x1, 1); }
            // CHAOS synth joins the source: it runs through all following effects like the track
            if (synthRun) synth.process(playing ? (double(now) - gT0()) / spbS() : double(now) / spbS(), x0, x1);
            float d0 = x0, d1 = x1;
            // FX path
            if (curveAmt > .005f) { float k = 1 + curveAmt * 12, nm = std::tanh(k * .5f) / .5f, g = (1 - curveAmt * .3f) / nm; x0 = std::tanh(k * x0) * g; x1 = std::tanh(k * x1) * g; }
            // FILTER: 4 zero-delay-feedback state-variable filters (TPT). Same response as the former biquads,
            // but cutoff and resonance glide per sample, so sweeps stay clean even at high resonance.
            if (fltDirty) updFilters();
            if (fRamp > 0) { for (int s = 0; s < 4; s++) { fG[s] += fGd[s]; fK[s] += fKd[s]; } --fRamp; }
            for (int s = 0; s < 4; s++) if (fUse[s]) { float l, b, h; svf[s][0].run(x0, fG[s], fK[s], l, b, h); x0 = s < 2 ? l : h; svf[s][1].run(x1, fG[s], fK[s], l, b, h); x1 = s < 2 ? l : h; }
            dsp.process(x0, x1);
            if (duckRun) duck.split(x0, x1, duckG);
            flanger.process(x0, x1, flOn, flMix, flFb, flDepth, flHz);
            gateTick(); float gg = sGate.next(); x0 *= gg; x1 *= gg;
            if (riserOn || riser.env > 1e-5f) {
                double sw = rsS; if (riserBeats > 0 && riserOn) sw = std::max(sw, std::min(1.0, (double(now) - double(riserT0)) / (riserBeats * spbS())));
                riser.process(x0, x1, riserOn, float(sw), rsA, rsH, rsC); }
            float e0, e1, r0, r1;
            delay.process(x0, x1, sDelaySend.next(), dTime, sDelayFb.next(), dTone, dWidth, dDrive, e0, e1);
            verb.process(x0, x1, sVerbSend.next(), vRT, vSize, vPre, vDamp, vShim, r0, r1);
            const float p0 = 0, p1 = 0;
            float rl = (e0 + r0 * 1.1f + p0) * duckRet, rr = (e1 + r1 * 1.1f + p1) * duckRet, gk = glue.gain(rl, rr);
            float w0 = x0 + rl * gk, w1 = x1 + rr * gk;
            float m = sMix.next(), o = sOut.next();
            float y0 = (d0 * (1 - m) + w0 * m) * o, y1 = (d1 * (1 - m) + w1 * m) * o;
            if (pumpOn || pump.g < .99999f) { const double bt = (playing ? (double(now) - gT0()) : double(now)) / spbS() / pmRate; pump.process(y0, y1, pumpOn, bt - std::floor(bt), pmD, pmS, pmB); }
            lim.process(y0, y1);
            outL[i] = y0; outR[i] = y1;
            pkL = std::max(pkL * .99995f, std::abs(y0)); pkR = std::max(pkR * .99995f, std::abs(y1));
            int sw = scWi; scL[size_t(sw)] = y0; scR[size_t(sw)] = y1; scWi = (sw + 1) & (SCOPE - 1);
        }
        scW.store(scWi, std::memory_order_release); if (live) ringW.store(now, std::memory_order_release); peakL = pkL; peakR = pkR; publish();
    }
    double latencySamples() const { return lim.la + (live ? LIVE_D : 0); }

    // ================= live mode (VST3): the host's audio is the source =================
    // A ring buffer keeps the last ~43 s of input; the deck reads it LIVE_D samples behind the write head,
    // so repeat / reverse / tape / glitch work on the incoming signal exactly like on a track.
    void setLive (bool on) { live = on; liveA = on; }
    bool isLive() const { return live; }
    // call on the audio thread before process(): host tempo and musical position (ppq) if the host provides them
    void setHost (double hostBpm, bool hasPpq, double ppq) {
        if (!live) return;
        if (hostBpm > 1) { if (std::abs(hostBpm - userBpm) > 1e-6) { userBpm = hostBpm; updateTempo(false); } hostTempoA = true; } else hostTempoA = false;
        if (hasPpq && hostBpm > 1) bOff = double(now) - ppq * spbS() - startT;
    }
    static constexpr int RING = 1 << 21, RMASK = RING - 1, LIVE_D = 64;
    std::vector<float> ringL, ringR; std::atomic<long long> ringW{0}; std::atomic<bool> liveA{false}, hostTempoA{false};

private:
    double sr = 48000; std::unique_ptr<std::atomic<float>[]> pv; Fifo<Cmd, 256> q;
    void cmd(const Cmd& c) { q.push(c); }
    static int I(const char* id) { return pid(id); }
    const int I_MIX = I("mix"), I_OUT = I("out"), I_VGAIN = I("vox.gain");
    float P(const char* id) const { return param(pid(id)); }   // control-rate lookups (≈1.5 kHz)
    std::string ch(const char* id) const { int i = pid(id); const auto& d = paramDefs()[size_t(i)]; return d.choices[size_t(std::lround(param(i)))]; }

    bool live = false, needNorm = false;
    Source* src = nullptr; const float* bL = nullptr; const float* bR = nullptr; long long len = 0, now = 0;
    double origBpm = 120, userBpm = 120, bpm = 120, TR = 1, bOff = 0, startT = 0, pausePos = 0;
    bool playing = false, sync = true; int keyShift = 0; bool prevAct[NUM_FX] = {}; std::vector<int> srcOrder;
    std::string curKey = "norm"; SincReader sinc; Rng rng;
    bool synthRun = false;
    Riser riser; Pump pump; Ducker duck; bool riserOn = false, pumpOn = false, duckOn = false; long long riserT0 = 0;
    float rsS = 0, rsA = 0, rsH = 0, rsC = 0, pmD = 0, pmS = 0, pmB = 0, pmRate = 1, spT = .25f, spF = .7f, spP = 5, dkD = .7f, dkR = .4f, dkT = .4f, dkMinG = 1; int dkSrc = 0; double riserBeats = 0;
    DspBlock dsp; Flanger flanger; PingPongDelay delay; FdnReverb verb; Glue glue; Limiter lim; KeyLock keyLock; std::vector<float> klBufL, klBufR; float klMix = 0; bool klEngaged = false; double lead = 0; int klLat = 0;
    Biquad tapeLP; Svf svf[4][2]; float fG[4] = {.5f, .5f, .5f, .5f}, fK[4] = {1.41f, 1.41f, 1.41f, 1.41f}, fGd[4] = {}, fKd[4] = {}; int fRamp = 0; bool fInit = false; bool fUse[4] = {}, uF[4] = {}, fltDirty = true; float lq = 0, hq = 0; Smooth sFlt[2], sMix, sOut, sDelaySend, sVerbSend, sDelayFb, sGate; float curveAmt = 0;
    bool flOn = false; float flMix = 0, flFb = 0, flDepth = 0, flHz = .5f;
    float dTime = .5f, dTone = 4000, dWidth = .8f, dDrive = .35f, vRT = 3, vSize = .5f, vPre = 15, vDamp = 8000, vShim = 0;
    double glNext = 0, bsEndAt = 0, bsExp = 1.25; bool bsDone = false; bool glOn = false; double tapeCut = 20000, relFrom = 20000; double relT = 0, relX = -1;
    struct Pend { int fx, hd, so; long long at; }; std::vector<Pend> pend;
    int micMode = 0; std::vector<float>* testV = nullptr; std::vector<float> micBuf, micOutL, micOutR;
    bool gOn = false; double gRate = .25, gDepth = .9, gLen = .5; float pkL = 0, pkR = 0; int scWi = 0;
    bool on[NUM_FX] = {}; int held[NUM_FX] = {};
    bool active(int fx) const { return on[fx] || held[fx] > 0; }

    // ---- deck voices ----
    enum Mode { M_NORM, M_LOOP, M_REV, M_REVLOOP, M_TAPE, M_SPIN, M_BSPIN };
    struct Voice { bool active = false; Mode mode = M_NORM; double rp = 0, inc = 1, ls = 0, L = 0; float g = 0, gTarget = 1; int n = 1; float dec = 0, glide = 0; double rate = 1; double tT = 0, tX = 0, r0 = 1, R = 0; bool glitch = false; };
    Voice voices[2]; int cur = 0;

    double spbS() const { return 60.0 / bpm * sr; }          // samples per beat, real time
    double bspbS() const { return 60.0 / origBpm * sr; }     // samples per beat, buffer time
    double gT0() const { return startT + bOff / TR; }
    // deck position at engine time t; `lead` = read-ahead that cancels the key lock latency
    double posAt(double t) const { if (!len) return 0; double p = std::fmod((t - startT + lead) * TR, double(len)); return p < 0 ? p + len : p; }
    // what is audible at engine time t (deck position minus the key lock read-ahead)
    double contentAt(double t) const { if (!len) return 0; double p = std::fmod((t - startT) * TR, double(len)); return p < 0 ? p + len : p; }
    double visPos() const { const Voice& v = voices[cur]; return v.active && v.mode != M_NORM ? v.rp - lead * TR : contentAt(double(now)); }
    // key lock engaged: fill the stretcher with the material from content position c so that its output
    // continues at c with no latency gap, and put the deck `klLat` samples ahead.
    void klPreroll(double c) {
        if (!len || !klEngaged) return;
        const int n = klLat; klBufL.resize(size_t(n)); klBufR.resize(size_t(n));
        for (int i = 0; i < n; i++) { double q = std::fmod(c + i * TR, double(len)); if (q < 0) q += len; long long i0 = (long long)q; float f = float(q - double(i0)); long long i1 = (i0 + 1) % len;
            klBufL[size_t(i)] = bL[i0] + (bL[i1] - bL[i0]) * f; klBufR[size_t(i)] = bR[i0] + (bR[i1] - bR[i0]) * f; }
        if (voices[cur].mode == M_NORM) { voices[cur].g = 1; voices[cur ^ 1].active = false; }
        keyLock.preroll(klBufL.data(), klBufR.data(), std::pow(2.0, keyShift / 12.0) * (sync ? 1.0 / TR : 1.0));
        klMix = 1;
    }

    void apply(const Cmd& c) {
        if (live && (c.t == C_PLAY || c.t == C_STOP || c.t == C_SEEK || c.t == C_SOURCE)) return;
        switch (c.t) {
            case C_PLAY: if (len == 0 || playing) break; startT = double(now) - pausePos / TR; playing = true; curKey = ""; updSrc(true); resetGlitch(); klPreroll(pausePos); break;
            case C_STOP: if (!playing) break; pausePos = contentAt(double(now)); for (auto& v : voices) v.gTarget = 0; playing = false; curKey = "norm"; glOn = false; tapeCut = 20000; relX = -1; flushPads(); break;
            case C_SEEK: { if (!len) break; double p = std::fmod(c.a * sr, double(len)); if (p < 0) p += len; if (playing) { startT = double(now) - p / TR; curKey = ""; updSrc(true); klPreroll(p); } else pausePos = p; break; }
            case C_BPM: userBpm = std::min(400.0, std::max(30.0, c.a)); updateTempo(true); break;   // exact (varispeed semitone steps must stay exact)
            case C_SYNC: sync = c.i != 0; updateTempo(false); break;
            case C_SOURCE: {
                bool was = playing; if (was) { playing = false; for (auto& v : voices) v.active = false; }
                src = c.src; bL = src ? src->L.data() : nullptr; bR = src ? src->R.data() : nullptr; len = src ? (long long)src->L.size() : 0;
                origBpm = src ? src->origBpm : 120; userBpm = origBpm; bOff = src ? src->beatOffsetSec * sr : 0; pausePos = 0;
                bpm = 0; updateTempo(true); srcGen = src ? src->gen : -1; if (was && len) { startT = double(now); playing = true; curKey = ""; updSrc(true); resetGlitch(); klPreroll(0); }
                break; }
            case C_PAD: {
                long long at = now;
                if (c.b > .5 && sync && playing) { double g = spbS() / 4, t = double(now); at = (long long)std::ceil(gT0() + std::ceil((t - gT0()) / g - 1e-3) * g); }
                if (at <= now) { firePad({c.i, c.j, int(c.a), at}); break; }
                pend.push_back({c.i, c.j, int(c.a), at}); break; }
            case C_MICMODE: micMode = c.i; micModeA = c.i; vox.reset(); break;
            case C_TESTVOICE: testV = c.test; break;
            default: break;
        }
    }
    void flushPads() { for (auto& p : pend) firePad(p); pend.clear(); }
    void firePad(const Pend& p) { held[p.fx] = std::max(0, held[p.fx] + p.hd); if (p.so >= 0) on[p.fx] = p.so != 0; pendingA[size_t(p.fx)]--; }
    void prepVox() {
        vox.on = micTune.load(); vox.retune = P("vox.retune"); vox.amount = P("vox.amount"); vox.formant = int(std::lround(P("vox.formant"))); vox.oct = int(std::lround(P("vox.oct")));
        vox.harmMode = int(std::lround(P("vox.harm"))); vox.mix = P("vox.mix"); vox.gateDb = P("vox.gate"); vox.scale = micScale.load();
        int k = micKey.load(); if (k < 0) { double vs = sync ? 0 : 12 * std::log2(TR); k = ((trackTonic.load() + int(std::lround(keyShift + vs))) % 12 + 12) % 12; } vox.key = k;
    }

    void readVoice(Voice& v, float& a, float& b) {
        double sp = std::abs(v.inc); long long L = len;
        const bool lv = live;
        auto gl = [&](long long i) { if (lv) i &= RMASK; else { i %= L; if (i < 0) i += L; } return bL[i]; }; auto gr = [&](long long i) { if (lv) i &= RMASK; else { i %= L; if (i < 0) i += L; } return bR[i]; };
        a = sinc.read(gl, v.rp, sp); b = sinc.read(gr, v.rp, sp);
    }
    void newVoice(Mode m, double rp, double inc, double ls = 0, double L = 0, float dec = 0, float glide = 0) {
        voices[cur].gTarget = 0; cur ^= 1; Voice& v = voices[cur]; v = Voice(); v.active = true; v.mode = m; v.rp = rp; v.inc = inc; v.ls = ls; v.L = L; v.dec = dec; v.glide = glide; v.rate = inc; v.g = 0; v.gTarget = 1;
    }
    double SEAM = 192;   // loop seam crossfade, set to 4 ms in prepare()
    void deck(float& x0, float& x1) {
        for (int k = 0; k < 2; k++) {
            Voice& v = voices[k]; if (!v.active) continue;
            v.g += (v.gTarget - v.g) * .006f; if (v.gTarget == 0 && v.g < 1e-4f) { v.active = false; continue; }
            if (v.mode == M_NORM && playing && k == cur) { v.rp = posAt(double(now)); v.inc = TR; }
            float a, b; readVoice(v, a, b); float g = v.g;
            // loop seam: a short equal-power crossfade into the material before the loop start (forward)
            // or after the loop end (reverse), so every repeat starts clean, without a click
            if ((v.mode == M_LOOP || v.mode == M_REVLOOP) && v.L > 4 * SEAM) {
                const double d = v.mode == M_LOOP ? v.ls + v.L - v.rp : v.rp - v.ls;
                if (d < SEAM && d >= 0) {
                    Voice w = v; w.rp += v.mode == M_LOOP ? -v.L : v.L; float a2, b2; readVoice(w, a2, b2);
                    const float t = float(1 - d / SEAM) * 1.5707963f, c0 = std::cos(t), c1 = std::sin(t);
                    a = a * c0 + a2 * c1; b = b * c0 + b2 * c1;
                }
            }
            if (v.mode == M_TAPE) {
                // tape stop: the motor slows down evenly at first and runs out smoothly (speed ~ (1-x)^1.35),
                // the sound darkens with the speed like real tape, the level only fades over the last quarter
                const double x = std::min(1.0, v.tX / v.tT), sp = std::pow(1 - x, 1.35);
                v.inc = std::max(.0004, v.r0 * sp);
                g *= x < .75 ? 1.f : float(std::pow(1 - (x - .75) / .25, 1.5));
                tapeCut = std::max(160.0, std::min(20000.0, 20000 * std::pow(sp, 1.15)));
                v.tX += 1; }
            if (v.mode == M_BSPIN) {
                // backspin: the hand pulls the platter back (smooth reversal in the first 7 %), then it spins
                // backwards and slows down by friction; DRAG sets how long it keeps its speed. The sound gets
                // darker as it slows, like a real record; after the spin the deck is silent until the drop.
                const double x = std::min(1.0, v.tX / v.tT), a = .07;
                if (x < a) { const double u = .5 - .5 * std::cos(PI * x / a); v.inc = v.r0 * (1 - u) - v.R * u; }
                else { const double y = (x - a) / (1 - a); v.inc = -v.R * std::pow(1 - y, bsExp); }
                g *= x < .8 ? 1.f : float(std::pow(std::max(0.0, 1 - (x - .8) / .2), 1.5));
                const double rs = std::min(1.0, std::abs(v.inc) / std::max(.05, v.r0));
                if (k == cur) tapeCut = std::max(180.0, std::min(20000.0, 20000 * std::pow(rs, 1.1)));   // a fading old spin must not hold the filter
                v.tX += 1; if (x >= 1) { v.inc = 0; g = 0; if (!bsDone && k == cur) { bsDone = true; bsEndAt = double(now); } } }
            if (v.mode == M_SPIN) { double x = std::min(1.0, v.tX / v.R); v.inc = std::max(.001, TR * x); v.tX += 1; if (x >= 1) { if (live) { if (k == cur) needNorm = true; } else v.mode = M_NORM; } }
            x0 += a * g; x1 += b * g;
            if (v.mode != M_NORM || k != cur) v.rp += v.inc;
            if (v.mode == M_LOOP) { if (v.rp >= v.ls + v.L) { v.rp -= v.L; v.n++; if (v.dec > 0) v.gTarget = std::max(.02f, std::pow(1 - .6f * v.dec, float(v.n - 1))); if (v.glide > 0) v.inc = std::max(.2, v.inc * std::pow(2.0, -v.glide * 2 / 12)); } }
            else if (v.mode == M_REVLOOP) { if (v.rp < v.ls) v.rp += v.L; }
            else { if (v.rp >= len) v.rp -= len; if (v.rp < 0) v.rp += len; }
        }
        if (needNorm) { needNorm = false; newVoice(M_NORM, posAt(double(now)), TR); }   // live: spin-up finished behind the input, crossfade back to it
        // tape release: exponential sweep of the low-pass back to 20 kHz
        if (relX >= 0) { relX += 1; double x = std::min(1.0, relX / relT); tapeCut = relFrom * std::pow(20000.0 / relFrom, x); if (x >= 1) relX = -1, tapeCut = 20000; }
    }
    void resetGlitch() { double g = beatsOf(ch("glitch.size")) * spbS(); glNext = gT0() + std::ceil((double(now) + lead - gT0()) / g) * g; }
    int desired() { for (int i = int(srcOrder.size()) - 1; i >= 0; i--) if (active(srcOrder[size_t(i)])) return srcOrder[size_t(i)]; return -1; }
    void updSrc(bool force) {
        if (!playing || len == 0) return; int id = desired(); std::string key = id < 0 ? "norm" : id == REPEAT ? "rep" + ch("repeat.len") : id == REVERSE ? "rev" + ch("reverse.len") : fxId(id);
        if (key == curKey && !force) {
            Voice& v = voices[cur];
            if (id == REPEAT && v.mode == M_LOOP) { double r = std::pow(2.0, std::round(P("repeat.pitch")) / 12) * TR; if (std::abs(r - v.rate) > 1e-6 && v.glide == 0) { v.inc = v.rate = r; } v.dec = P("repeat.decay"); v.glide = P("repeat.glide"); }
            if (id == REVERSE && (v.mode == M_REV || v.mode == M_REVLOOP)) v.inc = -P("reverse.speed") * TR;
            return;
        }
        std::string prev = curKey; curKey = key; glOn = false; double p = posAt(double(now));
        if (prev == "backspin") { tapeCut = 20000; relX = -1; }
        if (prev == "tape") { relFrom = std::max(60.0, tapeCut); relT = std::max(.06, P("tape.release") * 60.0 / bpm) * sr; relX = 0; }
        if (id < 0) { double R = P("tape.release") * spbS(); if (prev == "tape" && R > .02 * sr) { newVoice(M_SPIN, live ? voices[cur].rp : std::fmod(p + R * TR / 2, double(len)), .001); voices[cur].R = R; } else newVoice(M_NORM, p, TR); return; }
        if (id == REPEAT) { double L = std::min(double(len), beatsOf(ch("repeat.len")) * bspbS()); double ls = std::max(0.0, bOff + std::floor((p - bOff) / L) * L); newVoice(M_LOOP, p, std::pow(2.0, std::round(P("repeat.pitch")) / 12) * TR, ls, L, P("repeat.decay"), P("repeat.glide")); }
        else if (id == REVERSE) { double Lb = beatsOf(ch("reverse.len")); if (Lb > 0) { double L = Lb * bspbS(), ls = std::max(0.0, bOff + std::floor((p - bOff) / L) * L); newVoice(M_REVLOOP, p, -P("reverse.speed") * TR, ls, L); } else newVoice(M_REV, p, -P("reverse.speed") * TR); }
        else if (id == GLITCH) { glOn = true; resetGlitch(); }
        else if (id == TAPE) { Voice& v = voices[cur]; double Tt = beatsOf(ch("tape.time")) * spbS(); double base = v.active ? v.rp : p, r0 = std::max(.05, std::abs(v.active ? v.inc : TR)); float g0 = v.active ? v.g : 1.f;
            newVoice(M_TAPE, base, r0); voices[cur].g = g0; voices[cur].tT = Tt; voices[cur].r0 = r0; voices[cur ^ 1].active = false; relX = -1; }
        else if (id == BACKSPIN) { Voice& v = voices[cur]; double base = v.active ? v.rp : p, r0 = v.active ? v.inc : TR; float g0 = v.active ? v.g : 1.f;
            newVoice(M_BSPIN, base, r0); voices[cur].g = g0; voices[cur].tT = beatsOf(ch("backspin.len")) * spbS(); voices[cur].r0 = std::max(.05, r0);
            voices[cur].R = P("backspin.speed") * TR; voices[cur ^ 1].active = false; relX = -1; bsDone = false; bsExp = .45 + (1 - P("backspin.drag")) * 1.6; }
    }
    void updateTempo(bool force) {
        if (live) { bpm = origBpm = userBpm; TR = 1; return; }
        const double pf = 1.0;
        double nb = std::min(400.0, std::max(30.0, userBpm * pf));
        if (std::abs(nb - bpm) < 1e-9 && !force) return;
        double p = playing ? contentAt(double(now)) : pausePos; bpm = nb; TR = bpm / origBpm;
        if (playing) { startT = double(now) - p / TR; if (force) { curKey = ""; updSrc(true); } else { Voice& v = voices[cur]; if (v.mode == M_NORM) v.inc = TR; } }
    }
    void gateTick() {
        if (!gOn || !playing) { sGate.target = 1; return; }
        double beat = (double(now) - gT0()) / spbS(), st = beat / gRate; long long si = (long long)std::floor(st); double ph = st - double(si);
        int idx = int(((si % 16) + 16) % 16); float l = lv[size_t(idx)].load(std::memory_order_relaxed), lo = float(1 - gDepth), hi = lo + (1 - lo) * l;
        sGate.target = (l > 0 && ph < gLen) ? hi : lo; gStep = idx;
    }
    int gStep = -1;
    void updFilters() {
        fltDirty = false;
        // targets for the next 32 samples (Q in dB as in the web engine: Q = 10^(dB/20), k = 1/Q)
        const float qd[4] = {uF[0] ? lq : 0, uF[1] ? lq * .4f : 0, uF[2] ? hq : 0, uF[3] ? hq * .4f : 0};
        const double fc[4] = {sFlt[0].v, sFlt[0].v, sFlt[1].v, sFlt[1].v};
        for (int s = 0; s < 4; s++) { const float g = Svf::G(std::min(std::max(fc[s], 10.0), sr * .49), sr), k = 1.f / std::pow(10.f, qd[s] / 20.f);
            if (!fInit) { fG[s] = g; fK[s] = k; fGd[s] = fKd[s] = 0; } else { fGd[s] = (g - fG[s]) / 32; fKd[s] = (k - fK[s]) / 32; } }
        fRamp = fInit ? 32 : 0; fInit = true;
    }
    // control-rate update (every 32 samples): the equivalent of the web engine's applyAll()
    void control() {
        // pending pad events (quantized to the 1/16 grid while SYNC is on)
        for (size_t k = 0; k < pend.size();) { const bool deckFx = pend[k].fx == REPEAT || pend[k].fx == GLITCH || pend[k].fx == REVERSE || pend[k].fx == TAPE || pend[k].fx == BACKSPIN;
            if (now + (deckFx ? (long long)lead : 0) >= pend[k].at) { firePad(pend[k]); pend.erase(pend.begin() + long(k)); } else k++; }
        for (int f = 0; f < NUM_FX; f++) { bool a = active(f); if (a && !prevAct[f] && (f == REPEAT || f == GLITCH || f == REVERSE || f == TAPE || f == BACKSPIN)) { srcOrder.erase(std::remove(srcOrder.begin(), srcOrder.end(), f), srcOrder.end()); srcOrder.push_back(f); } prevAct[f] = a; }
        keyShift = keyShiftA.load();
        updateTempo(false);
        // engage / release the key lock (deck mode). Engaging moves the deck `klLat` samples ahead;
        // releasing moves it back, so the dry signal continues exactly where the stretched one was.
        if (!live) {
            const double klr = std::pow(2.0, keyShift / 12.0) * (sync ? 1.0 / TR : 1.0);
            const bool want = std::abs(klr - 1) >= 1e-4;
            if (want != klEngaged) {
                klEngaged = want; lead = want ? double(klLat) : 0.0;
                if (playing && voices[cur].mode == M_NORM) {
                    newVoice(M_NORM, posAt(double(now)), TR);
                    if (want) { voices[cur ^ 1].active = false; voices[cur].g = voices[cur].gTarget; klPreroll(contentAt(double(now))); }
                }
            }
        }
        sMix.target = param(I_MIX); sOut.target = param(I_OUT);
        // FILTER
        { bool fo = active(FILTER); int ty = int(std::lround(P("filter.type"))); float v = P("filter.cut"), qd = P("filter.res") * 20; double lpf = 22000, hpf = 10; bool u[4] = {};
          auto dj = [](float x) { return x < 0 ? 20000 * std::pow(60.0 / 20000, -x) : 20 * std::pow(9000.0 / 20, x); };
          auto un = [](float x) { return 30 * std::pow(20000.0 / 30, (x + 1) / 2); };
          float nlq = 0, nhq = 0;
          if (fo) { if (ty == 0) { if (v < -.02f) { lpf = dj(v); nlq = qd; u[0] = u[1] = true; } else if (v > .02f) { hpf = dj(v); nhq = qd; u[2] = u[3] = true; } }
            else { double f = un(v); if (ty == 1) { lpf = f; nlq = qd; u[0] = u[1] = true; } else if (ty == 2) { hpf = f; nhq = qd; u[2] = u[3] = true; } else { lpf = f * 1.3; hpf = f * .77; nlq = nhq = qd * .7f + 3; u[0] = u[2] = true; } } }
          sFlt[0].target = float(lpf); sFlt[1].target = float(hpf); float o0 = sFlt[0].v, o1 = sFlt[1].v; for (int k = 0; k < 32; k++) { sFlt[0].next(); sFlt[1].next(); }
          bool ch2 = std::abs(o0 - sFlt[0].v) > 1e-3f || std::abs(o1 - sFlt[1].v) > 1e-4f || nlq != lq || nhq != hq; for (int k = 0; k < 4; k++) if (u[k] != uF[k]) ch2 = true, uF[k] = u[k];
          lq = nlq; hq = nhq; if (ch2) fltDirty = true;
          fUse[0] = u[0] || sFlt[0].v < 21000; fUse[1] = u[1]; fUse[2] = u[2] || sFlt[1].v > 12; fUse[3] = u[3];
          curveAmt = fo ? P("filter.drive") : 0; }
        // DSP block
        dsp.fOn = active(FREEZE); dsp.fsize = P("freeze.size") * float(sr) / 1000; dsp.spread = P("freeze.spread"); dsp.fmix = P("freeze.mix"); dsp.fr = std::pow(2.f, std::round(P("freeze.pitch")) / 12);
        dsp.pOn = false; dsp.ratio = 1; dsp.pmix = 0;
        // CHAOS synth: always in the key of the track (detected key + KEY shift + varispeed)
        { const double vs = sync ? 0 : 12 * std::log2(TR);
          synth.tonic = ((trackTonic.load() + int(std::lround(keyShift + vs))) % 12 + 12) % 12; synth.minor = trackMinor.load();
          synth.active = active(CHAOS); synth.noteX = P("chaos.note"); synth.toneY = P("chaos.tone"); synth.wave = int(std::lround(P("chaos.wave")));
          synth.gateMode = int(std::lround(P("chaos.gate"))); synth.octave = int(std::lround(P("chaos.oct"))); synth.glide = P("chaos.glide"); synth.res = P("chaos.res"); synth.level = P("chaos.mix");
          if (synth.active) synthRun = true; }
        dsp.cOn = active(CRUSH); dsp.bits = std::round(P("crush.bits")); dsp.rate = std::round(P("crush.rate")); dsp.cmix = P("crush.mix");
        { bool o = active(PHASER); int fm = int(std::lround(P("phaser.mode"))); float hz = float(1.0 / (beatsOf(ch("phaser.rate")) * 60.0 / bpm));
          dsp.phOn = o && fm == 0; dsp.pinc = float(hz / sr); dsp.pdepth = P("phaser.depth"); dsp.pfb = P("phaser.fb"); dsp.pmx = P("phaser.mix"); dsp.pst = 4 * (1 + int(std::lround(P("phaser.stages"))));
          flOn = o && fm == 1; flMix = P("phaser.mix"); flFb = P("phaser.fb"); flDepth = P("phaser.depth"); flHz = float(1.0 / (beatsOf(ch("phaser.rate")) * 2 * 60.0 / bpm)); }
        // GATE
        gOn = active(GATE); gRate = beatsOf(ch("gate.rate")); gDepth = P("gate.depth"); gLen = P("gate.len"); sGate.setTime(.001f + P("gate.smooth") * .012f, sr);
        // DELAY
        { bool o = active(DELAY); dTime = float(beatsOf(ch("echo.time")) * 60.0 / bpm); sDelayFb.target = P("echo.fb"); sDelaySend.target = o ? P("echo.mix") : 0; dTone = float(500 * std::pow(32.0, P("echo.tone"))); dWidth = P("echo.width"); dDrive = P("echo.drive"); }
        // VERB
        { bool o = active(VERB); sVerbSend.target = o ? P("verb.mix") : 0; vSize = P("verb.size"); vRT = .4f + vSize * 7.6f; vPre = P("verb.pre"); vDamp = float(18000 * std::pow(1200.0 / 18000, P("verb.damp"))); vShim = (o || P("verb.shim") > 0) ? P("verb.shim") : 0; }
        // RISER / PUMP / DUCK
        { const bool ro = active(RISER); if (ro && !riserOn) riserT0 = now; riserOn = ro;
          rsS = P("riser.sweep"); rsA = P("riser.amount"); rsH = P("riser.hpf"); rsC = P("riser.color");
          { static const double BARS[5] = {0, 2, 4, 8, 16}; riserBeats = BARS[std::max(0, std::min(4, int(std::lround(P("riser.len")))))] * 4; }
          pumpOn = active(PUMP); pmD = P("pump.depth"); pmS = P("pump.shape"); pmB = P("pump.bass"); pmRate = float(beatsOf(ch("pump.rate")));
          duckOn = active(DUCK); dkD = P("duck.depth"); dkR = P("duck.release"); dkT = P("duck.thresh"); dkSrc = int(std::lround(P("duck.source"))); }
        // source effects + glitch scheduler
        updSrc(false);
        // BACKSPIN, DROP = AUTO: after the spin the track drops back in on the next bar (pad switches off)
        if (bsDone && curKey == "backspin" && on[BACKSPIN] && held[BACKSPIN] == 0 && std::lround(P("backspin.drop")) == 0) {
            const double bar = 4 * spbS(), at = gT0() + std::ceil((bsEndAt + lead - gT0()) / bar - 1e-6) * bar;
            if (double(now) + lead >= at) { on[BACKSPIN] = false; bsDone = false; updSrc(false); }
        }
        if (glOn && playing) {
            double stp = beatsOf(ch("glitch.size")) * spbS(), L = stp * TR;
            if (double(now) + lead >= glNext) {
                if (rng.uni() < P("glitch.chance")) { const double pp = posAt(double(now)); double ls = live ? bOff + std::floor((pp - bOff) / L) * L - (1 + std::floor(rng.uni() * 8)) * L : std::floor(rng.uni() * (len / L)) * L, sp = P("glitch.spread"); double r = std::pow(2.0, std::round((rng.uni() * 2 - 1) * 12 * sp) / 12) * TR;
                    if (rng.uni() < P("glitch.rev")) newVoice(M_REVLOOP, ls + L - 1, -r, ls, L); else newVoice(M_LOOP, ls, r, ls, L); voices[cur].glitch = true; }
                else newVoice(M_NORM, posAt(double(now)), TR);
                glNext += stp;
            }
        }
    }
    void publish() {
        playingA = playing; durA = live ? 0.0 : len / sr; posA = (playing ? visPos() : pausePos) / sr; bpmA = bpm; origBpmA = origBpm; trA = TR; bOffA = bOff / sr;
        beatA = playing ? (double(now) - gT0()) / spbS() : 0;
        for (int f = 0; f < NUM_FX; f++) { onA[f] = on[f]; heldA[f] = held[f]; }
        bsProgA = playing && voices[cur].mode == M_BSPIN ? float(std::min(1.0, voices[cur].tX / std::max(1.0, voices[cur].tT))) : -1.f; duckGrA = 20 * std::log10(std::max(1e-4f, dkMinG)); duckTalkA = duck.mode == 1; duckVoiceA = duck.voice; dkMinG = 1;
        const Voice& v = voices[cur]; bool lp = v.active && (v.mode == M_LOOP || v.mode == M_REVLOOP); loopVis = lp; loopLs = v.ls / sr; loopL = v.L / sr; repN = v.mode == M_LOOP ? v.n : 0;
        glitchSlice = v.active && v.glitch; gateStep = (gOn && playing) ? gStep : -1; tapeU = v.mode == M_TAPE ? std::min(1.0, v.tX / v.tT) : -1;
    }
};
} // namespace wise
