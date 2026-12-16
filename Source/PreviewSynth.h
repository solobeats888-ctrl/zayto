#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace zy
{
// Sintetizador simple para escuchar las melodías dentro de Zayto.
// Es solo para escuchar: lo que importa es el MIDI que arrastrás a FL.
enum class Preset { Pluck = 0, Keys, Pad, Bell, Sub, None };

struct ZSound : juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

class ZVoice : public juce::SynthesiserVoice
{
public:
    explicit ZVoice (std::atomic<int>& presetRef) : preset (presetRef) {}
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<ZSound*> (s) != nullptr; }
    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override;
    void stopNote (float, bool allowTailOff) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

private:
    float lowpass (float x, float cutoff);

    std::atomic<int>& preset;
    int current = 0;
    juce::ADSR env;
    double freq = 440.0, ph[3] {}, mph = 0.0, t = 0.0;
    float vel = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
};

class PreviewSynth
{
public:
    PreviewSynth();
    void prepare (double sampleRate);
    void render (juce::AudioBuffer<float>&, const juce::MidiBuffer&, int numSamples);
    void allOff() { synth.allNotesOff (0, false); }
    std::atomic<int> preset { 0 };
private:
    juce::Synthesiser synth;
};
}
