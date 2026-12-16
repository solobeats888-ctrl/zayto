#include "PluginProcessor.h"
#include "PluginEditor.h"

using juce::String;

namespace
{
const char* const COMPOSITION_PARAMS[] { "hook", "bounce", "density", "variation", "register", "tension",
                                         "chordMovement", "key", "progression", "harmony", "mode", "crBars" };

juce::var motifToVar (const zy::Motif& m)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("id", String (m.id));
    o->setProperty ("function", String (m.function));
    o->setProperty ("family", String (m.family));
    o->setProperty ("mode", String (m.mode));
    o->setProperty ("length", m.length);
    o->setProperty ("style", m.style);
    o->setProperty ("ending", String (m.ending));
    juce::Array<juce::var> ns;
    for (auto& n : m.notes)
    {
        auto* x = new juce::DynamicObject();
        x->setProperty ("s", n.start); x->setProperty ("d", n.dur); x->setProperty ("g", n.deg);
        x->setProperty ("v", n.vel); x->setProperty ("t", String (n.tag)); x->setProperty ("a", n.alt);
        ns.add (juce::var (x));
    }
    o->setProperty ("notes", ns);
    return juce::var (o);
}

zy::Motif motifFromVar (const juce::var& v)
{
    zy::Motif m;
    m.id = v["id"].toString().toStdString();
    m.function = v["function"].toString().toStdString();
    m.family = v["family"].toString().toStdString();
    m.mode = v["mode"].toString().toStdString();
    m.length = (int) v["length"];
    m.style = (double) v["style"];
    m.ending = v["ending"].toString().toStdString();
    if (auto* arr = v["notes"].getArray())
        for (auto& x : *arr)
            m.notes.push_back ({ (int) x["s"], (int) x["d"], (int) x["g"], (double) x["v"], x["t"].toString().toStdString(), (int) x["a"] });
    return m;
}
}

//==============================================================================
const juce::StringArray& ZaytoProcessor::keyNames()
{
    static const juce::StringArray k { "C menor", "C# menor", "D menor", "D# menor", "E menor", "F menor",
                                       "F# menor", "G menor", "G# menor", "A menor", "A# menor", "B menor" };
    return k;
}

juce::StringArray ZaytoProcessor::progressionChoices()
{
    juce::StringArray s { String::fromUTF8 ("Automática") };
    for (auto& [name, ch] : zy::progressions()) s.add (name);
    return s;
}

juce::AudioProcessorValueTreeState::ParameterLayout ZaytoProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 1.0f), def));
    };
    // valores por defecto = los del brief (ZaytovenParameters)
    knob ("hook", "HOOK", 80); knob ("bounce", "BOUNCE", 65); knob ("density", "DENSITY", 45);
    knob ("variation", "VARIATION", 25); knob ("register", "REGISTER", 55); knob ("tension", "TENSION", 30);
    knob ("chordMovement", "CHORD MOVEMENT", 35); knob ("humanize", "HUMANIZE", 20);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Tonalidad", keyNames(), 9));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "progression", 1 }, String::fromUTF8 ("Progresión"), progressionChoices(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "harmony", 1 }, String::fromUTF8 ("Armonía"), StringArray { "FOUNDATION", "GOSPEL" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Modo", StringArray { "HOOK (AAAB)", "CALL & RESPONSE" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "crBars", 1 }, String::fromUTF8 ("Compases de la frase"), StringArray { "2", "4", "8", "16" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Sonido", StringArray { "Piano", "Campana", "Pluck" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "guide", 1 }, String::fromUTF8 ("Acordes guía"), true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volumen", NormalisableRange<float> (0.0f, 1.0f), 0.7f));
    return l;
}

ZaytoProcessor::ZaytoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ZAYTO", layout())
{
    for (auto* id : COMPOSITION_PARAMS) apvts.addParameterListener (id, this);
    apvts.addParameterListener ("humanize", this);
    chordSynth.preset = (int) zy::Preset::Keys;
    bassSynth.preset = (int) zy::Preset::Sub;
    recipe.seed = 427;
    run (true);
}

ZaytoProcessor::~ZaytoProcessor()
{
    for (auto* id : COMPOSITION_PARAMS) apvts.removeParameterListener (id, this);
    apvts.removeParameterListener ("humanize", this);
    cancelPendingUpdate();
}

bool ZaytoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ZaytoProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    leadSynth.prepare (sampleRate);
    chordSynth.prepare (sampleRate);
    bassSynth.prepare (sampleRate);
}

float ZaytoProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

//==============================================================================
zy::Params ZaytoProcessor::currentParams() const
{
    zy::Params p;
    p.hook = getParam ("hook"); p.bounce = getParam ("bounce"); p.density = getParam ("density");
    p.variation = getParam ("variation"); p.registerAmount = getParam ("register");
    p.tension = getParam ("tension"); p.chordMovement = getParam ("chordMovement");
    p.humanize = getParam ("humanize");
    p.rootNote = (int) getParam ("key");
    p.harmonyLevel = getParam ("harmony") > 0.5f ? "GOSPEL" : "FOUNDATION";
    p.bpm = 145;
    p.bars = 8;
    const int prog = (int) getParam ("progression");
    if (prog > 0) p.progression = zy::progressions()[(size_t) prog - 1].first;
    else p.progression = recipe.forcedProgression;
    p.seed = recipe.seed;
    return p;
}

void ZaytoProcessor::run (bool newIdea)
{
    auto p = currentParams();
    const zy::Motif* keep = recipe.useHook ? &recipe.hook : nullptr;
    auto c = engine.generate (p, keep, recipe.avoid);
    if (newIdea && ! recipe.useHook)
    {
        recentHooks.push_back (c.hook.id.substr (0, c.hook.id.find ('+')));
        if (recentHooks.size() > 6) recentHooks.erase (recentHooks.begin());
    }
    view = View::Idea;
    setCurrent (c);
}

void ZaytoProcessor::setCurrent (const zy::Composition& c)
{
    comp = c;
    ++ver;
    pushPlayable();
}

int ZaytoProcessor::crBars() const
{
    static const int bars[] { 2, 4, 8, 16 };
    return bars[juce::jlimit (0, 3, (int) getParam ("crBars"))];
}

//==============================================================================
// CALL & RESPONSE
void ZaytoProcessor::crEnsure()
{
    if (cr == nullptr)
    {
        auto p = currentParams();
        p.seed = 1 + rnd.nextInt (999998);
        cr = std::make_shared<zy::CallResponseComposer> (p);
        cr->setParams (p);
        cr->newCall();
        view = View::Call;
        selected = -1;
    }
}

void ZaytoProcessor::crRender()
{
    crEnsure();
    auto p = currentParams();
    p.seed = cr->p.seed;
    p.progression = (int) getParam ("progression") > 0 ? p.progression : std::string();
    cr->setParams (p);
    if (view == View::Phrase && cr->response) setCurrent (cr->develop (crBars()));
    else if (view == View::Pair && selected >= 0 && selected < (int) cr->options.size()) setCurrent (cr->pair (cr->options[(size_t) selected].motif));
    else { view = View::Call; setCurrent (cr->callOnly()); }
}

void ZaytoProcessor::crNewCall()
{
    if (crCallLocked()) return;
    pushHistory();
    auto p = currentParams();
    p.seed = 1 + rnd.nextInt (999998);
    p.progression = (int) getParam ("progression") > 0 ? p.progression : std::string();
    cr = std::make_shared<zy::CallResponseComposer> (p);
    cr->setParams (p);
    cr->newCall();
    selected = -1;
    view = View::Call;
    setCurrent (cr->callOnly());
}

void ZaytoProcessor::crToggleLockCall()
{
    crEnsure();
    if (crCallLocked()) cr->locked.erase ("call"); else cr->locked.insert ("call");
    ++ver;
}

void ZaytoProcessor::crPropose()
{
    crEnsure();
    pushHistory();
    cr->locked.erase ("response");
    cr->proposeResponses (10);
    selected = -1;
    view = View::Call;
    setCurrent (cr->callOnly());
}

void ZaytoProcessor::crSelect (int k)
{
    if (cr == nullptr || k < 0 || k >= (int) cr->options.size()) return;
    cr->locked.erase ("response");
    cr->chooseResponse (k, true);
    selected = k;
    view = View::Pair;
    setCurrent (cr->pair (cr->options[(size_t) k].motif));
    if (! previewOn.load()) { previewOn = true; restart = true; }   // elegir = escuchar
}

void ZaytoProcessor::crDevelop()
{
    crEnsure();
    pushHistory();
    view = View::Phrase;
    setCurrent (cr->develop (crBars()));
}

