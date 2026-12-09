#include "WiseEditor.h"

using namespace juce;
using look::px;

static constexpr float A0 = -2.356f, AR = 4.712f;
static String U (const char* s) { return String::fromUTF8 (s); }
static double beats (const WiseEditor& ed, const char* id)
{
    const int k = wise::pid (id); const auto& d = wise::paramDefs()[(size_t) k];
    return wise::beatsOf (d.choices[(size_t) std::lround (ed.E (k))]);
}

//==============================================================================  Knob
Knob::Knob (WiseEditor& e, int p, String b, bool s) : param (p), ed (e), badge (b), small (s)
{
    setRepaintsOnMouseActivity (false);
    setWantsKeyboardFocus (false);
}

Rectangle<float> Knob::valueRect() const
{
    const float D = small ? 36.f : 52.f;
    return { 0.f, D + 8.f, (float) getWidth(), small ? 16.f : 18.f };
}

void Knob::paint (Graphics& g)
{
    const auto& d = wise::paramDefs()[(size_t) param];
    const float D = small ? 36.f : 52.f, s = D / 60.f, cx = getWidth() / 2.f, cy = D / 2.f + 4.f;
    const float sv = ed.S[(size_t) param], ev = ed.E (param);
    const float a = A0 + ed.nrm (param, sv) * AR;
    auto arc = [&] (float a0, float a1, float r) { Path p; if (a1 < a0) std::swap (a0, a1); if (a1 - a0 < .002f) return p; p.addCentredArc (cx, cy, r, r, 0, a0, a1, true); return p; };
    // track
    g.setColour (Colour (0x16ffffff));
    g.strokePath (arc (A0, -A0, 25 * s), PathStrokeType (3.2f * s * 1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    // value arc
    const float from = ed.bip (param) ? 0.f : A0;
    look::glowPath (g, arc (from, a, 25 * s), look::ac, 3.2f * s * 1.2f, 6.f * s);
    // modulation arc (XY / motion override)
    if (std::abs (ev - sv) > (d.max - d.min) * .003f)
    {
        g.setColour (Colours::white.withAlpha (.75f));
        g.strokePath (arc (a, A0 + ed.nrm (param, ev) * AR, 29.5f * s), PathStrokeType (1.6f * s, PathStrokeType::curved, PathStrokeType::rounded));
    }
    // body
    const float br = 19 * s;
    ColourGradient gr (Colour (0xff20252b), cx - br * .4f, cy - br * .6f, Colour (0xff07090b), cx + br * .5f, cy + br, true);
    g.setGradientFill (gr); g.fillEllipse (cx - br, cy - br, br * 2, br * 2);
    g.setColour (Colour (0x26ffffff)); g.drawEllipse (cx - br, cy - br, br * 2, br * 2, 1.f);
    // index
    Path ix; ix.startNewSubPath (cx, cy - 10 * s); ix.lineTo (cx, cy - 17 * s);
    g.setColour (look::ink); g.strokePath (ix, PathStrokeType (2.2f * s, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::rotation (a, cx, cy));
    // texts
    auto vr = valueRect();
    if (typing == nullptr)
    {
        g.setColour (look::ink); g.setFont (look::bold (px (small ? 11.5f : 13.f)));
        g.drawText (ed.fmt (param, ev), vr, Justification::centred, false);
    }
    g.setColour (look::dim); g.setFont (look::bold (px (small ? 8.5f : 11.f)));
    g.drawText (U (d.label.c_str()), vr.translated (0, small ? 14.f : 17.f), Justification::centred, false);
    if (badge.isNotEmpty())
    {
        Rectangle<float> b (cx + br + 2, 0, 15, 14);
        g.setColour (look::ac); g.fillRoundedRectangle (b, 3.f);
        g.setColour (look::ink05); g.setFont (look::bold (px (10.f))); g.drawText (badge, b, Justification::centred);
    }
}

void Knob::mouseDown (const MouseEvent& e)
{
    if (valueRect().contains (e.position)) { beginTyping(); return; }
    dragging = true; y0 = e.getScreenY(); n0 = ed.nrm (param, ed.S[(size_t) param]);
}
void Knob::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    ed.set (param, ed.fromN (param, n0 + (float) (y0 - e.getScreenY()) / (e.mods.isShiftDown() ? 800.f : 180.f)));
}
void Knob::mouseDoubleClick (const MouseEvent& e)
{
    if (valueRect().contains (e.position)) return;
    ed.set (param, wise::paramDefs()[(size_t) param].def);
}
void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const auto& d = wise::paramDefs()[(size_t) param];
    const float stp = d.step ? 1.f / (d.max - d.min) : .01f;
    const float dir = (w.deltaY > 0 ? 1.f : w.deltaY < 0 ? -1.f : 0.f) * (w.isReversed ? -1.f : 1.f);
    ed.set (param, ed.fromN (param, ed.nrm (param, ed.S[(size_t) param]) + dir * (e.mods.isShiftDown() ? stp / 4 : stp * 2)));
}
void Knob::beginTyping()
{
    typing = std::make_unique<TextEditor>();
    auto& t = *typing;
    t.setFont (look::bold (px (small ? 11.5f : 13.f)));
    t.setJustification (Justification::centred);
    t.setColour (TextEditor::backgroundColourId, Colour (0xff05070a));
    t.setColour (TextEditor::textColourId, look::ink);
    t.setColour (TextEditor::outlineColourId, look::ac);
    t.setColour (TextEditor::focusedOutlineColourId, look::ac);
    t.setText (ed.fmt (param, ed.S[(size_t) param]), false);
    t.setBounds (valueRect().reduced (4, 0).toNearestInt());
    addAndMakeVisible (t);
    t.grabKeyboardFocus(); t.selectAll();
    auto done = [this] (bool ok) {
        if (typing == nullptr) return;
        if (ok)
        {
            const double v = model::parse (param, typing->getText(), ed.filterType(), ed.S[(size_t) wise::pid ("filter.cut")]);
            if (std::isfinite (v)) ed.set (param, (float) v);
        }
        auto* old = typing.release();
        MessageManager::callAsync ([old] { delete old; });
        repaint();
    };
    t.onReturnKey = [done] { done (true); };
    t.onEscapeKey = [done] { done (false); };
    t.onFocusLost = [done] { done (true); };
}

//==============================================================================  Header
Header::Header (WiseEditor& e) : ed (e), mix (e, wise::pid ("mix"), {}, true), out (e, wise::pid ("out"), {}, true)
{
    addAndMakeVisible (mix); addAndMakeVisible (out);
    fft.init (8192);
}

// The BPM box is drawn (always shows the live tempo, also while pitching with SYNC off).
// A text field only appears while you type a new value: no blinking cursor otherwise.
void Header::editBpm()
{
    if (bpmEdit != nullptr || (ed.proc.pluginMode && ed.eng.hostTempoA)) return;
    bpmEdit = std::make_unique<TextEditor>();
    auto& t = *bpmEdit;
    t.setFont (look::text (px (18.f)));
    t.setJustification (Justification::centred);
    t.setColour (TextEditor::backgroundColourId, Colour (0xff05070a));
    t.setColour (TextEditor::textColourId, look::ink);
    t.setColour (TextEditor::outlineColourId, look::ac);
    t.setColour (TextEditor::focusedOutlineColourId, look::ac);
    t.setInputRestrictions (6, "0123456789.,");
    t.setText (String (ed.eng.bpmA.load(), 1), false);
    t.setBounds (rBpm.toNearestInt());
    addAndMakeVisible (t);
    t.grabKeyboardFocus(); t.selectAll();
    auto done = [this] (bool ok) {
        if (bpmEdit == nullptr) return;
        const auto txt = bpmEdit->getText().replaceCharacter (',', '.');
        auto* old = bpmEdit.release();
        MessageManager::callAsync ([old] { delete old; });
        if (ok && txt.isNotEmpty()) ed.setBpm (txt.getDoubleValue());
        ed.grabKeyboardFocus(); repaint();
    };
    t.onReturnKey = [done] { done (true); };
    t.onEscapeKey = [done] { done (false); };
    t.onFocusLost = [done] { done (true); };
}

void Header::resized()
{
    // left half: controls; right half: waveform and oscilloscope (large)
    rLogo   = { 18, 34, 32, 32 };
    rPreset = { 180, 31, 262, 44 };
    rPrev = { rPreset.getX() + 8, rPreset.getY(), 30, rPreset.getHeight() };
    rSave = { rPreset.getRight() - 40, rPreset.getY(), 32, rPreset.getHeight() };
    rNext = { rSave.getX() - 34, rPreset.getY(), 30, rPreset.getHeight() };
    mix.setBounds (450, 10, 56, 80);
    out.setBounds (508, 10, 56, 80);
    rMic     = { 578, 35, 70, 36 };
    rMicMenu = { 652, 35, 22, 36 };
    // row 2: transport
    const float y = 84, h = 36;
    rPlay = { 18, y - 2, 40, 40 };
    rSrc  = { 66, y, 112, h };                 // UPLOAD (the template track stays preloaded)
    rBpmL = { 184, y, 34, h };
    rBpm  = { 220, y + 2, 64, h - 4 };
    rTap  = { 290, y + 2, 52, h - 4 };
    rKeyL = { 348, y, 34, h };
    rKey  = { 384, y + 2, 174, h - 4 };
    rKdn = { rKey.getX(), rKey.getY(), 28, rKey.getHeight() };
    rKup = { rKey.getRight() - 28, rKey.getY(), 28, rKey.getHeight() };
    rSync = { 564, y + 2, 72, h - 4 };
    rReset = { 642, y + 2, 76, h - 4 };       // tempo, key and SYNC back to the original
    // row 3: REC under PLAY, track info next to it
    rRec     = { 18, 128, 180, 36 };
    rRecMenu = { rRec.getRight() - 26, rRec.getY(), 26, rRec.getHeight() };   // ⌄ opens WAV / MP3
    rInfo    = { 210, 128, 514, 36 };
    rWave  = { 740, 44, 262, 122 };
    rWavePlay = { rWave.getX() + 8, rWave.getBottom() - 38, 30, 30 };   // play from the start / stop
    rScope = { 1014, 44, 324, 122 };
    rScM   = { 1256, 12, 84, 26 };
    rGear  = { 1222, 12, 28, 26 };
    if (bpmEdit != nullptr) bpmEdit->setBounds (rBpm.toNearestInt());
    scopeImg = {}; overviewW = 0;
}

void Header::paint (Graphics& g)
{
    look::panel (g, getLocalBounds().toFloat());
    // logo: ring with a dot
    {
        auto r = rLogo;
        g.setColour (look::ln2); g.drawRoundedRectangle (r, 8.f, 1.f);
        g.setColour (look::ac); g.drawEllipse (r.getCentreX() - 1, r.getY() + 6, 12, 12, 1.6f);
        g.fillEllipse (r.getCentreX() + 3, r.getY() + 10, 4, 4);
        g.setColour (look::dim); g.fillRect (r.getX() + 8, r.getBottom() - 9, 6.f, 1.5f);
        g.setFont (look::mono (px (21.f)));
        const float ww = look::strW (look::mono (px (21.f)), "wise");
        g.setColour (look::ink); g.drawText ("wise", Rectangle<float> (60, 34, ww + 4, 32), Justification::centredLeft, false);
        g.setColour (look::ac); g.drawText ("fx", Rectangle<float> (60 + ww + 10, 34, 60, 32), Justification::centredLeft, false);
    }
    // preset bar
    g.setColour (Colour (0x40000000)); g.fillRoundedRectangle (rPreset, 11.f);
    g.setColour (look::ln); g.drawRoundedRectangle (rPreset.reduced (.5f), 11.f, 1.f);
    g.setColour (look::dim); g.setFont (look::text (px (16.f)));
    g.drawText (U ("\xe2\x80\xb9"), rPrev, Justification::centred); g.drawText (U ("\xe2\x80\xba"), rNext, Justification::centred);
    g.setColour (look::ink); g.setFont (look::mono (px (14.f)));
    g.drawText (ed.presets[(size_t) ed.pi].name.toLowerCase(), rPreset, Justification::centred);
    {   // save icon (floppy)
        auto r = rSave.withSizeKeepingCentre (14, 14);
        g.setColour (look::dim); g.drawRoundedRectangle (r, 2.f, 1.3f);
        g.fillRect (r.getX() + 3, r.getY(), 8.f, 4.f); g.drawRect (r.getX() + 3, r.getY() + 8, 8.f, 6.f, 1.2f);
    }
    const bool plug = ed.proc.pluginMode;
    // REC: records the master output to WAV or MP3 (standalone)
    if (! plug)
    {
        const bool rec = ed.proc.recorder.isRecording();
        const bool blink = rec && (Time::getMillisecondCounter() / 500) % 2 == 0;
        const Colour red (0xffff4d5e);
        g.setColour (rec ? red.withAlpha (.12f) : Colour (0x40000000)); g.fillRoundedRectangle (rRec, 9.f);
        g.setColour (rec ? red : look::ln2); g.drawRoundedRectangle (rRec.reduced (.5f), 9.f, rec ? 1.4f : 1.f);
        auto dot = Rectangle<float> (rRec.getX() + 11, rRec.getCentreY() - 5, 10, 10);
        if (rec && blink) { g.setColour (red.withAlpha (.3f)); g.fillEllipse (dot.expanded (3)); }
        g.setColour (red.withAlpha (rec ? 1.f : .85f)); g.fillEllipse (dot);
        g.setColour (rec ? red : Colour (0xffc8d0d6)); g.setFont (look::bold (px (13.f)));
        String t = "REC";
        if (rec) { const int sec = (int) ed.proc.recorder.seconds(); t = String (sec / 60) + ":" + String (sec % 60).paddedLeft ('0', 2); }
        if (ed.recSaving) t = U ("\xe2\x80\xa6");
        auto body = rRec.withTrimmedLeft (24).withTrimmedRight (26);
        g.drawText (t, body.removeFromLeft (body.getWidth() * .58f), Justification::centred);
        g.setColour (look::dim); g.setFont (look::bold (px (11.f)));
        g.drawText (ed.recMp3 ? "MP3" : "WAV", body, Justification::centredLeft);     // chosen format
        g.setColour (look::ln2); g.fillRect (rRecMenu.getX(), rRec.getY() + 8, 1.f, rRec.getHeight() - 16);
        g.setColour (look::dim);
        Path chev; const float cx = rRecMenu.getCentreX(), cy = rRecMenu.getCentreY();
        chev.startNewSubPath (cx - 4, cy - 2); chev.lineTo (cx, cy + 2); chev.lineTo (cx + 4, cy - 2);
        g.strokePath (chev, PathStrokeType (1.5f));
    }
    // play
    if (! plug)
    {
        auto r = rPlay; const bool pl = ed.eng.playingA;
        g.setColour (Colour (0x40000000)); g.fillEllipse (r);
        g.setColour (pl ? look::ac : look::ln2); g.drawEllipse (r.reduced (.5f), pl ? 1.4f : 1.f);
        g.setColour (pl ? look::ac : look::ink);
        const float cx = r.getCentreX(), cy = r.getCentreY();
        if (pl) { g.fillRect (cx - 6, cy - 7, 4.f, 14.f); g.fillRect (cx + 2, cy - 7, 4.f, 14.f); }
        else { Path p; p.addTriangle (cx - 4, cy - 7, cx - 4, cy + 7, cx + 8, cy); g.fillPath (p); }
    }
    if (plug)
    {   // VST3: the source is the host's audio
        auto r = Rectangle<float> (18, rSrc.getY(), rSrc.getRight() - 18, rSrc.getHeight());
        look::pill (g, r, "", false);
        const float lv = jmin (1.f, ed.proc.inPeak.load() * 1.4f);
        auto led = Rectangle<float> (r.getX() + 14, r.getCentreY() - 4, 8, 8);
        g.setColour (look::ac.withAlpha (.25f + .75f * lv)); g.fillEllipse (led);
        g.setColour (look::ink); g.setFont (look::bold (px (13.f))); g.drawText ("LIVE IN", r.withTrimmedLeft (26), Justification::centred);
    }
    else
    {   // UPLOAD: load your own track (the template stays preloaded)
        look::pill (g, rSrc, "", false);
        auto ic = Rectangle<float> (rSrc.getX() + 14, rSrc.getCentreY() - 7, 12, 14);
        g.setColour (Colour (0xffc8d0d6));
        Path ar; ar.startNewSubPath (ic.getCentreX(), ic.getBottom() - 4); ar.lineTo (ic.getCentreX(), ic.getY());
        ar.startNewSubPath (ic.getX() + 1.5f, ic.getY() + 4.5f); ar.lineTo (ic.getCentreX(), ic.getY()); ar.lineTo (ic.getRight() - 1.5f, ic.getY() + 4.5f);
        ar.startNewSubPath (ic.getX(), ic.getBottom() - 3); ar.lineTo (ic.getX(), ic.getBottom()); ar.lineTo (ic.getRight(), ic.getBottom()); ar.lineTo (ic.getRight(), ic.getBottom() - 3);
        g.strokePath (ar, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setFont (look::bold (px (13.f))); g.drawText ("UPLOAD", rSrc.withTrimmedLeft (24), Justification::centred);
    }
    {   // track info next to REC
        g.setColour (look::dim); g.setFont (look::text (px (12.f)));
        String inf = ed.proc.loading ? ed.proc.status : ed.proc.info.name;
        if (! plug && ! ed.proc.loading && ed.proc.info.name.isNotEmpty()) inf << U ("  \xc2\xb7  ") << String (ed.proc.info.bpm, 1) << U (" BPM original");
        if (plug) inf = U ("Quelle: Spur der DAW  \xc2\xb7  Tempo und Takt vom Host");
        g.drawText (inf, rInfo, Justification::centredLeft, true);
    }
    g.setColour (look::dim); g.setFont (look::bold (px (12.f)));
    g.drawText ("BPM", rBpmL, Justification::centred); g.drawText ("KEY", rKeyL, Justification::centred);
    const bool hostTempo = plug && ed.eng.hostTempoA;
    if (! hostTempo) look::pill (g, rTap, "TAP", Time::getMillisecondCounter() - tapFlash < 90, 13.f, false);
    else { g.setColour (look::fa); g.setFont (look::bold (px (11.f))); g.drawText ("HOST", rTap, Justification::centred); }
    // key box
    {
        g.setColour (Colour (0x59000000)); g.fillRoundedRectangle (rKey, 9.f);
        g.setColour (look::ln2); g.drawRoundedRectangle (rKey.reduced (.5f), 9.f, 1.f);
        g.setColour (look::dim); g.setFont (look::text (px (16.f)));
        g.drawText (U ("\xe2\x80\xb9"), rKdn, Justification::centred); g.drawText (U ("\xe2\x80\xba"), rKup, Justification::centred);
        bool sh = false; const auto kl = ed.keyLabel (sh);
        auto mid = rKey.reduced (28, 0);
        const auto parts = StringArray::fromTokens (kl, "|", "");
        const auto f1 = look::bold (px (15.f)), f2 = look::text (px (11.f));
        const float w1 = look::strW (f1, parts[0]), w2 = parts.size() > 1 ? look::strW (f2, parts[1]) : 0;
        float x = mid.getCentreX() - (w1 + 5 + w2) / 2;
        g.setColour (sh ? look::ac : look::ink); g.setFont (f1); g.drawText (parts[0], Rectangle<float> (x, mid.getY(), w1 + 2, mid.getHeight()), Justification::centredLeft, false);
        g.setColour (look::dim); g.setFont (f2); g.drawText (parts[1], Rectangle<float> (x + w1 + 5, mid.getY() + 2, w2 + 2, mid.getHeight()), Justification::centredLeft, false);
    }
    look::pill (g, rSync, "SYNC", ed.eng.syncA);
    {   // RESET lights up while tempo or key differ from the original
        const bool tempoOff = ! (plug && ed.eng.hostTempoA) && ed.proc.info.bpm > 0 && std::abs (ed.eng.bpmA.load() - ed.proc.info.bpm) > .05 && ! plug;
        const bool changed = tempoOff || ed.eng.keyShiftA.load() != 0 || ed.vsSemis != 0 || ! ed.eng.syncA;
        look::pill (g, rReset, "RESET", false, 12.f, false);
        if (changed) { g.setColour (look::ac); g.drawRoundedRectangle (rReset.reduced (1.f), rReset.getHeight() / 2, 1.2f); g.setFont (look::bold (px (12.f))); g.drawText ("RESET", rReset, Justification::centred); }
    }
    // MIC button with level ring (standalone only: the VST3 has no microphone)
    if (! plug)
    {
        const bool on = ed.proc.micMode() != 0;
        look::pill (g, rMic, "", on);
        const float lvl = on ? jmin (1.f, ed.eng.vox.level.load() * 5.f) : 0.f;
        if (lvl > .01f) { g.setColour (look::ac.withAlpha (.25f * lvl)); g.fillRoundedRectangle (rMic.expanded (3 * lvl), 11.f); }
        auto ic = Rectangle<float> (rMic.getX() + 11, rMic.getCentreY() - 7, 8, 11);
        g.setColour (on ? look::ac : Colour (0xffc8d0d6));
        g.drawRoundedRectangle (ic, 4.f, 1.4f);
        Path st; st.addCentredArc (ic.getCentreX(), ic.getBottom() - 3, 6, 6, 0, MathConstants<float>::pi * .5f, MathConstants<float>::pi * 1.5f, true);
        g.strokePath (st, PathStrokeType (1.3f)); g.fillRect (ic.getCentreX() - .6f, ic.getBottom() + 3, 1.2f, 3.f);
        g.setFont (look::bold (px (13.f))); g.drawText ("MIC", rMic.withTrimmedLeft (20), Justification::centred);
        g.setColour (look::dim);
        Path chev; const float cx = rMicMenu.getCentreX(), cy = rMicMenu.getCentreY();
        if (ed.micOpen) { chev.startNewSubPath (cx - 5, cy + 2); chev.lineTo (cx, cy - 3); chev.lineTo (cx + 5, cy + 2); }
        else { chev.startNewSubPath (cx - 5, cy - 2); chev.lineTo (cx, cy + 3); chev.lineTo (cx + 5, cy - 2); }
        g.strokePath (chev, PathStrokeType (1.5f));
    }
    drawWave (g);
    drawScope (g);
    look::seg (g, rScM, { "SCOPE", "EQ" }, eqMode ? 1 : 0, 10.f);
    if (! plug)
    {   // audio settings (standalone): gear
        const float cx = rGear.getCentreX(), cy = rGear.getCentreY(); Path gear;
        for (int i = 0; i < 8; ++i) { Path t; t.addRoundedRectangle (-1.8f, -8.5f, 3.6f, 4.f, .8f); gear.addPath (t, AffineTransform::rotation (i * MathConstants<float>::pi / 4).translated (cx, cy)); }
        gear.addEllipse (cx - 5.6f, cy - 5.6f, 11.2f, 11.2f);
        g.setColour (look::dim); g.fillPath (gear); g.setColour (Colour (0xff0d1013)); g.fillEllipse (cx - 2.4f, cy - 2.4f, 4.8f, 4.8f);
    }
    if (bpmEdit == nullptr)
    {   // live tempo (follows varispeed, PITCH with SYNC off and the host tempo in the plugin)
        const bool changedTempo = std::abs (ed.eng.bpmA.load() - ed.userBpmBase()) > .05;
        g.setColour (Colour (0x59000000)); g.fillRoundedRectangle (rBpm, 9.f);
        g.setColour (look::ln2); g.drawRoundedRectangle (rBpm.reduced (.5f), 9.f, 1.f);
        g.setColour (changedTempo ? look::ac : look::ink); g.setFont (look::text (px (18.f)));
        g.drawText (String (ed.eng.bpmA.load(), 1), rBpm, Justification::centred, false);
    }
}

void Header::drawWave (Graphics& g)
{
    auto r = rWave; const auto* src = ed.proc.currentSource();
    g.setColour (Colour (0x4d000000)); g.fillRect (r);
    if (ed.proc.pluginMode && ! ed.eng.ringL.empty())
    {   // the last 8 seconds of input, newest on the right
        auto& E = ed.eng; const long long w = E.ringW.load(); const double sr = E.sampleRate(), span = 8 * sr; const int W = (int) r.getWidth();
        const float mid = r.getCentreY(), amp = r.getHeight() * .42f; const long long start = w - (long long) span;
        g.setColour (Colours::white.withAlpha (.08f)); g.fillRect (r.getX(), std::round (mid), r.getWidth(), 1.f);
        for (int x = 0; x < W; ++x)
        {
            const long long k0 = start + (long long) (span * x / W), k1 = start + (long long) (span * (x + 1) / W); float m = 0;
            for (long long k = k0; k < k1; k += 6) { const size_t j = (size_t) (k & wise::Engine::RMASK); m = jmax (m, std::abs (E.ringL[j]), std::abs (E.ringR[j])); }
            const float h = jmax (1.f, jmin (1.f, m) * amp); g.setColour (Colours::white.withAlpha (.75f)); g.fillRect (r.getX() + x, mid - h, 1.f, h * 2);
        }
        if (E.loopVis)
        {   // loop region in the input history
            const double ls = E.loopLs.load() * sr + wise::Engine::LIVE_D, L = E.loopL.load() * sr;
            const float x = r.getX() + (float) ((ls - start) / span) * W, wd = jmax (2.f, (float) (L / span) * W);
            g.setColour (look::ac); g.drawRect (x, r.getY() + 2, wd, r.getHeight() - 4, 1.f);
        }
        g.setColour (Colours::white); g.fillRect (r.getRight() - 2, r.getY(), 2.f, r.getHeight());
        return;
    }
    if (ed.proc.audioError.isNotEmpty() && ! ed.proc.pluginMode)
    {
        g.setColour (Colour (0xffff8a8a)); g.setFont (look::text (px (12.f)));
        g.drawFittedText (ed.proc.audioError, r.reduced (8).toNearestInt(), Justification::centredLeft, 3);
        return;
    }
    if (src == nullptr || ed.proc.loading)
    {
        g.setColour (Colours::white.withAlpha (.35f)); g.setFont (look::text (px (11.f)));
        g.drawFittedText (ed.proc.status.isNotEmpty() ? ed.proc.status : U ("Lade \xe2\x80\xa6"), r.reduced (6).toNearestInt(), Justification::centredLeft, 4);
        return;
    }
    const int W = (int) r.getWidth();
    if (overviewW != W || (int) overview.size() != W)
    {
        overviewW = W; overview.assign ((size_t) W, 0.f);
        const size_t n = src->L.size(); float mx = 1e-6f;
        for (int x = 0; x < W; ++x)
        {
            const size_t k0 = n * (size_t) x / (size_t) W, k1 = jmax (k0 + 1, n * (size_t) (x + 1) / (size_t) W);
            float m = 0; for (size_t k = k0; k < k1; k += 4) m = jmax (m, std::abs ((src->L[k] + src->R[k]) * .5f));
            overview[(size_t) x] = m; mx = jmax (mx, m);
        }
        for (auto& v : overview) v /= mx;
    }
    const double D = ed.eng.durA.load(), pos = ed.eng.posA.load(), bs = 60.0 / ed.eng.origBpmA.load(), off = ed.eng.bOffA.load();
    const float mid = r.getCentreY(), amp = r.getHeight() * .42f, ph = D > 0 ? (float) (pos / D) * W : 0;
    g.setColour (Colours::white.withAlpha (.08f));
    const int nb = (int) std::lround (D / (bs * 4));
    for (int k = 8; k < nb; k += 8) g.fillRect (r.getX() + std::round ((float) ((off + k * 4 * bs) / D) * W), r.getY(), 1.f, r.getHeight());
    g.fillRect (r.getX(), std::round (mid), r.getWidth(), 1.f);
    for (int x = 0; x < W; ++x)
    {
        const float h = jmax (1.f, overview[(size_t) x] * amp);
        g.setColour (x < ph ? Colours::white : Colours::white.withAlpha (.32f));
        g.fillRect (r.getX() + x, mid - h, 1.f, h * 2);
    }
    if (ed.eng.loopVis)
    {
        const float x = (float) (ed.eng.loopLs.load() / D) * W, w = jmax (2.f, (float) (ed.eng.loopL.load() / D) * W);
        g.setColour (Colours::white); g.drawRect (r.getX() + x, r.getY() + 2, w, r.getHeight() - 4, 1.f);
    }
    g.setColour (Colours::white); g.fillRect (r.getX() + ph - 1, r.getY(), 2.f, r.getHeight());
    {   // start / stop in one: always starts the track from the beginning
        const auto b = rWavePlay; const bool on = ed.eng.playingA;
        g.setColour (Colour (0xcc05070a)); g.fillEllipse (b);
        g.setColour (on ? look::ac : Colours::white.withAlpha (.7f)); g.drawEllipse (b.reduced (.75f), 1.3f);
        const float cx = b.getCentreX(), cy = b.getCentreY();
        if (on) g.fillRoundedRectangle (cx - 5, cy - 5, 10, 10, 1.5f);
        else { Path t; t.addTriangle (cx - 4, cy - 6.5f, cx - 4, cy + 6.5f, cx + 7, cy); g.fillPath (t); }
    }
}

void Header::drawScope (Graphics& g)
{
    g.setColour (Colours::black); g.fillRect (rScope);
    if (scopeImg.isValid()) g.drawImage (scopeImg, rScope);
}

void Header::updateScope()
{
    const int W = (int) rScope.getWidth(), H = (int) rScope.getHeight();
    if (! scopeImg.isValid() || scopeImg.getWidth() != W * SS) { scopeImg = Image (Image::ARGB, W * SS, H * SS, true); }
    Graphics g (scopeImg); g.addTransform (AffineTransform::scale ((float) SS));
    auto& E = ed.eng; const int w = E.scW.load (std::memory_order_acquire), N = wise::Engine::SCOPE;
    float tdL[2048], tdR[2048], pk = 0;
    for (int i = 0; i < 2048; ++i) { const int j = (w - 2048 + i + N) & (N - 1); tdL[i] = E.scL[(size_t) j]; tdR[i] = E.scR[(size_t) j]; pk = jmax (pk, std::abs (tdL[i]), std::abs (tdR[i])); }
    pkH = jmax (pk, pkH * .97f);
    if (! eqMode)
    {
        // like the web canvas: 30 % black over the last frame leaves fading phosphor traces
        g.setColour (Colours::black.withAlpha (.3f)); g.fillRect (0, 0, W, H);
        g.setColour (Colours::white.withAlpha (.09f));
        for (int i = 1; i < 10; ++i) if (i != 5) g.fillRect (std::round (i * W / 10.f), 0.f, 1.f, (float) H);
        for (int i = 1; i < 8; ++i) g.fillRect (0.f, std::round (i * H / 8.f), (float) W, 1.f);
        int tr = 0; for (int i = 1; i < 1024; ++i) if (tdL[i - 1] < 0 && tdL[i] >= 0) { tr = i; break; }
        const float ys = H * .44f / jmax (.2f, jmin (1.f, pkH * 1.05f));
        for (int ch = 1; ch >= 0; --ch)
        {
            const float* a = ch ? tdR : tdL; Path p; const int pts = jmin (1024, W * 2);
            for (int k = 0; k < pts; ++k) { const int i = k * 1024 / pts; const float x = i / 1024.f * W, y = H / 2.f - a[tr + i] * ys; if (k) p.lineTo (x, y); else p.startNewSubPath (x, y); }
            look::glowPath (g, p, ch ? Colours::white.withAlpha (.4f) : Colours::white, ch ? 1.2f : 1.6f, 5.f);
        }
        return;
    }
    // EQ: 8192-point spectrum of the output, smoothed like an AnalyserNode (τ = .6)
    std::vector<double> re (8192), im (8192, 0.0);
    for (int i = 0; i < 8192; ++i) { const int j = (w - 8192 + i + N) & (N - 1); const double win = .5 - .5 * std::cos (2 * MathConstants<double>::pi * i / 8191); re[(size_t) i] = (E.scL[(size_t) j] + E.scR[(size_t) j]) * .5 * win; }
    fft.run (re.data(), im.data(), false);
    if (eqMag.size() != 4096) eqMag.assign (4096, 0.f);
    for (size_t k = 0; k < 4096; ++k) { const float m = (float) (std::sqrt (re[k] * re[k] + im[k] * im[k]) / 8192); eqMag[k] = .6f * eqMag[k] + .4f * m; }
    const double sr = E.sampleRate(); const int cols = W;
    auto fx = [&] (double x) { return 20 * std::pow (1000.0, x / W); };
    auto xf = [&] (double f) { return (float) (std::log (f / 20) / std::log (1000.0) * W); };
    auto yd = [&] (float v) { return jlimit (0.f, 1.f, -v / 84.f) * (H - 12) + 2; };
    g.setColour (Colours::black.withAlpha (.55f)); g.fillRect (0, 0, W, H);
    g.setFont (look::text (px (9.f)));
    for (int db : { -12, -24, -36, -48, -60, -72 }) { const float y = yd ((float) db); g.setColour (Colours::white.withAlpha (.08f)); g.fillRect (0.f, y, (float) W, 1.f); g.setColour (Colours::white.withAlpha (.3f)); g.drawText (String (db), Rectangle<float> (2, y - 11, 30, 10), Justification::left); }
    const std::pair<double, const char*> fl[] = { {50,"50"},{100,"100"},{200,""},{500,"500"},{1000,"1k"},{2000,""},{5000,"5k"},{10000,"10k"} };
    for (auto& [f, l] : fl) { const float x = xf (f); g.setColour (Colours::white.withAlpha (.08f)); g.fillRect (x, 0.f, 1.f, (float) H); if (*l) { g.setColour (Colours::white.withAlpha (.35f)); g.drawText (l, Rectangle<float> (x + 2, H - 12.f, 30, 10), Justification::left); } }
    if ((int) eqS.size() != cols) { eqS.assign ((size_t) cols, -120.f); eqP.assign ((size_t) cols, -120.f); }
    const int bins = 4096;
    for (int x = 0; x < cols; ++x)
    {
        const double f0 = fx (x - .5), f1 = fx (x + 1.5);
        const int k0 = jmax (1, (int) std::floor (f0 / sr * 2 * bins)), k1 = jmin (bins - 1, jmax (k0, (int) std::ceil (f1 / sr * 2 * bins)));
        double e = 0; for (int k = k0; k <= k1; ++k) e += (double) eqMag[(size_t) k] * eqMag[(size_t) k] * 4;
        const float v = (float) (10 * std::log10 (e + 1e-12)) - 6;
        eqS[(size_t) x] += (v - eqS[(size_t) x]) * .35f; eqP[(size_t) x] = jmax (eqS[(size_t) x], eqP[(size_t) x] - .25f);
    }
    auto sm = [&] (int x) { auto at = [&] (int i) { return eqS[(size_t) jlimit (0, cols - 1, i)]; }; return (at (x - 2) + at (x - 1) * 2 + at (x) * 3 + at (x + 1) * 2 + at (x + 2)) / 9; };
    Path p, f; f.startNewSubPath (0, (float) H);
    for (int x = 0; x < cols; ++x) { const float y = yd (sm (x)); if (x) p.lineTo ((float) x, y); else p.startNewSubPath (0, y); f.lineTo ((float) x, y); }
    f.lineTo ((float) W, (float) H); f.closeSubPath();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (.32f), 0, 0, Colours::white.withAlpha (.02f), 0, (float) H, false)); g.fillPath (f);
    look::glowPath (g, p, Colours::white, 1.6f, 5.f);
    Path pp; for (int x = 0; x < cols; x += 2) { const float y = yd (eqP[(size_t) x]); if (x) pp.lineTo ((float) x, y); else pp.startNewSubPath (0, y); }
    g.setColour (Colours::white.withAlpha (.35f)); g.strokePath (pp, PathStrokeType (1.f));
}

