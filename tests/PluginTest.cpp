// Prueba automática del plugin: composición completa, regeneración por partes, candados,
// perillas (cuánto cambia cada una), perfiles, reproducción con FL en loop de 1 compás,
// preview == MIDI exportado, estado guardado y capturas de la ventana.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, msg) do { if (c) std::printf ("OK   %s\n", msg); else { std::printf ("FAIL %s\n", msg); ++fails; } } while (0)

static std::string sigMel (const zy::Song& s)
{
    std::string r;
    for (auto& n : s.melody.notes) r += std::to_string (n.tick) + ":" + std::to_string (n.midi) + ",";
    return r;
}
static std::string sigCh (const zy::Song& s)
{
    std::string r = s.progressionName + "|";
    for (auto& h : s.harmony) { r += std::to_string (h.start) + h.name() + ":"; for (int m : h.rh) r += std::to_string (m) + "."; }
    return r;
}
static std::string sigBar (const zy::Song& s, int bar)
{
    std::string r;
    for (auto& n : s.melody.notes)
        if (n.tick >= bar * 48 && n.tick < bar * 48 + 48 && n.tag.find ("resp") == std::string::npos && n.tag != "run")
            r += std::to_string (n.tick) + ",";
    return r;
}
// cuánto cambió (0..1): notas de melodía distintas
static double diff (const zy::Song& a, const zy::Song& b)
{
    std::set<std::pair<int, int>> A, B;
    for (auto& n : a.melody.notes) A.insert ({ n.tick, n.midi });
    for (auto& n : b.melody.notes) B.insert ({ n.tick, n.midi });
    int same = 0;
    for (auto& x : A) same += B.count (x) ? 1 : 0;
    return 1.0 - same / (double) std::max<size_t> (1, std::max (A.size(), B.size()));
}

static void pump() { juce::MessageManager::getInstance()->runDispatchLoopUntil (40); }
static void setP (ZaytoProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    pump();
}

// host falso: FL con un pattern de 1 compás en loop (la causa del bug del preview)
struct FakeHost : juce::AudioPlayHead
{
    double ppq = 0, bpm = 140; bool playing = false; double loopBeats = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm);
        i.setIsPlaying (playing);
        i.setPpqPosition (std::fmod (ppq, loopBeats));
        return i;
    }
};

