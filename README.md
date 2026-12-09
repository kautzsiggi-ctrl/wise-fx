# WISE FX – Standalone (Windows & macOS)

Native Desktop-Version von WISE FX auf Basis von **FINAL 0412**: gleiche Oberfläche, gleiche Effekte, gleicher Vorlagen-Track (*The Need Is On*, 123.2 BPM, Bbm / 3A), jetzt als C++-Anwendung mit JUCE.

## Was drin ist

| Bereich | Umsetzung |
|---|---|
| Deck | Track im Speicher, Wiedergabe mit 32-Tap Windowed-Sinc (Blackman-Harris, Anti-Aliasing bei Varispeed), Slip-Timeline, 5-ms-Überblendungen |
| SYNC an | Key-Lock und Transposition mit Signalsmith Stretch (MIT, Multi-Resolution-Phase-Vocoder mit Phase-Locking und Transienten-Erhalt). Die Latenz des Stretchers wird durch Vorauslesen des Decks exakt ausgeglichen (Pre-Roll), die Beats bleiben auf dem Raster. Pads rasten auf 1/16 ein |
| SYNC aus | Varispeed: KEY-Pfeile und PITCH ändern das Tempo, BPM wird live angezeigt |
| Effekte | Filter (DJ / LP24 / HP24 / BP12, Drive), Gate (16 Schritte, sample-genau), Crush, Phaser / Flanger, Repeat, Glitch, Reverse, Tape-Stop, Ping-Pong-Tape-Delay, FDN-Hall (8 Leitungen, Shimmer), Pitch, Freeze |
| Master | Glue-Kompressor auf den Sends, Lookahead-Limiter (−0.8 dBFS, 1.5 ms) |
| Analyse | Tempo- und Tonart-Erkennung beim Laden eigener Dateien (WAV, AIFF, FLAC, OGG, MP3, unter macOS zusätzlich M4A/AAC) |
| MIC | Pitch-Korrektur wie im Web: YIN + PSOLA, Stile NATURAL / HARD TUNE / ROBOT / HARMONY / CHOIR / DEEP, AUTO-Key, 9 Skalen, TEST-Stimme. Das Mikrofon wird erst geöffnet, wenn MIC eingeschaltet wird |
| Bedienung | XY mit TOUCH / HOLD / MOTION, Presets inkl. eigener (werden gespeichert), Tastatur (1–4, Q–R, A–F, T, Leertaste), Datei per Drag & Drop, Fenster frei skalierbar |
| Audio | Geräteauswahl über das Zahnrad: WASAPI / DirectSound (Windows), CoreAudio (macOS), ASIO optional |

Gemessen am Vorlagen-Track (48 kHz): Ohne Effekte ist der Signalweg praktisch verlustfrei (Null-Test 106 dB, 72 Samples Latenz durch den Limiter), Key-Lock 123.2 → 128 BPM ergibt gemessen 128.2 BPM, Transponierung +2 st gemessen 2.00 st, CPU 2–6 % eines Kerns. Die Pitch-Korrektur zieht die absichtlich schiefe Test-Stimme im Mittel von 29 auf 5 Cent an die Skala.

## Bauen

Voraussetzungen: CMake ≥ 3.22 und Git. JUCE 8 wird beim ersten Konfigurieren automatisch geladen.

**Windows** (Visual Studio 2022 mit „Desktopentwicklung mit C++“):

```
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release --target WiseFX
```
Ergebnis: `build/WiseFX_artefacts/Release/WISE FX.exe` (eine Datei, alle Schriften und der Vorlagen-Track sind eingebettet).

Optional ASIO: Steinberg ASIO SDK herunterladen und `-DWISE_ASIO_SDK=C:/SDKs/asiosdk` beim ersten `cmake` angeben.

**macOS** (Xcode Command Line Tools):

```
cmake -B build -G Xcode
cmake --build build --config Release --target WiseFX
```
Ergebnis: `build/WiseFX_artefacts/Release/WISE FX.app` (Universal: Apple Silicon und Intel). Ohne Apple-Entwicklerzertifikat beim ersten Start mit Rechtsklick → Öffnen starten.

**Automatisch über GitHub:** Projekt in ein GitHub-Repository legen. Der Workflow `.github/workflows/build.yml` baut bei jedem Push die Windows-ZIP und die macOS-DMG, sie liegen danach unter *Actions → Artifacts*.

## VST3-Plugin

