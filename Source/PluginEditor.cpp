#include "PluginEditor.h"

using juce::String;
static String U (const char* s) { return String::fromUTF8 (s); }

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
    const auto& s = proc.song();
    const auto& c = s.melody;
    const int bars = c.params.bars;
    if (bars <= 0) return;

    auto area = r.reduced (12.0f, 8.0f).withTrimmedTop (22.0f);
    const float total = (float) (bars * zy::TICKS_PER_BAR);
    auto xOf = [&] (double t) { return area.getX() + (float) (t / total) * area.getWidth(); };

    // rango que se está escuchando
    if (proc.isPreviewing())
    {
        auto [a, b] = proc.listenRange();
        g.setColour (zcol::accent.withAlpha (0.12f));
        g.fillRect (juce::Rectangle<float> (xOf (a * 48.0), r.getY() + 2, xOf (b * 48.0) - xOf (a * 48.0), r.getHeight() - 4));
    }

    // compases y secciones
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    for (int b = 0; b <= bars; ++b)
    {
        const float x = xOf (b * 48.0);
        g.setColour (zcol::line.brighter (b % 4 == 0 ? 0.4f : 0.1f));
        g.drawVerticalLine ((int) x, area.getY() - 2, area.getBottom());
        if (b < bars && b < (int) s.sections.size())
        {
            static const std::map<std::string, const char*> nm { { "CALL", "CALL" }, { "RESP", "RESPONSE" }, { "DES", "DESARROLLO" },
                                                                 { "FINAL", "FINAL" }, { "A", "A (hook)" }, { "B", "B" } };
            auto it = nm.find (s.sections[(size_t) b]);
            g.setColour (s.sections[(size_t) b] == "CALL" || s.sections[(size_t) b] == "A" ? zcol::accentHi : zcol::dim);
            g.drawText (String (b + 1) + "  " + U (it == nm.end() ? s.sections[(size_t) b].c_str() : it->second),
                        (int) x + 5, (int) r.getY() + 4, (int) (xOf ((b + 1) * 48.0) - x) - 6, 16, juce::Justification::left, true);
        }
    }

    // carril de acordes (abajo) y melodía (arriba)
    const float split = area.getY() + area.getHeight() * 0.64f;
    auto melArea = area.withBottom (split - 6);
    auto chArea = area.withTop (split + 4);
    g.setColour (zcol::line);
    g.drawHorizontalLine ((int) split, area.getX(), area.getRight());

    int clo = 127, chi = 0;
    for (auto& h : s.harmony) { for (int m : h.rh) { clo = juce::jmin (clo, m); chi = juce::jmax (chi, m); } for (int m : h.lh) { clo = juce::jmin (clo, m); chi = juce::jmax (chi, m); } }
    if (clo > chi) { clo = 36; chi = 72; }
    const float crow = (chArea.getHeight() - 16) / (float) (chi - clo + 1);
    for (auto& h : s.harmony)
    {
        const float x0 = xOf (h.start), x1 = xOf (h.start + h.dur);
        g.setColour ((h.passing ? zcol::tension : zcol::chord).withAlpha (0.14f));
        g.fillRoundedRectangle (x0 + 1, chArea.getY(), x1 - x0 - 2, chArea.getHeight(), 4.0f);
        auto drawNote = [&] (int m, float alpha) {
            const float y = chArea.getY() + 16 + (chi - m) * crow;
            g.setColour ((h.passing ? zcol::tension : zcol::chord).withAlpha (alpha));
            g.fillRoundedRectangle (x0 + 2, y, x1 - x0 - 4, juce::jmax (2.0f, crow - 1), 1.5f);
        };
        for (int m : h.lh) drawNote (m, 0.55f);
        for (int m : h.rh) drawNote (m, 0.9f);
        g.setColour (h.passing ? zcol::tension : zcol::text);
        g.setFont (juce::FontOptions (h.passing ? 11.0f : 13.0f, juce::Font::bold));
        g.drawText (String (h.name()), (int) x0 + 4, (int) chArea.getY() + 1, (int) (x1 - x0) - 6, 14, juce::Justification::left, true);
    }

    if (! c.notes.empty())
    {
        int lo = 127, hi = 0;
        for (auto& n : c.notes) { lo = juce::jmin (lo, n.midi); hi = juce::jmax (hi, n.midi); }
        lo -= 2; hi += 2;
        const float rowH = melArea.getHeight() / (float) (hi - lo + 1);
        for (auto& n : c.notes)
        {
            auto col = n.func == "anchor" ? zcol::accentHi
                     : n.func == "tension" ? zcol::tension
                     : (n.func == "ornament" || n.func == "chromatic") ? zcol::dim
                     : zcol::accent.brighter (0.35f);
            const float x0 = xOf (n.tick), x1 = xOf (n.tick + n.dur);
            g.setColour (col);
            g.fillRoundedRectangle (x0, melArea.getY() + (hi - n.midi) * rowH, juce::jmax (3.0f, x1 - x0 - 1.5f), juce::jmax (3.0f, rowH - 1.0f), 2.0f);
        }
    }

    const double t = proc.previewTick();
    if (t >= 0)
    {
        const float x = xOf (t / zy::GRID_TO_PPQ);
        g.setColour (zcol::text);
        g.drawVerticalLine ((int) x, area.getY() - 2, area.getBottom());
    }
}

