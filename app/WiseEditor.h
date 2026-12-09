// WISE FX — user interface (port of the FINAL 0412 web interface)
#pragma once
#include "WiseProcessor.h"
#include "WiseLook.h"
#include "WiseModel.h"
#include <set>
#include <map>

class WiseEditor;

// ------------------------------------------------------------------ knob
class Knob : public juce::Component
{
public:
    Knob (WiseEditor& e, int param, juce::String badge = {}, bool small = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    int param;
private:
    WiseEditor& ed; juce::String badge; bool small; float n0 = 0; int y0 = 0; bool dragging = false;
    std::unique_ptr<juce::TextEditor> typing;
    juce::Rectangle<float> valueRect() const;
    void beginTyping();
};

// ------------------------------------------------------------------ panels
struct Header : juce::Component, private juce::Timer
{
    explicit Header (WiseEditor& e);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    WiseEditor& ed;
    Knob mix, out;
    bool bpmDrag = false; double bpmDragStart = 0; float bpmWheelAcc = 0;
    bool bpmAdjustable() const;
    void resetPitch();
    juce::Rectangle<float> rReset, rWavePlay;
    std::unique_ptr<juce::TextEditor> bpmEdit; juce::uint32 editBpmAt = 0;
    void editBpm();
    void timerCallback() override { stopTimer(); editBpm(); }
    juce::Rectangle<float> rRec, rRecMenu, rInfo;
    void showRecMenu();
    juce::Rectangle<float> rLogo, rPreset, rPrev, rNext, rSave, rPlay, rSrc, rBpmL, rBpm, rTap, rKeyL, rKey, rKdn, rKup, rSync, rMic, rMicMenu, rWave, rScope, rScM, rGear;
    std::vector<float> overview; int overviewW = 0;
    juce::uint32 tapFlash = 0;
    // scope / EQ
    bool eqMode = false; std::vector<float> eqS, eqP, eqMag; wise::FFT fft; float pkH = 0;
    juce::Image scopeImg; static constexpr int SS = 1;   // scope drawn into an image that keeps fading traces
    void drawWave (juce::Graphics&); void drawScope (juce::Graphics&); void updateScope();
};

struct XYPanel : juce::Component
{
    explicit XYPanel (WiseEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    WiseEditor& ed;
    juce::Rectangle<float> rMode, rPad; int xySource = -1;
    void at (juce::Point<float>);
};

struct PadsPanel : juce::Component
{
    explicit PadsPanel (WiseEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    WiseEditor& ed; std::map<int, int> touches;
    juce::Rectangle<float> padRect (int i) const;
};

struct EditPanel : juce::Component
{
    explicit EditPanel (WiseEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void rebuild();
    WiseEditor& ed;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<float> rOn, rDisp; float noteY = 0;
    std::array<float, 150> duckHist {}; int duckHi = 0; double duckT = 0;
    void drawDisplay (juce::Graphics&, juce::Rectangle<float>);
    void gateAt (juce::Point<float>);
};

struct MicPanel : juce::Component
{
    explicit MicPanel (WiseEditor& e);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    WiseEditor& ed;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<float> rIn, rTune, rClose, rGraph; std::vector<juce::Rectangle<float>> rSty, rKey, rSc;
    void layoutChips();
};

struct ChainBar : juce::Component
{
    explicit ChainBar (WiseEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    WiseEditor& ed; std::vector<std::pair<int, juce::Rectangle<float>>> nodes;
};

// ------------------------------------------------------------------ editor
class WiseEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit WiseEditor (WiseProcessor&);
    ~WiseEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    // ---- model (message thread) ----
    WiseProcessor& proc; wise::Engine& eng;
    std::vector<float> S; std::map<int, float> M;
    float E (int k) const { auto it = M.find (k); return it != M.end() ? it->second : S[(size_t) k]; }
    float filterType() const { return S[(size_t) wise::pid ("filter.type")]; }
    void set (int k, float v);
    void setOverride (int k, float v) { M[k] = v; push (k); }
    void clearOverride (int k) { M.erase (k); push (k); }
    void push (int k) { eng.setParam (k, E (k)); }
    float nrm (int k, float v) const { const auto& d = wise::paramDefs()[(size_t) k]; return juce::jlimit (0.f, 1.f, (v - d.min) / (d.max - d.min)); }
    float fromN (int k, float n) const { const auto& d = wise::paramDefs()[(size_t) k]; float v = d.min + juce::jlimit (0.f, 1.f, n) * (d.max - d.min); return d.step ? std::round (v) : v; }
    bool bip (int k) const { const auto& d = wise::paramDefs()[(size_t) k]; return d.bip || (d.id == "filter.cut" && std::lround (filterType()) == 0); }
    juce::String fmt (int k, float v) const { return model::fmt (k, v, filterType()); }