void Header::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    bpmDrag = false;
    if (rBpm.contains (p) && e.getNumberOfClicks() == 1) { bpmDragStart = ed.eng.bpmA.load(); editBpmAt = Time::getMillisecondCounter(); startTimer (260); return; }   // single click: type a tempo; drag: change it
    if (rPrev.contains (p)) ed.loadPreset (ed.pi - 1);
    else if (rNext.contains (p)) ed.loadPreset (ed.pi + 1);
    else if (rSave.contains (p)) ed.savePreset();
    else if (ed.proc.pluginMode && (rPlay.contains (p) || rSrc.contains (p) || rMic.contains (p) || rMicMenu.contains (p) || rGear.contains (p) || (rTap.contains (p) && ed.eng.hostTempoA))) {}
    else if (! ed.proc.pluginMode && rRec.contains (p))
    {
        if (rRecMenu.contains (p) || e.mods.isPopupMenu()) showRecMenu();   // submenu: WAV / MP3
        else ed.recToggle();
    }
    else if (rPlay.contains (p)) ed.toggle();
    else if (rSrc.contains (p)) ed.openFile();
    else if (rTap.contains (p)) { ed.tap(); tapFlash = Time::getMillisecondCounter(); }
    else if (rKdn.contains (p)) ed.keyStep (-1);
    else if (rKup.contains (p)) ed.keyStep (1);
    else if (rSync.contains (p)) ed.eng.setSync (! ed.eng.syncA);
    else if (rReset.contains (p)) resetPitch();
    else if (! ed.proc.pluginMode && rWavePlay.contains (p) && ed.proc.currentSource() != nullptr)
    {   // one button: stopped -> play from the start, playing -> stop and back to the start
        if (ed.eng.playingA) { ed.stop(); ed.eng.seek (0); } else { ed.eng.seek (0); ed.play(); }
    }
    else if (rMic.contains (p)) ed.micToggle();
    else if (rMicMenu.contains (p)) ed.openMic (! ed.micOpen);
    else if (rScM.contains (p)) { auto rs = look::segRects (rScM, { "SCOPE", "EQ" }, px (10.f)); eqMode = rs[1].contains (p); scopeImg = {}; }
    else if (rGear.contains (p)) { if (ed.proc.onShowAudioSettings) ed.proc.onShowAudioSettings(); }
    else if (rWave.contains (p)) { const double D = ed.eng.durA.load(); if (D > 0) ed.eng.seek ((p.x - rWave.getX()) / rWave.getWidth() * D); }
    repaint();
}
void Header::mouseUp (const MouseEvent&) { bpmDrag = false; }

