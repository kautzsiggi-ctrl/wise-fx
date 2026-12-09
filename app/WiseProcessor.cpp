#include "WiseProcessor.h"
#include "WiseEditor.h"
#include "BinaryData.h"

WiseProcessor::WiseProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("WISE FX loader")
{
    formats.registerBasicFormats();
    pluginMode = wrapperType != wrapperType_Undefined && wrapperType != wrapperType_Standalone;
    engine.setLive (pluginMode);
    engine.prepare (sr);
    startThread();
}

WiseProcessor::~WiseProcessor()
{
    *alive = false;   // queued callbacks from the loader thread must not touch a deleted processor
    signalThreadShouldExit();
    notify();
    stopThread (4000);
}

bool WiseProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void WiseProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    const bool rateChanged = std::abs (sampleRate - sr) > 0.5;
    sr = sampleRate;
    engine.prepare (sr);
    micScratch.setSize (1, juce::jmax (blockSize, 4096));
    setLatencySamples ((int) engine.latencySamples());
    if (rateChanged && current != nullptr && ! pluginMode)
    {
        // the track is held at the device rate: reload it for the new rate
        const juce::ScopedLock sl (jobLock);
        job = {}; job.templ = info.kind == SourceKind::Track; job.file = juce::File (info.kind == SourceKind::File ? uiState.getProperty ("lastFile").toString() : juce::String());
        jobPending = true;
        notify();
    }
}

void WiseProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    blocksProcessed.fetch_add (1, std::memory_order_relaxed);
    if (pluginMode)
    {
        double hostBpm = 0, ppq = 0; bool hasPpq = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) hostBpm = *b;
                if (auto q = pos->getPpqPosition()) { ppq = *q; hasPpq = true; }
            }
        engine.setHost (hostBpm, hasPpq, ppq);
        const int nin = getTotalNumInputChannels();
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
        if (nin == 0) buffer.clear();
        else if (nin == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
        float pk = 0; for (int i = 0; i < n; ++i) pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i]));
        inPeak = juce::jmax (pk, inPeak.load() * .9f);
        engine.process (nullptr, L, R, n, L, R);   // in place: each sample is read before it is written
        for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
        return;
    }
    const float* mic = nullptr;
    if (micModeUi == 1 && getTotalNumInputChannels() > 0 && buffer.getNumChannels() > 0)
    {
        if (micScratch.getNumSamples() < n) micScratch.setSize (1, n, false, false, true);
        micScratch.copyFrom (0, 0, buffer, 0, 0, n);                   // mono: first input channel
        mic = micScratch.getReadPointer (0);
    }
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
    engine.process (mic, L, R, n);
    recorder.write (L, R, n);
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

juce::AudioProcessorEditor* WiseProcessor::createEditor() { return new WiseEditor (*this); }

// ---------------------------------------------------------------- state
void WiseProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree st ("WISEFX");
    for (const auto& d : engine.params()) st.setProperty (juce::Identifier (juce::String (d.id).replaceCharacter ('.', '_')), engine.get (d.id), nullptr);
    st.addChild (uiState.createCopy(), -1, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void WiseProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto st = juce::ValueTree::fromXml (*xml);
        if (! st.hasType ("WISEFX")) return;
        for (const auto& d : engine.params())
        {
            const juce::Identifier id (juce::String (d.id).replaceCharacter ('.', '_'));
            if (st.hasProperty (id)) engine.set (d.id, (float) st[id]);
        }
        auto ui = st.getChildWithName ("WISEUI");
        if (ui.isValid()) uiState.copyPropertiesAndChildrenFrom (ui, nullptr);
    }
}

// ---------------------------------------------------------------- loading
juce::StringArray WiseProcessor::supportedWildcards() const
{
    return juce::StringArray::fromTokens (formats.getWildcardForAllFormats(), ";", "");
}

void WiseProcessor::loadTemplateTrack()
{
    const juce::ScopedLock sl (jobLock);
    job = {}; job.templ = true; jobPending = true; loading = true; status = juce::String::fromUTF8 ("Lade \xe2\x80\xa6");
    notify();
}

void WiseProcessor::loadFile (const juce::File& f)
{
    const juce::ScopedLock sl (jobLock);
    job = {}; job.file = f; jobPending = true; loading = true; status = juce::String::fromUTF8 ("Lade ") + f.getFileName() + juce::String::fromUTF8 (" \xe2\x80\xa6");
    notify();
}