void DragPill::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isMouseOver() ? zcol::accent : (big ? zcol::accent.withAlpha (0.55f) : zcol::panelHi));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (zcol::accentHi);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
    g.setColour (zcol::text);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (text, getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
juce::Label& ZaytoEditor::label (const String& text, float size, bool bold, juce::Colour c)
{
    auto* l = labels.add (new juce::Label());
    l->setText (text, juce::dontSendNotification);
    l->setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    l->setColour (juce::Label::textColourId, c);
    l->setJustificationType (juce::Justification::topLeft);
    l->setMinimumHorizontalScale (1.0f);
    l->setInterceptsMouseClicks (false, false);
    addAndMakeVisible (l);
    lab[text] = l;
    return *l;
}

ZaytoEditor::ZaytoEditor (ZaytoProcessor& p) : AudioProcessorEditor (&p), proc (p), roll (p)
{
    setLookAndFeel (&look);

    // PERFIL
    for (size_t i = 0; i < zy::profiles().size(); ++i) profile.addItem (U (zy::profiles()[i].name.c_str()), (int) i + 1);
    profile.setSelectedId ((int) proc.getParam ("profile") + 1, juce::dontSendNotification);
    profile.onChange = [this] { proc.applyProfile (profile.getSelectedId() - 1); };
    profile.setTooltip (U ("Cambia el carácter: mueve las perillas y cambia cómo elige acordes, voicings, respuestas y adornos. Mantiene la idea (mismas semillas)."));
    addAndMakeVisible (profile);
    profileDesc.setFont (juce::FontOptions (13.0f));
    profileDesc.setColour (juce::Label::textColourId, zcol::dim);
    profileDesc.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (profileDesc);
    label ("PERFIL", 12.0f, true, zcol::dim);

    // ACCIONES
    generate.setButtonText ("GENERATE");
    generate.getProperties().set ("primary", true);
    generate.getProperties().set ("fs", 24.0f);
    generate.setTooltip (U ("Composición nueva completa: acordes + CALL, RESPONSE, desarrollo y final. Lo que esté FIJO queda."));
    generate.onClick = [this] { proc.generate(); };
    addAndMakeVisible (generate);
    auto setupRegen = [this] (juce::TextButton& b, const char* text, const char* tip, std::function<void()> fn) {
        b.setButtonText (U (text));
        b.getProperties().set ("fs", 14.5f);
        b.setTooltip (U (tip));
        b.onClick = fn;
        addAndMakeVisible (b);
    };
    setupRegen (regenCall, "NUEVO CALL", "Cambia solo el motivo del CALL. Los acordes quedan; la respuesta se adapta al CALL nuevo (si no está fija).", [this] { proc.regenCall(); });
    setupRegen (regenResp, "NUEVA RESPUESTA", "Otra respuesta para el mismo CALL. Elegí el estilo abajo.", [this] { proc.regenResponse(); });
    setupRegen (regenChords, "NUEVOS ACORDES", "Otra progresión. La melodía queda y sus notas se acomodan a los acordes nuevos.", [this] { proc.regenChords(); });
    setupRegen (regenMelody, "NUEVA MELODÍA", "Melodía nueva sobre los mismos acordes (lo fijo queda).", [this] { proc.regenMelody(); });
    for (auto& t : ZaytoProcessor::responseChoices()) respStyle.addItem (t, respStyle.getNumItems() + 1);
    respA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "responseStyle", respStyle);
    respStyle.setTooltip (U ("Cómo contesta la RESPONSE al CALL. Al cambiarlo se escucha enseguida."));
    addAndMakeVisible (respStyle);
    label ("Estilo de respuesta", 12.5f, false, zcol::dim);
    label (U ("Todo nuevo. Lo FIJO no cambia."), 12.5f, false, zcol::dim);

    // PARTES
    const std::pair<const char*, const char*> partDefs[] { { "chords", "ACORDES" }, { "call", "CALL" }, { "response", "RESPONSE" },
                                                           { "development", "DESARROLLO" }, { "resolution", "FINAL" } };
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& pt = parts[i];
        pt.id = partDefs[i].first;
        pt.name = U (partDefs[i].second);
        pt.lock.getProperties().set ("fs", 13.0f);
        pt.lock.setClickingTogglesState (false);
        pt.lock.onClick = [this, i] { proc.toggleLock (parts[i].id); };
        pt.lock.setTooltip (U ("FIJAR: esta parte no cambia cuando regenerás ni cuando movés perillas."));
        pt.play.getProperties().set ("fs", 13.0f);
        pt.play.setButtonText (U ("▶ OÍR"));
        pt.play.setTooltip (U ("Escuchar solo esta parte (en loop)."));
        pt.play.onClick = [this, i] {
            static const char* sec[] { "chords", "CALL", "RESP", "DES", "FINAL" };
            String what = sec[i];
            if (proc.isAAAB() && i == 1) what = "A";
            if (proc.isPreviewing() && proc.listening() == what) proc.stopPreview();
            else proc.listen (what);
        };
        addAndMakeVisible (pt.lock);
        addAndMakeVisible (pt.play);
    }

    // PERILLAS
    struct KD { const char* id; const char* name; const char* desc; };
    const KD kd[12] {
        { "density", "DENSIDAD", "pocas notas → muchas" },
        { "hook", "REPETICIÓN", "cuánto vuelve el motivo" },
        { "register", "REGISTRO", "grave → agudo" },
        { "bounce", "SÍNCOPA", "derecho → sincopado → tresillos" },
        { "swing", "SWING", "atrasa las semicorcheas" },
        { "humanize", "HUMANIZE", "dinámica y timing humano" },
        { "extensions", "EXTENSIONES", "tríadas → 7mas → 9nas y sus" },
        { "complexity", "COMPLEJIDAD", "acordes de paso y dominantes" },
        { "chordMovement", "MOVIMIENTO", "pocos cambios → muchos acordes" },
        { "ornament", "ADORNOS", "runs gospel y grace notes" },
        { "tension", "TENSIÓN", "notas que tensan y resuelven" },
        { "variation", "VARIACIÓN", "cuánto cambia al repetirse" } };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setDoubleClickReturnValue (true, (double) zy::profiles()[1].knobs.at (kd[i].id));
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kd[i].id, k.slider);
        k.slider.setTooltip (U (kd[i].desc));
        addAndMakeVisible (k.slider);
        k.name.setText (U (kd[i].name), juce::dontSendNotification);
        k.name.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        k.desc.setText (U (kd[i].desc), juce::dontSendNotification);
        k.desc.setFont (juce::FontOptions (12.0f));
        k.desc.setColour (juce::Label::textColourId, zcol::dim);
        k.desc.setMinimumHorizontalScale (1.0f);
        k.value.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        k.value.setColour (juce::Label::textColourId, zcol::accentHi);
        for (auto* l : { &k.name, &k.desc, &k.value }) { l->setInterceptsMouseClicks (false, false); l->setJustificationType (juce::Justification::topLeft); addAndMakeVisible (*l); }
        k.slider.onValueChange = [&k] { k.value.setText (String ((int) k.slider.getValue()), juce::dontSendNotification); };
        k.value.setText (String ((int) k.slider.getValue()), juce::dontSendNotification);
    }
    for (auto t : { U ("MELODÍA"), U ("GROOVE"), U ("ARMONÍA"), U ("EXPRESIÓN") }) label (t, 13.0f, true, zcol::accentHi);

    // AJUSTES
    auto combo = [this] (juce::ComboBox& b, const char* id, const juce::StringArray& items, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& a) {
        b.addItemList (items, 1);
        a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, b);
        addAndMakeVisible (b);
    };
    combo (key, "key", ZaytoProcessor::keyNames(), keyA);
    combo (progression, "progression", ZaytoProcessor::progressionChoices(), progA);
    combo (structure, "structure", { "CALL & RESPONSE", "HOOK AAAB" }, structA);
    combo (bars, "bars", { "4 compases", "8 compases", "16 compases" }, barsA);
    combo (sound, "sound", { "Piano", "Campana", "Pluck" }, soundA);
    structure.setTooltip (U ("CALL & RESPONSE: pregunta, respuesta, desarrollo y final. HOOK AAAB: un hook que se repite 3 veces y un cierre."));
    progression.setTooltip (U ("Automática: la elige el perfil según MOVIMIENTO. O elegí una fija."));
    for (auto* t : { "Tonalidad", "Progresión", "Estructura", "Largo", "Sonido del preview", "Volumen" }) label (U (t), 12.5f, false, zcol::dim);
    label ("AJUSTES", 13.0f, true, zcol::accentHi);
    chordsOn.setButtonText ("Escuchar los acordes");
    loop.setButtonText ("LOOP");
    chordsA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "chordsOn", chordsOn);
    loopA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "loop", loop);
    chordsOn.onClick = [this] { if (proc.isPreviewing()) proc.listen (proc.listening()); };
    addAndMakeVisible (chordsOn);
    addAndMakeVisible (loop);
    volume.setSliderStyle (juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "volume", volume);
    addAndMakeVisible (volume);

    // ABAJO
    play.getProperties().set ("fs", 16.0f);
    play.onClick = [this] {
        if (proc.isPreviewing()) proc.stopPreview();
        else proc.listen ("all");
    };
    back.setButtonText (U ("◀ ANTERIOR"));
    back.setTooltip (U ("Vuelve a la versión anterior (hasta 40 pasos)."));
    back.onClick = [this] { proc.goBack(); };
    addAndMakeVisible (play);
    addAndMakeVisible (back);
    status.setFont (juce::FontOptions (13.5f));
    status.setColour (juce::Label::textColourId, zcol::dim);
    addAndMakeVisible (status);
    addAndMakeVisible (roll);
    const char* pillText[] { "⇣ COMPLETA", "⇣ ACORDES", "⇣ MELODÍA" };
    const char* pillKind[] { "full", "chords", "lead" };
    const char* pillTip[] { "Arrastrá a FL: un MIDI con 2 pistas (CHORDS y LEAD).", "Arrastrá a FL solo los acordes.", "Arrastrá a FL solo la melodía." };
    for (int i = 0; i < 3; ++i)
    {
        pills[(size_t) i].text = U (pillText[i]);
        pills[(size_t) i].big = i == 0;
        String kind = pillKind[i];
        pills[(size_t) i].onDrag = [this, kind] { dragOut (kind); };
        pills[(size_t) i].setTooltip (U (pillTip[i]));
        addAndMakeVisible (pills[(size_t) i]);
    }
    label (U ("ARRASTRÁ A FL"), 12.0f, true, zcol::dim);

    setSize (1080, 870);
    refresh();
    startTimerHz (30);
}

