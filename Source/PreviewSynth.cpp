#include "PreviewSynth.h"

namespace zy
{
void ZVoice::startNote (int note, float velocity, juce::SynthesiserSound*, int)
{
    current = juce::jlimit (0, 4, preset.load());
    freq = juce::MidiMessage::getMidiNoteInHertz (note);
    vel = velocity;
    t = 0.0; mph = 0.0; ic1 = ic2 = 0.0f;
    for (auto& p : ph) p = juce::Random::getSystemRandom().nextDouble();

    juce::ADSR::Parameters p;
    switch ((Preset) current)
    {
        case Preset::Pluck: p = { 0.002f, 0.35f, 0.0f, 0.18f }; break;
        case Preset::Keys:  p = { 0.004f, 0.9f, 0.35f, 0.3f };  break;
        case Preset::Pad:   p = { 0.25f, 0.6f, 0.8f, 0.9f };    break;
        case Preset::Bell:  p = { 0.001f, 1.4f, 0.0f, 0.7f };   break;
        case Preset::Sub:   p = { 0.005f, 0.3f, 0.9f, 0.15f };  break;
        default:            p = { 0.01f, 0.1f, 1.0f, 0.1f };    break;
    }
    env.setSampleRate (getSampleRate());
    env.setParameters (p);
    env.noteOn();
}

void ZVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff) env.noteOff();
    else { env.reset(); clearCurrentNote(); }
}

float ZVoice::lowpass (float x, float cutoff)
{
    const float sr = (float) getSampleRate();
    const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (30.0f, sr * 0.45f, cutoff) / sr);
    const float k = 1.2f;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    return v2;
}

void ZVoice::renderNextBlock (juce::AudioBuffer<float>& out, int start, int num)
{
    if (! isVoiceActive()) return;
    const double sr = getSampleRate(), dt = 1.0 / sr;
    const double inc = freq / sr;
    auto saw = [] (double p) { return (float) (2.0 * p - 1.0); };

    for (int i = 0; i < num; ++i)
    {
        float s = 0.0f;
        switch ((Preset) current)
        {
            case Preset::Pluck:
            {
                float x = 0.5f * (saw (ph[0]) + saw (ph[1]));
                float cut = 600.0f + 5200.0f * (float) std::exp (-t * 9.0) * (0.5f + vel);
                s = lowpass (x, cut);
                ph[0] += inc; ph[1] += inc * 1.006;
                break;
            }
            case Preset::Keys:
            {
                const double w = juce::MathConstants<double>::twoPi;
                s = (float) (std::sin (w * ph[0]) + 0.35 * std::sin (w * ph[0] * 2.0) * std::exp (-t * 4.0)
                             + 0.12 * std::sin (w * ph[0] * 3.0) * std::exp (-t * 8.0));
                s *= 0.8f;
                ph[0] += inc;
                break;
            }
            case Preset::Pad:
            {
                float x = (saw (ph[0]) + saw (ph[1]) + saw (ph[2])) / 3.0f;
                s = lowpass (x, 1300.0f + 500.0f * (float) std::sin (t * 1.3));
                ph[0] += inc; ph[1] += inc * 1.008; ph[2] += inc * 0.993;
                break;
            }
            case Preset::Bell:
            {
                const double w = juce::MathConstants<double>::twoPi;
                double index = 3.0 * std::exp (-t * 3.5);
                s = (float) std::sin (w * ph[0] + index * std::sin (w * mph)) * 0.8f;
                ph[0] += inc; mph += inc * 3.5;
                break;
            }
            case Preset::Sub:
            {
                const double w = juce::MathConstants<double>::twoPi;
                s = (float) (std::sin (w * ph[0]) + 0.15 * std::sin (w * ph[0] * 2.0));
                ph[0] += inc;
                break;
            }
            default: break;
        }
        for (auto& p : ph) if (p >= 1.0) p -= 1.0;
        if (mph >= 1.0) mph -= 1.0;

        const float a = env.getNextSample() * vel * 0.3f;
        for (int c = 0; c < out.getNumChannels(); ++c)
            out.addSample (c, start + i, s * a);
        t += dt;

        if (! env.isActive()) { clearCurrentNote(); break; }
    }
}

//==============================================================================
PreviewSynth::PreviewSynth()
{
    for (int i = 0; i < 16; ++i) synth.addVoice (new ZVoice (preset));
    synth.addSound (new ZSound());
}

void PreviewSynth::prepare (double sampleRate) { synth.setCurrentPlaybackSampleRate (sampleRate); }

void PreviewSynth::render (juce::AudioBuffer<float>& buf, const juce::MidiBuffer& midi, int numSamples)
{
    synth.renderNextBlock (buf, midi, 0, numSamples);
}
}
