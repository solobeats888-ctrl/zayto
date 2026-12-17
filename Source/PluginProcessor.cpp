#include "PluginProcessor.h"
#include "PluginEditor.h"

using juce::String;

const char* const ZaytoProcessor::KNOBS[12] { "density", "hook", "register",          // MELODÍA
                                              "bounce", "swing", "humanize",          // GROOVE
                                              "extensions", "complexity", "chordMovement", // ARMONÍA
                                              "ornament", "tension", "variation" };   // EXPRESIÓN

namespace
{
// qué hace cada parámetro al moverse
const char* const RECOMPOSE[] { "density", "hook", "register", "bounce", "ornament", "tension", "variation",
                                "extensions", "complexity", "chordMovement", "key", "progression", "structure", "bars",
                                "responseStyle" };
const char* const REPLAY[] { "humanize", "swing" };
// estas no cambian la melodía: si veníamos de REGEN CHORDS, la melodía queda igual
bool harmonyOnly (const String& id) { return id == "extensions" || id == "complexity" || id == "key"; }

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

String setToString (const std::set<std::string>& s)
{
    juce::StringArray a;
    for (auto& x : s) a.add (x);
    return a.joinIntoString (",");
}
std::set<std::string> setFromString (const String& s)
{
    std::set<std::string> r;
    for (auto& x : juce::StringArray::fromTokens (s, ",", "")) if (x.isNotEmpty()) r.insert (x.toStdString());
    return r;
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
    juce::StringArray s { String::fromUTF8 ("Automática (según el perfil)") };
    for (auto& [name, ch] : zy::progressions()) s.add (name);
    return s;
}

juce::StringArray ZaytoProcessor::responseChoices()
{
    juce::StringArray s { String::fromUTF8 ("Automática (según el perfil)") };
    for (auto& m : zy::responseModes()) s.add (String::fromUTF8 (zy::modeLabel (m).c_str()));
    return s;
}

juce::AudioProcessorValueTreeState::ParameterLayout ZaytoProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto& z = zy::profiles()[1].knobs;   // ZAYTOVEN = valores iniciales
    auto knob = [&] (const char* id, const char* name)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, String::fromUTF8 (name),
                                                      NormalisableRange<float> (0.0f, 100.0f, 1.0f), (float) z.at (id)));
    };
    knob ("density", "DENSIDAD"); knob ("hook", "REPETICIÓN"); knob ("register", "REGISTRO");
    knob ("bounce", "SÍNCOPA"); knob ("swing", "SWING"); knob ("humanize", "HUMANIZE");
    knob ("extensions", "EXTENSIONES"); knob ("complexity", "COMPLEJIDAD"); knob ("chordMovement", "MOVIMIENTO");
    knob ("ornament", "ADORNOS"); knob ("tension", "TENSIÓN"); knob ("variation", "VARIACIÓN");
    StringArray prof;
    for (auto& p : zy::profiles()) prof.add (String::fromUTF8 (p.name.c_str()));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "profile", 1 }, "Perfil", prof, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Tonalidad", keyNames(), 9));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "progression", 1 }, String::fromUTF8 ("Progresión"), progressionChoices(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "structure", 1 }, "Estructura",
                                                   StringArray { "CALL & RESPONSE", "HOOK AAAB" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Compases", StringArray { "4", "8", "16" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "responseStyle", 1 }, "Estilo de respuesta", responseChoices(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Sonido", StringArray { "Piano", "Campana", "Pluck" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "chordsOn", 1 }, "Escuchar acordes", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "loop", 1 }, "Loop", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volumen", NormalisableRange<float> (0.0f, 1.0f), 0.7f));
    return l;
}

ZaytoProcessor::ZaytoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ZAYTO", layout())
{
    for (auto* id : RECOMPOSE) apvts.addParameterListener (id, this);
    for (auto* id : REPLAY) apvts.addParameterListener (id, this);
    apvts.addParameterListener ("profile", this);
    chordSynth.preset = (int) zy::Preset::Keys;
    outEvents.reserve (8192);
    // estado inicial: ya hay una composición lista para escuchar
    composer.seeds = { 11, 427, 733, 1201, 1607, 2003 };
    recompose();
}

ZaytoProcessor::~ZaytoProcessor()
{
    for (auto* id : RECOMPOSE) apvts.removeParameterListener (id, this);
    for (auto* id : REPLAY) apvts.removeParameterListener (id, this);
    apvts.removeParameterListener ("profile", this);
    cancelPendingUpdate();
}

bool ZaytoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ZaytoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    leadSynth.prepare (sampleRate);
    chordSynth.prepare (sampleRate);
    outEvents.reserve ((size_t) juce::jmax (8192, samplesPerBlock));
}

float ZaytoProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

