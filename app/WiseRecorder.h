// WISE FX — recording of the master output to WAV (24 bit) or MP3 (LAME, 320 kbit/s)
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>

class WiseRecorder
{
public:
    WiseRecorder() { thread.startThread(); }
    ~WiseRecorder() { stop(); thread.stopThread (2000); }

    // message thread
    bool start (double sampleRate);
    juce::File stop();                          // returns the finished temporary WAV (or an empty File)
    bool isRecording() const { return active.load() != nullptr; }
    double seconds() const { return sr > 0 ? (double) samples.load() / sr : 0.0; }

    // audio thread (lock-free)
    void write (const float* l, const float* r, int n)
    {
        inUse.fetch_add (1, std::memory_order_acquire);
        if (auto* w = active.load (std::memory_order_acquire))
        {
            const float* ch[2] = { l, r };
            if (w->write (ch, n)) samples.fetch_add (n, std::memory_order_relaxed);
        }
        inUse.fetch_sub (1, std::memory_order_release);
    }

    // encode a WAV file to MP3 (blocking, run it on a background thread)
    static bool encodeMp3 (const juce::File& wavIn, const juce::File& mp3Out, int kbps = 320);

private:
    juce::TimeSliceThread thread { "WISE FX recorder" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> active { nullptr };
    std::atomic<int> inUse { 0 };
    std::atomic<juce::int64> samples { 0 };
    juce::File tmp; double sr = 0;
};
