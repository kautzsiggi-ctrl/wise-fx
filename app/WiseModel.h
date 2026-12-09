// WISE FX — UI model: effect metadata, value formatting/parsing, presets (ported from the web app)
#pragma once
#include <juce_core/juce_core.h>
#include "../core/wise_engine.h"

namespace model
{
using juce::String;

struct FxMeta { const char* id; const char* name; int group; char key; const char* x; const char* y; const char* note; };
inline const std::array<FxMeta, wise::NUM_FX>& fx()
{
    static const std::array<FxMeta, wise::NUM_FX> m { {
        { "filter", "FILTER", 0, '1', "cut", "res", "DJ-Filter mit 24 dB. Im Typ DJ geht der Regler links in den Lowpass und rechts in den Highpass, die Mitte ist neutral. DRIVE s\xc3\xa4ttigt vor dem Filter." },
        { "gate", "GATE", 0, '2', "rate", "depth", "Trance-Gate im Songtempo. Im Display zeichnest du pro Schritt die Lautst\xc3\xa4rke: ziehen setzt die H\xc3\xb6he, ganz unten ist stumm." },
        { "crush", "CRUSH", 0, '3', "bits", "rate", "Bitcrusher: BITS reduziert die Aufl\xc3\xb6sung, RATE die Abtastrate. MIX mischt das Original dazu." },
        { "phaser", "PHASER", 0, '4', "depth", "fb", "Phaser mit 4, 8 oder 12 Allpass-Stufen und echter R\xc3\xbc" "ckkopplung, links und rechts versetzt f\xc3\xbcr Breite. DEPTH \xc3\xb6" "ffnet den Sweep von fester F\xc3\xa4rbung bis 60 Hz \xe2\x80\xa6 8 kHz, FEEDBACK macht ihn singend, STAGES bestimmt die Zahl der Kerben. MODE schaltet auf Flanger." },
        { "repeat", "REPEAT", 1, 'q', "len", "pitch", "Beat Repeater: wiederholt die gew\xc3\xa4hlte L\xc3\xa4nge im Raster. PITCH transponiert die Wiederholung, DECAY l\xc3\xa4sst jede Wiederholung leiser werden, DROP zieht jede Wiederholung tiefer (Gross-Beat-Style). Danach l\xc3\xa4uft der Track per Slip synchron weiter." },
        { "glitch", "GLITCH", 1, 'w', "size", "chance", "Springt im Raster zuf\xc3\xa4llig an andere Stellen des Tracks. CHANCE bestimmt, wie oft gesprungen wird, SPREAD wie stark die Tonh\xc3\xb6he dabei streut, REVERSE wie oft ein Schnipsel r\xc3\xbc" "ckw\xc3\xa4rts kommt." },
        { "reverse", "REVERSE", 1, 'e', "len", "speed", "Spielt r\xc3\xbc" "ckw\xc3\xa4rts. Bei FREE l\xc3\xa4uft der ganze Track r\xc3\xbc" "ckw\xc3\xa4rts, sonst wird die gew\xc3\xa4hlte L\xc3\xa4nge r\xc3\xbc" "ckw\xc3\xa4rts geloopt. SPEED \xc3\xa4ndert Tempo und Tonh\xc3\xb6he." },
        { "tape", "TAPE", 1, 'r', "time", "release", "Bandstopp wie eine echte Bandmaschine: Das Band bremst erst z\xc3\xbcgig und gleitet dann lang aus, dabei wird der Klang dunkler und leiser. STOP ist die Bremszeit bis 4 Takte. RELEASE ist das Wiederanlaufen nach dem Loslassen. Es endet exakt im Takt, bei 0 springt der Track sofort per Slip zur\xc3\xbc" "ck." },
        { "echo", "DELAY", 2, 'a', "time", "fb", "Ping-Pong-Tape-Delay im Songtempo: DRIVE s\xc3\xa4ttigt jede Wiederholung wie Band, leichtes Flutter macht es lebendig. FEEDBACK \xc3\xbc" "ber 100 % l\xc3\xa4sst es kontrolliert aufschaukeln. Beim Ausschalten klingen die Wiederholungen aus." },
        { "verb", "VERB", 2, 's', "damp", "mix", "Gro\xc3\x9f" "er Stereo-Hall, dessen Fahne mit der Zeit dunkler wird. DAMP dunkelt zus\xc3\xa4tzlich ab, SIZE ist die Nachhallzeit bis 8 s, PRE-DELAY der Abstand zum Original. SHIMMER schickt den Hall eine Oktave h\xc3\xb6her zur\xc3\xbc" "ck in sich selbst, f\xc3\xbcr Fl\xc3\xa4" "chen wie aus einem Kathedralen-Plugin." },
        { "chaos", "CHAOS", 3, 'd', "note", "tone", "Synth zum Spielen auf dem XY-Feld: X w\xc3\xa4hlt den Ton (immer in Tonart und Skala des Tracks), Y \xc3\xb6" "ffnet Filter und Klang. GATE spielt im Songtempo oder als Arpeggio." },
        { "freeze", "FREEZE", 2, 'f', "size", "spread", "Granular-Freeze: friert den Moment beim Einschalten ein und spielt ihn als Klangwolke. SIZE ist die Korngr\xc3\xb6\xc3\x9f" "e, SPREAD die Streuung im eingefrorenen Material, PITCH transponiert die K\xc3\xb6rner (Crystallizer-Style)." },
        { "riser", "RISER", 4, 'y', "sweep", "amount", "Build-up wie am DJ-Mixer: Rauschen steigt \xc3\xbc" "ber die gew\xc3\xa4hlte L\xc3\xa4nge im Takt an, gleichzeitig wird der Track von unten ausged\xc3\xbc" "nnt. Bei MANUAL f\xc3\xa4hrst du den Sweep selbst mit X. Loslassen = Drop." },
        { "pump", "PUMP", 4, 'x', "depth", "shape", "Sidechain-Pumpen im Songtempo, wie eine Kick, die den Mix wegdr\xc3\xbc" "ckt. DEPTH ist die Tiefe, RELEASE wie schnell der Mix zur\xc3\xbc" "ckkommt. BASS ONLY pumpt nur die tiefen Frequenzen." },
        { "backspin", "BACKSPIN", 4, 'c', "len", "speed", "Der klassische DJ-Backspin: die Platte wird zur\xc3\xbc" "ckgerissen, dreht r\xc3\xbc" "ckw\xc3\xa4rts und l\xc3\xa4uft aus, mit hochwertiger Varispeed (Sinc-Interpolation). LENGTH ist die Dauer, SPEED die Anfangsgeschwindigkeit, DRAG wie lange sie Schwung beh\xc3\xa4lt. DROP AUTO bringt den Track auf der n\xc3\xa4" "chsten Eins zur\xc3\xbc" "ck, HOLD erst beim Loslassen." },
        { "duck", "DUCK", 4, 'v', "depth", "release", "Sidechain-Ducking vom Signal selbst: KICK l\xc3\xa4sst jede Kick des Tracks den Mix \xc3\xbc" "ber dem Bass und alle Echos und Hall-Fahnen wegdr\xc3\xbc" "cken (Ducked Echo). MIC ist Talkover: deine Stimme senkt den Track ab. AUTO nimmt MIC, sobald du sprichst. DEPTH ist die Tiefe, RELEASE wie schnell der Mix zur\xc3\xbc" "ckkommt, SENS die Empfindlichkeit." },
    } };
    return m;
}
inline const char* groupName (int g) { static const char* n[] = { "TONE", "TIME", "SPACE", "SYNTH", "LIVE" }; return n[g]; }
inline String U (const char* s) { return String::fromUTF8 (s); }

// knob order: X, Y, then the rest in definition order
inline std::vector<int> knobsOf (int f)
{
    const auto& m = fx()[(size_t) f]; std::vector<int> k;
    const String pre = String (m.id) + ".";
    k.push_back (wise::pid ((pre + m.x).toStdString())); k.push_back (wise::pid ((pre + m.y).toStdString()));
    const auto& d = wise::paramDefs();
    for (int i = 0; i < (int) d.size(); ++i) if (String (d[(size_t) i].id).startsWith (pre) && i != k[0] && i != k[1]) k.push_back (i);
    return k;
}
inline int xyParam (int f, int axis) { return knobsOf (f)[(size_t) axis]; }

// ---- value formatting (identical strings to the web UI) ----
inline double djF (double v) { return v < 0 ? 20000 * std::pow (60.0 / 20000, -v) : 20 * std::pow (9000.0 / 20, v); }
inline double uniF (double v) { return 30 * std::pow (20000.0 / 30, (v + 1) / 2); }
inline double toneF (double v) { return 500 * std::pow (32.0, v); }
inline double dampF (double v) { return 18000 * std::pow (1200.0 / 18000, v); }
inline String hz (double f) { return f >= 1000 ? String (f / 1000, f >= 9950 ? 0 : 1) + " kHz" : String ((int) std::lround (f)) + " Hz"; }
inline String pct (double v) { return String ((int) std::lround (v * 100)) + "%"; }
inline String signedSt (double v) { int r = (int) std::lround (v); return (r > 0 ? String ("+") : r < 0 ? U ("\xe2\x88\x92") : U ("\xc2\xb1")) + String (std::abs (r)) + " st"; }
inline String dB (double v) { return v < .002 ? U ("\xe2\x88\x92\xe2\x88\x9e") : String (20 * std::log10 (v), 1) + " dB"; }

// key of the track for the CHAOS note display (set by the editor)
inline int gTonic = 10; inline bool gMinor = true; inline int gChaosOct = 1;
inline int chaosMidi (double v)
{
    static const int MIN[7] = {0,2,3,5,7,8,10}, MAJ[7] = {0,2,4,5,7,9,11};
    const int deg = (int) std::floor (v * 14.999); const int* sc = gMinor ? MIN : MAJ;
    return 36 + 12 * gChaosOct + gTonic + 12 * (deg / 7) + sc[deg % 7];
}
inline const char* keyNameM (int pc) { static const char* n[] = { "C","Db","D","Eb","E","F","F#","G","Ab","A","Bb","B" }; return n[((pc % 12) + 12) % 12]; }

inline String fmt (int k, double v, double filterType)
{
    const auto& d = wise::paramDefs()[(size_t) k];
    const std::string& id = d.id;
    if (! d.choices.empty()) return U (d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, (int) std::lround (v))].c_str());
    if (id == "filter.cut") { int t = (int) std::lround (filterType); return t == 0 ? (std::abs (v) < .02 ? String ("OFF") : String (v < 0 ? "LP " : "HP ") + hz (djF (v))) : hz (uniF (v)); }
    if (id == "gate.smooth") return String ((int) std::lround (1 + v * 39)) + " ms";
    if (id == "crush.bits") return String ((int) std::lround (v)) + " bit";
    if (id == "crush.rate") return String (44.1 / std::lround (v), 1) + " kHz";
    if (id == "repeat.pitch" || id == "freeze.pitch" || id == "vox.formant") return signedSt (v);
    if (id == "reverse.speed") return U ("\xc3\x97") + String (v, 2);
    if (id == "tape.release") return v < .02 ? String ("SLIP") : String (v, 2) + " Beats";
    if (id == "echo.tone") return hz (toneF (v));
    if (id == "verb.damp") return hz (dampF (v));
    if (id == "verb.size") return String (.4 + v * 7.6, 1) + " s";
    if (id == "verb.pre" || id == "freeze.size") return String ((int) std::lround (v)) + " ms";
    if (id == "pitch.fine") { int r = (int) std::lround (v); return (r > 0 ? "+" : "") + String (r) + " ct"; }
    if (id == "chaos.note") { const int m = chaosMidi (v); return String (keyNameM (m)) + String (m / 12 - 1); }
    if (id == "chaos.tone") return hz (80 * std::pow (175.0, v));
    if (id == "vox.retune") return v < 1 ? String ("HARD") : String ((int) std::lround (v)) + " ms";
    if (id == "vox.gain" || id == "out") return dB (v);
    if (id == "vox.gate") return String ((int) std::lround (v)) + " dB";
    if (id == "backspin.speed") return String::fromUTF8 ("\xc3\x97") + String (v, 1);
    if (id == "duck.depth") return String (-32 * v, 1) + " dB";
    if (id == "duck.release") { const int ms = (int) std::lround (40 * std::pow (30.0, v)); return ms >= 1000 ? String (ms / 1000.0, 2) + " s" : String (ms) + " ms"; }
    return pct (v);
}

