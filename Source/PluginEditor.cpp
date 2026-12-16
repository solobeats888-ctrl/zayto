#include "PluginEditor.h"

using juce::String;
static String U (const char* s) { return String::fromUTF8 (s); }

static String shortLabel (const std::string& mode)
{
    static const std::map<std::string, const char*> m {
        { "ECHO", "eco" }, { "ANSWER_UP", "arriba" }, { "ANSWER_DOWN", "abajo" }, { "RHYTHMIC_FLIP", "otro ritmo" },
        { "MELODIC_VARIATION", "otro dibujo" }, { "GOSPEL_FILL", "relleno gospel" }, { "SPARSE_ANSWER", "pocas notas" },
        { "TENSION_RELEASE", "tensión" }, { "QUESTION_QUESTION", "pregunta" } };
    auto it = m.find (mode);
    return it == m.end() ? String (mode) : U (it->second);
}

//==============================================================================
ZaytoLook::ZaytoLook()
{
    setColour (juce::ResizableWindow::backgroundColourId, zcol::bg);
    setColour (juce::Label::textColourId, zcol::text);
    setColour (juce::ComboBox::textColourId, zcol::text);
    setColour (juce::ComboBox::backgroundColourId, zcol::panel);
    setColour (juce::ComboBox::outlineColourId, zcol::line);
    setColour (juce::PopupMenu::backgroundColourId, zcol::panelHi);
    setColour (juce::PopupMenu::textColourId, zcol::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, zcol::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, zcol::text);
    setColour (juce::TextButton::textColourOffId, zcol::text);
    setColour (juce::TextButton::textColourOnId, zcol::text);
    setColour (juce::ToggleButton::textColourId, zcol::text);
    setColour (juce::ToggleButton::tickColourId, zcol::accentHi);
    setColour (juce::ToggleButton::tickDisabledColourId, zcol::dim);
    setColour (juce::Slider::thumbColourId, zcol::accentHi);
    setColour (juce::Slider::trackColourId, zcol::accent);
    setColour (juce::Slider::backgroundColourId, zcol::line);
    setColour (juce::Slider::textBoxTextColourId, zcol::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, zcol::panelHi);
    setColour (juce::TooltipWindow::textColourId, zcol::text);
    setColour (juce::TooltipWindow::outlineColourId, zcol::line);
}

void ZaytoLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (size, size);
    const auto c = r.getCentre();
    const float rad = size * 0.5f, ang = a0 + pos * (a1 - a0);
    juce::Path bgArc, valArc;
    bgArc.addCentredArc (c.x, c.y, rad - 4, rad - 4, 0, a0, a1, true);
    valArc.addCentredArc (c.x, c.y, rad - 4, rad - 4, 0, a0, ang, true);
    g.setColour (zcol::line);
    g.strokePath (bgArc, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (zcol::accentHi);
    g.strokePath (valArc, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (zcol::panelHi.brighter (0.08f));
    g.fillEllipse (r.reduced (rad * 0.3f));
    juce::Point<float> tip (c.x + (rad * 0.58f) * std::sin (ang), c.y - (rad * 0.58f) * std::cos (ang));
    g.setColour (zcol::text);
    g.drawLine ({ c, tip }, 2.5f);
}

void ZaytoLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState(), primary = (bool) b.getProperties()["primary"];
    auto fill = (on || primary) ? zcol::accent : zcol::panelHi;
    if (! b.isEnabled()) fill = zcol::panel;
    else if (down) fill = fill.brighter (0.25f);
    else if (over) fill = fill.brighter (0.12f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (! b.isEnabled() ? zcol::line : ((on || primary) ? zcol::accentHi : zcol::line.brighter (0.3f)));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
}

void ZaytoLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    float fs = b.getProperties().contains ("fs") ? (float) b.getProperties()["fs"] : 15.0f;
    g.setFont (juce::FontOptions (fs, juce::Font::bold));
    g.setColour (b.isEnabled() ? zcol::text : zcol::dim.withAlpha (0.6f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 2), juce::Justification::centred, 2, 0.9f);
}

void ZaytoLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (zcol::panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (zcol::line.brighter (0.3f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5, ay - 2.5f, ax + 5, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (zcol::dim);
    g.fillPath (arrow);
}

void ZaytoLook::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (zcol::panel);
    g.fillRoundedRectangle (r, 8.0f);
    const auto& c = proc.current();
    const int bars = c.params.bars;
    if (c.notes.empty() || bars <= 0) return;

    // leyenda de colores
    struct Item { const char* t; juce::Colour col; };
    const Item legend[] { { "nota del acorde", zcol::accentHi }, { "de paso", zcol::accent.brighter (0.35f) },
                          { "tensión que resuelve", zcol::tension }, { "adorno", zcol::dim } };
    float lx = r.getRight() - 470;
    g.setFont (juce::FontOptions (12.0f));
    for (auto& it : legend)
    {
        g.setColour (it.col);
        g.fillRoundedRectangle (lx, r.getY() + 9, 10, 10, 2);
        g.setColour (zcol::dim);
        auto tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), U (it.t));
        g.drawText (U (it.t), (int) lx + 14, (int) r.getY() + 5, (int) tw + 4, 18, juce::Justification::left);
        lx += tw + 34;
    }

    auto area = r.reduced (12.0f, 8.0f).withTrimmedTop (34.0f);
    int lo = 127, hi = 0;
    for (auto& n : c.notes) { lo = juce::jmin (lo, n.midi); hi = juce::jmax (hi, n.midi); }
    lo -= 2; hi += 2;
    const float rowH = area.getHeight() / (float) (hi - lo + 1);
    const float total = (float) (bars * zy::TICKS_PER_BAR);
    auto xOf = [&] (double t) { return area.getX() + (float) (t / total) * area.getWidth(); };

    for (int b = 0; b <= bars; ++b)
    {
        float x = xOf (b * zy::TICKS_PER_BAR);
        g.setColour (b % 4 == 0 ? zcol::line.brighter (0.4f) : zcol::line);
        g.drawVerticalLine ((int) x, area.getY() - 16, area.getBottom());
        if (b == bars) break;
        if (bars <= 8)
            for (int q = 1; q < 4; ++q)
            {
                g.setColour (zcol::line.withAlpha (0.4f));
                g.drawVerticalLine ((int) xOf (b * zy::TICKS_PER_BAR + q * zy::TICKS_PER_BEAT), area.getY(), area.getBottom());
            }
        auto& ch = c.chords[(size_t) b];
        int pc = zy::pymod (c.params.rootNote + zy::MINOR[(size_t) zy::pymod (ch.root, 7)], 12);
        String q = ch.quality == "m" ? "m" : ch.quality == "m7" ? "m7" : ch.quality == "maj7" ? "maj7" : ch.quality == "7" ? "7" : "";
        String lab = String (zy::NOTE_NAMES[pc]) + q;
        if (proc.currentView() == ZaytoProcessor::View::Phrase && b < (int) c.plan.size())
        {
            static const std::map<std::string, const char*> roleName { { "C", "CALL" }, { "R", "RESP" }, { "D", "DES" },
                                                                    { "D2", "DES" }, { "D3", "DES" }, { "Z", "FINAL" } };
            auto it = roleName.find (c.plan[(size_t) b].motif);
            if (it != roleName.end()) lab = String (it->second) + U ("  ·  ") + lab;
        }
        else if (proc.currentView() == ZaytoProcessor::View::Pair || proc.currentView() == ZaytoProcessor::View::Call)
            lab = (b == 0 ? String ("CALL  ·  ") : String ("RESPUESTA  ·  ")) + lab;
        g.setColour (zcol::text.withAlpha (0.85f));
        g.setFont (juce::FontOptions (bars > 8 ? 11.0f : 12.5f, juce::Font::bold));
        g.drawText (lab, (int) x + 5, (int) area.getY() - 18, (int) (area.getWidth() / bars) - 6, 16, juce::Justification::left);
    }
    for (auto& n : c.notes)
    {
        float x0 = xOf (n.tick), x1 = xOf (n.tick + n.dur);
        float y = area.getBottom() - (float) (n.midi - lo + 1) * rowH;
        auto col = n.func == "anchor" ? zcol::accentHi : n.func == "tension" ? zcol::tension
                 : (n.func == "ornament" || n.func == "chromatic") ? zcol::dim : zcol::accent.brighter (0.35f);
        g.setColour (col.withAlpha (0.45f + 0.55f * (float) n.vel / 115.0f));
        g.fillRoundedRectangle (x0 + 0.5f, y + 1, juce::jmax (2.5f, x1 - x0 - 1.0f), juce::jmax (3.0f, rowH - 2), 2.0f);
    }
    double ppq = proc.previewPpq();
    if (ppq >= 0)
    {
        float x = xOf (ppq / zy::GRID_TO_PPQ);
        g.setColour (zcol::text);
        g.drawVerticalLine ((int) x, area.getY() - 16, area.getBottom());
    }
}