//==============================================================================
void ZaytoProcessor::syncSettings()
{
    auto& s = composer.s;
    s.p.density = getParam ("density"); s.p.hook = getParam ("hook"); s.p.registerAmount = getParam ("register");
    s.p.bounce = getParam ("bounce"); s.p.ornament = getParam ("ornament"); s.p.tension = getParam ("tension");
    s.p.variation = getParam ("variation"); s.p.chordMovement = getParam ("chordMovement");
    s.p.humanize = getParam ("humanize");
    s.p.rootNote = (int) getParam ("key");
    s.p.bpm = 145;
    s.extensions = getParam ("extensions");
    s.complexity = getParam ("complexity");
    s.profile = (int) getParam ("profile");
    s.structure = isAAAB() ? "AAAB" : "CR";
    static const int bars[] { 4, 8, 16 };
    s.bars = bars[juce::jlimit (0, 2, (int) getParam ("bars"))];
    const int prog = (int) getParam ("progression");
    s.forcedProgression = prog > 0 ? zy::progressions()[(size_t) prog - 1].first : std::string();
    const int rs = (int) getParam ("responseStyle");
    composer.responseMode = rs > 0 ? zy::responseModes()[(size_t) rs - 1] : std::string();
}

void ZaytoProcessor::recompose()
{
    syncSettings();
    current = composer.compose();
    ++ver;
    rebuildPlayable();
}

void ZaytoProcessor::rebuildPlayable()
{
    playable = std::make_shared<zy::Playable> (zy::makePlayable (current, getParam ("humanize"), getParam ("swing")));
    rebuildSchedule();
}

void ZaytoProcessor::rebuildSchedule()
{
    const auto& pl = *playable;
    const int bars = pl.bars;
    range = { 0, bars };
    bool lead = true, chords = getParam ("chordsOn") > 0.5f;
    if (listenWhat == "chords") { lead = false; chords = true; }
    else if (listenWhat != "all")
    {
        // primera vez que aparece la sección; si dura varios compases seguidos, todos
        const auto& sec = current.sections;
        int a = -1;
        for (int b = 0; b < (int) sec.size(); ++b) if (String (sec[(size_t) b]) == listenWhat) { a = b; break; }
        if (a < 0) listenWhat = "all";
        else
        {
            int b = a + 1;
            while (b < (int) sec.size() && String (sec[(size_t) b]) == listenWhat) ++b;
            range = { a, b };
        }
    }
    std::vector<zy::NoteIn> in;
    if (lead) for (auto& n : pl.lead) in.push_back ({ 0, n.pitch, n.start, n.len, n.vel });
    if (chords) for (auto& n : pl.chords) in.push_back ({ 1, n.pitch, n.start, n.len, n.vel });
    auto s = zy::buildSchedule (in, range.first * 4 * zy::PPQ, range.second * 4 * zy::PPQ);
    std::atomic_store (&schedule, s);
    restartFlag = true;
}

void ZaytoProcessor::pushHistory()
{
    history.push_back ({ composer, apvts.copyState() });
    if (history.size() > 40) history.erase (history.begin());
}

void ZaytoProcessor::generate()
{
    pushHistory();
    syncSettings();
    juce::int64 s = rnd.nextInt64() & 0x7fffffff;
    zy::PyRandom r (s);
    composer.generate (r);
    recompose();
}

void ZaytoProcessor::regenCall()
{
    pushHistory();
    syncSettings();
    zy::PyRandom r (rnd.nextInt64() & 0x7fffffff);
    composer.regenCall (r);
    recompose();
}

void ZaytoProcessor::regenResponse()
{
    pushHistory();
    syncSettings();
    zy::PyRandom r (rnd.nextInt64() & 0x7fffffff);
    composer.regenResponse (r);
    recompose();
}

void ZaytoProcessor::regenChords()
{
    pushHistory();
    syncSettings();
    zy::PyRandom r (rnd.nextInt64() & 0x7fffffff);
    // con una progresión elegida a mano, REGEN ACORDES vuelve a "Automática"
    if (getParam ("progression") > 0.5f)
    {
        restoring = true;
        if (auto* p = apvts.getParameter ("progression")) p->setValueNotifyingHost (0.0f);
        restoring = false;
        syncSettings();
    }
    composer.regenChords (r);
    recompose();
}

void ZaytoProcessor::regenMelody()
{
    pushHistory();
    syncSettings();
    zy::PyRandom r (rnd.nextInt64() & 0x7fffffff);
    composer.regenMelody (r);
    recompose();
}

void ZaytoProcessor::toggleLock (const std::string& part)
{
    pushHistory();
    composer.toggleLock (part);
    ++ver;
}