bool Header::bpmAdjustable() const { return bpmEdit == nullptr && ! (ed.proc.pluginMode && ed.eng.hostTempoA); }

// BPM: drag up/down (0.1 BPM per 3 px, Shift finer) or scroll the mouse wheel (0.1 per notch, Shift 1.0)
void Header::mouseDrag (const MouseEvent& e)
{
    if (! rBpm.contains (e.mouseDownPosition) || ! bpmAdjustable()) return;
    const float dy = e.mouseDownPosition.y - e.position.y;
    if (! bpmDrag && std::abs (dy) < 3) return;
    if (! bpmDrag) { bpmDrag = true; stopTimer(); }
    const float pxPerStep = e.mods.isShiftDown() ? 10.f : 3.f;   // 0.1 BPM per step, Shift = finer
    ed.setBpm (bpmDragStart + std::round (dy / pxPerStep) * .1);
    repaint (rBpm.getSmallestIntegerContainer().expanded (4));
}
void Header::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (! rBpm.contains (e.position) || ! bpmAdjustable()) { Component::mouseWheelMove (e, w); return; }
    bpmWheelAcc += (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.f : 1.f);
    const int notches = (int) (bpmWheelAcc / .1f);   // trackpads deliver small deltas, wheels about 0.1 per notch
    if (notches == 0) return;
    bpmWheelAcc -= notches * .1f;
    ed.setBpm (ed.eng.bpmA.load() + notches * (e.mods.isShiftDown() ? 1.0 : .1));
    repaint (rBpm.getSmallestIntegerContainer().expanded (4));
}
// RESET: original tempo, original key, SYNC on -> the track plays exactly as recorded
void Header::resetPitch()
{
    ed.setKS (0); ed.vsSemis = 0;
    if (! ed.eng.syncA) ed.eng.setSync (true);
    if (! ed.proc.pluginMode && ed.proc.info.bpm > 0) ed.setBpm (ed.proc.info.bpm);
    repaint();
}
void Header::mouseDoubleClick (const MouseEvent& e)
{
    if (rBpm.contains (e.position)) { stopTimer(); ed.vsSemis = 0; ed.setBpm (ed.proc.info.bpm); repaint(); return; }   // double click: original tempo
    auto r = rKey.reduced (28, 0);
    if (r.contains (e.position)) { ed.setKS (0); if (! ed.eng.syncA) { ed.vsSemis = 0; ed.setBpm (ed.proc.info.bpm); } }
}

//==============================================================================  XY
void XYPanel::paint (Graphics& g)
{
    look::panel (g, getLocalBounds().toFloat());
    const auto& m = model::fx()[(size_t) ed.sel];
    g.setColour (look::dim); g.setFont (look::mono (px (12.f))); g.drawText ("xy", Rectangle<float> (14, 18, 24, 34), Justification::centredLeft);
    g.setColour (look::ac); g.setFont (look::mono (px (13.f))); g.drawText (String (m.name).toLowerCase(), Rectangle<float> (40, 18, 160, 34), Justification::centredLeft);
    rMode = { 205, 18, 222, 36 };
    look::seg (g, rMode, { "TOUCH", "HOLD", "MOTION" }, (int) ed.xyMode);

    rPad = { 43, 63, 383, 383 };
    auto r = rPad; const float W = r.getWidth(), H = r.getHeight();
    g.setColour (Colour (0xff05070a)); g.fillRoundedRectangle (r, 12.f);
    g.saveState(); { Path clip; clip.addRoundedRectangle (r, 12.f); g.reduceClipRegion (clip); }
    const int kx = model::xyParam (ed.sel, 0), ky = model::xyParam (ed.sel, 1);
    const float X = r.getX() + ed.nrm (kx, ed.E (kx)) * W, Y = r.getY() + (1 - ed.nrm (ky, ed.E (ky))) * H;
    const bool live = ed.xyDown || ed.eng.heldA[ed.sel] > 0 || ed.mot.on;
    const auto col = look::ac;
    {
        ColourGradient gl (col.withAlpha (live ? .27f : .11f), X, Y, col.withAlpha (0.f), X + W * (live ? .6f : .4f), Y, true);
        gl.addColour (.5, col.withAlpha (.05f));
        g.setGradientFill (gl); g.fillRect (r);
    }
    g.setColour (Colours::white.withAlpha (.13f));
    for (int i = 1; i < 16; ++i) for (int j = 1; j < 16; ++j) g.fillRect (r.getX() + i * W / 16 - .6f, r.getY() + j * H / 16 - .6f, 1.2f, 1.2f);
    g.setColour (Colours::white.withAlpha (.06f));
    g.fillRect (r.getCentreX(), r.getY(), 1.f, H); g.fillRect (r.getX(), r.getCentreY(), W, 1.f);
    const auto& dx = wise::paramDefs()[(size_t) kx];
    if (! dx.choices.empty())
    {
        const int sx = (int) dx.choices.size(); g.setColour (col.withAlpha (.19f));
        for (int i = 1; i < sx; ++i) { const float x = r.getX() + (i / (float) (sx - 1)) * W - (.5f / (sx - 1)) * W; g.fillRect (x, r.getBottom() - 8, 1.f, 8.f); }
    }
    // live spectrum at the bottom of the pad (as in the web version)
    if (ed.eng.playingA && ed.xySpec.size() == 49)
    {
        Path p; p.startNewSubPath (r.getX(), r.getBottom());
        for (int i = 0; i <= 48; ++i) p.lineTo (r.getX() + i / 48.f * W, r.getBottom() - ed.xySpec[(size_t) i] * H * .18f);
        p.lineTo (r.getRight(), r.getBottom()); p.closeSubPath(); g.setColour (col.withAlpha (.063f)); g.fillPath (p);
    }
    const double now = WiseEditor::nowMs();
    for (size_t i = 1; i < ed.trail.size(); ++i)
    {
        const auto& a = ed.trail[i - 1]; const auto& b = ed.trail[i]; const float k = 1 - (float) ((now - b.t) / 650);
        if (k <= 0) continue;
        g.setColour (col.withAlpha (k * .78f));
        g.drawLine (r.getX() + a.x * W, r.getY() + (1 - a.y) * H, r.getX() + b.x * W, r.getY() + (1 - b.y) * H, 1 + k * 5);
    }
    for (auto& rp : ed.ripples)
    {
        if (now < rp.t) continue; const float k = (float) ((now - rp.t) / 700); if (k >= 1) continue;
        const float rad = 14 + k * 90;
        g.setColour (Colours::white.withAlpha (.5f * (1 - k))); g.drawEllipse (r.getX() + rp.x * W - rad, r.getY() + (1 - rp.y) * H - rad, rad * 2, rad * 2, 1.2f);
    }
    g.setColour (col.withAlpha (live ? .4f : .2f));
    g.fillRect (X, r.getY(), 1.f, H); g.fillRect (r.getX(), Y, W, 1.f);
    const float cr = live ? 16.f : 13.f;
    Path c; c.addEllipse (X - cr, Y - cr, cr * 2, cr * 2); look::glowPath (g, c, col, 1.8f, live ? 14.f : 8.f);
    g.setColour (live ? Colours::white : col); g.fillEllipse (X - 3.4f, Y - 3.4f, 6.8f, 6.8f);
    // hint
    const double ht = now - ed.xyHintT;
    if (! ed.xyDown && ed.xyHint.isNotEmpty() && ht < 99999999)
    {
        const float a = ed.xyHintT == 0 ? .55f : (float) jlimit (0.0, .55, (1400 - ht) / 600 * .55);
        g.setColour (Colours::white.withAlpha (a)); g.setFont (look::text (px (13.f)));
        g.drawText (ed.xyHint, r.reduced (12, 10).withHeight (20), Justification::centredLeft);
    }
    g.restoreState();
    g.setColour (look::ln); g.drawRoundedRectangle (r.reduced (.5f), 12.f, 1.f);

    // axis labels
    auto axis = [&] (int k, const char* tag) {
        AttributedString s; s.append (String (wise::paramDefs()[(size_t) k].label) + " ", look::text (px (13.f)), look::dim);
        s.append (ed.fmt (k, ed.E (k)), look::bold (px (13.f)), look::ink); (void) tag; return s; };
    {   // X below
        auto s = axis (kx, "X"); TextLayout tl; tl.createLayout (s, 400);
        const float tw = tl.getWidth() + 22, x0 = r.getCentreX() - tw / 2;
        g.setColour (col); g.fillRoundedRectangle (x0, r.getBottom() + 12, 15, 14, 3.f);
        g.setColour (look::ink05); g.setFont (look::bold (px (11.f))); g.drawText ("X", Rectangle<float> (x0, r.getBottom() + 12, 15, 14), Justification::centred);
        tl.draw (g, { x0 + 22, r.getBottom() + 9, tl.getWidth() + 2, 20 });
    }
    {   // Y rotated
        auto s = axis (ky, "Y"); TextLayout tl; tl.createLayout (s, 400);
        const float tw = tl.getWidth() + 22;
        g.saveState(); g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, 23, r.getCentreY()));
        const float x0 = 23 - tw / 2, y0 = r.getCentreY() - 10;
        g.setColour (col); g.fillRoundedRectangle (x0, y0 + 3, 15, 14, 3.f);
        g.setColour (look::ink05); g.setFont (look::bold (px (11.f))); g.drawText ("Y", Rectangle<float> (x0, y0 + 3, 15, 14), Justification::centred);
        tl.draw (g, { x0 + 22, y0, tl.getWidth() + 2, 20 });
        g.restoreState();
    }
}