ZaytoEditor::~ZaytoEditor() { stopTimer(); setLookAndFeel (nullptr); }

void ZaytoEditor::paint (juce::Graphics& g)
{
    g.fillAll (zcol::bg);
    g.setColour (zcol::text);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("ZAYTO", 22, 12, 140, 36, juce::Justification::left);
    g.setColour (zcol::accentHi);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText ("MODO ZAYTOVEN", 24, 46, 160, 16, juce::Justification::left);
    g.setColour (zcol::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Viszeversza", getWidth() - 160, 18, 140, 16, juce::Justification::right);

    for (auto rr : { actionPanel, partPanel, knobPanel, sidePanel })
    {
        g.setColour (zcol::panel);
        g.fillRoundedRectangle (rr.toFloat(), 10.0f);
    }
    // nombre de cada parte
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& pt = parts[i];
        const bool enabled = ! proc.isAAAB() || i < 2;
        g.setColour (proc.isLocked (pt.id) ? zcol::accent.withAlpha (0.35f) : zcol::panelHi);
        g.fillRoundedRectangle (pt.area.toFloat(), 8.0f);
        g.setColour (enabled ? zcol::text : zcol::dim.withAlpha (0.5f));
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        String nm = (proc.isAAAB() && i == 1) ? String ("HOOK") : pt.name;
        g.drawText (nm, pt.area.reduced (10, 6).withHeight (20), juce::Justification::left);
        if (proc.isLocked (pt.id))
        {
            g.setColour (zcol::accentHi);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText ("FIJO", pt.area.reduced (10, 8).withHeight (16), juce::Justification::right);
        }
    }
    // separadores de grupos de perillas
    g.setColour (zcol::line);
    for (int c = 1; c < 4; ++c)
    {
        const int x = knobPanel.getX() + c * knobPanel.getWidth() / 4;
        g.drawVerticalLine (x, (float) knobPanel.getY() + 12, (float) knobPanel.getBottom() - 12);
    }
}

