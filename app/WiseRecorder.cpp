#include "WiseRecorder.h"
#include "lame.h"

bool WiseRecorder::start (double sampleRate)
{
    stop();
    sr = sampleRate;
    tmp = juce::File::getSpecialLocation (juce::File::tempDirectory)
              .getChildFile ("WISE FX recording " + juce::String (juce::Time::currentTimeMillis()) + ".wav");
    tmp.deleteFile();
    std::unique_ptr<juce::OutputStream> os (tmp.createOutputStream());
    if (os == nullptr) return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sampleRate, 2, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();                                       // now owned by the writer
    samples = 0;
    writer = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w.release(), thread, 1 << 18);
    active.store (writer.get(), std::memory_order_release);
    return true;
}

juce::File WiseRecorder::stop()
{
    if (writer == nullptr) return {};
    active.store (nullptr, std::memory_order_release);
    while (inUse.load (std::memory_order_acquire) != 0) juce::Thread::yield();   // the audio thread has left write()
    writer = nullptr;                                   // flushes the FIFO and closes the file
    return samples.load() > 0 ? tmp : juce::File();
}

bool WiseRecorder::encodeMp3 (const juce::File& wavIn, const juce::File& mp3Out, int kbps)
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (wavIn.createInputStream().release(), true));
    if (r == nullptr) return false;

    lame_global_flags* gf = lame_init();
    if (gf == nullptr) return false;
    lame_set_num_channels (gf, 2);
    lame_set_in_samplerate (gf, (int) r->sampleRate);
    lame_set_out_samplerate (gf, (int) r->sampleRate <= 48000 ? (int) r->sampleRate : 48000);
    lame_set_brate (gf, kbps);
    lame_set_mode (gf, JOINT_STEREO);
    lame_set_quality (gf, 2);                          // 2 = high quality (slow, best psychoacoustics)
    lame_set_VBR (gf, vbr_off);
    id3tag_init (gf); id3tag_set_title (gf, "WISE FX Aufnahme"); id3tag_set_artist (gf, "WISE FX");
    if (lame_init_params (gf) < 0) { lame_close (gf); return false; }

    mp3Out.deleteFile();
    std::unique_ptr<juce::FileOutputStream> out (mp3Out.createOutputStream());
    if (out == nullptr) { lame_close (gf); return false; }

    const int chunk = 8192;
    juce::AudioBuffer<float> buf (2, chunk);
    std::vector<unsigned char> mp3 ((size_t) (1.25 * chunk + 7200));
    for (juce::int64 pos = 0; pos < r->lengthInSamples; pos += chunk)
    {
        const int n = (int) juce::jmin<juce::int64> (chunk, r->lengthInSamples - pos);
        r->read (&buf, 0, n, pos, true, true);
        const int bytes = lame_encode_buffer_ieee_float (gf, buf.getReadPointer (0), buf.getReadPointer (1), n, mp3.data(), (int) mp3.size());
        if (bytes < 0) { lame_close (gf); return false; }
        out->write (mp3.data(), (size_t) bytes);
    }
    const int bytes = lame_encode_flush (gf, mp3.data(), (int) mp3.size());
    if (bytes > 0) out->write (mp3.data(), (size_t) bytes);
    out->flush();
    lame_close (gf);
    return true;
}