void XYPanel::at (Point<float> p)
{
    ed.xyP = { jlimit (0.f, 1.f, (p.x - rPad.getX()) / rPad.getWidth()), jlimit (0.f, 1.f, 1 - (p.y - rPad.getY()) / rPad.getHeight()) };
    const int kx = model::xyParam (ed.sel, 0), ky = model::xyParam (ed.sel, 1); const double now = WiseEditor::nowMs();
    if (ed.xyMode == WiseEditor::HOLD) { ed.set (kx, ed.fromN (kx, ed.xyP.x)); ed.set (ky, ed.fromN (ky, ed.xyP.y)); }
    else { ed.setOverride (kx, ed.fromN (kx, ed.xyP.x)); ed.setOverride (ky, ed.fromN (ky, ed.xyP.y)); }
    ed.trail.push_back ({ ed.xyP.x, ed.xyP.y, now });
    if (ed.xyMode == WiseEditor::MOTION) ed.mot.rec.push_back ({ (float) (now - ed.mot.rs), ed.xyP.x, ed.xyP.y });
}

void XYPanel::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    if (rMode.contains (p))
    {
        auto rs = look::segRects (rMode, { "TOUCH", "HOLD", "MOTION" }, px (13.f));
        for (int i = 0; i < 3; ++i) if (rs[(size_t) i].contains (p)) { ed.stopMotion(); ed.xyMode = (WiseEditor::XYMode) i; }
        repaint(); return;
    }
    if (! rPad.contains (p) || ed.xyDown) return;          // one finger drives the XY pad
    xySource = e.source.getIndex();
    const double now = WiseEditor::nowMs();
    if (now - ed.lastTapT < 320 && p.getDistanceFrom (ed.lastTapP) < 34) { ed.lastTapT = 0; ed.xyReset(); return; }
    ed.lastTapT = now; ed.lastTapP = p;
    ed.xyDown = true; ed.xyHint = {};
    if (! ed.eng.playingA) ed.play();
    ed.stopMotion();
    if (ed.xyMode == WiseEditor::HOLD) ed.setOn (ed.sel, true);
    else { ed.hold (ed.sel, 1); if (ed.xyMode == WiseEditor::MOTION) { ed.mot.rec.clear(); ed.mot.rs = now; ed.mot.id = ed.sel; } }
    at (p);
    ed.ripples.push_back ({ ed.xyP.x, ed.xyP.y, now });
}
void XYPanel::mouseDrag (const MouseEvent& e) { if (ed.xyDown && e.source.getIndex() == xySource) at (e.position); }
void XYPanel::mouseUp (const MouseEvent& e)
{
    if (! ed.xyDown || e.source.getIndex() != xySource) return; ed.xyDown = false;
    if (ed.xyMode == WiseEditor::HOLD) return;
    if (ed.xyMode == WiseEditor::MOTION && ed.mot.rec.size() > 2)
    {
        const double last = ed.mot.rec.back()[0] / 1000.0, spb = 60.0 / ed.eng.bpmA.load();
        ed.mot.len = jmax (1.0, std::ceil (last / spb)) * spb * 1000; ed.mot.on = true; ed.mot.t0 = WiseEditor::nowMs(); return;
    }
    ed.clearOverride (model::xyParam (ed.sel, 0)); ed.clearOverride (model::xyParam (ed.sel, 1)); ed.hold (ed.sel, -1);
}

//==============================================================================  Pads
Rectangle<float> PadsPanel::padRect (int i) const
{
    const float x0 = 15, y0 = 61, W = (float) getWidth() - 30, H = (float) getHeight() - 76, gap = 8;
    const float w = (W - gap * 3) / 4, h = (H - gap * 3) / 4;   // 4 x 4 pads
    return { x0 + (i % 4) * (w + gap), y0 + (i / 4) * (h + gap), w, h };
}
void PadsPanel::paint (Graphics& g)
{
    look::panel (g, getLocalBounds().toFloat());
    g.setColour (look::dim); g.setFont (look::mono (px (12.f))); g.drawText ("fx", Rectangle<float> (15, 18, 40, 34), Justification::centredLeft);
    g.setColour (look::fa); g.setFont (look::text (px (13.f)));
    g.drawText (U ("Tippen = an/aus \xc2\xb7 Halten = momentan"), Rectangle<float> (60, 18, (float) getWidth() - 75, 34), Justification::centredRight);
    for (int i = 0; i < wise::NUM_FX; ++i)
    {
        const auto r = padRect (i); const auto& m = model::fx()[(size_t) i];
        const bool sel = ed.sel == i, lat = ed.eng.onA[i], hot = ed.eng.heldA[i] > 0, arm = ed.eng.pendingA[i] > 0;
        auto rr = hot ? r.reduced (r.getWidth() * .0125f) : r;
        ColourGradient bgc (hot ? look::ac.withAlpha (.2f).overlaidWith (Colour (0xff13161b).withAlpha (.8f)) : Colour (0xff13161b), 0, rr.getY(), Colour (0xff0a0c0f), 0, rr.getBottom(), false);
        if (hot) { g.setColour (look::ac.withAlpha (.12f)); g.fillRoundedRectangle (rr.expanded (6), 16.f); }
        g.setGradientFill (bgc); g.fillRoundedRectangle (rr, 12.f);
        const Colour border = hot ? look::ac : sel ? Colours::white.withAlpha (.55f) : lat ? look::ac.withAlpha (.55f) : look::ln2;
        g.setColour (border); g.drawRoundedRectangle (rr.reduced (.5f), 12.f, hot ? 1.6f : 1.f);
        if (arm) { g.setColour (look::ac.withAlpha (.6f)); Path p; p.addRoundedRectangle (rr.reduced (2.5f), 10.f); const float dl[] = { 4, 4 }; PathStrokeType (1.f).createDashedStroke (p, p, dl, 2); g.fillPath (p); }
        // LED
        auto led = Rectangle<float> (rr.getX() + 10, rr.getY() + 11, 7, 7);
        if (lat) { g.setColour (look::ac.withAlpha (.3f)); g.fillEllipse (led.expanded (3)); g.setColour (look::ac); g.fillEllipse (led); }
        else { g.setColour (look::ac.withAlpha (.7f)); g.drawEllipse (led, 1.5f); }
        // key badge
        g.setColour (look::fa); g.setFont (look::bold (px (12.f)));
        const auto kr = Rectangle<float> (rr.getRight() - 24, rr.getY() + 7, 15, 15);
        g.drawRoundedRectangle (kr, 2.f, 1.f); g.drawText (String::charToString ((juce_wchar) m.key).toUpperCase(), kr, Justification::centred);
        // name and X/Y values
        const int kx = model::xyParam (i, 0), ky = model::xyParam (i, 1);
        g.setColour (look::ink); g.setFont (look::mono (px (14.f)));
        g.drawFittedText (String (m.name).toLowerCase(), Rectangle<float> (rr.getX() + 10, rr.getBottom() - 64, rr.getWidth() - 16, 22).toNearestInt(), Justification::centredLeft, 1, .6f);
        g.setColour (look::dim); g.setFont (look::text (px (12.f)));
        g.drawText ("X " + ed.fmt (kx, ed.E (kx)), Rectangle<float> (rr.getX() + 10, rr.getBottom() - 40, rr.getWidth() - 14, 16), Justification::centredLeft, true);
        g.drawText ("Y " + ed.fmt (ky, ed.E (ky)), Rectangle<float> (rr.getX() + 10, rr.getBottom() - 24, rr.getWidth() - 14, 16), Justification::centredLeft, true);
        if (sel) { Path p; p.addRoundedRectangle (rr.getX() + 10, rr.getBottom() - 2, rr.getWidth() - 20, 2.f, 1.f); look::glowPath (g, p, look::ac, .5f, 6.f); g.setColour (look::ac); g.fillPath (p); }
    }
}
// several fingers can hold several pads at once (touch screens): one pad per touch source
void PadsPanel::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < wise::NUM_FX; ++i) if (padRect (i).contains (e.position)) { touches[e.source.getIndex()] = i; ed.padDown (i); return; }
}
void PadsPanel::mouseUp (const MouseEvent& e)
{
    auto it = touches.find (e.source.getIndex()); if (it == touches.end()) return;
    const int pad = it->second; touches.erase (it); ed.padUp (pad);
}

//==============================================================================  Editor panel
void EditPanel::rebuild()
{
    knobs.clear();
    const auto ks = model::knobsOf (ed.sel);
    for (size_t i = 0; i < ks.size(); ++i)
    {
        auto k = std::make_unique<Knob> (ed, ks[i], i == 0 ? "X" : i == 1 ? "Y" : "");
        addAndMakeVisible (*k); knobs.push_back (std::move (k));
    }
    resized(); repaint();
}
void EditPanel::resized()
{
    const float W = (float) getWidth();
    rOn = { W - 79, 14, 64, 34 };
    // up to 5 knobs per row (as in the web editor), rows centred
    const int n = (int) knobs.size(), per = 5, rows = (n + per - 1) / per;
    const float dispH = rows > 1 ? 118.f : 168.f, rowH = rows > 1 ? 94.f : 102.f;
    rDisp = { 15, 62, W - 30, dispH };
    const float cw = (W - 30) / (float) jmax (4, jmin (n, per)), top = rDisp.getBottom() + 14;
    for (int i = 0; i < n; ++i)
    {
        const int row = i / per, inRow = jmin (per, n - row * per);
        const float x0 = 15 + ((W - 30) - cw * inRow) / 2;
        knobs[(size_t) i]->setBounds ((int) (x0 + (i % per) * cw), (int) (top + row * rowH), (int) cw, 94);
    }
    noteY = top + rows * rowH + 6;
}
void EditPanel::paint (Graphics& g)
{
    look::panel (g, getLocalBounds().toFloat());
    const auto& m = model::fx()[(size_t) ed.sel];
    g.setColour (look::fa); g.setFont (look::mono (px (12.f))); g.drawText (String (ed.sel + 1).paddedLeft ('0', 2), Rectangle<float> (15, 14, 26, 34), Justification::centredLeft);
    g.setColour (look::ac); g.setFont (look::mono (px (24.f)));
    const String nm = String (m.name).toLowerCase(); g.drawText (nm, Rectangle<float> (42, 12, 220, 38), Justification::centredLeft);
    const float nw = look::strW (look::mono (px (24.f)), nm);
    auto tag = Rectangle<float> (42 + nw + 12, 21, look::strW (look::bold (px (11.f)), model::groupName (m.group)) + 16, 20);
    g.setColour (look::ln2); g.drawRoundedRectangle (tag, 4.f, 1.f); g.setColour (look::dim); g.setFont (look::bold (px (11.f))); g.drawText (model::groupName (m.group), tag, Justification::centred);
    // on button
    {
        const bool a = ed.act (ed.sel), hot = ed.eng.heldA[ed.sel] > 0 && ! ed.eng.onA[ed.sel];
        g.setColour (a ? look::ac.withAlpha (.1f) : Colour (0x40000000)); g.fillRoundedRectangle (rOn, 10.f);
        g.setColour (a ? look::ac : look::ln2); g.drawRoundedRectangle (rOn.reduced (.5f), 10.f, a ? 1.4f : 1.f);
        auto led = Rectangle<float> (rOn.getX() + 14, rOn.getCentreY() - 4, 8, 8);
        if (a) { g.setColour (look::ac); g.fillEllipse (led); } else { g.setColour (look::dim); g.drawEllipse (led, 1.4f); }
        g.setColour (a ? look::ac : look::dim); g.setFont (look::bold (px (12.f))); g.drawText (hot ? "HOLD" : "ON", rOn.withTrimmedLeft (20), Justification::centred);
    }
    // display
    g.setColour (Colour (0xff05070a)); g.fillRoundedRectangle (rDisp, 10.f);
    g.saveState(); g.reduceClipRegion (rDisp.reduced (1).toNearestInt()); drawDisplay (g, rDisp.reduced (1)); g.restoreState();
    g.setColour (look::ln); g.drawRoundedRectangle (rDisp.reduced (.5f), 10.f, 1.f);
    if (ed.sel == wise::GATE) { g.setColour (Colours::white.withAlpha (.4f)); g.setFont (look::text (px (12.f))); g.drawText ("Schritte zeichnen", rDisp.reduced (12, 8).withHeight (16), Justification::centredLeft); }
    // note
    {   // explanation, line height 1.4 like the web page
        AttributedString as; as.setLineSpacing (14.f * .4f); as.setJustification (Justification::topLeft);
        as.append (U (m.note), look::text (px (14.f)), Colour (0xffc3cbd2));
        TextLayout tl; tl.createLayout (as, (float) getWidth() - 34);
        tl.draw (g, { 17.f, noteY, (float) getWidth() - 34, (float) getHeight() - noteY - 10 });
    }
}