    int sel = wise::FILTER; void select (int fx);
    double riserT0 = 0;   // UI start time of the riser (for its display)
    bool act (int fx) const { return eng.activeUI (fx); }
    void padDown (int fx); void padUp (int fx);
    std::map<int, std::pair<double, bool>> downs;
    void focusLost (FocusChangeType) override;
    std::array<int, wise::NUM_FX> wantOn {};   // last latch state requested by a pad tap
    void setOn (int fx, bool v) { wantOn[fx] = v ? 1 : 0; eng.padEvent (fx, 0, v ? 1 : 0, false); }
    void hold (int fx, int d) { eng.padEvent (fx, d, -1, false); }

    // transport
    double userBpm = 123.2; std::vector<double> taps;
    int vsSemis = 0; double vsBase = 123.2;   // SYNC off: varispeed steps in semitones
    void play() { if (proc.currentSource() == nullptr && ! proc.loading && ! proc.pluginMode) proc.loadTemplateTrack(); eng.play(); } void stop() { eng.stop(); } void toggle() { eng.playingA ? stop() : play(); }
    void setBpm (double v, bool orig = false);
    void keyStep (int d);
    void setKS (int v) { eng.setKeyShift (juce::jlimit (-12, 12, v)); }
    double userBpmBase() const { return vsSemis == 0 ? userBpm : vsBase; }
    void tap();
    void openFile();
    juce::String keyLabel (bool& shifted) const;

    // XY
    enum XYMode { TOUCH, HOLD, MOTION } xyMode = TOUCH; bool xyDown = false; juce::Point<float> xyP { .5f, .5f };
    struct TrailPt { float x, y; double t; }; std::vector<TrailPt> trail; std::vector<TrailPt> ripples;
    struct Motion { bool on = false; std::vector<std::array<float, 3>> rec; double len = 0, t0 = 0, rs = 0; int id = -1; } mot;
    double lastTapT = 0; juce::Point<float> lastTapP;
    void stopMotion(); void xyReset(); void motTick (double now);
    juce::String xyHint; double xyHintT = 0;

    // presets
    std::vector<model::Preset> presets; int pi = 0;
    void loadPreset (int i); void savePreset(); void storeUserPresets();
    float lv[16];
    void pushLevels() { for (int i = 0; i < 16; ++i) eng.lv[(size_t) i] = lv[i]; }

    // recording (REC button): WAV 24 bit or MP3 320 kbit/s
    bool recMp3 = false, recSaving = false;
    void recToggle(); void saveRecording (juce::File tmpWav);
    std::unique_ptr<juce::FileChooser> saveChooser;

    // mic (standalone)
    bool micOpen = false; int micLastMode = 1; int micStyle = 0;
    void openMic (bool v);
    void micToggle();
    void micStart (int mode);
    juce::String micStatus;

    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    Header header; XYPanel xy; PadsPanel pads; EditPanel edit; MicPanel mic; ChainBar chain;
    juce::Component content;
    std::unique_ptr<juce::FileChooser> chooser;
    void timerCallback() override { tick(); }
    juce::Image bgCache; juce::String lastSig, lastHdrSig; int chainTick = 0; unsigned frame = 0;
    void tick();
    // smooth musical clock for animations (the audio thread reports once per block)
    double uiBeat = 0, beatVal = -1, beatT = 0, beatSm = 0, beatSmT = 0; bool beatInit = false;
    std::vector<float> xySpec; wise::FFT xyFft;
    std::set<int> keysDown;
    static constexpr int DW = 1440, DH = 830, DHC = 712;   // DHC: compact phone layout
    bool compact = false;
    juce::AffineTransform canvasTransform() const;
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WiseEditor)
};
