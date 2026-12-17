#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/Song.h"
#include "Performance.h"
#include "PreviewSynth.h"
#include "Scheduler.h"

// ZAYTO: abrís, tocás GENERATE y tenés una composición completa (acordes + CALL,
// RESPONSE, DESARROLLO y FINAL). Después cambiás cada parte por separado o la bloqueás.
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
    // acciones
    void generate();
    void regenCall();
    void regenResponse();
    void regenChords();
    void regenMelody();
    void toggleLock (const std::string& part);
    bool isLocked (const std::string& part) const { return composer.isLocked (part); }
    bool goBack();
    bool canGoBack() const { return ! history.empty(); }
    void applyProfile (int index);       // pone las perillas del perfil y recompone
    bool isAAAB() const { return getParam ("structure") > 0.5f; }

    // escucha: "all" = todo, "chords" = solo acordes, o una sección (CALL RESP DES FINAL A B)
    void listen (const juce::String& what);
    void stopPreview();
    bool isPreviewing() const { return previewOn.load(); }
    juce::String listening() const { return listenWhat; }
    double previewTick() const { return playTick.load(); }   // en 960 PPQ, -1 = parado
    std::pair<int, int> listenRange() const { return range; } // compases [a, b)

    // datos
    const zy::Song& song() const { return current; }
    const zy::Playable& playableNow() const { return *playable; }
    int version() const { return ver; }
    juce::String statusText() const;
    juce::String fileName (const juce::String& kind) const;      // kind: full | chords | lead
    juce::MemoryBlock midiFile (const juce::String& kind) const;

    float getParam (const juce::String& id) const;
    juce::AudioProcessorValueTreeState apvts;

    static const juce::StringArray& keyNames();
    static juce::StringArray progressionChoices();
    static juce::StringArray responseChoices();
    static const char* const KNOBS[12];

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void parameterChanged (const juce::String& id, float v) override;
    void handleAsyncUpdate() override;

    void syncSettings();
    void recompose();
    void rebuildPlayable();
    void rebuildSchedule();
    void pushHistory();

    zy::SongComposer composer;
    zy::Song current;
    juce::Random rnd;
    int ver = 0;
    bool restoring = false, applyingProfile = false;
    std::atomic<bool> recomposePending { false }, replayPending { false }, unpinPending { false };

    struct Snapshot { zy::SongComposer c; juce::ValueTree params; };
    std::vector<Snapshot> history;

    // preview == exportación: las dos salen de este mismo Playable
    std::shared_ptr<const zy::Playable> playable;
    juce::String listenWhat = "all";
    std::pair<int, int> range { 0, 4 };

    // audio
    zy::PreviewSynth leadSynth, chordSynth;
    std::shared_ptr<const zy::Schedule> schedule;      // lo escribe el hilo de mensajes
    std::shared_ptr<const zy::Schedule> playingSched;  // lo usa el hilo de audio
    zy::Scheduler scheduler;
    std::vector<zy::Scheduler::Out> outEvents;
    std::atomic<bool> previewOn { false }, restartFlag { false };
    std::atomic<double> playTick { -1.0 }, hostBpm { 145.0 };
    double sr = 44100.0;
    bool hostWasPlaying = false, wasOn = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZaytoProcessor)
};