void EditPanel::drawDisplay (Graphics& g, Rectangle<float> R)
{
    const float W = R.getWidth(), H = R.getHeight(), X0 = R.getX(), Y0 = R.getY();
    const auto c = look::ac; const double now = WiseEditor::nowMs();
    auto line = [&] (const std::vector<Point<float>>& pts, bool fill) {
        Path p; for (size_t i = 0; i < pts.size(); ++i) { if (i) p.lineTo (pts[i]); else p.startNewSubPath (pts[i]); }
        if (fill) { Path f (p); f.lineTo (pts.back().x, Y0 + H); f.lineTo (pts.front().x, Y0 + H); f.closeSubPath(); g.setGradientFill (ColourGradient (c.withAlpha (.33f), 0, Y0, c.withAlpha (0.f), 0, Y0 + H, false)); g.fillPath (f); }
        look::glowPath (g, p, c, 2.f, 8.f);
    };
    auto bars = [&] (const std::vector<float>& vals, int hi, float al) {
        const float w = W / vals.size();
        for (size_t i = 0; i < vals.size(); ++i) { const float h = jmax (2.f, vals[i] * (H - 28)); g.setColour ((int) i == hi ? Colours::white : c.withAlpha (al)); g.fillRect (X0 + i * w + w * .18f, Y0 + H - 10 - h, w * .64f, h); }
    };
    auto E = [&] (const char* id) { return ed.E (wise::pid (id)); };
    switch (ed.sel)
    {
        case wise::FILTER:
        {
            // same response as the engine's 4 biquads
            const bool on = ed.act (wise::FILTER); const int ty = (int) std::lround (E ("filter.type")); const float v = E ("filter.cut"), q = E ("filter.res") * 20;
            double lpf = 22000, hpf = 10; float lq = 0, hq = 0; bool u[4] = {};
            if (on) { if (ty == 0) { if (v < -.02f) { lpf = model::djF (v); lq = q; u[0] = u[1] = true; } else if (v > .02f) { hpf = model::djF (v); hq = q; u[2] = u[3] = true; } }
                else { const double f = model::uniF (v); if (ty == 1) { lpf = f; lq = q; u[0] = u[1] = true; } else if (ty == 2) { hpf = f; hq = q; u[2] = u[3] = true; } else { lpf = f * 1.3; hpf = f * .77; lq = hq = q * .7f + 3; u[0] = u[2] = true; } } }
            const double sr = 48000; wise::Biquad b[4];
            b[0].set (wise::Biquad::LP, u[0] ? lpf : 22000, u[0] ? lq : 0, sr); b[1].set (wise::Biquad::LP, u[1] ? lpf : 22000, u[1] ? lq * .4 : 0, sr);
            b[2].set (wise::Biquad::HP, u[2] ? hpf : 10, u[2] ? hq : 0, sr); b[3].set (wise::Biquad::HP, u[3] ? hpf : 10, u[3] ? hq * .4 : 0, sr);
            std::vector<Point<float>> pts;
            for (int i = 0; i < 120; ++i) { const double f = 20 * std::pow (1000.0, i / 119.0); double m = 1; for (auto& bq : b) m *= bq.mag (f, sr);
                pts.push_back ({ X0 + i / 119.f * W, Y0 + jlimit (4.f, H - 4, H * .55f - (float) (20 * std::log10 (m + 1e-6)) / 30 * H * .45f) }); }
            g.setColour (Colours::white.withAlpha (.25f)); g.setFont (look::text (px (11.f)));
            for (double f : { 100.0, 1000.0, 10000.0 }) { const float x = X0 + (float) (std::log (f / 20) / std::log (1000.0)) * W; g.fillRect (x, Y0 + H - 14, 1.f, 6.f); g.drawText (model::hz (f), Rectangle<float> (x + 4, Y0 + H - 16, 60, 14), Justification::left); }
            line (pts, true); break;
        }
        case wise::GATE:
        {
            std::vector<float> v (16); for (int i = 0; i < 16; ++i) v[(size_t) i] = ed.lv[i];
            const bool on = ed.act (wise::GATE); bars (v, ed.eng.gateStep.load(), on ? 1.f : .55f);
            const float w = W / 16; g.setColour (Colours::white.withAlpha (.3f));
            for (int i = 0; i < 16; i += 4) g.fillRect (X0 + i * w + w * .18f, Y0 + H - 6, w * 4 - w * .36f, 1.5f);
            break;
        }
        case wise::CRUSH:
        {
            const double q = std::pow (2.0, std::lround (E ("crush.bits")) - 1); const int r = (int) std::lround (E ("crush.rate"));
            std::vector<Point<float>> pts, o; double hv = 0;
            for (int x = 0; x <= (int) W; x += 2) { const double s = std::sin (x / W * MathConstants<double>::pi * 4); o.push_back ({ X0 + x, Y0 + H / 2 - (float) s * H * .36f }); if ((x / 2) % jmax (1, r) == 0) hv = std::round (s * q) / q; pts.push_back ({ X0 + x, Y0 + H / 2 - (float) hv * H * .36f }); }
            Path op; for (size_t i = 0; i < o.size(); ++i) { if (i) op.lineTo (o[i]); else op.startNewSubPath (o[i]); }
            g.setColour (Colours::white.withAlpha (.15f)); g.strokePath (op, PathStrokeType (1.f)); line (pts, false); break;
        }
        case wise::PHASER:
        {
            const double ph = ed.uiBeat / beats (ed, "phaser.rate") * MathConstants<double>::twoPi; const float dp = E ("phaser.depth"), fb = E ("phaser.fb"); const int fm = (int) std::lround (E ("phaser.mode"));
            std::vector<Point<float>> pts;
            if (fm)
                for (int x = 0; x <= (int) W; x += 2) { const double lf = x / W; const double dl = .3 + .25 * dp * std::sin (ph); const double m = .55 + .45 * std::cos (lf * 60 * dl * MathConstants<double>::pi) * (.4 + fb * .6);
                    pts.push_back ({ X0 + x, Y0 + H * .82f - jlimit (0.f, 1.f, (float) m) * H * .62f }); }
            else
            {   // the real frequency response of the phaser at this moment of the sweep (log axis 20 Hz … 20 kHz)
                const int N = 4 * (1 + (int) std::lround (E ("phaser.stages"))); const double oct = .25 + dp * 3.5, swp = .5 - .5 * std::cos (ph);
                const double fc = 700 * std::pow (2.0, oct * (2 * swp - 1)), t = std::tan (MathConstants<double>::pi * jmin (fc, 16000.0) / 48000), ac = (t - 1) / (t + 1), m = E ("phaser.mix") * .5;
                for (int x = 0; x <= (int) W; x += 2)
                {
                    const double f = 20 * std::pow (1000.0, x / W), w = MathConstants<double>::twoPi * f / 48000;
                    const std::complex<double> z1 = std::polar (1.0, -w), h1 = (ac + z1) / (1.0 + ac * z1); std::complex<double> P = 1; for (int k = 0; k < N; ++k) P *= h1;
                    const std::complex<double> Y = P / (1.0 - (double) fb * .8 * P), o = (1 - m) + m * Y;
                    const float db = (float) (20 * std::log10 (std::abs (o) + 1e-6));
                    pts.push_back ({ X0 + x, Y0 + H * .5f - jlimit (-H * .42f, H * .42f, db / 24.f * H * .42f) });
                }
            }
            line (pts, true); break;
        }
        case wise::REPEAT:
        {
            const float dc = E ("repeat.decay"); std::vector<float> v; for (int n = 0; n < 12; ++n) v.push_back (jmax (.05f, std::pow (1 - .6f * dc, (float) n)));
            const int rn = ed.eng.repN.load(); bars (v, rn > 0 && ed.act (wise::REPEAT) ? jmin (11, rn - 1) : -1, ed.act (wise::REPEAT) ? 1.f : .55f); break;
        }
        case wise::GLITCH:
        {
            const int n = 16; const float w = W / n; const double D = ed.eng.durA.load();
            const int hi = ed.act (wise::GLITCH) && ed.eng.glitchSlice && D > 0 ? (int) std::floor (ed.eng.loopLs.load() / D * n) : -1;
            const bool on = ed.act (wise::GLITCH);
            for (int i = 0; i < n; ++i) { g.setColour (i == hi ? Colours::white : c.withAlpha (std::sin (i * 7.3 + std::floor (now / 180)) > .4 ? .33f : .13f)); g.fillRect (X0 + i * w + 2, Y0 + H * .25f, w - 4, H * .5f); }
            (void) on; break;
        }
        case wise::REVERSE:
        {
            const double L = beats (ed, "reverse.len"), D = ed.eng.durA.load(), bs = 60.0 / ed.eng.origBpmA.load();
            const float w = L > 0 && D > 0 ? (float) jmin (1.0, L / (D / bs)) * W : W, y = Y0 + H / 2;
            g.setColour (c.withAlpha (.13f)); g.fillRect (X0 + W / 2 - w / 2, Y0 + H * .3f, w, H * .4f);
            g.setColour (c); g.drawLine (X0 + W / 2 + w / 2 - 8, y, X0 + W / 2 - w / 2 + 14, y, 2.f);
            Path t; t.addTriangle (X0 + W / 2 - w / 2 + 4, y, X0 + W / 2 - w / 2 + 18, y - 8, X0 + W / 2 - w / 2 + 18, y + 8); g.fillPath (t); break;
        }
        case wise::TAPE:
        {
            const double ts = beats (ed, "tape.time"), rl = E ("tape.release"), tot = ts + rl + 1;
            auto x = [&] (double b) { return X0 + (float) (b / tot) * W; }; auto yl = [&] (double v) { return Y0 + H * .82f - (float) v * H * .62f; };
            std::vector<Point<float>> pts { { X0, yl (1) }, { x (.5), yl (1) } };
            for (int k = 1; k <= 40; ++k) { const double u = k / 40.0; pts.push_back ({ x (.5 + u * ts), yl ((1 - u) * (1 - u)) }); }
            pts.push_back ({ x (.5 + ts + .25), yl (0) });
            for (int k = 1; k <= 20; ++k) { const double u = k / 20.0; pts.push_back ({ x (.75 + ts + u * jmax (.02, rl)), yl (u) }); }
            pts.push_back ({ X0 + W, yl (1) }); line (pts, true);
            const double u = ed.eng.tapeU.load(); if (u >= 0) { g.setColour (Colours::white); g.fillEllipse (x (.5 + u * ts) - 4, yl ((1 - u) * (1 - u)) - 4, 8, 8); }
            break;
        }
        case wise::DELAY:
        {
            const float tw = (float) (beats (ed, "echo.time") / 4) * W * .85f, fb = E ("echo.fb"), wd = E ("echo.width"); float a = 1;
            for (int i = 0; i * tw < W - 6 && i < 40; ++i) { const bool up = i % 2 == 0; const float h = a * H * .36f, xx = X0 + 8 + i * tw, k = i ? (.5f + wd * .5f) : 1.f;
                g.setColour ((i ? c : Colours::white).withAlpha (jmax (.15f, jmin (1.f, a)))); g.fillRect (xx, up ? Y0 + H / 2 - h * k : Y0 + H / 2, 3.f, h * k); if (i) a *= fb; else a = 1; }
            g.setColour (Colours::white.withAlpha (.15f)); g.fillRect (X0, Y0 + H / 2, W, 1.f); break;
        }
        case wise::VERB:
        {
            const double s = .4 + E ("verb.size") * 7.6, pre = E ("verb.pre") / 1000, tot = 9; std::vector<Point<float>> pts;
            for (int x = 0; x <= (int) W; x += 2) { const double t = x / W * tot; pts.push_back ({ X0 + x, Y0 + H * .85f - (float) (t < pre ? 0 : std::exp (-6.9 * (t - pre) / s)) * H * .65f }); }
            line (pts, true); g.setColour (Colours::black.withAlpha (E ("verb.damp") * .5f)); g.fillRect (X0, Y0, W, H * .4f); break;
        }
        case wise::CHAOS:
        {   // the 15 notes X can play (scale of the track), current note lit; wave and gate written above
            const int cur = jlimit (0, 14, (int) std::floor (E ("chaos.note") * 14.999f));
            const int wv = (int) std::lround (E ("chaos.wave")), gm = (int) std::lround (E ("chaos.gate"));
            const bool on = ed.act (wise::CHAOS); const float w = W / 15;
            for (int i = 0; i < 15; ++i)
            {
                const bool root = i % 7 == 0, hi = i == cur;
                const float h = H * (root ? .52f : .4f);
                g.setColour (hi ? (on ? Colours::white : c) : c.withAlpha (root ? .45f : .22f));
                g.fillRoundedRectangle (X0 + i * w + w * .18f, Y0 + H * .82f - h, w * .64f, h, 2.f);
                if (root || hi) { g.setColour (Colours::white.withAlpha (hi ? .9f : .4f)); g.setFont (look::text (px (10.f)));
                    const int m = model::chaosMidi ((i + .5) / 15.0); g.drawText (String (model::keyNameM (m)) + String (m / 12 - 1), Rectangle<float> (X0 + i * w - 6, Y0 + H * .84f, w + 12, 14), Justification::centred); }
            }
            const auto& dw = wise::paramDefs()[(size_t) wise::pid ("chaos.wave")]; const auto& dg = wise::paramDefs()[(size_t) wise::pid ("chaos.gate")];
            g.setColour (Colours::white.withAlpha (.45f)); g.setFont (look::text (px (11.f)));
            g.drawText (String (dw.choices[(size_t) wv].c_str()) + U ("  \xc2\xb7  ") + String (dg.choices[(size_t) gm].c_str()) + U ("  \xc2\xb7  ") + String (model::keyNameM (model::gTonic)) + (model::gMinor ? " MOLL" : " DUR"),
                        Rectangle<float> (X0 + 12, Y0 + 8, W - 24, 16), Justification::centredRight);
            break;
        }
        case wise::RISER:
        {   // the build-up ramp: noise level rising over the chosen length, current position marked
            const int ln = (int) std::lround (E ("riser.len")); const float sw = E ("riser.sweep"); const bool on = ed.act (wise::RISER);
            std::vector<Point<float>> pts;
            for (int x = 0; x <= (int) W; x += 3) { const float u = x / W; pts.push_back ({ X0 + x, Y0 + H * .85f - std::pow (u, 1.4f) * H * .65f }); }
            line (pts, true);
            const float u = ln == 0 ? sw : (on ? jlimit (0.f, 1.f, (float) ((WiseEditor::nowMs() - ed.riserT0) / 1000.0 * ed.eng.bpmA.load() / 60.0 / (ln == 1 ? 8 : ln == 2 ? 16 : ln == 3 ? 32 : 64))) : sw);
            if (on || ln == 0) { g.setColour (Colours::white); g.fillEllipse (X0 + u * W - 4, Y0 + H * .85f - std::pow (u, 1.4f) * H * .65f - 4, 8, 8); }
            const float nz = (float) (on ? .6 : .2); Random rnd ((int64) (WiseEditor::nowMs() / 60));
            for (int i = 0; i < 60; ++i) { const float x = X0 + rnd.nextFloat() * W, y = Y0 + rnd.nextFloat() * H; g.setColour (c.withAlpha (nz * .25f * rnd.nextFloat())); g.fillRect (x, y, 1.5f, 1.5f); }
            break;
        }
        case wise::PUMP:
        {   // gain curve over 4 steps with the play position
            const float dp = E ("pump.depth"), sh = E ("pump.shape"); const double rb = beats (ed, "pump.rate");
            std::vector<Point<float>> pts; const double rel = .08 + sh * .85;
            for (int x = 0; x <= (int) W; x += 2) { const double ph = std::fmod (x / W * 4, 1.0); const double t = ph < rel ? ph / rel : 1.0; const float gv = (float) (1 - dp * std::pow (1 - t, 2.2)); pts.push_back ({ X0 + x, Y0 + H * .85f - gv * H * .65f }); }
            line (pts, true);
            if (ed.act (wise::PUMP)) { const double pos = std::fmod (ed.uiBeat / rb, 4.0) / 4.0; g.setColour (Colours::white.withAlpha (.8f)); g.fillRect (X0 + (float) pos * W, Y0 + 8, 1.5f, H - 16); }
            break;
        }
        case wise::BACKSPIN:
        {   // platter speed over the spin: forward at the top, backwards below the line, the dot runs with it
            const double R = E ("backspin.speed"), ex = .45 + (1 - E ("backspin.drag")) * 1.6, a = .07; const float mid = Y0 + H * .38f, sc = H * .5f / 6.f;
            g.setColour (Colours::white.withAlpha (.14f)); g.fillRect (X0 + 6, mid, W - 12, 1.f);
            auto spd = [&] (double x) { if (x < a) { const double u = .5 - .5 * std::cos (MathConstants<double>::pi * x / a); return 1 - u - R * u; } return -R * std::pow (1 - (x - a) / (1 - a), ex); };
            std::vector<Point<float>> pts; for (int x = 0; x <= (int) W - 12; x += 2) pts.push_back ({ X0 + 6 + x, mid - (float) spd (x / (W - 12)) * sc });
            line (pts, false);
            const float pr = ed.eng.bsProgA.load();
            if (pr >= 0) { const float px2 = X0 + 6 + pr * (W - 12); g.setColour (Colours::white); g.fillEllipse (px2 - 4, mid - (float) spd (pr) * sc - 4, 8, 8); }
            g.setFont (look::text (px (12.f))); g.setColour (Colours::white.withAlpha (.5f));
            g.drawText (String::fromUTF8 (std::lround (E ("backspin.drop")) == 0 ? "DROP AUTO \xc2\xb7 zur\xc3\xbc" "ck auf der n\xc3\xa4" "chsten Eins" : "DROP HOLD \xc2\xb7 zur\xc3\xbc" "ck beim Loslassen"), Rectangle<float> (X0 + 10, Y0 + H - 22, W - 20, 16), Justification::centredLeft);
            break;
        }
        case wise::DUCK:
        {   // live gain-reduction history (scrolls right to left), depth line and the current reduction
            const float gr = ed.eng.duckGrA.load(); const double tn = WiseEditor::nowMs();
            if (tn - duckT > 30) { duckT = tn; duckHist[(size_t) duckHi] = gr; duckHi = (duckHi + 1) % (int) duckHist.size(); }
            const float top = Y0 + 22, rng = H - 36; auto yOf = [&] (float db) { return top + jlimit (0.f, 1.f, -db / 34.f) * rng; };
            g.setColour (Colours::white.withAlpha (.08f));
            for (int d : { 0, -6, -12, -24 }) g.fillRect (X0 + 6, yOf ((float) d), W - 12, 1.f);
            const float dl = -32 * E ("duck.depth"); g.setColour (c.withAlpha (.35f)); for (float x = X0 + 6; x < X0 + W - 6; x += 8) g.fillRect (x, yOf (dl), 4.f, 1.f);
            std::vector<Point<float>> pts; const int n = (int) duckHist.size();
            for (int i = 0; i < n; ++i) pts.push_back ({ X0 + 6 + (W - 12) * i / (float) (n - 1), yOf (duckHist[(size_t) ((duckHi + i) % n)]) });
            Path p; p.startNewSubPath (pts.front().x, top); for (auto& q : pts) p.lineTo (q); p.lineTo (pts.back().x, top); p.closeSubPath();
            g.setGradientFill (ColourGradient (c.withAlpha (.05f), 0, top, c.withAlpha (.4f), 0, top + rng, false)); g.fillPath (p);
            line (pts, false);
            const bool talk = ed.eng.duckTalkA.load(); g.setFont (look::mono (px (11.f)));
            g.setColour (Colours::white.withAlpha (.55f)); g.drawText (talk ? "TALKOVER" : "KICK", Rectangle<float> (X0 + 10, Y0 + 4, 120, 16), Justification::centredLeft);
            g.setColour (gr < -1 ? Colours::white : Colours::white.withAlpha (.4f)); g.drawText (String (gr, 1) + " dB", Rectangle<float> (X0 + W - 110, Y0 + 4, 100, 16), Justification::centredRight);
            if (talk && ed.eng.duckVoiceA.load()) { g.setColour (c); g.fillEllipse (X0 + 84, Y0 + 9, 6, 6); }
            break;
        }
        case wise::FREEZE:
        {
            const float sp = E ("freeze.spread"), sz = E ("freeze.size") / 400; const bool on = ed.act (wise::FREEZE);
            for (int i = 0; i < 26; ++i) { const double r = std::sin (i * 91.7 + std::floor (now / (on ? 90 : 600)) * 1.3) * .5 + .5;
                const float x = X0 + W * (1 - sp) * (.5f + .4f * (i / 26.f)) + (float) r * W * sp * .9f, y = Y0 + H * (.25f + ((i * 37) % 50) / 100.f), w = jmax (4.f, sz * W * .35f);
                g.setColour (c.withAlpha (on ? .4f : .13f)); g.fillEllipse (x - w / 2, y - 4, w, 8); }
            break;
        }
        default: break;
    }
}
void EditPanel::gateAt (Point<float> p)
{
    if (ed.sel != wise::GATE || ! rDisp.contains (p)) return;
    const int i = jlimit (0, 15, (int) std::floor ((p.x - rDisp.getX()) / rDisp.getWidth() * 16));
    const float y = jlimit (0.f, 1.f, 1 - (p.y - rDisp.getY() - 18) / (rDisp.getHeight() - 28));
    ed.lv[i] = y < .08f ? 0.f : std::round (y * 20) / 20; ed.pushLevels(); repaint();
}
void EditPanel::mouseDown (const MouseEvent& e)
{
    if (rOn.contains (e.position))
    {
        if (ed.act (ed.sel)) { if (ed.mot.on && ed.mot.id == ed.sel) ed.stopMotion(); ed.setOn (ed.sel, false); }
        else ed.setOn (ed.sel, true);
        return;
    }
    gateAt (e.position);
}
void EditPanel::mouseDrag (const MouseEvent& e) { gateAt (e.position); }

