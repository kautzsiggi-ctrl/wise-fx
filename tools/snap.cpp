// Renders the WISE FX interface to PNG (no window needed). Used to check the UI on a build machine.
#include <juce_gui_basics/juce_gui_basics.h>
#include "WiseProcessor.h"
#include "WiseEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    WiseProcessor proc; proc.standaloneHost = true;
    proc.prepareToPlay (48000, 512);
    std::unique_ptr<WiseEditor> ed (dynamic_cast<WiseEditor*> (proc.createEditor()));
    ed->setSize (WiseEditor::DW, WiseEditor::DH);
    auto mm = juce::MessageManager::getInstance();
    for (int i = 0; i < 200 && (proc.loading || proc.currentSource() == nullptr); ++i) mm->runDispatchLoopUntil (50);
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    auto run = [&] (double sec) { for (int i = 0; i < (int) (sec * 48000 / 512); ++i) { buf.clear(); proc.processBlock (buf, midi); } mm->runDispatchLoopUntil (20); };
    auto shot = [&] (const char* name) {
        ed->tick();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (outDir.getChildFile (name)); os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        printf ("wrote %s\n", name);
    };
    if (auto* src = proc.currentSource()) { juce::WavAudioFormat wf; std::unique_ptr<juce::OutputStream> os (outDir.getChildFile ("decoded.wav").createOutputStream()); if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wf.createWriterFor (os.release(), 48000, 2, 16, {}, 0))) { const float* ch[2] = { src->L.data(), src->R.data() }; w->writeFromFloatArrays (ch, 2, (int) juce::jmin<size_t> (src->L.size(), 48000 * 20)); } }
    {   // paint benchmark (software renderer)
        proc.engine.seek (60); proc.engine.play(); run (1.0); ed->setSize (1280, 738);
        juce::Image im (juce::Image::ARGB, 1280, 738, true); auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 30; ++i) { ed->tick(); juce::Graphics g (im); ed->paintEntireComponent (g, true); }
        printf ("full repaint: %.1f ms per frame\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 30);
        // typical frame while playing: only the dirty regions (waveform, scope, XY, display)
        {
            auto t2 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 30; ++i) {
                ed->tick(); juce::Graphics g (im); const float sc = 1280.f / WiseEditor::DW;
                for (auto r : { ed->header.rWave.translated (42, 22), ed->header.rScope.translated (42, 22) }) { juce::Graphics::ScopedSaveState ss (g); auto rr = (r * sc).getSmallestIntegerContainer(); g.reduceClipRegion (rr); ed->paintEntireComponent (g, true); }
                { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion ((ed->xy.getBounds().toFloat() * sc).getSmallestIntegerContainer()); ed->paintEntireComponent (g, true); }
                { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (((ed->edit.rDisp + ed->edit.getPosition().toFloat()) * sc).getSmallestIntegerContainer()); ed->paintEntireComponent (g, true); }
            }
            printf ("typical frame (dirty regions): %.1f ms\n", (juce::Time::getMillisecondCounterHiRes() - t2) / 30);
        }
        for (juce::Component* c : { (juce::Component*) &ed->header, (juce::Component*) &ed->xy, (juce::Component*) &ed->pads, (juce::Component*) &ed->edit, (juce::Component*) &ed->chain, (juce::Component*) ed.get() })
        {
            juce::Image ci (juce::Image::ARGB, c->getWidth(), c->getHeight(), true); auto t1 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 30; ++i) { juce::Graphics g (ci); if (c == ed.get()) c->paint (g); else c->paintEntireComponent (g, true); }
            printf ("  %-12s %.2f ms\n", c == ed.get() ? "background" : c == &ed->header ? "header" : c == &ed->xy ? "xy" : c == &ed->pads ? "pads" : c == &ed->edit ? "edit" : "chain", (juce::Time::getMillisecondCounterHiRes() - t1) / 30);
        }
        { auto t1 = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 30; ++i) ed->tick(); printf ("  tick(): %.2f ms\n", (juce::Time::getMillisecondCounterHiRes() - t1) / 30); }
        ed->setSize (WiseEditor::DW, WiseEditor::DH); proc.engine.stop(); run (.1);
    }
    printf ("track: %s  bpm %.1f  tonic %d\n", proc.info.name.toRawUTF8(), proc.info.bpm, proc.info.tonic);
    shot ("ui_idle.png");
    {   // REC test: 3 s of the running engine to WAV, then MP3
        proc.engine.seek (60); proc.engine.play(); proc.recorder.start (48000); run (3.0);
        auto wav = proc.recorder.stop(); auto mp3 = wav.withFileExtension ("mp3");
        const bool ok = WiseRecorder::encodeMp3 (wav, mp3, 320);
        printf ("REC: wav %lld bytes, mp3 %s %lld bytes\n", (long long) wav.getSize(), ok ? "ok" : "FAILED", (long long) mp3.getSize());
        wav.copyFileTo (outDir.getChildFile ("rec_test.wav")); mp3.copyFileTo (outDir.getChildFile ("rec_test.mp3")); wav.deleteFile(); mp3.deleteFile();
        proc.engine.stop(); run (.1);
    }
    {   // SYNC off: KEY +2 must raise the shown tempo (varispeed)
        proc.engine.setSync (false); run (.1); ed->keyStep (1); ed->keyStep (1); run (.2); shot ("ui_varispeed.png");
        printf ("SYNC aus, KEY +2: Anzeige-Tempo %.1f BPM\n", proc.engine.bpmA.load());
        ed->keyStep (-1); ed->keyStep (-1); proc.engine.setSync (true); run (.1);
    }
    proc.engine.seek (60); proc.engine.play(); run (1.0);
    ed->padDown (wise::FILTER); run (.2);
    ed->set (wise::pid ("filter.cut"), -.45f); run (.5);
    shot ("ui_playing_filter.png");
    ed->padUp (wise::FILTER);
    ed->select (wise::GATE); ed->padDown (wise::GATE); ed->padUp (wise::GATE); run (1.0);
    shot ("ui_gate.png");
    ed->select (wise::DELAY); run (.2); shot ("ui_delay.png");
    ed->select (wise::CHAOS); ed->padDown (wise::CHAOS); run (1.0); shot ("ui_chaos.png"); ed->padUp (wise::CHAOS); run (.2);
    for (int f : { wise::RISER, wise::PUMP, wise::BACKSPIN, wise::DUCK }) { ed->padDown (f); run (1.0); shot ((juce::String ("ui_") + wise::fxId (f) + ".png").toRawUTF8()); ed->padUp (f); ed->padDown (f); ed->padUp (f); run (.3); }
    ed->setSize ((int) (WiseEditor::DW * .4), (int) (WiseEditor::DH * .4)); shot ("ui_tiny.png"); ed->setSize (WiseEditor::DW, WiseEditor::DH);
    ed->padDown (wise::PHASER); ed->padUp (wise::PHASER); run (1.5); shot ("ui_phaser.png"); ed->padDown (wise::PHASER); ed->padUp (wise::PHASER); run (.3);
    ed->header.eqMode = true; run (.5); shot ("ui_eq.png");
    ed->openMic (true); proc.setMic (2); ed->micStatus = "Test"; run (3.0); shot ("ui_mic.png");
    ed->setSize (900, (int) (900.0 * WiseEditor::DH / WiseEditor::DW)); shot ("ui_small.png");
    ed->openMic (false); ed->select (wise::FILTER);
    ed->setSize (852 * 2, 393 * 2); shot ("ui_iphone_landscape.png");     // iPhone 15/16 landscape (2x)
    ed->setSize (1194, 834); shot ("ui_ipad.png");                       // iPad Air/Pro 11" landscape
    proc.setMic (0);
    ed = nullptr;
    {   // the same editor as a VST3 plugin (live input, no MIC)
        juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_VST3);
        WiseProcessor vp; juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
        vp.prepareToPlay (48000, 512);
        std::unique_ptr<WiseEditor> ve (dynamic_cast<WiseEditor*> (vp.createEditor())); ve->setSize (WiseEditor::DW, WiseEditor::DH);
        juce::AudioBuffer<float> b2 (2, 512); juce::MidiBuffer m2; const auto* s = proc.currentSource(); size_t pos = 48000 * 60;
        auto feed = [&] (double sec) { for (int i = 0; i < (int) (sec * 48000 / 512); ++i) { for (int k = 0; k < 512; ++k) { b2.setSample (0, k, s->L[pos + k]); b2.setSample (1, k, s->R[pos + k]); } pos += 512; vp.processBlock (b2, m2); } mm->runDispatchLoopUntil (20); };
        feed (6); ve->padDown (wise::REPEAT); feed (.6);
        ve->tick(); auto img = ve->createComponentSnapshot (ve->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (outDir.getChildFile ("ui_vst3.png")); os.setPosition (0); os.truncate(); juce::PNGImageFormat().writeImageToStream (img, os); printf ("wrote ui_vst3.png\n");
        ve->padUp (wise::REPEAT); feed (.2); ve = nullptr;
    }
    return 0;
}