inline double fHz (const String& s) { double n = s.getDoubleValue(); return s.containsIgnoreCase ("k") ? n * 1000 : n; }
// parse a typed value; returns NaN when not understood
inline double parse (int k, const String& in, double filterType, double cutNow)
{
    const auto& d = wise::paramDefs()[(size_t) k];
    const std::string& id = d.id; const String s = in.trim();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (! d.choices.empty())
    {
        for (size_t i = 0; i < d.choices.size(); ++i) if (U (d.choices[i].c_str()).equalsIgnoreCase (s)) return (double) i;
        return s.containsOnly ("0123456789") && s.isNotEmpty() ? s.getIntValue() - 1 : nan;
    }
    if (id == "filter.cut") { double f = fHz (s); if (! (f > 0)) return nan; int t = (int) std::lround (filterType); if (t) return std::log (f / 30) / std::log (20000.0 / 30) * 2 - 1; return cutNow < 0 ? -std::log (f / 20000) / std::log (60.0 / 20000) : std::log (f / 20) / std::log (9000.0 / 20); }
    if (id == "gate.smooth") return (s.getDoubleValue() - 1) / 39;
    if (id == "crush.rate") return 44.1 / fHz (s.replace ("khz", "", true));
    if (id == "echo.tone") return std::log (fHz (s) / 500) / std::log (32.0);
    if (id == "verb.damp") return std::log (fHz (s) / 18000) / std::log (1200.0 / 18000);
    if (id == "verb.size") return (s.getDoubleValue() - .4) / 7.6;
    if (id == "vox.gain" || id == "out") return std::pow (10.0, s.getDoubleValue() / 20);
    if (id == "crush.bits" || id == "repeat.pitch" || id == "pitch.semi" || id == "freeze.pitch" || id == "vox.formant" || id == "reverse.speed" || id == "tape.release"
        || id == "verb.pre" || id == "freeze.size" || id == "pitch.fine" || id == "vox.retune" || id == "vox.gate")
        return s.retainCharacters ("0123456789.-+").getDoubleValue() * (s.startsWith (U ("\xe2\x88\x92")) ? -1 : 1);
    return s.getDoubleValue() / 100;   // percentages
}