//==============================================================================  MIC panel
MicPanel::MicPanel (WiseEditor& e) : ed (e)
{
    for (auto id : { "vox.retune", "vox.amount", "vox.formant", "vox.oct", "vox.harm", "vox.mix", "vox.gain", "vox.gate" })
    {
        auto k = std::make_unique<Knob> (ed, wise::pid (id), String(), true);
        addAndMakeVisible (*k); knobs.push_back (std::move (k));
    }
}
void MicPanel::layoutChips()
{
    const float R = (float) getWidth() - 14; float y = rGraph.getBottom() + 12;
    auto row = [&] (const StringArray& items, std::vector<Rectangle<float>>& out) {
        out.clear(); float x = 60;
        for (auto& s : items) { const float w = look::strW (look::bold (px (10.5f)), s) + 8; if (x + w > R) { x = 60; y += 28; } out.push_back ({ x, y, w, 24 }); x += w + 3; }
        y += 34;
    };
    StringArray sty; for (auto& s : wise::voxStyles()) sty.add (s.name);
    StringArray keys { "AUTO" }; for (int i = 0; i < 12; ++i) keys.add (model::keyName (i));
    StringArray sc; for (auto& s : wise::voxScales()) sc.add (s.name);
    row (sty, rSty); row (keys, rKey); row (sc, rSc);
}
void MicPanel::resized()
{
    const float W = (float) getWidth();
    rClose = { W - 44, 22, 28, 28 }; rTune = { W - 112, 20, 62, 32 }; rIn = { W - 236, 20, 118, 32 };
    rGraph = { 15, 82, W - 30, 128 };
    layoutChips();
    const float y = (rSc.empty() ? 330 : rSc.back().getBottom()) + 16, cw = (W - 30) / 8;
    for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds ((int) (15 + i * cw), (int) y, (int) cw, 80);
}
void MicPanel::paint (Graphics& g)
{
    look::panel (g, getLocalBounds().toFloat());
    g.setColour (look::ac); g.setFont (look::mono (px (24.f))); g.drawText ("mic", Rectangle<float> (18, 14, 120, 38), Justification::centredLeft);
    g.setColour (ed.micStatus.startsWith ("!") ? Colour (0xffff8a8a) : look::dim); g.setFont (look::text (px (13.f)));
    g.drawText (ed.micStatus.startsWith ("!") ? ed.micStatus.substring (1) : ed.micStatus, Rectangle<float> (18, 52, (float) getWidth() - 36, 20), Justification::centredLeft);
    const int mode = ed.proc.micMode();
    look::seg (g, rIn, { "MIC", "TEST" }, mode == 1 ? 0 : mode == 2 ? 1 : -1);
    look::pill (g, rTune, "TUNE", ed.eng.micTune);
    g.setColour (look::dim); g.drawLine (rClose.getX() + 9, rClose.getY() + 9, rClose.getRight() - 9, rClose.getBottom() - 9, 1.6f); g.drawLine (rClose.getRight() - 9, rClose.getY() + 9, rClose.getX() + 9, rClose.getBottom() - 9, 1.6f);
    // pitch graph
    auto r = rGraph; g.setColour (Colour (0xff05070a)); g.fillRoundedRectangle (r, 10.f); g.setColour (look::ln); g.drawRoundedRectangle (r.reduced (.5f), 10.f, 1.f);
    auto& vx = ed.eng.vox; const int hw = vx.histW.load (std::memory_order_acquire); const int span = jmin (wise::Vox::HN - 1, (int) (5.0 * ed.eng.sampleRate() / 512));
    std::vector<float> vv; for (int i = jmax (0, hw - span); i < hw; ++i) { const auto& h = vx.hist[(size_t) (i % wise::Vox::HN)]; if (h.v) vv.push_back (h.mi); }
    float lo = 48, hi = 72; if (! vv.empty()) { std::sort (vv.begin(), vv.end()); lo = std::round (vv[vv.size() / 2]) - 10; hi = lo + 20; }
    int key = ed.eng.micKey.load(); if (key < 0) { const double vs = ed.eng.syncA ? 0 : 12 * std::log2 (ed.eng.trA.load()); key = ((jmax (0, ed.proc.info.tonic) + (int) std::lround (ed.eng.keyShiftA + vs)) % 12 + 12) % 12; }
    const auto& sc = wise::voxScales()[(size_t) ed.eng.micScale.load()].st;
    auto yy = [&] (float m) { return r.getBottom() - 10 - (m - lo) / (hi - lo) * (r.getHeight() - 20); };
    const float gx0 = r.getX() + 36;
    g.setFont (look::text (px (10.f)));
    float lastLabel = 1e9f;
    for (int n = (int) std::ceil (lo); n <= (int) hi; ++n)
    {
        const int pc = ((n % 12) + 12) % 12; const bool ins = std::find (sc.begin(), sc.end(), (pc - key + 12) % 12) != sc.end();
        g.setColour (pc == key ? look::ac.withAlpha (.38f) : ins ? Colours::white.withAlpha (.12f) : Colours::white.withAlpha (.03f)); g.fillRect (gx0, yy ((float) n), r.getRight() - gx0 - 6, 1.f);
        if (ins && (pc == key || lastLabel - yy ((float) n) >= 11)) { lastLabel = yy ((float) n); g.setColour (pc == key ? look::ac : Colours::white.withAlpha (.38f)); g.drawText (String (model::keyName (pc)) + String (n / 12 - 1), Rectangle<float> (r.getX() + 6, yy ((float) n) - 6, 30, 12), Justification::left); }
    }
    auto trace = [&] (bool out, Colour col, float lw) {
        Path p; bool pen = false;
        for (int i = jmax (0, hw - span); i < hw; ++i)
        {
            const auto& h = vx.hist[(size_t) (i % wise::Vox::HN)]; const float x = gx0 + (1 - (float) (hw - i) / span) * (r.getRight() - gx0 - 6);
            if (! h.v) { pen = false; continue; }
            const float y = jlimit (r.getY() + 2, r.getBottom() - 2, yy (out ? h.mo : h.mi));
            if (pen) p.lineTo (x, y); else p.startNewSubPath (x, y); pen = true;
        }
        if (out) look::glowPath (g, p, col, lw, 10.f); else { g.setColour (col); g.strokePath (p, PathStrokeType (lw)); }
    };
    if (mode != 0) { trace (false, Colours::white.withAlpha (.35f), 1.4f); trace (true, look::ac, 2.f); }
    else { g.setColour (Colours::white.withAlpha (.45f)); g.setFont (look::text (px (13.f))); g.drawText (U ("MIC ist aus \xc2\xb7 MIC oder TEST w\xc3\xa4hlen"), r.reduced (40, 0), Justification::centredLeft); }
    // chip rows
    auto chips = [&] (const char* label, float y, const std::vector<Rectangle<float>>& rs, const StringArray& items, int on) {
        g.setColour (look::dim); g.setFont (look::bold (px (10.f))); g.drawText (label, Rectangle<float> (16, rs.empty() ? y : rs.front().getY(), 56, 24), Justification::centredLeft);
        for (size_t i = 0; i < rs.size(); ++i)
        {
            const bool o = (int) i == on; auto rr = rs[i];
            if (o) { g.setColour (look::ac.withAlpha (.25f)); g.fillRoundedRectangle (rr.expanded (2), 7.f); g.setColour (look::ac); g.fillRoundedRectangle (rr, 6.f); }
            else { g.setColour (Colour (0x40000000)); g.fillRoundedRectangle (rr, 6.f); g.setColour (look::ln2); g.drawRoundedRectangle (rr.reduced (.5f), 6.f, 1.f); }
            g.setColour (o ? look::ink05 : Colour (0xffc8d0d6)); g.setFont (look::bold (px (10.5f))); g.drawText (items[(int) i], rr, Justification::centred);
        }
    };
    StringArray sty; for (auto& s : wise::voxStyles()) sty.add (s.name);
    StringArray keys { "AUTO" }; for (int i = 0; i < 12; ++i) keys.add (model::keyName (i));
    StringArray scl; for (auto& s : wise::voxScales()) scl.add (s.name);
    chips ("STIL", 226, rSty, sty, ed.micStyle);
    chips ("KEY", 260, rKey, keys, ed.eng.micKey.load() + 1);
    chips ("SKALA", 294, rSc, scl, ed.eng.micScale.load());
}
void MicPanel::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    if (rClose.contains (p)) { ed.openMic (false); return; }
    if (rTune.contains (p)) { ed.eng.micTune = ! ed.eng.micTune; repaint(); return; }
    if (rIn.contains (p))
    {
        auto rs = look::segRects (rIn, { "MIC", "TEST" }, px (13.f)); const int m = rs[1].contains (p) ? 2 : 1;
        if (ed.proc.micMode() == m) { ed.proc.setMic (0); ed.micStatus = "aus"; } else ed.micStart (m);
        repaint(); return;
    }
    for (size_t i = 0; i < rSty.size(); ++i) if (rSty[i].contains (p))
    {
        ed.micStyle = (int) i; const auto& s = wise::voxStyles()[i];
        ed.set (wise::pid ("vox.retune"), s.retune); ed.set (wise::pid ("vox.amount"), s.amount); ed.set (wise::pid ("vox.formant"), s.formant);
        ed.set (wise::pid ("vox.oct"), s.oct); ed.set (wise::pid ("vox.harm"), s.harm); repaint(); return;
    }
    for (size_t i = 0; i < rKey.size(); ++i) if (rKey[i].contains (p)) { ed.eng.micKey = (int) i - 1; if (ed.proc.micMode() == 2) ed.proc.rebuildTestVoice(); repaint(); return; }
    for (size_t i = 0; i < rSc.size(); ++i) if (rSc[i].contains (p)) { ed.eng.micScale = (int) i; repaint(); return; }
}