static void shot (ZaytoProcessor& p, const juce::File& f)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    pump();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    f.deleteFile();
    juce::FileOutputStream os (f);
    png.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto outDir = juce::File (argc > 1 ? argv[1] : "/tmp/zayto_test");
    outDir.createDirectory();

    ZaytoProcessor p;
    p.setPlayConfigDetails (0, 2, 44100, 512);
    p.prepareToPlay (44100, 512);

    // 1) al abrir ya hay una composición completa
    CHECK (! p.song().melody.notes.empty() && ! p.song().harmony.empty(), "al abrir: hay acordes y melodia");
    CHECK (p.song().sections.size() == 4 && p.song().sections[0] == "CALL" && p.song().sections[1] == "RESP"
           && p.song().sections[2] == "DES" && p.song().sections[3] == "FINAL", "4 compases: CALL, RESPONSE, DESARROLLO, FINAL");

    // 2) GENERATE y regeneración por partes
    auto s0 = p.song();
    p.generate();
    CHECK (sigMel (p.song()) != sigMel (s0), "GENERATE: melodia nueva");
    auto s1 = p.song();
    p.regenCall();
    CHECK (sigBar (p.song(), 0) != sigBar (s1, 0) && p.song().progressionName == s1.progressionName, "NUEVO CALL: cambia el call, mismos acordes");
    p.toggleLock ("call");
    auto s2 = p.song();
    p.regenResponse();
    CHECK (sigBar (p.song(), 0) == sigBar (s2, 0), "NUEVA RESPUESTA: el CALL queda igual");
    CHECK (sigBar (p.song(), 1) != sigBar (s2, 1) || sigMel (p.song()) != sigMel (s2), "NUEVA RESPUESTA: cambia la respuesta");
    auto s3 = p.song();
    p.regenChords();
    CHECK (p.song().progressionName != s3.progressionName, "NUEVOS ACORDES: otra progresion");
    CHECK (sigBar (p.song(), 0) == sigBar (s3, 0), "NUEVOS ACORDES: el ritmo de la melodia se mantiene");
    p.toggleLock ("chords");
    auto s4 = p.song();
    p.toggleLock ("call");
    p.regenMelody();
    CHECK (sigCh (p.song()) == sigCh (s4) || p.song().progressionName == s4.progressionName, "NUEVA MELODIA con acordes fijos: mismos acordes");
    CHECK (sigMel (p.song()) != sigMel (s4), "NUEVA MELODIA: otra melodia");
    p.generate();
    CHECK (p.song().progressionName == s4.progressionName, "GENERATE respeta ACORDES FIJOS");
    p.toggleLock ("chords");
    auto beforeBack = p.song();
    p.generate();
    CHECK (p.goBack() && sigMel (p.song()) == sigMel (beforeBack), "ANTERIOR vuelve exacto");

    // 3) estilo de respuesta
    {
        auto* rs = p.apvts.getParameter ("responseStyle");
        auto modes = zy::responseModes();
        int hits = 0;
        for (size_t i = 0; i < modes.size(); ++i)
        {
            rs->setValueNotifyingHost (rs->convertTo0to1 ((float) i + 1));
            pump();
            hits += p.song().responseMode == modes[i] ? 1 : 0;
        }
        rs->setValueNotifyingHost (0.0f);
        pump();
        std::printf ("     estilo de respuesta respetado en %d de %zu\n", hits, modes.size());
        CHECK (hits >= 7, "ESTILO DE RESPUESTA cambia el tipo de respuesta");
    }

    // 4) auditoría de perillas: cuánto cambia la composición al llevar cada una a 0 y a 100,
    //    promedio sobre 4 composiciones distintas
    {
        std::printf ("\n     PERILLA        cambio melodia  acordes  notas movidas (reproduccion)\n");
        int dead = 0;
        std::map<std::string, double> mel, perf; std::map<std::string, int> chg;
        for (int round = 0; round < 4; ++round)
        {
            p.generate();
            for (auto* id : ZaytoProcessor::KNOBS)
            {
                const float orig = p.getParam (id);
                auto base = p.song();
                setP (p, id, 0); auto a = p.song(); auto plA = p.playableNow().lead;
                setP (p, id, 100); auto b = p.song(); auto plB = p.playableNow().lead;
                setP (p, id, orig);
                mel[id] += std::max (diff (base, a), diff (base, b)) / 4;
                chg[id] += (sigCh (a) != sigCh (base) || sigCh (b) != sigCh (base)) ? 1 : 0;
                int pd = 0;
                for (size_t i = 0; i < std::min (plA.size(), plB.size()); ++i)
                    if (plA[i].start != plB[i].start || plA[i].vel != plB[i].vel) ++pd;
                perf[id] += pd / 4.0;
                if (sigMel (p.song()) != sigMel (base)) { ++fails; std::printf ("FAIL volver %s a su valor no restaura\n", id); }
            }
        }
        for (auto* id : ZaytoProcessor::KNOBS)
        {
            std::printf ("     %-14s %9.0f%%  %7s  %8.1f\n", id, mel[id] * 100, chg[id] ? (std::to_string (chg[id]) + "/4").c_str() : "-", perf[id]);
            if (mel[id] < 0.10 && chg[id] == 0 && perf[id] < 4) { ++dead; std::printf ("     ^ casi no cambia nada\n"); }
        }
        CHECK (dead == 0, "cada perilla cambia algo audible; volver la perilla restaura la composicion");
    }

    // 5) perfiles: resultados distintos
    {
        std::set<std::string> progs, voic;
        for (int i = 0; i < (int) zy::profiles().size(); ++i)
        {
            p.applyProfile (i);
            progs.insert (p.song().progressionName);
            voic.insert (sigCh (p.song()));
            std::printf ("     %-13s %s\n", zy::profiles()[(size_t) i].name.c_str(), p.statusText().toRawUTF8());
        }
        CHECK (voic.size() == zy::profiles().size(), "los 5 perfiles dan armonias distintas");
        p.applyProfile (1);
    }

    // 6) reproducción: FL en play con un pattern de 1 compás; el preview tiene que sonar entero
    for (int barsIdx : { 0, 1, 2 })
    {
        setP (p, "bars", (float) barsIdx);
        FakeHost host;
        p.setPlayHead (&host);
        p.listen ("all");
        const auto& pl = p.playableNow();
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        // primero un bloque parado, después FL arranca
        host.playing = true;
        int leadOn = 0, chordOn = 0;
        const long long total = (long long) (pl.lengthPpq() / (140.0 * 960 / (60.0 * 44100)));   // una vuelta exacta
        for (long long t = 0; t < total; t += 512)
        {
            midi.clear();
            p.processBlock (buf, midi);
            for (const auto m : midi)
                if (m.getMessage().isNoteOn() && t + m.samplePosition < total) (m.getMessage().getChannel() == 1 ? leadOn : chordOn)++;
            host.ppq += 512 * 140.0 / (60.0 * 44100);
        }
        char msg[160];
        std::snprintf (msg, sizeof msg, "%d compases con FL en loop de 1 compas: suenan %d de %zu notas de melodia y %d de %zu de acordes",
                       pl.bars, leadOn, pl.lead.size(), chordOn, pl.chords.size());
        CHECK (leadOn == (int) pl.lead.size() && chordOn == (int) pl.chords.size(), msg);
        p.stopPreview();
        midi.clear();
        p.processBlock (buf, midi);
        int offs = 0;
        for (const auto m : midi) offs += m.getMessage().isNoteOff() ? 1 : 0;
        p.setPlayHead (nullptr);
        host.playing = false;
    }
    setP (p, "bars", 0);

    // 7) LOOP apagado: suena una vez y se detiene
    {
        setP (p, "loop", 0);
        p.listen ("all");
        juce::AudioBuffer<float> buf (2, 1024);
        juce::MidiBuffer midi;
        for (int i = 0; i < 600 && p.isPreviewing(); ++i) { midi.clear(); p.processBlock (buf, midi); }
        CHECK (! p.isPreviewing(), "LOOP apagado: el preview se detiene solo al final");
        setP (p, "loop", 1);
    }

    // 8) escuchar una sección
    {
        p.listen ("RESP");
        CHECK (p.listenRange().first == 1 && p.listenRange().second == 2, "escuchar RESPONSE = compas 2");
        p.listen ("chords");
        CHECK (p.listenRange().first == 0 && p.listenRange().second == 4, "escuchar ACORDES = todo, solo acordes");
        p.stopPreview();
    }

    // 9) preview == MIDI exportado
    {
        auto data = p.midiFile ("full");
        juce::MemoryInputStream in (data, false);
        juce::MidiFile mf;
        CHECK (mf.readFrom (in) && mf.getNumTracks() == 3, "MIDI COMPLETA: 3 pistas (tempo, CHORDS, LEAD)");
        auto count = [&] (int t, const std::vector<zy::PNote>& ref) {
            auto* seq = mf.getTrack (t);
            std::multiset<std::tuple<int, int, int>> a, b;
            for (int i = 0; i < seq->getNumEvents(); ++i)
            {
                auto* e = seq->getEventPointer (i);
                if (e->message.isNoteOn() && e->noteOffObject)
                    a.insert ({ e->message.getNoteNumber(), (int) e->message.getTimeStamp(), (int) (e->noteOffObject->message.getTimeStamp() - e->message.getTimeStamp()) });
            }
            for (auto& n : ref) b.insert ({ n.pitch, n.start, n.len });
            if (a != b)
            {
                int shown = 0;
                for (auto& x : b) if (! a.count (x) && shown++ < 4) std::printf ("     falta en el MIDI: nota %d en %d largo %d\n", std::get<0> (x), std::get<1> (x), std::get<2> (x));
                for (auto& x : a) if (! b.count (x) && shown++ < 8) std::printf ("     sobra en el MIDI: nota %d en %d largo %d\n", std::get<0> (x), std::get<1> (x), std::get<2> (x));
            }
            return a == b;
        };
        CHECK (count (1, p.playableNow().chords) && count (2, p.playableNow().lead), "el MIDI tiene exactamente las notas del preview (altura, inicio y largo)");
        auto lead = p.midiFile ("lead"), chords = p.midiFile ("chords");
        CHECK (lead.getSize() > 50 && chords.getSize() > 50, "MIDI solo melodia y solo acordes");
    }

    // 10) estado guardado
    {
        p.toggleLock ("call");
        juce::MemoryBlock st;
        p.getStateInformation (st);
        ZaytoProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        CHECK (sigMel (q.song()) == sigMel (p.song()) && sigCh (q.song()) == sigCh (p.song()) && q.isLocked ("call"),
               "reabrir el proyecto: misma composicion y mismos candados");
        p.toggleLock ("call");
    }

    // 11) HOOK AAAB sigue funcionando
    setP (p, "structure", 1);
    CHECK (p.song().sections[0] == "A" && ! p.song().harmony.empty(), "estructura HOOK AAAB con acordes");
    shot (p, outDir.getChildFile ("ventana_aaab.png"));
    setP (p, "structure", 0);

    p.listen ("RESP");
    shot (p, outDir.getChildFile ("ventana.png"));
    p.stopPreview();

    std::printf (fails ? "\n%d FALLAS\n" : "\nTODO OK\n", fails);
    return fails ? 1 : 0;
}