void DragPill::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isMouseOver() ? zcol::accent : zcol::panelHi);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (zcol::accentHi);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
    g.setColour (zcol::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (U ("⇣  ARRASTRÁ EL MIDI A FL"), getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
juce::Label& ZaytoEditor::caption (const String& keyName, const char* text, float size, bool dimmed)
{
    auto* l = captionLabels.add (new juce::Label());
    l->setText (U (text), juce::dontSendNotification);
    l->setFont (juce::FontOptions (size, dimmed ? juce::Font::plain : juce::Font::bold));
    l->setColour (juce::Label::textColourId, dimmed ? zcol::dim : zcol::text);
    l->setJustificationType (juce::Justification::topLeft);
    l->setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (l);
    cap[keyName] = l;
    return *l;
}

ZaytoEditor::ZaytoEditor (ZaytoProcessor& p) : AudioProcessorEditor (&p), proc (p), roll (p)
{
    setLookAndFeel (&look);

    // --- modos
    modeHook.setButtonText (U ("HOOK  ·  AAAB"));
    modeCR.setButtonText (U ("CALL & RESPONSE"));
    for (auto* b : { &modeHook, &modeCR })
    {
        b->getProperties().set ("fs", 15.0f);
        addAndMakeVisible (*b);
    }
    modeHook.onClick = [this] { setMode (false); };
    modeCR.onClick = [this] { setMode (true); };
    caption ("modeExplain", "", 14.0f);

    // --- perillas
    const char* ids[8] { "hook", "bounce", "density", "variation", "register", "tension", "chordMovement", "humanize" };
    const char* names[8] { "HOOK", "BOUNCE", "DENSITY", "VARIATION", "REGISTER", "TENSION", "CHORD MOVEMENT", "HUMANIZE" };
    const char* descs[8] {
        "Cuánto se repite el motivo. Alto: insistente.",
        "Ritmo: tranquilo → sincopado → tresillos.",
        "Cantidad de notas por compás.",
        "Cuánto cambia el motivo al repetirse.",
        "Registro: grave → agudo.",
        "Color: tensiones (9na, sus) que resuelven.",
        "Acordes: pocos cambios → cuatro con V7.",
        "Toque humano: dinámica y timing." };
    for (int i = 0; i < 8; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 20);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxTextColourId, zcol::text);
        k.name.setText (names[i], juce::dontSendNotification);
        k.name.setJustificationType (juce::Justification::centred);
        k.name.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        k.desc.setText (U (descs[i]), juce::dontSendNotification);
        k.desc.setJustificationType (juce::Justification::centredTop);
        k.desc.setFont (juce::FontOptions (12.5f));
        k.desc.setColour (juce::Label::textColourId, zcol::dim);
        k.desc.setMinimumHorizontalScale (1.0f);   // que pase a 2 líneas en vez de achicarse
        for (auto* c : { (juce::Component*) &k.slider, (juce::Component*) &k.name, (juce::Component*) &k.desc }) addAndMakeVisible (c);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
    }
    caption ("knobTitle", "PERILLAS  —  moverlas vuelve a generar con la misma semilla: escuchás qué hace cada una", 13.0f);

    // --- tonalidad, acordes, preview
    caption ("sideTitle", "TONALIDAD Y ACORDES", 14.0f, false);
    caption ("keyL", "Tonalidad", 13.0f);
    caption ("progL", "Progresión", 13.0f);
    caption ("harmL", "Armonía  ·  FOUNDATION: tríadas  ·  GOSPEL: 7mas y V7", 13.0f);
    caption ("prevTitle", "PARA ESCUCHAR ACÁ ADENTRO", 14.0f, false);
    caption ("soundL", "Sonido", 13.0f);
    caption ("volL", "Volumen", 13.0f);
    key.addItemList (ZaytoProcessor::keyNames(), 1);
    juce::StringArray progs;
    for (auto& s : ZaytoProcessor::progressionChoices()) progs.add (s.replace ("-", U ("  ")));
    progression.addItemList (progs, 1);
    harmony.addItemList ({ "FOUNDATION", "GOSPEL" }, 1);
    sound.addItemList ({ "Piano", "Campana", "Pluck" }, 1);
    for (auto* c : { &key, &progression, &harmony, &sound }) addAndMakeVisible (*c);
    keyA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", key);
    progA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "progression", progression);
    harmA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "harmony", harmony);
    soundA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "sound", sound);
    guide.setButtonText (U ("Sumar acordes y bajo de guía (no se exportan)"));
    guideA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "guide", guide);
    addAndMakeVisible (guide);
    volume.setSliderStyle (juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "volume", volume);
    addAndMakeVisible (volume);

    // --- HOOK AAAB
    generate.setButtonText ("GENERATE");
    keepHook.setButtonText ("KEEP HOOK");
    regenerate.setButtonText ("REGENERATE");
    generate.getProperties().set ("primary", true);
    for (auto* b : { &generate, &keepHook, &regenerate }) { b->getProperties().set ("fs", 18.0f); addAndMakeVisible (*b); }
    caption ("genC", "Idea nueva. No repite los últimos motivos.", 13.0f);
    caption ("keepC", "Deja fijo el motivo y cambia acordes y variaciones. Tocalo otra vez para soltarlo.", 13.0f);
    caption ("regenC", "Mismo motivo y mismos acordes: otra versión.", 13.0f);
    generate.onClick = [this] { proc.generateNew(); refresh(); };
    keepHook.onClick = [this] { proc.keepHookToggle(); refresh(); };
    regenerate.onClick = [this] { proc.regenerate(); refresh(); };

    // --- CALL & RESPONSE
    caption ("s1", "1  ·  CALL", 16.0f, false);
    caption ("s2", "2  ·  RESPUESTAS", 16.0f, false);
    caption ("s3", "3  ·  FRASE COMPLETA", 16.0f, false);
    caption ("s1c", "El motivo que pregunta. Si te gusta, fijalo.", 13.0f);
    caption ("s2c", "Tocá una respuesta para escucharla después del CALL.", 13.0f);
    caption ("s3c", "Arma la frase con la respuesta elegida.", 13.0f);
    caption ("barsL", "Compases", 13.0f);
    newCall.setButtonText ("NUEVO CALL");
    lockCall.setButtonText ("FIJAR CALL");
    propose.setButtonText ("PEDIR 10 RESPUESTAS");
    develop.setButtonText ("DESARROLLAR");
    otherDev.setButtonText ("OTRO DESARROLLO");
    otherEnd.setButtonText ("OTRO FINAL");
    lockDev.setButtonText ("FIJAR DESARROLLO");
    lockEnd.setButtonText ("FIJAR FINAL");
    autoBtn.setButtonText (U ("TODO AUTOMÁTICO"));
    newCall.getProperties().set ("primary", true);
    develop.getProperties().set ("primary", true);
    for (auto* b : { &newCall, &propose, &develop }) b->getProperties().set ("fs", 16.0f);
    for (auto* b : { &lockCall, &otherDev, &otherEnd, &lockDev, &lockEnd, &autoBtn }) b->getProperties().set ("fs", 13.0f);
    newCall.onClick = [this] { proc.crNewCall(); refresh(); };
    lockCall.onClick = [this] { proc.crToggleLockCall(); refresh(); };
    propose.onClick = [this] { proc.crPropose(); refresh(); };
    develop.onClick = [this] { proc.crDevelop(); refresh(); };
    otherDev.onClick = [this] { proc.crOtherDevelopment(); refresh(); };
    otherEnd.onClick = [this] { proc.crOtherEnding(); refresh(); };
    lockDev.onClick = [this] { proc.crToggleLock ("development"); refresh(); };
    lockEnd.onClick = [this] { proc.crToggleLock ("resolution"); refresh(); };
    autoBtn.onClick = [this] { proc.crAuto(); refresh(); };
    autoBtn.setTooltip (U ("Hace los 3 pasos solo: CALL, elige una respuesta y desarrolla."));
    for (auto* b : { &newCall, &lockCall, &propose, &develop, &otherDev, &otherEnd, &lockDev, &lockEnd, &autoBtn }) addAndMakeVisible (*b);
    for (int i = 0; i < 10; ++i)
    {
        chips[(size_t) i].getProperties().set ("fs", 13.0f);
        chips[(size_t) i].onClick = [this, i] { proc.crSelect (i); refresh(); };
        addAndMakeVisible (chips[(size_t) i]);
    }
    bars.addItemList ({ "2", "4", "8", "16" }, 1);
    barsA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "crBars", bars);
    addAndMakeVisible (bars);

    // --- comunes
    back.setButtonText (U ("◀  ANTERIOR"));
    play.setButtonText (U ("▶  ESCUCHAR"));
    back.getProperties().set ("fs", 15.0f);
    play.getProperties().set ("fs", 16.0f);
    back.setTooltip (U ("Vuelve a lo que había antes del último botón."));
    play.setTooltip (U ("Suena adentro del plugin. Si FL está en play, sigue el proyecto."));
    back.onClick = [this] { proc.goBack(); refresh(); };
    play.onClick = [this] { proc.togglePreview(); refresh(); };
    addAndMakeVisible (back);
    addAndMakeVisible (play);
    status.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    status.setColour (juce::Label::textColourId, zcol::text);
    addAndMakeVisible (status);
    addAndMakeVisible (roll);
    pill.onDrag = [this] { dragOut(); };
    pill.setTooltip (U ("Arrastrá este botón al piano roll o al playlist de FL. Exporta lo que se ve abajo."));
    addAndMakeVisible (pill);

    setSize (1080, 860);
    lastMode = proc.callResponseMode();
    refresh();
    startTimerHz (30);
}