// ---- presets ----
struct Preset { String name; std::vector<std::pair<std::string, float>> s; std::vector<std::string> on; std::vector<float> lv; bool user = false; };
inline std::vector<Preset> factoryPresets()
{
    return {
        { "INIT", {}, {}, {} },
        { "NIGHT DRIVE", { {"filter.cut",-.22f},{"filter.res",.4f},{"echo.time",2},{"echo.fb",.5f},{"echo.mix",.3f},{"verb.size",.7f},{"verb.mix",.25f} }, {"filter","echo","verb"}, {} },
        { "DUB SPACE", { {"filter.cut",-.35f},{"filter.res",.55f},{"echo.time",4},{"echo.fb",.72f},{"echo.tone",.35f},{"echo.width",1},{"echo.mix",.45f},{"verb.size",.9f},{"verb.damp",.6f},{"verb.mix",.35f} }, {"filter","echo","verb"}, {} },
        { "LO-FI TAPE", { {"crush.bits",8},{"crush.rate",5},{"crush.mix",.6f},{"filter.type",1},{"filter.cut",.3f},{"filter.drive",.35f},{"verb.size",.35f},{"verb.mix",.2f},{"tape.time",3},{"tape.release",1} }, {"crush","filter","verb"}, {} },
        { "TRANCE GATE", { {"gate.rate",2},{"gate.depth",.95f},{"gate.len",.45f},{"echo.time",1},{"echo.fb",.35f},{"echo.mix",.22f},{"filter.cut",.1f} }, {"gate","echo"}, {1,0,1,1,0,1,1,0,1,0,1,1,0,1,1,1} },
        { "GLITCH LAB", { {"crush.bits",5},{"crush.rate",4},{"crush.mix",.5f},{"glitch.size",2},{"glitch.chance",.7f},{"glitch.spread",.5f},{"glitch.rev",.4f},{"repeat.len",4},{"repeat.pitch",7},{"echo.time",0},{"echo.fb",.6f},{"echo.mix",.25f} }, {"echo"}, {} },
        { "SHIMMER SKY", { {"freeze.size",260},{"freeze.spread",.7f},{"freeze.mix",.9f},{"freeze.pitch",12},{"verb.size",.95f},{"verb.damp",.25f},{"verb.mix",.5f},{"verb.shim",.6f},{"verb.pre",40},{"pitch.semi",12},{"pitch.mix",.4f},{"phaser.mode",1},{"phaser.rate",4} }, {"verb"}, {} },
        { "TAPE MONSTER", { {"echo.time",4},{"echo.fb",1.02f},{"echo.drive",.8f},{"echo.tone",.4f},{"echo.width",1},{"echo.mix",.5f},{"filter.cut",-.3f},{"filter.res",.5f},{"filter.drive",.4f},{"repeat.len",2},{"repeat.decay",.3f},{"repeat.glide",.6f},{"tape.time",3},{"tape.release",1.5f} }, {"echo","filter"}, {} },
        { "BUILD UP", { {"riser.len",2},{"riser.amount",.75f},{"pump.depth",.6f},{"pump.rate",1},{"verb.size",.8f},{"verb.mix",.3f} }, {"riser","pump","verb"}, {} },
        { "DUCKED ECHO", { {"duck.source",2},{"duck.depth",.75f},{"duck.release",.45f},{"echo.time",4},{"echo.fb",.6f},{"echo.mix",.45f},{"verb.size",.7f},{"verb.mix",.3f} }, {"duck","echo","verb"}, {} },
        { "SPIN BACK", { {"backspin.len",2},{"backspin.speed",4},{"backspin.drag",.55f},{"verb.size",.85f},{"verb.mix",.3f} }, {"backspin","verb"}, {} },
        { "PHASE SPACE", { {"phaser.depth",.9f},{"phaser.fb",.8f},{"phaser.rate",4},{"verb.size",.8f},{"verb.mix",.35f},{"verb.shim",.3f},{"echo.time",2},{"echo.fb",.55f},{"echo.mix",.3f} }, {"phaser","verb","echo"}, {} },
    };
}
inline const float BLV[16] = { 1,.55f,1,.3f,1,.55f,0,1,1,.55f,1,.3f,1,0,.85f,.5f };

inline const char* keyName (int pc) { static const char* n[] = { "C","Db","D","Eb","E","F","F#","G","Ab","A","Bb","B" }; return n[((pc % 12) + 12) % 12]; }
} // namespace model