void ZaytoEditor::resized()
{
    const int W = getWidth();
    // cabecera: perfil
    lab["PERFIL"]->setBounds (200, 10, 100, 16);
    profile.setBounds (200, 28, 230, 34);
    profileDesc.setBounds (444, 28, W - 444 - 20, 34);

    // acciones
    actionPanel = { 20, 74, W - 40, 112 };
    generate.setBounds (actionPanel.getX() + 12, actionPanel.getY() + 12, 220, 66);
    lab[U ("Todo nuevo. Lo FIJO no cambia.")]->setBounds (actionPanel.getX() + 12, actionPanel.getY() + 82, 230, 20);
    {
        int x = actionPanel.getX() + 250;
        const int bw = (actionPanel.getRight() - 12 - x - 3 * 10) / 4;
        for (auto* b : { &regenCall, &regenResp, &regenChords, &regenMelody })
        {
            b->setBounds (x, actionPanel.getY() + 12, bw, 44);
            x += bw + 10;
        }
        lab["Estilo de respuesta"]->setBounds (actionPanel.getX() + 250, actionPanel.getY() + 70, 140, 30);
        respStyle.setBounds (actionPanel.getX() + 250 + 140, actionPanel.getY() + 66, 300, 32);
    }

    // partes
    partPanel = { 20, 194, W - 40, 82 };
    {
        const int pw = (partPanel.getWidth() - 12 * 2 - 4 * 10) / 5;
        int x = partPanel.getX() + 12;
        for (auto& pt : parts)
        {
            pt.area = { x, partPanel.getY() + 8, pw, 66 };
            pt.lock.setBounds (x + 8, partPanel.getY() + 38, pw / 2 - 12, 30);
            pt.play.setBounds (x + pw / 2 + 4, partPanel.getY() + 38, pw / 2 - 12, 30);
            x += pw + 10;
        }
    }

    roll.setBounds (20, 284, W - 40, 230);
    status.setBounds (24, 518, W - 48, 20);

    // perillas: 4 grupos x 3
    knobPanel = { 20, 544, 724, 252 };
    const int gw = knobPanel.getWidth() / 4;
    const char* groups[] { "MELODÍA", "GROOVE", "ARMONÍA", "EXPRESIÓN" };
    for (int gi = 0; gi < 4; ++gi)
    {
        const int gx = knobPanel.getX() + gi * gw + 12;
        lab[U (groups[gi])]->setBounds (gx, knobPanel.getY() + 8, gw - 20, 18);
        for (int k = 0; k < 3; ++k)
        {
            auto& kn = knobs[(size_t) (gi * 3 + k)];
            const int y = knobPanel.getY() + 30 + k * 74;
            kn.slider.setBounds (gx - 4, y, 58, 58);
            kn.name.setBounds (gx + 56, y + 2, gw - 66, 18);
            kn.value.setBounds (gx + 56, y + 20, 40, 16);
            kn.desc.setBounds (gx + 56, y + 36, gw - 64, 32);
        }
    }

    // ajustes
    sidePanel = { 756, 544, W - 756 - 20, 252 };
    {
        const int x = sidePanel.getX() + 14, w = sidePanel.getWidth() - 28;
        lab["AJUSTES"]->setBounds (x, sidePanel.getY() + 8, w, 18);
        const int half = (w - 10) / 2;
        int y = sidePanel.getY() + 30;
        lab["Tonalidad"]->setBounds (x, y, half, 16);
        lab["Largo"]->setBounds (x + half + 10, y, half, 16);
        key.setBounds (x, y + 17, half, 30);
        bars.setBounds (x + half + 10, y + 17, half, 30);
        y += 52;
        lab[U ("Progresión")]->setBounds (x, y, w, 16);
        progression.setBounds (x, y + 17, w, 30);
        y += 52;
        lab["Estructura"]->setBounds (x, y, half, 16);
        lab["Sonido del preview"]->setBounds (x + half + 10, y, half, 16);
        structure.setBounds (x, y + 17, half, 30);
        sound.setBounds (x + half + 10, y + 17, half, 30);
        y += 54;
        lab["Volumen"]->setBounds (x, y + 4, 64, 16);
        volume.setBounds (x + 64, y, w - 64, 24);
        y += 28;
        chordsOn.setBounds (x - 4, y, w - 80, 26);
        loop.setBounds (x + w - 76, y, 80, 26);
    }

    // abajo
    auto bottom = juce::Rectangle<int> (20, getHeight() - 62, W - 40, 48);
    play.setBounds (bottom.removeFromLeft (210));
    bottom.removeFromLeft (10);
    back.setBounds (bottom.removeFromLeft (150));
    auto pr = bottom.removeFromRight (520);
    lab[U ("ARRASTRÁ A FL")]->setBounds (pr.getX() - 110, pr.getY() + 16, 104, 18);
    pills[0].setBounds (pr.removeFromLeft (190));
    pr.removeFromLeft (10);
    pills[1].setBounds (pr.removeFromLeft (155));
    pr.removeFromLeft (10);
    pills[2].setBounds (pr);
}