Gleiche Oberfläche und Engine, aber ohne Mikrofon: Quelle ist das Audiosignal der Spur. Ein Ringpuffer hält die letzten rund 43 Sekunden, darauf arbeiten REPEAT, GLITCH, REVERSE und TAPE wie beim Track. Tempo und Taktraster kommen aus der DAW (SYNC rastet die Pads auf 1/16 des DAW-Rasters ein), ohne DAW-Tempo gelten BPM-Feld und TAP. KEY transponiert per Phase-Vocoder. Latenz: 136 Samples, wird der DAW gemeldet und automatisch ausgeglichen.

```
cmake --build build --config Release --target WiseFXPlugin_VST3
```
Ergebnis: `build/WiseFXPlugin_artefacts/Release/VST3/WISE FX.vst3`. Windows: nach `C:\Program Files\Common Files\VST3\` kopieren. macOS: nach `~/Library/Audio/Plug-Ins/VST3/` kopieren.

## iOS (iPhone und iPad)

Dieselbe App für iPhone und iPad, im Querformat und im Vollbild. Auf dem iPad erscheint die volle Oberfläche. Auf dem iPhone fallen Effektkette und Fußzeile weg, damit Pads, XY-Feld und Regler größer werden. Mehrere Pads lassen sich gleichzeitig mit mehreren Fingern halten. MIC mit Pitch-Korrektur ist dabei; das Mikrofon wird erst beim Einschalten angefragt. Die App spielt im Hintergrund weiter. Eigene Tracks: über DATEI aus der Dateien-App oder per Finder (Dateifreigabe) auf das Gerät kopieren.

Auf deinem Mac bauen und aufs eigene iPhone spielen (kostenlose Apple-ID reicht, dann läuft die App jeweils 7 Tage):

```
cmake -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
open build-ios/WISEFX.xcodeproj
```
In Xcode das Ziel **WiseFX** wählen, unter *Signing & Capabilities* das eigene Team (Apple-ID) eintragen, iPhone per Kabel anschließen und auf ▶ klicken. Beim ersten Start auf dem iPhone unter *Einstellungen → Allgemein → VPN & Geräteverwaltung* dem Entwickler vertrauen.

Ohne Xcode: Der GitHub-Workflow erzeugt zusätzlich `WISE-FX-iOS-unsigned.ipa`. Diese Datei lässt sich mit Sideloadly oder AltStore und der eigenen Apple-ID signieren und installieren. Für den App Store braucht es ein kostenpflichtiges Apple-Entwicklerkonto (99 € im Jahr).

## Projektaufbau

```
core/      Audio-Engine ohne Abhängigkeiten (C++17): wise_dsp.h, wise_fx.h, wise_engine.h, wise_vox.h, wise_analysis.h
app/       JUCE: WiseProcessor (Engine, Laden, Analyse), WiseEditor (Oberfläche), Main.cpp (Anwendung, Audiogeräte)
assets/    Schriften (Major Mono Display, Oxanium – SIL Open Font License), Vorlagen-Track, Icon
tools/     wise_render / wise_analyze: Offline-Tests der Engine, snap.cpp: Oberfläche als PNG rendern
```

Der Kern unter `core/` ist bewusst von JUCE getrennt: Das VST3-Plugin (nächster Schritt, ohne Mikrofon) sowie die iOS- und Android-App verwenden dieselbe Engine.

## Lizenzhinweis

JUCE 8 steht unter AGPLv3 oder einer kommerziellen JUCE-Lizenz (kostenloser „Starter“-Tarif bis zu einer Umsatzgrenze). Für einen Verkauf von WISE FX ohne offenen Quellcode wird eine passende JUCE-Lizenz benötigt.

## Klangqualität (Stand Dezember 2026)

- Key-Lock / KEY-Transposition: Signalsmith Stretch, latenzkompensiert, nahtloses Ein- und Ausblenden.
- FILTER: vier TPT-State-Variable-Filter (Zero-Delay-Feedback), Cutoff und Resonanz gleiten pro Sample; stabil auch bei schnellen Sweeps mit voller Resonanz.
- DUCK (Pad V, ersetzt LO-FI): echter Sidechain-Ducker. KICK duckt alles über 150 Hz plus Echo-, Hall- und Spiral-Fahnen bei jeder Kick des Tracks, MIC ist Talkover, AUTO wählt selbst. DEPTH bis −32 dB, RELEASE 40 ms bis 1,2 s, SENS.
- PHASER: 4/8/12 Allpass-Stufen, Sweep 60 Hz bis 8 kHz, weich begrenzte Rückkopplung, Koeffizienten gleiten pro Sample, Raten 1/16 bis 4 Takte.
- BACKSPIN (Pad C, ersetzt SPIRAL): Platte wird zurückgerissen und läuft rückwärts aus (Sinc-Varispeed, klangabhängiger Tiefpass). DROP AUTO bringt den Track auf der nächsten Eins zurück, HOLD beim Loslassen.