//==============================================================================  Chain
void ChainBar::paint (Graphics& g)
{
    look::panel (g, getLocalBounds().toFloat(), 14.f);
    nodes.clear();
    struct Item { const char* label; std::vector<int> ids; };
    const std::vector<Item> chain { { "DECK", { wise::REPEAT, wise::GLITCH, wise::REVERSE, wise::TAPE, wise::BACKSPIN } }, { "", { wise::CHAOS } }, { "", { wise::FILTER } }, { "", { wise::FREEZE } },
                                    { "", { wise::DUCK } }, { "", { wise::CRUSH } }, { "", { wise::PHASER } }, { "", { wise::GATE } }, { "", { wise::RISER } }, { "SEND", { wise::DELAY, wise::VERB } }, { "", { wise::PUMP } } };
    const float cy = getHeight() / 2.f; const auto f = look::mono (px (11.f));
    auto nodeW = [&] (int id) { return look::strW (f, String (model::fx()[(size_t) id].name).toLowerCase()) + 22; };
    float total = 0; for (auto& it : chain) { for (int id : it.ids) total += nodeW (id) + 4; if (it.ids.size() > 1) total += 10; }
    const float ioW = 28, avail = getWidth() - 28 - ioW * 2, lineW = (avail - total) / (chain.size() + 1);
    float x = 14;
    const bool go = ed.eng.playingA; const double t = WiseEditor::nowMs() / 1000.0;
    auto lineSeg = [&] (float x0, float x1) {
        g.setColour (Colours::white.withAlpha (.14f)); g.fillRect (x0 + 6, cy, x1 - x0 - 12, 1.f);
        if (go) { const float ph = (float) std::fmod (t * .8, 1.0); g.setColour (look::ac.withAlpha (.6f)); g.fillRect (x0 + 6 + ph * (x1 - x0 - 16), cy - .5f, 4.f, 2.f); }
    };
    g.setColour (look::fa); g.setFont (look::mono (px (11.f))); g.drawText ("in", Rectangle<float> (x, cy - 10, ioW, 20), Justification::centred); x += ioW;
    for (auto& it : chain)
    {
        lineSeg (x, x + lineW); x += lineW;
        const float gx = x;
        if (it.ids.size() > 1) x += 5;
        for (int id : it.ids)
        {
            const float w = nodeW (id); Rectangle<float> r (x, cy - 19, w, 38); nodes.push_back ({ id, r });
            const bool a = ed.act (id), sel = ed.sel == id;
            g.setColour (a ? look::ac.withAlpha (.12f) : Colour (0x30000000)); g.fillRoundedRectangle (r, 9.f);
            g.setColour (sel ? Colours::white.withAlpha (.6f) : a ? look::ac : look::ln2); g.drawRoundedRectangle (r.reduced (.5f), 9.f, sel || a ? 1.3f : 1.f);
            g.setColour (a ? look::ac : look::dim); g.setFont (f); g.drawText (String (model::fx()[(size_t) id].name).toLowerCase(), r, Justification::centred);
            x += w + 4;
        }
        if (it.ids.size() > 1)
        {
            x += 5; Rectangle<float> gr (gx, cy - 24, x - gx - 4, 48); Path p; p.addRoundedRectangle (gr, 12.f);
            const float dl[] = { 3, 3 }; PathStrokeType (1.f).createDashedStroke (p, p, dl, 2); g.setColour (Colours::white.withAlpha (.12f)); g.fillPath (p);
        }
    }
    lineSeg (x, x + lineW); x += lineW;
    g.setColour (look::fa); g.setFont (look::mono (px (11.f))); g.drawText ("out", Rectangle<float> (x, cy - 10, ioW + 6, 20), Justification::centred);
}
void ChainBar::mouseDown (const MouseEvent& e) { for (auto& [id, r] : nodes) if (r.contains (e.position)) { ed.select (id); return; } }

//==============================================================================  WiseEditor
WiseEditor::WiseEditor (WiseProcessor& p)
    : AudioProcessorEditor (p), proc (p), eng (p.engine), header (*this), xy (*this), pads (*this), edit (*this), mic (*this), chain (*this)
{
    const auto& d = wise::paramDefs();
    S.resize (d.size()); for (size_t i = 0; i < d.size(); ++i) S[i] = eng.param ((int) i);
    for (int i = 0; i < 16; ++i) lv[i] = eng.lv[(size_t) i];
    presets = model::factoryPresets();
    {   // user presets stored with the app
        auto up = proc.uiState.getChildWithName ("USERPRESETS");
        for (auto c : up)
        {
            model::Preset pr; pr.name = c["name"].toString(); pr.user = true;
            for (int i = 0; i < c.getNumProperties(); ++i) { const auto nm = c.getPropertyName (i).toString(); if (nm.startsWith ("p_")) pr.s.push_back ({ nm.substring (2).replaceCharacter ('_', '.').toStdString(), (float) c[c.getPropertyName (i)] }); }
            for (auto& t : StringArray::fromTokens (c["on"].toString(), ",", "")) if (t.isNotEmpty()) pr.on.push_back (t.toStdString());
            for (auto& t : StringArray::fromTokens (c["lv"].toString(), ",", "")) if (t.isNotEmpty()) pr.lv.push_back (t.getFloatValue());
            presets.push_back (pr);
        }
    }
    addAndMakeVisible (content);
    for (Component* c : { (Component*) &header, (Component*) &xy, (Component*) &pads, (Component*) &edit, (Component*) &mic, (Component*) &chain }) content.addAndMakeVisible (c);
    mic.setVisible (false);
    content.setBounds (0, 0, DW, DH);
    header.setBounds (42, 22, 1356, 178);
    xy.setBounds (42, 212, 441, 486);
    pads.setBounds (495, 212, 432, 486);
    edit.setBounds (939, 212, 459, 486);
    mic.setBounds (939, 212, 459, 486);
    chain.setBounds (42, 710, 1356, 66);
    select (wise::FILTER);
    micStatus = "aus";
    recMp3 = (bool) proc.uiState.getProperty ("recMp3", false);
    // menus in the WISE FX colours
    auto& lf = getLookAndFeel();
    lf.setColour (PopupMenu::backgroundColourId, Colour (0xff101317));
    lf.setColour (PopupMenu::textColourId, look::ink);
    lf.setColour (PopupMenu::headerTextColourId, look::dim);
    lf.setColour (PopupMenu::highlightedBackgroundColourId, look::ac.withAlpha (.18f));
    lf.setColour (PopupMenu::highlightedTextColourId, look::ac);

    proc.onTrackChanged = [this] { header.overviewW = 0; userBpm = proc.info.bpm; vsSemis = 0; repaint(); };
    if (proc.pluginMode) userBpm = eng.bpmA.load() > 0 ? eng.bpmA.load() : 120.0;
    else if (proc.currentSource() == nullptr && ! proc.loading) proc.loadTemplateTrack();
    else userBpm = proc.info.bpm;

    setWantsKeyboardFocus (true);
   #if ! (JUCE_IOS || JUCE_ANDROID)
    setResizable (true, true);
    setResizeLimits ((int) (DW * .35), (int) (DH * .35), DW * 2, DH * 2);   // freely scalable, down to about a third
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) DW / DH);
   #endif
    setSize (1280, (int) std::round (1280.0 * DH / DW));
    startTimerHz (60);
}

WiseEditor::~WiseEditor() { proc.onTrackChanged = nullptr; }

void WiseEditor::paint (Graphics& g)
{
    // static background (gradient glow) is rendered once per size into an image
    if (bgCache.getWidth() != getWidth() || bgCache.getHeight() != getHeight())
    {
        bgCache = Image (Image::RGB, jmax (1, getWidth()), jmax (1, getHeight()), false);
        Graphics bg (bgCache); bg.fillAll (look::bg); bg.addTransform (canvasTransform());
        ColourGradient a (look::ac.withAlpha (.08f), DW * .1f, -DH * .15f, look::ac.withAlpha (0.f), DW * .1f + 700, -DH * .15f + 300, true);
        bg.setGradientFill (a); bg.fillRect (-DW, -DH, DW * 3, DH * 3);
    }
    g.drawImageAt (bgCache, 0, 0);
    g.addTransform (canvasTransform());
    if (compact) return;
    // footer hints
    g.setFont (look::text (px (12.f))); g.setColour (look::dim);
    g.drawText (U ("Pads 1\xe2\x80\x93" "4 \xc2\xb7 Q\xe2\x80\x93R \xc2\xb7 A\xe2\x80\x93" "F \xc2\xb7 Y\xe2\x80\x93V  \xc2\xb7  T Tap  \xc2\xb7  ") + (proc.pluginMode ? String() : U ("Leertaste Start/Stop  \xc2\xb7  ")) + U ("Regler: ziehen, Shift fein, Doppelklick Reset, Wert anklicken zum Eintippen  \xc2\xb7  BPM: ziehen oder scrollen  \xc2\xb7  XY-Doppelklick = Start"),
                Rectangle<float> (47, 788, 1080, 22), Justification::centredLeft);
    g.drawText (proc.pluginMode ? U ("VST3 \xc2\xb7 Live-Eingang \xc2\xb7 WISE FX 1.0") : U ("Datei hierher ziehen \xc2\xb7 WISE FX 1.0"), Rectangle<float> (1130, 788, 263, 22), Justification::centredRight);
}

AffineTransform WiseEditor::canvasTransform() const
{
    // Desktop/iPad: full layout. Phones in landscape (very wide screens): compact layout without chain bar and footer.
    auto area = getLocalBounds();
   #if JUCE_IOS || JUCE_ANDROID
    if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())) area = d->safeAreaInsets.subtractedFrom (area);
   #endif
    const float ch = compact ? (float) DHC : (float) DH;
    const float sc = jmin (area.getWidth() / (float) DW, area.getHeight() / ch);
    return AffineTransform::scale (sc).translated (area.getX() + (area.getWidth() - DW * sc) / 2, area.getY() + (area.getHeight() - ch * sc) / 2);
}

void WiseEditor::resized()
{
    compact = getHeight() > 0 && getWidth() / (float) getHeight() > 1.95f;
    chain.setVisible (! compact);
    content.setTransform (canvasTransform());
}

void WiseEditor::tick()
{
    const double now = nowMs();
    {   // CHAOS note names follow the key of the track (detected key + KEY shift + varispeed)
        const double vs = eng.syncA ? 0 : 12 * std::log2 (jmax (1e-6, eng.trA.load()));
        model::gTonic = ((jmax (0, proc.info.tonic) + (int) std::lround (eng.keyShiftA + vs)) % 12 + 12) % 12;
        model::gMinor = proc.info.minor; model::gChaosOct = (int) std::lround (E (wise::pid ("chaos.oct")));
    }
    {   // musical clock: follows the audio thread but advances smoothly between audio blocks
        const double bpm = jmax (1.0, eng.bpmA.load());
        double target;
        if (eng.playingA)
        {
            const double b = eng.beatA.load(); if (b != beatVal) { beatVal = b; beatT = now; }
            target = beatVal + (now - beatT) / 1000.0 * bpm / 60.0;
        }
        else target = now / 1000.0 * bpm / 60.0;          // stopped: free running like the web version
        if (! beatInit || std::abs (target - beatSm) > .25) { beatSm = target; beatInit = true; }
        else beatSm += (now - beatSmT) / 1000.0 * bpm / 60.0 + (target - beatSm - (now - beatSmT) / 1000.0 * bpm / 60.0) * .2;
        beatSmT = now; uiBeat = beatSm;
    }
    if (eng.playingA)
    {   // 1024-point spectrum for the XY pad (byte-scaled like getByteFrequencyData: -100..-30 dB)
        if (xyFft.n != 1024) xyFft.init (1024);
        std::vector<double> re (1024), im (1024, 0.0); const int w = eng.scW.load(), N = wise::Engine::SCOPE;
        for (int i = 0; i < 1024; ++i) { const int j = (w - 1024 + i + N) & (N - 1); re[(size_t) i] = (eng.scL[(size_t) j] + eng.scR[(size_t) j]) * .5 * (.5 - .5 * std::cos (MathConstants<double>::twoPi * i / 1023)); }
        xyFft.run (re.data(), im.data(), false);
        if (xySpec.size() != 49) xySpec.assign (49, 0.f);
        for (int i = 0; i <= 48; ++i)
        {
            const int f = jmin (511, (int) std::floor (std::pow (512 * .7, i / 48.0)));
            const double mag = std::sqrt (re[(size_t) f] * re[(size_t) f] + im[(size_t) f] * im[(size_t) f]) / 1024, db = 20 * std::log10 (mag + 1e-12);
            const float v = (float) jlimit (0.0, 1.0, (db + 100) / 70); xySpec[(size_t) i] = .82f * xySpec[(size_t) i] + .18f * v;
        }
    }
    header.updateScope();
    // never leave a pad hanging: release keys that are no longer held (e.g. focus went to another window)
    for (auto it = keysDown.begin(); it != keysDown.end();)
    {
        if (! KeyPress::isKeyCurrentlyDown (*it) || ! hasKeyboardFocus (true))
        {
            const juce_wchar c = CharacterFunctions::toLowerCase ((juce_wchar) *it);
            for (int f = 0; f < wise::NUM_FX; ++f) if (model::fx()[(size_t) f].key == (char) c) padUp (f);
            it = keysDown.erase (it);
        }
        else ++it;
    }
    motTick (now);
    trail.erase (std::remove_if (trail.begin(), trail.end(), [now] (auto& p) { return now - p.t > 650; }), trail.end());
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [now] (auto& p) { return now - p.t > 700; }), ripples.end());
    // repaint only what changed (keeps the message thread free for mouse and keyboard)
    const bool playing = eng.playingA;
    String fxSig; for (int f = 0; f < wise::NUM_FX; ++f) fxSig << (int) eng.onA[f] << eng.heldA[f].load() << eng.pendingA[f].load();
    String valSig; for (size_t k = 0; k < S.size(); ++k) valSig << String (E ((int) k), 3) << ",";
    bool sh = false; const String hdrSig = keyLabel (sh) + String (eng.bpmA.load(), 1) + (eng.syncA ? "s" : "") + String (proc.micMode()) + (playing ? "p" : "")
                                         + String (pi) + (header.eqMode ? "e" : "") + (micOpen ? "m" : "") + String ((int) (Time::getMillisecondCounter() - header.tapFlash < 90))
                                         + proc.status + proc.audioError + String ((int) (proc.recorder.seconds() * 2)) + (recSaving ? "S" : "") + (recMp3 ? "3" : "") + (proc.recorder.isRecording() ? "R" : "") + String ((int) eng.hostTempoA) + String (proc.info.kind == WiseProcessor::SourceKind::Track ? 1 : 0);
    const String sig = fxSig + "|" + valSig + "|" + String (sel) + String ((int) xyMode);
    if (hdrSig != lastHdrSig) { lastHdrSig = hdrSig; header.repaint(); }
    else
    {
        header.repaint (header.rWave.getSmallestIntegerContainer().expanded (2));
        header.repaint (header.rScope.getSmallestIntegerContainer().expanded (2));
        if (proc.micMode() != 0 || proc.pluginMode) { header.repaint (header.rMic.getSmallestIntegerContainer().expanded (6)); header.repaint (header.rSrc.getSmallestIntegerContainer().expanded (4)); }
    }
    const bool changed = sig != lastSig; lastSig = sig;
    ++frame;
    const bool touching = xyDown || mot.on || ! trail.empty() || ! ripples.empty() || (xyHintT > 0 && now - xyHintT < 1600);
    if (changed || touching || (playing && frame % 2 == 0)) xy.repaint();   // idle animation at 30 fps
    if (changed) { pads.repaint(); for (auto& k : edit.knobs) k->repaint(); header.mix.repaint(); header.out.repaint(); }
    if (changed || (playing && ++chainTick % 4 == 0)) chain.repaint();
    if (edit.isVisible())
    {
        if (changed) edit.repaint();
        else if (frame % 2 == 0) edit.repaint (edit.rDisp.getSmallestIntegerContainer().expanded (2));   // animated displays, 30 fps
    }
    if (mic.isVisible()) mic.repaint();
}

