// WISE FX — audio processor: hosts the engine, loads tracks, runs tempo/key detection.
// Used by the standalone app now and by the VST3 plugin in the next step.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../core/wise_engine.h"
#include "../core/wise_analysis.h"
#include "WiseRecorder.h"

class WiseProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    WiseProcessor();
    ~WiseProcessor() override;

    // ---- juce::AudioProcessor ----
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "WISE FX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- WISE FX ----
    wise::Engine engine;

    enum class SourceKind { Track, File };
    struct TrackInfo { juce::String name; double bpm = 120; int tonic = -1; bool minor = true; double offset = 0; SourceKind kind = SourceKind::Track; };
    TrackInfo info;                        // message thread only
    std::atomic<bool> loading { false };
    juce::String status;                   // "Lade …", "Tempo wird erkannt …" (message thread)
    std::function<void()> onTrackChanged;  // called on the message thread

    void loadTemplateTrack();
    void loadFile (const juce::File&);
    juce::StringArray supportedWildcards() const;
    const wise::Source* currentSource() const { return current.get(); }

    // microphone (standalone only)
    std::function<void (bool)> onMicInputRequest;   // ask the host app to open/close the input device
    std::function<void()> onShowAudioSettings;
    std::atomic<juce::int64> blocksProcessed { 0 };   // counts audio callbacks (standalone watchdog)
    juce::String audioError;
    WiseRecorder recorder;                           // REC button (standalone)
    double sampleRateNow() const { return sr; }                         // shown in the waveform when no output device could be opened
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    void setMic (int mode);                          // 0 off, 1 live, 2 test
    int micMode() const { return micModeUi.load(); }
    void rebuildTestVoice();
    bool isStandalone() const { return wrapperType == wrapperType_Standalone || standaloneHost; }
    bool standaloneHost = false;                     // set by the custom app
    bool pluginMode = false;                         // VST3: the host's audio is the source, no microphone
    std::atomic<float> inPeak { 0 };

    // UI state persisted with the processor (presets, last settings)
    juce::ValueTree uiState { "WISEUI" };

private:
    void run() override;                             // loader thread
    void install (std::unique_ptr<wise::Source>, TrackInfo);
    std::unique_ptr<wise::Source> decode (juce::AudioFormatReader&, juce::String& err);

    juce::AudioFormatManager formats;
    double sr = 48000;
    std::unique_ptr<wise::Source> current;
    std::vector<std::unique_ptr<wise::Source>> retired;
    std::vector<std::unique_ptr<std::vector<float>>> testVoices;
    int gen = 0; std::atomic<int> micModeUi { 0 };
    juce::CriticalSection jobLock;
    struct Job { bool templ = false; juce::File file; } job;
    bool jobPending = false;
    juce::AudioBuffer<float> micScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WiseProcessor)
};