void ZaytoProcessor::crOtherDevelopment()
{
    if (cr == nullptr) return;
    pushHistory();
    cr->regenerate ("development");
    view = View::Phrase;
    setCurrent (cr->develop (crBars()));
}

void ZaytoProcessor::crOtherEnding()
{
    if (cr == nullptr) return;
    pushHistory();
    cr->regenerate ("resolution");
    view = View::Phrase;
    setCurrent (cr->develop (crBars()));
}

void ZaytoProcessor::crToggleLock (const std::string& section)
{
    if (cr == nullptr) return;
    if (cr->locked.count (section)) cr->locked.erase (section); else cr->locked.insert (section);
    ++ver;
}

void ZaytoProcessor::crAuto()
{
    pushHistory();
    if (cr == nullptr || ! crCallLocked())
    {
        auto p = currentParams();
        p.seed = 1 + rnd.nextInt (999998);
        p.progression = (int) getParam ("progression") > 0 ? p.progression : std::string();
        auto keepLocks = cr ? cr->locked : std::set<std::string>();
        cr = std::make_shared<zy::CallResponseComposer> (p);
        cr->setParams (p);
    }
    auto c = cr->autoCompose (crBars());
    selected = -1;
    for (size_t i = 0; i < cr->options.size(); ++i)
        if (cr->response && cr->options[i].motif.id == cr->response->id) selected = (int) i;
    view = View::Phrase;
    setCurrent (c);
}

juce::String ZaytoProcessor::statusText() const
{
    auto U = [] (const char* t) { return String::fromUTF8 (t); };
    String chords = chordNames();
    switch (view)
    {
        case View::Call:
            return U ("Sonando: el CALL solo (2 compases)  ·  ") + chords
                 + (crOptions().empty() ? U ("  ·  Paso 2: pedí 10 respuestas") : U ("  ·  Paso 2: tocá una respuesta para escucharla"));
        case View::Pair:
            return U ("Sonando: CALL + respuesta ") + String (selected + 1) + " (" + String::fromUTF8 (zy::modeLabel (cr->options[(size_t) selected].mode).c_str())
                 + U (")  ·  ") + chords + U ("  ·  Paso 3: DESARROLLAR arma la frase");
        case View::Phrase:
            return U ("Sonando: frase de ") + String (comp.params.bars) + U (" compases (CALL, respuesta, desarrollo y final)  ·  ") + chords;
        case View::Idea:
        default:
            return U ("Motivo ") + String (comp.hook.id.substr (2, 2)) + U (" de la biblioteca  ·  forma ") + String (comp.form)
                 + U ("  ·  ") + (comp.treatment == "pedal" ? U ("melodía quieta sobre los acordes") : U ("el motivo sigue a los acordes"))
                 + U ("  ·  ") + chords + U ("  ·  semilla ") + String ((juce::int64) comp.params.seed);
    }
}

void ZaytoProcessor::pushPlayable()
{
    auto pl = std::make_shared<zy::Playable> (zy::makePlayable (comp, getParam ("humanize")));
    std::atomic_store (&playable, std::shared_ptr<const zy::Playable> (pl));
    restart = true;
}

void ZaytoProcessor::pushHistory()
{
    history.push_back ({ recipe, apvts.copyState(), hookLocked, lockedHook,
                         cr ? std::make_shared<zy::CallResponseComposer> (*cr) : nullptr, view, selected });
    if (history.size() > 50) history.erase (history.begin());
}

void ZaytoProcessor::generateNew()
{
    pushHistory();
    recipe.seed = 1 + rnd.nextInt (999998);
    recipe.avoid = recentHooks;
    recipe.forcedProgression.clear();
    recipe.useHook = hookLocked;
    if (hookLocked) recipe.hook = lockedHook;
    run (true);
}

void ZaytoProcessor::keepHookToggle()
{
    if (hookLocked)
    {
        hookLocked = false;
        ++ver;           // solo cambia el estado del botón
        return;
    }
    pushHistory();
    hookLocked = true;
    lockedHook = comp.hook;
    recipe.useHook = true;
    recipe.hook = lockedHook;
    recipe.seed = 1 + rnd.nextInt (999998);
    recipe.forcedProgression.clear();     // otros acordes alrededor del mismo motivo
    run (false);
}

void ZaytoProcessor::regenerate()
{
    pushHistory();
    recipe.useHook = true;
    recipe.hook = comp.hook;
    recipe.forcedProgression = comp.progressionName;   // misma estructura armónica
    recipe.seed = 1 + rnd.nextInt (999998);
    run (false);
}

