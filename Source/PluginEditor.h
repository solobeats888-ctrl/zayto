#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Estética Viszeversza: negro, rojo bordó, minimalista. Prioridad: que se lea y se entienda.
namespace zcol
{
const juce::Colour bg { 0xff0e0b0c }, panel { 0xff18120f }, panelHi { 0xff221a17 }, line { 0xff342826 };
const juce::Colour accent { 0xff8e1b2c }, accentHi { 0xffd2384f }, text { 0xfff1ebe4 }, dim { 0xffa89c92 };
const juce::Colour tension { 0xffd9a441 };
}

class ZaytoLook : public juce::LookAndFeel_V4
{
public:
    ZaytoLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (15.0f)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (15.0f)); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

class PianoRoll : public juce::Component
{
public:
    explicit PianoRoll (ZaytoProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    ZaytoProcessor& proc;
};

class DragPill : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onDrag;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! started && e.getDistanceFromDragStart() > 4) { started = true; if (onDrag) onDrag(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
private:
    bool started = false;
};

class ZaytoEditor : public juce::AudioProcessorEditor,
                    public juce::DragAndDropContainer,
                    private juce::Timer
{
public:
    explicit ZaytoEditor (ZaytoProcessor&);
    ~ZaytoEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh();
    void dragOut();
    void setMode (bool callResponse);
    juce::Label& caption (const juce::String& key, const char* text, float size = 13.0f, bool dimmed = true);

    ZaytoProcessor& proc;
    ZaytoLook look;
    juce::TooltipWindow tips { this, 400 };

    juce::TextButton modeHook, modeCR;

    struct Knob
    {
        juce::Slider slider;
        juce::Label name, desc;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    std::array<Knob, 8> knobs;

    juce::ComboBox key, progression, harmony, sound;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyA, progA, harmA, soundA, barsA;
    juce::ToggleButton guide;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> guideA;
    juce::Slider volume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volA;

    juce::TextButton generate, keepHook, regenerate;

    juce::TextButton newCall, lockCall, propose, develop, otherDev, otherEnd, lockDev, lockEnd, autoBtn;
    std::array<juce::TextButton, 10> chips;
    juce::ComboBox bars;

    juce::TextButton back, play;
    juce::Label status;
    PianoRoll roll;
    DragPill pill;

    juce::OwnedArray<juce::Label> captionLabels;
    std::map<juce::String, juce::Label*> cap;
    juce::Rectangle<int> knobPanel, sidePanel, actionPanel;
    int lastVersion = -1;
    bool lastPreview = false, lastMode = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZaytoEditor)
};
