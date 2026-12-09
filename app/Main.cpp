// WISE FX — standalone application (Windows / macOS)
// Hosts WiseProcessor with its own audio device handling: the microphone input is only opened
// while MIC is armed, so there is no microphone prompt when the app starts.
#include <juce_audio_utils/juce_audio_utils.h>
#if JUCE_MODULE_AVAILABLE_juce_opengl
 #include <juce_opengl/juce_opengl.h>
#endif
#include "WiseProcessor.h"

class MainWindow : public juce::DocumentWindow, private juce::ChangeListener, private juce::Timer
{
public:
    MainWindow (juce::String name, juce::PropertiesFile& props)
        : DocumentWindow (name, juce::Colour (0xff060709), DocumentWindow::allButtons), settings (props)
    {
        processor = std::make_unique<WiseProcessor>();
        processor->standaloneHost = true;
        // only the user presets are carried over between starts; every start is fresh (all effects off,
        // default values), like the web version. A bad saved value can never leave the app silent.
        if (auto xml = settings.getXmlValue ("pluginState"))
            if (auto ui = xml->getChildByName ("WISEUI"))
                processor->uiState.copyPropertiesAndChildrenFrom (juce::ValueTree::fromXml (*ui), nullptr);
        openAudio();
        player.setProcessor (processor.get());
        deviceManager.addAudioCallback (&player);
        deviceManager.addChangeListener (this);
        startTimer (2000);   // watchdog: is the sound card really running?

        processor->onShowAudioSettings = [this] { showAudioSettings(); };
        processor->onMicInputRequest = [this] (bool on) { setInputOpen (on); };

        setUsingNativeTitleBar (true);
       #if JUCE_IOS || JUCE_ANDROID
        setFullScreen (true);
       #else
        setResizable (true, false);
       #endif
        setContentOwned (processor->createEditorIfNeeded(), true);
       #if JUCE_MODULE_AVAILABLE_juce_opengl
        // Windows: draw the interface on the graphics card (smooth 60 fps animations)
        if (auto* c = getContentComponent()) { glContext.setContinuousRepainting (false); glContext.attachTo (*c); }
       #endif
       #if ! (JUCE_IOS || JUCE_ANDROID)
        if (auto* ed = getContentComponent())
            if (auto* c = dynamic_cast<juce::AudioProcessorEditor*> (ed)->getConstrainer())
                setConstrainer (c);
       #endif
       #if ! (JUCE_IOS || JUCE_ANDROID)
        const auto bounds = settings.getValue ("windowBounds");
        if (bounds.isNotEmpty()) restoreWindowStateFromString (bounds); else centreWithSize (getWidth(), getHeight());
       #endif
        setVisible (true);
        if (auto* c = getContentComponent()) c->grabKeyboardFocus();
    }

    ~MainWindow() override
    {
        stopTimer();
        save();
        deviceManager.removeChangeListener (this);
        if (settingsDialog != nullptr) delete settingsDialog.getComponent();
        setConstrainer (nullptr);                 // the constrainer belongs to the editor, which is deleted below
       #if JUCE_MODULE_AVAILABLE_juce_opengl
        glContext.detach();
       #endif
        deviceManager.removeAudioCallback (&player);
        deviceManager.closeAudioDevice();         // release the sound card completely before the process ends
        player.setProcessor (nullptr);
        clearContentComponent();
        processor = nullptr;
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    void save()
    {
        settings.setValue ("windowBounds", getWindowStateAsString());
        if (auto xml = deviceManager.createStateXml())
        {   // never store the microphone: the next start opens the output only
            xml->removeAttribute ("audioInputDeviceName"); xml->removeAttribute ("audioDeviceInChans");
            settings.setValue ("audioDevice", xml.get());
        }
        juce::MemoryBlock mb; processor->getStateInformation (mb);
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize())) settings.setValue ("pluginState", xml.get());
        settings.saveIfNeeded();
    }

private:
    // open the saved output device; if that fails (device gone, busy, wrong rate) fall back to the default output
    void openAudio()
    {
        auto dev = settings.getXmlValue ("audioDevice");
        if (dev != nullptr) { dev->removeAttribute ("audioInputDeviceName"); dev->removeAttribute ("audioDeviceInChans"); }
        auto err = deviceManager.initialise (0, 2, dev.get(), true);
        if (err.isNotEmpty() || deviceManager.getCurrentAudioDevice() == nullptr)
        {
            log ("saved audio device failed: " + err);
            err = deviceManager.initialiseWithDefaultDevices (0, 2);
        }
        if (auto* d = deviceManager.getCurrentAudioDevice())
            log ("audio: " + deviceManager.getCurrentAudioDeviceType() + " / " + d->getName() + " / " + juce::String (d->getCurrentSampleRate()) + " Hz / " + juce::String (d->getCurrentBufferSizeSamples()) + " samples");
        else
            log ("no audio device: " + err);
        processor->audioError = deviceManager.getCurrentAudioDevice() == nullptr ? juce::String::fromUTF8 ("Kein Audio-Ausgang \xc2\xb7 Zahnrad \xe2\x86\x92 Audio-Einstellungen") : juce::String();
    }
    void log (const juce::String& s)
    {
        auto f = settings.getFile().getSiblingFile ("WISE FX.log");
        if (f.getSize() > 200000) f.deleteFile();
        f.appendText (juce::Time::getCurrentTime().toString (true, true) + "  " + s + "\n");
    }