ZaytoEditor::~ZaytoEditor() { stopTimer(); setLookAndFeel (nullptr); }

void ZaytoEditor::setMode (bool callResponse)
{
    if (auto* prm = proc.apvts.getParameter ("mode"))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (callResponse ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void ZaytoEditor::paint (juce::Graphics& g)
{
    g.fillAll (zcol::bg);
    g.setColour (zcol::text);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("ZAYTO", 24, 14, 120, 40, juce::Justification::left);
    g.setColour (zcol::accentHi);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (U ("MODO ZAYTOVEN"), 130, 28, 130, 18, juce::Justification::left);
    g.setColour (zcol::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (U ("Viszeversza · uso personal"), getWidth() - 220, 28, 196, 18, juce::Justification::right);

    for (auto r : { knobPanel, sidePanel, actionPanel })
    {
        g.setColour (zcol::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
    }
    if (proc.callResponseMode())
    {
        g.setColour (zcol::line);
        for (auto* k : { "s2", "s3" })
            if (auto* l = cap[k]) g.drawVerticalLine (l->getX() - 14, (float) actionPanel.getY() + 14, (float) actionPanel.getBottom() - 14);
    }
}

void ZaytoEditor::resized()
{
    const int W = getWidth();
    modeHook.setBounds (290, 16, 200, 40);
    modeCR.setBounds (500, 16, 210, 40);
    cap["modeExplain"]->setBounds (24, 64, W - 48, 22);

    // --- perillas
    knobPanel = { 20, 92, 660, 316 };
    cap["knobTitle"]->setBounds (knobPanel.getX() + 16, knobPanel.getY() + 10, knobPanel.getWidth() - 32, 18);
    auto ka = knobPanel.reduced (10, 0).withTrimmedTop (34).withTrimmedBottom (6);
    const int kw = ka.getWidth() / 4, kh = ka.getHeight() / 2;
    for (int i = 0; i < 8; ++i)
    {
        juce::Rectangle<int> cell (ka.getX() + (i % 4) * kw, ka.getY() + (i / 4) * kh, kw, kh);
        auto& k = knobs[(size_t) i];
        k.name.setBounds (cell.removeFromTop (20));
        k.desc.setBounds (cell.removeFromBottom (34).reduced (6, 0));
        k.slider.setBounds (cell.reduced (24, 0));
    }

    // --- tonalidad y acordes
    sidePanel = { 696, 92, W - 716, 316 };
    auto s = sidePanel.reduced (16, 10);
    cap["sideTitle"]->setBounds (s.removeFromTop (20));
    auto row = [&] (const char* lab, juce::ComboBox& cb)
    {
        cap[lab]->setBounds (s.removeFromTop (18));
        cb.setBounds (s.removeFromTop (30));
        s.removeFromTop (6);
    };
    row ("keyL", key);
    row ("progL", progression);
    row ("harmL", harmony);
    s.removeFromTop (4);
    cap["prevTitle"]->setBounds (s.removeFromTop (20));
    auto sr = s.removeFromTop (30);
    cap["soundL"]->setBounds (sr.removeFromLeft (60).withTrimmedTop (6));
    sound.setBounds (sr.removeFromLeft (130));
    sr.removeFromLeft (14);
    cap["volL"]->setBounds (sr.removeFromLeft (62).withTrimmedTop (6));
    volume.setBounds (sr);
    s.removeFromTop (6);
    guide.setBounds (s.removeFromTop (26));

    // --- acciones
    const bool crModeNow = proc.callResponseMode();
    actionPanel = { 20, 420, W - 40, crModeNow ? 196 : 132 };
    auto a = actionPanel.reduced (18, 14);
    const bool crMode = proc.callResponseMode();
    for (auto* c : { (juce::Component*) &generate, (juce::Component*) &keepHook, (juce::Component*) &regenerate,
                     (juce::Component*) cap["genC"], (juce::Component*) cap["keepC"], (juce::Component*) cap["regenC"] })
        c->setVisible (! crMode);
    for (auto* c : { (juce::Component*) &newCall, (juce::Component*) &lockCall, (juce::Component*) &propose,
                     (juce::Component*) &develop, (juce::Component*) &otherDev, (juce::Component*) &otherEnd,
                     (juce::Component*) &lockDev, (juce::Component*) &lockEnd, (juce::Component*) &autoBtn,
                     (juce::Component*) &bars, (juce::Component*) cap["s1"], (juce::Component*) cap["s2"],
                     (juce::Component*) cap["s3"], (juce::Component*) cap["s1c"], (juce::Component*) cap["s2c"],
                     (juce::Component*) cap["s3c"], (juce::Component*) cap["barsL"] })
        c->setVisible (crMode);
    for (int i = 0; i < 10; ++i) chips[(size_t) i].setVisible (crMode && i < (int) proc.crOptions().size());

    if (! crMode)
    {
        const int bw = (a.getWidth() - 40) / 3;
        auto col = [&] (juce::TextButton& b, const char* c)
        {
            auto r = a.removeFromLeft (bw);
            a.removeFromLeft (20);
            b.setBounds (r.removeFromTop (62));
            r.removeFromTop (8);
            cap[c]->setBounds (r);
        };
        col (generate, "genC");
        col (keepHook, "keepC");
        col (regenerate, "regenC");
    }
    else
    {
        auto c1 = a.removeFromLeft (250);
        a.removeFromLeft (28);
        auto c3 = a.removeFromRight (300);
        a.removeFromRight (28);
        auto c2 = a;
        cap["s1"]->setBounds (c1.removeFromTop (22));
        cap["s1c"]->setBounds (c1.removeFromTop (20));
        c1.removeFromTop (6);
        newCall.setBounds (c1.removeFromTop (48));
        c1.removeFromTop (8);
        auto r1 = c1.removeFromTop (36);
        lockCall.setBounds (r1.removeFromLeft (r1.getWidth() / 2 - 4));
        r1.removeFromLeft (8);
        autoBtn.setBounds (r1);

        cap["s2"]->setBounds (c2.removeFromTop (22));
        cap["s2c"]->setBounds (c2.removeFromTop (20));
        c2.removeFromTop (6);
        propose.setBounds (c2.removeFromTop (40).removeFromLeft (260));
        c2.removeFromTop (8);
        const int cw = (c2.getWidth() - 4 * 6) / 5, chh = (c2.getHeight() - 6) / 2;
        for (int i = 0; i < 10; ++i)
            chips[(size_t) i].setBounds (c2.getX() + (i % 5) * (cw + 6), c2.getY() + (i / 5) * (chh + 6), cw, chh);

        cap["s3"]->setBounds (c3.removeFromTop (22));
        cap["s3c"]->setBounds (c3.removeFromTop (20));
        c3.removeFromTop (6);
        auto r3 = c3.removeFromTop (40);
        cap["barsL"]->setBounds (r3.removeFromLeft (70).withTrimmedTop (11));
        bars.setBounds (r3.removeFromLeft (64).reduced (0, 4));
        r3.removeFromLeft (10);
        develop.setBounds (r3);
        c3.removeFromTop (8);
        auto r4 = c3.removeFromTop (30);
        otherDev.setBounds (r4.removeFromLeft (r4.getWidth() / 2 - 3));
        r4.removeFromLeft (6);
        otherEnd.setBounds (r4);
        c3.removeFromTop (6);
        auto r5 = c3.removeFromTop (30);
        lockDev.setBounds (r5.removeFromLeft (r5.getWidth() / 2 - 3));
        r5.removeFromLeft (6);
        lockEnd.setBounds (r5);
    }

    // --- estado, piano roll y barra de abajo
    status.setBounds (24, actionPanel.getBottom() + 10, W - 48, 22);
    auto bottom = juce::Rectangle<int> (20, getHeight() - 62, W - 40, 46);
    play.setBounds (bottom.removeFromLeft (200));
    bottom.removeFromLeft (12);
    back.setBounds (bottom.removeFromLeft (170));
    pill.setBounds (bottom.removeFromRight (340));
    const int rollTop = status.getBottom() + 4;
    roll.setBounds (20, rollTop, W - 40, getHeight() - 62 - 12 - rollTop);
}

void ZaytoEditor::refresh()
{
    const bool crMode = proc.callResponseMode();
    modeHook.setToggleState (! crMode, juce::dontSendNotification);
    modeCR.setToggleState (crMode, juce::dontSendNotification);
    cap["modeExplain"]->setText (crMode
        ? U ("CALL & RESPONSE: una frase que pregunta (CALL) y otra que contesta. Elegís la respuesta y el motor arma la frase.")
        : U ("HOOK  ·  AAAB: un motivo que se repite tres veces y el cuarto compás cambia. Tocá GENERATE y escuchá."),
        juce::dontSendNotification);

    keepHook.setToggleState (proc.isHookLocked(), juce::dontSendNotification);
    keepHook.setButtonText (proc.isHookLocked() ? U ("HOOK FIJO  ✓") : U ("KEEP HOOK"));

    lockCall.setToggleState (proc.crCallLocked(), juce::dontSendNotification);
    lockCall.setButtonText (proc.crCallLocked() ? U ("CALL FIJO ✓") : U ("FIJAR CALL"));
    newCall.setEnabled (! proc.crCallLocked());
    newCall.setTooltip (proc.crCallLocked() ? U ("El CALL está fijo. Tocá CALL FIJO para soltarlo.") : U ("Un CALL nuevo."));
    const bool phrase = proc.currentView() == ZaytoProcessor::View::Phrase;
    otherDev.setEnabled (phrase && ! proc.crLocked ("development"));
    otherEnd.setEnabled (phrase && ! proc.crLocked ("resolution"));
    lockDev.setEnabled (phrase);
    lockEnd.setEnabled (phrase);
    lockDev.setToggleState (proc.crLocked ("development"), juce::dontSendNotification);
    lockEnd.setToggleState (proc.crLocked ("resolution"), juce::dontSendNotification);
    lockDev.setButtonText (proc.crLocked ("development") ? U ("DESARROLLO FIJO ✓") : U ("FIJAR DESARROLLO"));
    lockEnd.setButtonText (proc.crLocked ("resolution") ? U ("FINAL FIJO ✓") : U ("FIJAR FINAL"));
    const auto& opts = proc.crOptions();
    for (int i = 0; i < 10; ++i)
    {
        auto& c = chips[(size_t) i];
        if (i < (int) opts.size())
        {
            c.setButtonText (String (i + 1) + U ("  ·  ") + shortLabel (opts[(size_t) i].mode));
            c.setTooltip (U ("Respuesta ") + String (i + 1) + ": " + String::fromUTF8 (zy::modeLabel (opts[(size_t) i].mode).c_str()));
            c.setToggleState (i == proc.crSelected(), juce::dontSendNotification);
        }
        c.setVisible (crMode && i < (int) opts.size());
    }

    back.setEnabled (proc.canGoBack());
    play.setToggleState (proc.isPreviewing(), juce::dontSendNotification);
    play.setButtonText (proc.isPreviewing() ? U ("■  PARAR") : U ("▶  ESCUCHAR"));
    status.setText (proc.statusText(), juce::dontSendNotification);
    lastVersion = proc.version();
    if (crMode != lastMode) { lastMode = crMode; resized(); repaint(); }
    roll.repaint();
}

void ZaytoEditor::timerCallback()
{
    if (proc.version() != lastVersion || proc.isPreviewing() != lastPreview || proc.callResponseMode() != lastMode)
    {
        lastPreview = proc.isPreviewing();
        refresh();
    }
    if (proc.isPreviewing()) roll.repaint();
}

void ZaytoEditor::dragOut()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ZAYTO MIDI");
    dir.createDirectory();
    auto f = dir.getChildFile (proc.midiFileName());
    auto data = proc.leadMidi();
    if (! f.replaceWithData (data.getData(), data.getSize())) return;
    performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
