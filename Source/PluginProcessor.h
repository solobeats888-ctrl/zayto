#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/Composition.h"
#include "Engine/CallResponse.h"
#include "Performance.h"
#include "PreviewSynth.h"

// Lo que hace falta para volver a generar EXACTAMENTE la misma idea (modo HOOK AAAB).
struct Recipe
{
    long long seed = 427;
    std::vector<std::string> avoid;      // hooks recientes que se evitaron
    bool useHook = false;                // KEEP HOOK / REGENERATE: hook fijo
    zy::Motif hook;
    std::string forcedProgression;       // REGENERATE: misma progresión
};

class ZaytoProcessor : public juce::AudioProcessor,
                       private juce::AudioProcessorValueTreeState::Listener,
                       private juce::AsyncUpdater
{
public:
    ZaytoProcessor();
    ~ZaytoProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ZAYTO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // Modo HOOK (AAAB)
    void generateNew();
    void keepHookToggle();
    void regenerate();
    bool isHookLocked() const { return hookLocked; }

    // Modo CALL & RESPONSE
    enum class View { Idea, Call, Pair, Phrase };
    bool callResponseMode() const { return getParam ("mode") > 0.5f; }
    void crNewCall();
    void crToggleLockCall();
    bool crCallLocked() const { return cr != nullptr && cr->locked.count ("call") > 0; }
    void crPropose();
    const std::vector<zy::ResponseOption>& crOptions() const { static const std::vector<zy::ResponseOption> none; return cr ? cr->options : none; }
    int crSelected() const { return selected; }
    void crSelect (int k);
    void crDevelop();
    void crOtherDevelopment();
    void crOtherEnding();
    void crToggleLock (const std::string& section);
    bool crLocked (const std::string& section) const { return cr != nullptr && cr->locked.count (section) > 0; }
    void crAuto();
    View currentView() const { return view; }

    // comunes
    bool goBack();
    bool canGoBack() const { return ! history.empty(); }
    const zy::Composition& current() const { return comp; }
    int version() const { return ver; }
    juce::String chordNames() const;
    juce::String statusText() const;
    juce::String midiFileName() const;
    juce::MemoryBlock leadMidi() const;
    void togglePreview();
    bool isPreviewing() const { return previewOn.load(); }
    double previewPpq() const { return playPpq.load(); }

    float getParam (const juce::String& id) const;
    juce::AudioProcessorValueTreeState apvts;

    static const juce::StringArray& keyNames();
    static juce::StringArray progressionChoices();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void parameterChanged (const juce::String& id, float v) override;
    void handleAsyncUpdate() override;

    zy::Params currentParams() const;
    int crBars() const;
    void run (bool newIdea);
    void crEnsure();
    void crRender();
    void setCurrent (const zy::Composition& c);
    void pushPlayable();
    void pushHistory();

    zy::CompositionEngine engine;
    zy::Composition comp;
    Recipe recipe;
    bool hookLocked = false;
    zy::Motif lockedHook;
    std::vector<std::string> recentHooks;

    std::shared_ptr<zy::CallResponseComposer> cr;
    View view = View::Idea;
    int selected = -1;

    struct Snapshot
    {
        Recipe recipe; juce::ValueTree params; bool locked; zy::Motif lockedHook;
        std::shared_ptr<zy::CallResponseComposer> cr; View view; int selected;
    };
    std::vector<Snapshot> history;
    juce::Random rnd;
    int ver = 0;
    bool restoring = false;
    std::atomic<bool> rerunPending { false }, replayPending { false };

    // audio
    zy::PreviewSynth leadSynth, chordSynth, bassSynth;
    std::shared_ptr<const zy::Playable> playable;
    std::atomic<bool> previewOn { false }, restart { false };
    std::atomic<double> playPpq { -1.0 }, hostBpm { 145.0 };
    double tick = 0.0, sr = 44100.0;
    bool wasOn = false;
    std::array<bool, 128> heldLead {}, heldChord {}, heldBass {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZaytoProcessor)
};
