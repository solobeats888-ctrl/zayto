#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Estética Viszeversza: negro, rojo bordó, minimalista. Prioridad: que se lea y se entienda.
namespace zcol
{
const juce::Colour bg { 0xff0e0b0c }, panel { 0xff18120f }, panelHi { 0xff221a17 }, line { 0xff342826 };
const juce::Colour accent { 0xff8e1b2c }, accentHi { 0xffd2384f }, text { 0xfff1ebe4 }, dim { 0xffa89c92 };
const juce::Colour tension { 0xffd9a441 }, chord { 0xff6f8fa8 };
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
    juce::String text;
    bool big = false;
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
    void dragOut (const juce::String& kind);
    juce::Label& label (const juce::String& text, float size, bool bold, juce::Colour c);

    ZaytoProcessor& proc;
    ZaytoLook look;
    juce::TooltipWindow tips { this, 400 };

    juce::ComboBox profile;
    juce::Label profileDesc;

    juce::TextButton generate, regenCall, regenResp, regenChords, regenMelody;
    juce::ComboBox respStyle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> respA;

    struct Part { std::string id; juce::String name; juce::TextButton lock, play; juce::Rectangle<int> area; };
    std::array<Part, 5> parts;

    struct Knob
    {
        juce::Slider slider;
        juce::Label name, value, desc;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    std::array<Knob, 12> knobs;

    juce::ComboBox key, progression, structure, bars, sound;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyA, progA, structA, barsA, soundA;
    juce::ToggleButton chordsOn, loop;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chordsA, loopA;
    juce::Slider volume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volA;

    juce::TextButton back, play;
    juce::Label status;
    PianoRoll roll;
    std::array<DragPill, 3> pills;

    juce::OwnedArray<juce::Label> labels;
    std::map<juce::String, juce::Label*> lab;
    juce::Rectangle<int> knobPanel, sidePanel, actionPanel, partPanel;
    int lastVersion = -1;
    bool lastPreview = false;
    juce::String lastListen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZaytoEditor)
};