public:
    void toFrontAgain() { setMinimised (false); toFront (true); }
private:
    void setInputOpen (bool on)
    {
        auto setup = deviceManager.getAudioDeviceSetup();
        if (on)
        {
            if (setup.inputDeviceName.isEmpty())
            {
                // choose the default input of the current device type
                if (auto* type = deviceManager.getCurrentDeviceTypeObject())
                {
                    type->scanForDevices();
                    const auto names = type->getDeviceNames (true);
                    if (names.isEmpty()) { processor->setMic (0); return; }
                    setup.inputDeviceName = names[type->getDefaultDeviceIndex (true)];
                }
            }
            setup.useDefaultInputChannels = false;
            setup.inputChannels.clear(); setup.inputChannels.setBit (0);
        }
        else { setup.inputChannels.clear(); setup.useDefaultInputChannels = false; setup.inputDeviceName = {}; }   // close the microphone completely
        auto openDevice = [this, setup, on] {
            const auto err = deviceManager.setAudioDeviceSetup (setup, true);
            if (err.isNotEmpty()) log ("input switch failed: " + err);
            if (on && err.isNotEmpty()) processor->setMic (0);
        };
        if (on && juce::RuntimePermissions::isRequired (juce::RuntimePermissions::recordAudio)
               && ! juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
            juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio, [this, openDevice] (bool ok) { if (ok) openDevice(); else processor->setMic (0); });
        else
            openDevice();
    }

    void showAudioSettings()
    {
        auto* sel = new juce::AudioDeviceSelectorComponent (deviceManager, 0, 2, 2, 2, false, false, true, false);
        sel->setSize (520, 420);
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (sel);
        o.dialogTitle = "Audio-Einstellungen";
        o.dialogBackgroundColour = juce::Colour (0xff101317);
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        settingsDialog = o.launchAsync();
    }
    juce::Component::SafePointer<juce::DialogWindow> settingsDialog;

    // Watchdog: if no audio callbacks arrive (device blocked by another program, driver hiccup,
    // headphones unplugged), reopen the system's default output once and tell the user if that fails too.
    void timerCallback() override
    {
        const auto n = processor->blocksProcessed.load();
        auto* d = deviceManager.getCurrentAudioDevice();
        const bool running = d != nullptr && d->isPlaying() && n != lastBlocks;
        lastBlocks = n;
        if (running) { stalls = 0; if (processor->audioError.isNotEmpty()) processor->audioError = {}; return; }
        if (++stalls == 2)
        {
            log ("audio stalled, reopening default output");
            deviceManager.closeAudioDevice();
            const auto err = deviceManager.initialiseWithDefaultDevices (0, 2);
            if (err.isNotEmpty()) log ("default output failed: " + err);
        }
        if (stalls >= 3)
            processor->audioError = juce::String::fromUTF8 ("Kein Ton vom Audio-Ausgang \xc2\xb7 Zahnrad \xe2\x86\x92 anderes Ger\xc3\xa4t w\xc3\xa4hlen");
    }
    juce::int64 lastBlocks = -1; int stalls = 0;
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {   // device changed in the settings (or unplugged): update the message in the waveform
        auto* d = deviceManager.getCurrentAudioDevice();
        processor->audioError = d == nullptr ? juce::String::fromUTF8 ("Kein Audio-Ausgang \xc2\xb7 Zahnrad \xe2\x86\x92 Audio-Einstellungen") : juce::String();
        if (d != nullptr) log ("audio now: " + d->getName() + " / " + juce::String (d->getCurrentSampleRate()) + " Hz");
    }

    juce::PropertiesFile& settings;
    juce::AudioDeviceManager deviceManager;
    juce::AudioProcessorPlayer player;
    std::unique_ptr<WiseProcessor> processor;
   #if JUCE_MODULE_AVAILABLE_juce_opengl
    juce::OpenGLContext glContext;
   #endif
};

class WiseApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "WISE FX"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }   // a hanging old instance must never block a new start

    void initialise (const juce::String&) override
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "WISE FX"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX
        o.folderName = "~/.config";
       #endif
        props.setStorageParameters (o);
        window = std::make_unique<MainWindow> ("WISE FX", *props.getUserSettings());
    }
    void shutdown() override { window = nullptr; props.saveIfNeeded(); }
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override { if (window != nullptr) window->toFrontAgain(); }   // a second start brings the window back
    void suspended() override { if (window != nullptr) window->save(); }   // mobile: the app can be closed while in the background

private:
    juce::ApplicationProperties props;
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (WiseApp)