bool ZaytoProcessor::goBack()
{
    if (history.empty()) return false;
    auto s = history.back();
    history.pop_back();
    recipe = s.recipe;
    hookLocked = s.locked;
    lockedHook = s.lockedHook;
    cr = s.cr;
    view = s.view;
    selected = s.selected;
    restoring = true;      // el cambio de perillas no dispara otra generación
    apvts.replaceState (s.params);
    restoring = false;
    cancelPendingUpdate();
    rerunPending = false;
    if (view == View::Idea) run (false); else crRender();
    return true;
}

void ZaytoProcessor::parameterChanged (const juce::String& id, float)
{
    if (restoring) return;
    if (id == "humanize") replayPending = true;
    else rerunPending = true;
    triggerAsyncUpdate();
}

void ZaytoProcessor::handleAsyncUpdate()
{
    // Mover una perilla vuelve a generar con la MISMA receta (misma semilla, mismo hook
    // si está fijo): así se escucha qué hace la perilla. Nunca desde processBlock().
    if (rerunPending.exchange (false))
    {
        replayPending = false;
        if (callResponseMode()) crRender();
        else run (false);
    }
    else if (replayPending.exchange (false)) { ++ver; pushPlayable(); }
}

//==============================================================================
juce::String ZaytoProcessor::chordNames() const
{
    juce::StringArray out;
    for (int i = 0; i < juce::jmin (4, (int) comp.chords.size()); ++i)
    {
        auto& c = comp.chords[(size_t) i];
        int pc = zy::pymod (comp.params.rootNote + zy::MINOR[(size_t) zy::pymod (c.root, 7)], 12);
        String q = c.quality == "m" ? "m" : c.quality == "m7" ? "m7" : c.quality == "maj7" ? "maj7" : c.quality == "7" ? "7" : "";
        out.add (String (zy::NOTE_NAMES[pc]) + q);
    }
    return out.joinIntoString (" ");
}

juce::String ZaytoProcessor::midiFileName() const
{
    auto key = String (zy::NOTE_NAMES[comp.params.rootNote]).replace ("#", "s") + "m";
    String what = view == View::Call ? "CALL" : view == View::Pair ? "CALL_RESP" + String (selected + 1)
                : view == View::Phrase ? "FRASE" + String (comp.params.bars) + "c" : "LEAD";
    return "ZAYTO_" + what + "_" + key + "_s" + String ((juce::int64) comp.params.seed) + ".mid";
}

juce::MemoryBlock ZaytoProcessor::leadMidi() const
{
    auto pl = zy::makePlayable (comp, getParam ("humanize"));
    return zy::toMidiFile (pl.lead, (int) std::round (hostBpm.load()), "LEAD");
}

void ZaytoProcessor::togglePreview()
{
    previewOn = ! previewOn.load();
    restart = true;
}