std::unique_ptr<wise::Source> WiseProcessor::decode (juce::AudioFormatReader& r, juce::String& err)
{
    const auto len = (juce::int64) r.lengthInSamples;
    if (len <= 0 || len > (juce::int64) r.sampleRate * 60 * 30) { err = "Datei ist leer oder zu lang (max. 30 min)"; return {}; }
    juce::AudioBuffer<float> raw (2, (int) len);
    r.read (&raw, 0, (int) len, 0, true, true);
    if (r.numChannels == 1) raw.copyFrom (1, 0, raw, 0, 0, (int) len);

    auto s = std::make_unique<wise::Source>();
    const double ratio = r.sampleRate / sr;
    if (std::abs (ratio - 1.0) < 1e-9)
    {
        s->L.assign (raw.getReadPointer (0), raw.getReadPointer (0) + len);
        s->R.assign (raw.getReadPointer (1), raw.getReadPointer (1) + len);
    }
    else
    {
        // high-quality band-limited resampling to the device rate (32-tap windowed sinc)
        const auto outLen = (size_t) std::floor ((double) len / ratio);
        s->L.resize (outLen); s->R.resize (outLen);
        wise::SincReader rd;
        const float* a = raw.getReadPointer (0); const float* b = raw.getReadPointer (1);
        auto ga = [&] (long long i) { return (i < 0 || i >= len) ? 0.f : a[i]; };
        auto gb = [&] (long long i) { return (i < 0 || i >= len) ? 0.f : b[i]; };
        for (size_t i = 0; i < outLen; ++i) { const double p = (double) i * ratio; s->L[i] = rd.read (ga, p, ratio); s->R[i] = rd.read (gb, p, ratio); }
    }
    return s;
}

void WiseProcessor::run()
{
    while (! threadShouldExit())
    {
        Job j; bool have = false;
        { const juce::ScopedLock sl (jobLock); if (jobPending) { j = job; jobPending = false; have = true; } }
        if (! have) { wait (-1); continue; }

        std::unique_ptr<juce::AudioFormatReader> reader;
        TrackInfo ti;
        if (j.templ)
        {
            auto mem = std::make_unique<juce::MemoryInputStream> (BinaryData::TheNeedIsOn_mp3, BinaryData::TheNeedIsOn_mp3Size, false);
            reader.reset (formats.createReaderFor (std::move (mem)));
            ti.name = "The Need Is On"; ti.bpm = 123.2; ti.offset = .1395;   // first kick at 0.1165 s + 1105 samples MP3 encoder delay (the JUCE decoder keeps it)
            ti.tonic = 10; ti.minor = true; ti.kind = SourceKind::Track;
        }
        else
        {
            reader.reset (formats.createReaderFor (j.file));
            ti.name = j.file.getFileNameWithoutExtension().substring (0, 30); ti.kind = SourceKind::File;
        }
        juce::String err = "Datei konnte nicht gelesen werden";
        std::unique_ptr<wise::Source> s;
        if (reader != nullptr) s = decode (*reader, err);
        if (s == nullptr)
        {
            juce::MessageManager::callAsync ([this, err, a = alive] { if (! *a) return; loading = false; status = err; if (onTrackChanged) onTrackChanged(); });
            continue;
        }
        if (! j.templ)
        {
            juce::MessageManager::callAsync ([this, a = alive] { if (! *a) return; status = juce::String::fromUTF8 ("Tempo wird erkannt \xe2\x80\xa6"); if (onTrackChanged) onTrackChanged(); });
            const auto tm = wise::detectTempo (s->L, s->R, sr);
            const auto km = wise::detectKey (s->L, s->R, sr);
            ti.bpm = tm.bpm; ti.offset = tm.offsetSec; ti.tonic = km.tonic; ti.minor = km.minor;
        }
        s->origBpm = ti.bpm; s->beatOffsetSec = ti.offset;
        auto* raw = s.release();
        const auto file = j.file;
        juce::MessageManager::callAsync ([this, raw, ti, file, a = alive] {
            if (! *a) { delete raw; return; }
            if (ti.kind == SourceKind::File) uiState.setProperty ("lastFile", file.getFullPathName(), nullptr);
            install (std::unique_ptr<wise::Source> (raw), ti);
        });
    }
}

void WiseProcessor::install (std::unique_ptr<wise::Source> s, TrackInfo ti)
{
    s->gen = ++gen;
    engine.setSource (s.get());
    engine.setKeyShift (0);
    engine.trackTonic = juce::jmax (0, ti.tonic);
    engine.trackMinor = ti.minor;
    if (current != nullptr) retired.push_back (std::move (current));
    current = std::move (s);
    // free sources the audio thread has already let go of
    const int ack = engine.srcGen.load();
    retired.erase (std::remove_if (retired.begin(), retired.end(), [ack, this] (const auto& r) { return r->gen < ack && r->gen < gen - 1; }), retired.end());
    info = ti;
    loading = false;
    status = {};
    if (micModeUi == 2) rebuildTestVoice();
    if (onTrackChanged) onTrackChanged();
}

// ---------------------------------------------------------------- microphone
void WiseProcessor::setMic (int mode)
{
    micModeUi = mode;
    if (mode == 2) rebuildTestVoice();
    engine.setMicMode (mode);
    if (onMicInputRequest) onMicInputRequest (mode == 1);
}

void WiseProcessor::rebuildTestVoice()
{
    int key = engine.micKey.load();
    if (key < 0)
    {
        const double vs = engine.syncA.load() ? 0.0 : 12.0 * std::log2 (engine.trA.load());
        key = ((juce::jmax (0, info.tonic) + (int) std::lround (engine.keyShiftA.load() + vs)) % 12 + 12) % 12;
    }
    auto v = std::make_unique<std::vector<float>> (wise::renderTestVoice (engine.bpmA.load() > 0 ? engine.bpmA.load() : 123.2, key, sr));
    engine.setTestVoice (v.get());
    testVoices.push_back (std::move (v));
    while (testVoices.size() > 3) testVoices.erase (testVoices.begin());   // the engine swaps within one block
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WiseProcessor(); }