void WiseEditor::set (int k, float v)
{
    const auto& d = wise::paramDefs()[(size_t) k];
    v = jlimit (d.min, d.max, v); if (d.step) v = std::round (v);
    if (! std::isfinite (v) || S[(size_t) k] == v) return;
    S[(size_t) k] = v; push (k);
}

void WiseEditor::select (int fx)
{
    if (micOpen) openMic (false);
    if (sel != fx) stopMotion();
    sel = fx; edit.rebuild();
    xyHint = "Ber" + U ("\xc3\xbc") + "hren = " + String (model::fx()[(size_t) fx].name) + U (" spielen \xc2\xb7 Doppelklick = Start"); xyHintT = 0;
}

void WiseEditor::padDown (int fx)
{
    select (fx);
    if (fx == wise::RISER && ! eng.activeUI (fx)) riserT0 = nowMs();
    if (mot.on && mot.id == fx) stopMotion();                       // a pad always wins over a running XY motion
    // "was on" must include a latch that is still waiting for the next 1/16 (fast double taps)
    const bool was = eng.pendingA[fx] > 0 && wantOn[fx] >= 0 ? wantOn[fx] == 1 : eng.onA[fx].load();
    downs[fx] = { nowMs(), was };
    if (! eng.playingA) play();
    eng.padEvent (fx, 1, -1, true);
}
void WiseEditor::padUp (int fx)
{
    auto it = downs.find (fx); if (it == downs.end()) return;
    const bool tapped = nowMs() - it->second.first < 260, was = it->second.second; downs.erase (it);
    if (tapped) wantOn[fx] = was ? 0 : 1;
    eng.padEvent (fx, -1, tapped ? (was ? 0 : 1) : -1, true);
}

void WiseEditor::setBpm (double v, bool)
{
    if (! (v > 0)) v = userBpm;
    v = jlimit (60.0, 200.0, std::round (v * 10) / 10);
    vsSemis = 0; userBpm = v; eng.setBpm (v);
    if (proc.micMode() == 2) proc.rebuildTestVoice();
}
void WiseEditor::keyStep (int d)
{
    if (eng.syncA || proc.pluginMode) { setKS (eng.keyShiftA + d); return; }
    // SYNC off = varispeed like a turntable: each step changes pitch AND tempo by exactly one semitone
    if (vsSemis == 0) vsBase = userBpm;
    vsSemis = jlimit (-12, 12, vsSemis + d);
    userBpm = vsBase * std::pow (2.0, vsSemis / 12.0);
    eng.setBpm (userBpm);
    if (proc.micMode() == 2) proc.rebuildTestVoice();
}
void WiseEditor::tap()
{
    const double n = nowMs();
    if (! taps.empty() && n - taps.back() > 2000) taps.clear();
    taps.push_back (n); if (taps.size() > 8) taps.erase (taps.begin());
    if (taps.size() >= 3) setBpm (60000.0 / ((taps.back() - taps.front()) / (taps.size() - 1)));
}
String WiseEditor::keyLabel (bool& shifted) const
{
    shifted = false;
    if (proc.pluginMode) { const int st = eng.keyShiftA; shifted = st != 0; return model::signedSt (st) + "|"; }
    const int tonic = proc.info.tonic;
    if (tonic < 0) return U ("\xe2\x80\x94|");
    const double vs = eng.syncA ? 0 : 12 * std::log2 (eng.trA.load()), tot = eng.keyShiftA + vs;
    const int st = (int) std::lround (tot), ct = (int) std::lround ((tot - st) * 100), t = ((tonic + st) % 12 + 12) % 12;
    shifted = st != 0 || std::abs (ct) > 2;
    String s = String (model::keyName (t)) + (proc.info.minor ? "m" : "") + "|" + String (wise::camelot (t, proc.info.minor)) + (proc.info.minor ? "A" : "B");
    if (st) s << U (" \xc2\xb7 ") << (st > 0 ? "+" : "") << st;
    if (std::abs (ct) > 2) s << " " << (ct > 0 ? "+" : "") << ct << "ct";
    return s;
}
void WiseEditor::openFile()
{
    chooser = std::make_unique<FileChooser> ("Audiodatei laden", File(), proc.supportedWildcards().joinIntoString (";"));
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) {
        const auto f = fc.getResult(); if (f.existsAsFile()) proc.loadFile (f);
    });
}
bool WiseEditor::isInterestedInFileDrag (const StringArray& files)
{
    if (proc.pluginMode) return false;
    for (auto& f : files) for (auto& w : proc.supportedWildcards()) if (File (f).getFileName().matchesWildcard (w, true)) return true;
    return false;
}
void WiseEditor::filesDropped (const StringArray& files, int, int) { if (! files.isEmpty()) proc.loadFile (File (files[0])); }

// ---- XY helpers
void WiseEditor::stopMotion()
{
    if (! mot.on) return;
    clearOverride (model::xyParam (mot.id, 0)); clearOverride (model::xyParam (mot.id, 1));
    mot.on = false; hold (mot.id, -1);
}
void WiseEditor::xyReset()
{
    stopMotion();
    const int kx = model::xyParam (sel, 0), ky = model::xyParam (sel, 1);
    M.erase (kx); M.erase (ky);
    set (kx, wise::paramDefs()[(size_t) kx].def); set (ky, wise::paramDefs()[(size_t) ky].def); push (kx); push (ky);
    if (xyMode == HOLD) setOn (sel, false);
    const double t = nowMs(); const float x = nrm (kx, S[(size_t) kx]), y = nrm (ky, S[(size_t) ky]);
    ripples.push_back ({ x, y, t }); ripples.push_back ({ x, y, t + 120 });
    xyHint = String (model::fx()[(size_t) sel].name) + U (" \xc2\xb7 zur\xc3\xbc" "ck auf Start"); xyHintT = t;
}
void WiseEditor::motTick (double now)
{
    if (! mot.on || xyDown || mot.rec.empty()) return;
    const double tt = std::fmod (now - mot.t0, mot.len); auto p = mot.rec.front();
    for (auto& r : mot.rec) { if (r[0] > tt) break; p = r; }
    setOverride (model::xyParam (mot.id, 0), fromN (model::xyParam (mot.id, 0), p[1]));
    setOverride (model::xyParam (mot.id, 1), fromN (model::xyParam (mot.id, 1), p[2]));
    if (mot.id == sel) trail.push_back ({ p[1], p[2], now });
}

// ---- presets
void WiseEditor::loadPreset (int i)
{
    const int n = (int) presets.size(); pi = ((i % n) + n) % n; const auto& p = presets[(size_t) pi];
    const auto& d = wise::paramDefs();
    for (size_t k = 0; k < d.size(); ++k) if (d[k].id != "out" && d[k].id.rfind ("vox.", 0) != 0) S[k] = d[k].def;
    for (auto& [id, v] : p.s) { const int k = wise::pid (id); if (k >= 0) S[(size_t) k] = v; }
    for (int f = 0; f < wise::NUM_FX; ++f) setOn (f, std::find (p.on.begin(), p.on.end(), std::string (wise::fxId (f))) != p.on.end());
    for (int k = 0; k < 16; ++k) lv[k] = p.lv.size() == 16 ? p.lv[(size_t) k] : model::BLV[k];
    pushLevels();
    for (size_t k = 0; k < d.size(); ++k) push ((int) k);
    select (sel);
}
void WiseEditor::savePreset()
{
    int nu = 0; for (auto& p : presets) if (p.user) ++nu;
    model::Preset pr; pr.name = "USER " + String (nu + 1); pr.user = true;
    const auto& d = wise::paramDefs();
    for (size_t k = 0; k < d.size(); ++k) if (d[k].id != "out") pr.s.push_back ({ d[k].id, S[k] });
    for (int f = 0; f < wise::NUM_FX; ++f) if (eng.onA[f]) pr.on.push_back (wise::fxId (f));
    pr.lv.assign (lv, lv + 16);
    presets.push_back (pr); pi = (int) presets.size() - 1;
    storeUserPresets();
}
void WiseEditor::storeUserPresets()
{
    ValueTree up ("USERPRESETS");
    for (auto& p : presets) if (p.user)
    {
        ValueTree c ("P"); c.setProperty ("name", p.name, nullptr);
        for (auto& [id, v] : p.s) c.setProperty (Identifier ("p_" + String (id).replaceCharacter ('.', '_')), v, nullptr);
        StringArray on; for (auto& o : p.on) on.add (o); c.setProperty ("on", on.joinIntoString (","), nullptr);
        StringArray l; for (float v : p.lv) l.add (String (v)); c.setProperty ("lv", l.joinIntoString (","), nullptr);
        up.addChild (c, -1, nullptr);
    }
    auto old = proc.uiState.getChildWithName ("USERPRESETS"); if (old.isValid()) proc.uiState.removeChild (old, nullptr);
    proc.uiState.addChild (up, -1, nullptr);
}

// ---- mic
void WiseEditor::openMic (bool v)
{
    micOpen = v; mic.setVisible (v); edit.setVisible (! v);
    if (v) { mic.resized(); mic.toFront (false); }
}
void WiseEditor::micStart (int mode)
{
    micLastMode = mode;
    proc.setMic (mode);
    if (mode == 1)
    {
        micStatus = proc.micMode() == 1 ? U ("Mikrofon live \xc2\xb7 Kopfh\xc3\xb6rer benutzen") : String ("!Kein Audio-Eingang gefunden \xc2\xb7 Zahnrad = Audio-Einstellungen");
    }
    else { micStatus = U ("Test-Stimme singt absichtlich schief \xc2\xb7 TUNE an/aus vergleichen"); if (! eng.playingA) play(); }
}
void WiseEditor::micToggle()
{
    if (proc.micMode() != 0) { proc.setMic (0); micStatus = "aus"; }
    else micStart (micLastMode);
}

// ---- keyboard
bool WiseEditor::keyPressed (const KeyPress& k)
{
    if (k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown() || k.getModifiers().isAltDown()) return false;
    if (k == KeyPress::spaceKey) { if (! proc.pluginMode) toggle(); return true; }
    const juce_wchar c = CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (c == 't') { tap(); header.tapFlash = Time::getMillisecondCounter(); return true; }
    for (int f = 0; f < wise::NUM_FX; ++f)
        if (model::fx()[(size_t) f].key == (char) c)
        {
            if (keysDown.count (k.getKeyCode()) == 0) { keysDown.insert (k.getKeyCode()); padDown (f); }
            return true;
        }
    return false;
}
bool WiseEditor::keyStateChanged (bool isKeyDown)
{
    if (isKeyDown) return false;
    for (auto it = keysDown.begin(); it != keysDown.end();)
    {
        if (! KeyPress::isKeyCurrentlyDown (*it))
        {
            const juce_wchar c = CharacterFunctions::toLowerCase ((juce_wchar) *it);
            for (int f = 0; f < wise::NUM_FX; ++f) if (model::fx()[(size_t) f].key == (char) c) padUp (f);
            it = keysDown.erase (it);
        }
        else ++it;
    }
    return false;
}

void WiseEditor::focusLost (FocusChangeType)
{
    // like the web version's window blur: release every pad held by a key
    for (int code : keysDown)
    {
        const juce_wchar c = CharacterFunctions::toLowerCase ((juce_wchar) code);
        for (int f = 0; f < wise::NUM_FX; ++f) if (model::fx()[(size_t) f].key == (char) c) padUp (f);
    }
    keysDown.clear();
}

// ---- recording
void WiseEditor::recToggle()
{
    if (recSaving) return;
    if (! proc.recorder.isRecording())
    {
        if (proc.recorder.start (proc.sampleRateNow()) && ! eng.playingA) play();
        return;
    }
    saveRecording (proc.recorder.stop());
}

void WiseEditor::saveRecording (File tmpWav)
{
    if (! tmpWav.existsAsFile()) return;
    recSaving = true;
    const bool mp3 = recMp3;
    const String stamp = Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");
    const String name = "WISE FX " + stamp + (mp3 ? ".mp3" : ".wav");
    Component::SafePointer<WiseEditor> safe (this);
    auto finish = [safe, name, mp3] (File ready) {
        if (safe == nullptr) { ready.deleteFile(); return; }
        auto* ed = safe.getComponent();
        if (! ready.existsAsFile()) { ed->recSaving = false; return; }
       #if JUCE_IOS || JUCE_ANDROID
        // mobile: straight into the app's documents (Files app / Finder)
        const auto target = File::getSpecialLocation (File::userDocumentsDirectory).getNonexistentChildFile (name.upToLastOccurrenceOf (".", false, false), mp3 ? ".mp3" : ".wav");
        ready.moveFileTo (target); ed->recSaving = false; return;
       #else
        const auto dir = File::getSpecialLocation (File::userMusicDirectory);
        ed->saveChooser = std::make_unique<FileChooser> ("Aufnahme speichern", dir.getChildFile (name), mp3 ? "*.mp3" : "*.wav");
        ed->saveChooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
            [safe, ready, mp3] (const FileChooser& fc) {
                auto target = fc.getResult();
                if (target != File())
                {
                    if (! target.hasFileExtension (mp3 ? "mp3" : "wav")) target = target.withFileExtension (mp3 ? "mp3" : "wav");
                    target.deleteFile();
                    if (! ready.moveFileTo (target)) { ready.copyFileTo (target); ready.deleteFile(); }
                }
                else ready.deleteFile();
                if (safe != nullptr) safe->recSaving = false;
            });
       #endif
    };
    if (! mp3) { finish (tmpWav); return; }
    // MP3: encode in the background, the interface keeps running
    Thread::launch ([tmpWav, finish] {
        const auto mp3File = tmpWav.withFileExtension ("mp3");
        const bool ok = WiseRecorder::encodeMp3 (tmpWav, mp3File, 320);
        tmpWav.deleteFile();
        MessageManager::callAsync ([finish, mp3File, ok] { finish (ok ? mp3File : File()); });
    });
}

// REC submenu: choose the recording format
void Header::showRecMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Aufnahme-Format");
    m.addItem (1, U ("WAV  \xc2\xb7  24 Bit, verlustfrei"), ! ed.proc.recorder.isRecording(), ! ed.recMp3);
    m.addItem (2, U ("MP3  \xc2\xb7  320 kbit/s"), ! ed.proc.recorder.isRecording(), ed.recMp3);
    Component::SafePointer<Header> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (rRec.getSmallestIntegerContainer())).withMinimumWidth (220),
        [safe] (int r) {
            if (safe == nullptr || r == 0) return;
            safe->ed.recMp3 = r == 2;
            safe->ed.proc.uiState.setProperty ("recMp3", safe->ed.recMp3, nullptr);
            safe->repaint();
        });
}