//==============================================================================
void ZaytoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer lead, chords, bass;
    auto pl = std::atomic_load (&playable);
    const bool on = previewOn.load() && pl != nullptr;

    auto releaseAll = [&] (int pos)
    {
        for (int p = 0; p < 128; ++p)
        {
            if (heldLead[(size_t) p]) { lead.addEvent (juce::MidiMessage::noteOff (1, p), pos); heldLead[(size_t) p] = false; }
            if (heldChord[(size_t) p]) { chords.addEvent (juce::MidiMessage::noteOff (1, p), pos); heldChord[(size_t) p] = false; }
            if (heldBass[(size_t) p]) { bass.addEvent (juce::MidiMessage::noteOff (1, p), pos); heldBass[(size_t) p] = false; }
        }
    };

    bool hostPlaying = false;
    double bpm = 145.0, hostPpq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm = bpm; }
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) hostPpq = *q; else hostPlaying = false;
        }

    if (restart.exchange (false) || (! on && wasOn)) { releaseAll (0); tick = 0.0; }

    if (on)
    {
        const double loopLen = (double) pl->lengthPpq();
        const double rate = bpm * zy::PPQ / (60.0 * sr);
        if (hostPlaying)
        {
            // con FL en play, el preview sigue la posición del proyecto
            double t = std::fmod (hostPpq * zy::PPQ, loopLen);
            if (t < 0) t += loopLen;
            if (std::abs (t - tick) > rate * 4 + 1) { releaseAll (0); }
            tick = t;
        }

        auto segment = [&] (double s0, double s1, double baseSample)
        {
            auto toSample = [&] (double t) { return juce::jlimit (0, n - 1, (int) (baseSample + (t - s0) / rate)); };
            auto play = [&] (const std::vector<zy::PNote>& list, juce::MidiBuffer& buf, std::array<bool, 128>& held)
            {
                for (auto& nt : list)
                {
                    double end = juce::jmin ((double) (nt.start + nt.len), loopLen - 1.0);
                    if (end >= s0 && end < s1 && held[(size_t) nt.pitch])
                    {
                        buf.addEvent (juce::MidiMessage::noteOff (1, nt.pitch), toSample (end));
                        held[(size_t) nt.pitch] = false;
                    }
                }
                for (auto& nt : list)
                    if (nt.start >= s0 && nt.start < s1)
                    {
                        int pos = toSample (nt.start);
                        if (held[(size_t) nt.pitch]) buf.addEvent (juce::MidiMessage::noteOff (1, nt.pitch), pos);
                        buf.addEvent (juce::MidiMessage::noteOn (1, nt.pitch, (juce::uint8) juce::jlimit (1, 127, nt.vel)), pos);
                        held[(size_t) nt.pitch] = true;
                    }
            };
            play (pl->lead, lead, heldLead);
            play (pl->chords, chords, heldChord);
            play (pl->bass, bass, heldBass);
        };

        double a = tick, b = tick + n * rate;
        if (b >= loopLen)
        {
            segment (a, loopLen, 0.0);
            const double first = (loopLen - a) / rate;
            releaseAll (juce::jlimit (0, n - 1, (int) first));
            segment (0.0, b - loopLen, first);
            tick = std::fmod (b - loopLen, loopLen);
        }
        else
        {
            segment (a, b, 0.0);
            tick = b;
        }
        playPpq = tick;
    }
    else playPpq = -1.0;
    wasOn = on;

    const int sound = (int) getParam ("sound");
    leadSynth.preset = sound == 1 ? (int) zy::Preset::Bell : (sound == 2 ? (int) zy::Preset::Pluck : (int) zy::Preset::Keys);
    const float vol = getParam ("volume");
    const bool guide = getParam ("guide") > 0.5f;

    leadSynth.render (buffer, lead, n);
    if (guide)
    {
        juce::AudioBuffer<float> tmp (buffer.getNumChannels(), n);
        tmp.clear();
        chordSynth.render (tmp, chords, n);
        bassSynth.render (tmp, bass, n);
        for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.addFrom (c, 0, tmp, c, 0, n, 0.45f);
    }
    else
    {
        chordSynth.allOff();
        bassSynth.allOff();
    }
    buffer.applyGain (vol);

    // el lead también sale por MIDI (para mandarlo a otro instrumento si querés)
    juce::MidiBuffer out;
    out.addEvents (midi, 0, n, 0);
    out.addEvents (lead, 0, n, 0);
    midi.swapWith (out);
}