void ZaytoEditor::refresh()
{
    const bool aaab = proc.isAAAB();
    profile.setSelectedId ((int) proc.getParam ("profile") + 1, juce::dontSendNotification);
    profileDesc.setText (U (zy::profiles()[(size_t) proc.getParam ("profile")].description.c_str()), juce::dontSendNotification);
    regenResp.setEnabled (! aaab && ! proc.isLocked ("response"));
    respStyle.setEnabled (! aaab);
    regenCall.setButtonText (aaab ? U ("NUEVO HOOK") : U ("NUEVO CALL"));
    regenCall.setEnabled (! proc.isLocked ("call"));
    regenChords.setEnabled (! proc.isLocked ("chords"));
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& pt = parts[i];
        const bool enabled = ! aaab || i < 2;
        pt.lock.setEnabled (enabled);
        pt.play.setEnabled (enabled);
        const bool locked = proc.isLocked (pt.id);
        pt.lock.setToggleState (locked, juce::dontSendNotification);
        pt.lock.setButtonText (locked ? U ("✓ FIJO") : U ("FIJAR"));
    }
    status.setText (proc.statusText(), juce::dontSendNotification);
    back.setEnabled (proc.canGoBack());
    roll.repaint();
    repaint (partPanel);
}

void ZaytoEditor::timerCallback()
{
    const bool on = proc.isPreviewing();
    const auto what = proc.listening();
    if (proc.version() != lastVersion) { lastVersion = proc.version(); refresh(); }
    if (on != lastPreview || what != lastListen)
    {
        lastPreview = on;
        lastListen = what;
        play.setButtonText (on ? U ("■ PARAR") : U ("▶ ESCUCHAR TODO"));
        play.setToggleState (on && what == "all", juce::dontSendNotification);
        static const char* sec[] { "chords", "CALL", "RESP", "DES", "FINAL" };
        for (size_t i = 0; i < parts.size(); ++i)
        {
            String s = sec[i];
            if (proc.isAAAB() && i == 1) s = "A";
            const bool playing = on && what == s;
            parts[i].play.setButtonText (playing ? U ("■ PARAR") : U ("▶ OÍR"));
            parts[i].play.setToggleState (playing, juce::dontSendNotification);
        }
        roll.repaint();
    }
    if (on) roll.repaint();
}

void ZaytoEditor::dragOut (const String& kind)
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ZAYTO MIDI");
    dir.createDirectory();
    auto f = dir.getChildFile (proc.fileName (kind));
    auto data = proc.midiFile (kind);
    if (! f.replaceWithData (data.getData(), data.getSize())) return;
    performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