bool ZaytoProcessor::goBack()
{
    if (history.empty()) return false;
    auto snap = history.back();
    history.pop_back();
    restoring = true;
    apvts.replaceState (snap.params);
    restoring = false;
    cancelPendingUpdate();
    recomposePending = replayPending = unpinPending = false;
    composer = snap.c;
    recompose();
    return true;
}

void ZaytoProcessor::applyProfile (int index)
{
    const auto& pr = zy::profiles()[(size_t) juce::jlimit (0, (int) zy::profiles().size() - 1, index)];
    pushHistory();
    applyingProfile = true;
    for (auto& [id, v] : pr.knobs)
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
    if (auto* p = apvts.getParameter ("profile")) p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
    applyingProfile = false;
    cancelPendingUpdate();
    recomposePending = replayPending = false;
    composer.pinned.clear();
    recompose();
}

void ZaytoProcessor::parameterChanged (const juce::String& id, float)
{
    if (restoring || applyingProfile) return;
    if (id == "profile") { recomposePending = true; triggerAsyncUpdate(); return; }
    for (auto* r : REPLAY) if (id == r) { replayPending = true; triggerAsyncUpdate(); return; }
    if (! harmonyOnly (id)) unpinPending = true;
    recomposePending = true;
    triggerAsyncUpdate();
}

void ZaytoProcessor::handleAsyncUpdate()
{
    // Mover una perilla vuelve a componer las partes no bloqueadas con LAS MISMAS semillas:
    // es la misma idea, y se oye qué cambia la perilla. Nunca desde processBlock().
    if (recomposePending.exchange (false))
    {
        replayPending = false;
        if (unpinPending.exchange (false)) composer.pinned.clear();
        recompose();
    }
    else if (replayPending.exchange (false)) { ++ver; rebuildPlayable(); }
}

//==============================================================================
void ZaytoProcessor::listen (const juce::String& what)
{
    listenWhat = what;
    rebuildSchedule();
    previewOn = true;
    restartFlag = true;
}

void ZaytoProcessor::stopPreview()
{
    previewOn = false;
}

juce::String ZaytoProcessor::statusText() const
{
    juce::StringArray chords;
    for (auto& h : current.harmony) chords.add (String (h.name()));
    String what = isAAAB() ? String::fromUTF8 ("hook AAAB") : String::fromUTF8 ("respuesta: ") + String::fromUTF8 (zy::modeLabel (current.responseMode).c_str());
    return String (current.melody.params.bars) + String::fromUTF8 (" compases  ·  ") + what + String::fromUTF8 ("  ·  ") + chords.joinIntoString ("  ");
}

juce::String ZaytoProcessor::fileName (const juce::String& kind) const
{
    auto key = String (zy::NOTE_NAMES[current.melody.params.rootNote]).replace ("#", "s") + "m";
    String prof = String (zy::profiles()[(size_t) composer.s.profile].id).toUpperCase();
    String what = kind == "chords" ? "ACORDES" : kind == "lead" ? "MELODIA" : "COMPLETA";
    return "ZAYTO_" + what + "_" + prof + "_" + key + "_" + String (current.melody.params.bars) + "c_"
           + String ((juce::int64) (composer.seeds.call % 100000)) + ".mid";
}

juce::MemoryBlock ZaytoProcessor::midiFile (const juce::String& kind) const
{
    return zy::toMidiFile (*playable, (int) std::round (hostBpm.load()), kind);
}

//==============================================================================
void ZaytoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    outEvents.clear();

    bool hostPlaying = false;
    double bpm = 145.0, hostPpq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm = bpm; }
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) hostPpq = *q;
        }

    const bool on = previewOn.load();
    auto sched = std::atomic_load (&schedule);
    if (sched != playingSched) { scheduler.setSchedule (sched, outEvents); playingSched = sched; }
    if (restartFlag.exchange (false)) scheduler.restart (outEvents);
    if (! on && wasOn) scheduler.stop (outEvents);
    if (on && ! wasOn) scheduler.restart (outEvents);
    // FL arranca: el preview arranca con él, en el mismo lugar del compás. Después corre
    // con su propio reloj: los loops de FL (un pattern de 1 compás) no lo cortan.
    if (on && hostPlaying && ! hostWasPlaying)
        scheduler.restart (outEvents, std::fmod (juce::jmax (0.0, hostPpq), 4.0) * zy::PPQ);
    hostWasPlaying = hostPlaying;

    if (on)
    {
        const double rate = bpm * zy::PPQ / (60.0 * sr);
        scheduler.process (n, rate, getParam ("loop") > 0.5f, outEvents);
        if (scheduler.isFinished()) { previewOn = false; playTick = -1.0; }
        else playTick = (sched ? sched->startTick : 0.0) + scheduler.position();
    }
    else playTick = -1.0;
    wasOn = previewOn.load();

    juce::MidiBuffer lead, chords;
    for (auto& e : outEvents)
    {
        auto msg = e.vel > 0 ? juce::MidiMessage::noteOn (1, e.pitch, (juce::uint8) e.vel) : juce::MidiMessage::noteOff (1, e.pitch);
        (e.part == 0 ? lead : chords).addEvent (msg, juce::jlimit (0, n - 1, e.sample));
    }

    const int sound = (int) getParam ("sound");
    leadSynth.preset = sound == 1 ? (int) zy::Preset::Bell : (sound == 2 ? (int) zy::Preset::Pluck : (int) zy::Preset::Keys);
    leadSynth.render (buffer, lead, n);
    juce::AudioBuffer<float> tmp (buffer.getNumChannels(), n);
    tmp.clear();
    chordSynth.render (tmp, chords, n);
    for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.addFrom (c, 0, tmp, c, 0, n, 0.55f);
    buffer.applyGain (getParam ("volume"));

    // la composición también sale por MIDI: melodía en el canal 1, acordes en el 2
    juce::MidiBuffer out;
    out.addEvents (midi, 0, n, 0);
    out.addEvents (lead, 0, n, 0);
    for (const auto m : chords)
    {
        auto msg = m.getMessage();
        msg.setChannel (2);
        out.addEvent (msg, m.samplePosition);
    }
    midi.swapWith (out);
}