//==============================================================================
void ZaytoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("seed", String ((juce::int64) recipe.seed), nullptr);
    juce::StringArray av;
    for (auto& a : recipe.avoid) av.add (a);
    state.setProperty ("avoid", av.joinIntoString (","), nullptr);
    state.setProperty ("useHook", recipe.useHook, nullptr);
    state.setProperty ("hook", juce::JSON::toString (motifToVar (recipe.hook), true), nullptr);
    state.setProperty ("forcedProg", String (recipe.forcedProgression), nullptr);
    state.setProperty ("locked", hookLocked, nullptr);
    state.setProperty ("lockedHook", juce::JSON::toString (motifToVar (lockedHook), true), nullptr);
    juce::StringArray rh;
    for (auto& a : recentHooks) rh.add (a);
    state.setProperty ("recent", rh.joinIntoString (","), nullptr);
    state.setProperty ("view", (int) view, nullptr);
    state.setProperty ("selected", selected, nullptr);
    if (cr != nullptr)
    {
        // Call & Response: todo lo necesario para volver a la misma frase
        auto* o = new juce::DynamicObject();
        o->setProperty ("seed", String ((juce::int64) cr->p.seed));
        o->setProperty ("counter", String ((juce::int64) cr->counter));
        juce::StringArray lk;
        for (auto& x : cr->locked) lk.add (x);
        o->setProperty ("locked", lk.joinIntoString (","));
        if (cr->call) o->setProperty ("call", motifToVar (*cr->call));
        if (cr->response) o->setProperty ("response", motifToVar (*cr->response));
        if (cr->development) o->setProperty ("development", motifToVar (*cr->development));
        if (cr->resolution) o->setProperty ("resolution", motifToVar (*cr->resolution));
        if (cr->devSeed) o->setProperty ("devSeed", String ((juce::int64) *cr->devSeed));
        if (cr->resSeed) o->setProperty ("resSeed", String ((juce::int64) *cr->resSeed));
        o->setProperty ("responseMode", String (cr->responseMode));
        juce::Array<juce::var> opts;
        for (auto& op : cr->options)
        {
            auto* x = new juce::DynamicObject();
            x->setProperty ("mode", String (op.mode));
            x->setProperty ("total", op.total);
            x->setProperty ("relation", op.relation);
            x->setProperty ("seed", String ((juce::int64) op.seed));
            x->setProperty ("motif", motifToVar (op.motif));
            opts.add (juce::var (x));
        }
        o->setProperty ("options", opts);
        state.setProperty ("cr", juce::JSON::toString (juce::var (o), true), nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ZaytoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;
    Recipe r;
    r.seed = state.getProperty ("seed", "427").toString().getLargeIntValue();
    auto split = [] (const juce::String& s)
    {
        std::vector<std::string> v;
        for (auto& x : juce::StringArray::fromTokens (s, ",", "")) if (x.isNotEmpty()) v.push_back (x.toStdString());
        return v;
    };
    r.avoid = split (state.getProperty ("avoid").toString());
    r.useHook = (bool) state.getProperty ("useHook", false);
    if (r.useHook) r.hook = motifFromVar (juce::JSON::parse (state.getProperty ("hook").toString()));
    r.forcedProgression = state.getProperty ("forcedProg").toString().toStdString();
    hookLocked = (bool) state.getProperty ("locked", false);
    if (hookLocked) lockedHook = motifFromVar (juce::JSON::parse (state.getProperty ("lockedHook").toString()));
    recentHooks = split (state.getProperty ("recent").toString());
    auto crText = state.getProperty ("cr").toString();
    auto savedView = (View) (int) state.getProperty ("view", 0);
    selected = (int) state.getProperty ("selected", -1);
    for (auto* k : { "seed", "avoid", "useHook", "hook", "forcedProg", "locked", "lockedHook", "recent", "view", "selected", "cr" })
        state.removeProperty (k, nullptr);
    recipe = r;
    restoring = true;
    apvts.replaceState (state);
    restoring = false;
    cancelPendingUpdate();
    rerunPending = false;
    cr = nullptr;
    if (crText.isNotEmpty())
    {
        auto v = juce::JSON::parse (crText);
        auto p = currentParams();
        p.seed = v["seed"].toString().getLargeIntValue();
        p.progression = (int) getParam ("progression") > 0 ? p.progression : std::string();
        cr = std::make_shared<zy::CallResponseComposer> (p);
        cr->setParams (p);
        cr->counter = v["counter"].toString().getLargeIntValue();
        for (auto& x : juce::StringArray::fromTokens (v["locked"].toString(), ",", "")) if (x.isNotEmpty()) cr->locked.insert (x.toStdString());
        if (v.hasProperty ("call")) cr->call = motifFromVar (v["call"]);
        if (v.hasProperty ("response")) cr->response = motifFromVar (v["response"]);
        if (v.hasProperty ("development")) cr->development = motifFromVar (v["development"]);
        if (v.hasProperty ("resolution")) cr->resolution = motifFromVar (v["resolution"]);
        if (v.hasProperty ("devSeed")) cr->devSeed = v["devSeed"].toString().getLargeIntValue();
        if (v.hasProperty ("resSeed")) cr->resSeed = v["resSeed"].toString().getLargeIntValue();
        cr->responseMode = v["responseMode"].toString().toStdString();
        if (auto* arr = v["options"].getArray())
            for (auto& x : *arr)
                cr->options.push_back ({ x["mode"].toString().toStdString(), motifFromVar (x["motif"]), (double) x["total"],
                                         (double) x["relation"], x["seed"].toString().getLargeIntValue() });
        if (! cr->call) cr = nullptr;
    }
    view = savedView;
    if (view != View::Idea && cr != nullptr) crRender();
    else run (false);
}

juce::AudioProcessorEditor* ZaytoProcessor::createEditor() { return new ZaytoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ZaytoProcessor(); }
