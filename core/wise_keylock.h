// WISE FX — key lock / transposition with Signalsmith Stretch (MIT licence, one of the best
// open pitch-shifters available: multi-resolution phase vocoder with phase locking and
// transient handling). Wrapped for sample-by-sample use: 64-sample blocks.
#pragma once
#include <vector>
#include "../thirdparty/signalsmith/signalsmith-stretch.h"

namespace wise {

class KeyLock {
public:
    void prepare(double sr) {
        // 80 ms analysis blocks with 4x overlap: tonal quality of the default preset, but tighter drums
        // (less transient smear and less latency); computation spread evenly over the blocks
        st.configure(2, int(sr * .08), int(sr * .02), true);
        for (auto* v : {&iL, &iR, &oL, &oR}) v->assign(B, 0.f);
        pos = 0; st.reset();
        latency = st.inputLatency() + st.outputLatency() + B;
    }
    int latencySamples() const { return latency; }
    int prerollSamples() const { return latency - B; }
    // jump: `inL/inR` hold prerollSamples()+B samples of the new material. Afterwards the very next output
    // sample is the (transposed) first input sample, i.e. the stretcher continues without any gap.
    void preroll(const float* inL, const float* inR, double ratio) {
        st.setTransposeFactor(float(ratio)); lastRatio = ratio;
        const int n = latency - B;
        { const float* in[2] = {inL, inR}; st.outputSeek(in, n); }
        { const float* in[2] = {inL + n, inR + n}; float* out[2] = {oL.data(), oR.data()}; st.process(in, B, out, B); }
        pos = 0;
    }
    void reset() { st.reset(); for (auto* v : {&oL, &oR}) std::fill(v->begin(), v->end(), 0.f); pos = 0; }
    // feed one stereo sample, get the transposed sample from `latency` samples ago
    inline void run(float& x0, float& x1, double ratio) {
        iL[pos] = x0; iR[pos] = x1; x0 = oL[pos]; x1 = oR[pos];
        if (++pos == B) {
            if (std::abs(ratio - lastRatio) > 1e-7) { st.setTransposeFactor(float(ratio)); lastRatio = ratio; }
            float* in[2] = {iL.data(), iR.data()}; float* out[2] = {oL.data(), oR.data()};
            st.process(in, B, out, B);
            pos = 0;
        }
    }
private:
    static constexpr int B = 64;
    signalsmith::stretch::SignalsmithStretch<float> st;
    std::vector<float> iL, iR, oL, oR; int pos = 0, latency = 0; double lastRatio = 1;
};
} // namespace wise