//==============================================================================
void ZaytoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    auto* o = new juce::DynamicObject();
    const auto& c = composer;
    o->setProperty ("v", 2);
    juce::Array<juce::var> sd { String ((juce::int64) c.seeds.chords), String ((juce::int64) c.seeds.call),
                                String ((juce::int64) c.seeds.response), String ((juce::int64) c.seeds.development),
                                String ((juce::int64) c.seeds.resolution), String ((juce::int64) c.seeds.phrasing) };
    o->setProperty ("seeds", sd);
    o->setProperty ("locks", setToString (c.locks));
    o->setProperty ("pinned", setToString (c.pinned));
    o->setProperty ("lastMode", String (c.lastResponseMode));
    if (c.prog) o->setProperty ("prog", String (c.prog->first));
    if (c.callOctaveRef) o->setProperty ("oct", *c.callOctaveRef);
    if (c.callM) o->setProperty ("call", motifToVar (*c.callM));
    if (c.respM) o->setProperty ("response", motifToVar (*c.respM));
    if (c.devM) o->setProperty ("development", motifToVar (*c.devM));
    if (c.resM) o->setProperty ("resolution", motifToVar (*c.resM));
    state.setProperty ("song", juce::JSON::toString (juce::var (o), true), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ZaytoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;
    auto text = state.getProperty ("song").toString();
    state.removeProperty ("song", nullptr);
    restoring = true;
    apvts.replaceState (state);
    restoring = false;
    cancelPendingUpdate();
    recomposePending = replayPending = unpinPending = false;
    zy::SongComposer c;
    auto v = juce::JSON::parse (text);
    if (v.isObject())
    {
        if (auto* sd = v["seeds"].getArray(); sd != nullptr && sd->size() == 6)
            c.seeds = { (*sd)[0].toString().getLargeIntValue(), (*sd)[1].toString().getLargeIntValue(), (*sd)[2].toString().getLargeIntValue(),
                        (*sd)[3].toString().getLargeIntValue(), (*sd)[4].toString().getLargeIntValue(), (*sd)[5].toString().getLargeIntValue() };
        c.locks = setFromString (v["locks"].toString());
        c.pinned = setFromString (v["pinned"].toString());
        c.lastResponseMode = v["lastMode"].toString().toStdString();
        if (v.hasProperty ("prog"))
            if (auto* p = zy::findProgression (v["prog"].toString().toStdString()))
            {
                c.prog = std::make_pair (v["prog"].toString().toStdString(), *p);
                if (getParam ("extensions") < 35)
                    for (auto& x : c.prog->second) { if (x.quality == "m7") x.quality = "m"; else if (x.quality == "maj7") x.quality = ""; }
            }
        if (v.hasProperty ("oct")) c.callOctaveRef = (int) v["oct"];
        if (v.hasProperty ("call")) c.callM = motifFromVar (v["call"]);
        if (v.hasProperty ("response")) c.respM = motifFromVar (v["response"]);
        if (v.hasProperty ("development")) c.devM = motifFromVar (v["development"]);
        if (v.hasProperty ("resolution")) c.resM = motifFromVar (v["resolution"]);
        // lo que no estaba fijo se recompone igual desde las semillas
    }
    composer = c;
    history.clear();
    recompose();
}

juce::AudioProcessorEditor* ZaytoProcessor::createEditor() { return new ZaytoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ZaytoProcessor(); }
