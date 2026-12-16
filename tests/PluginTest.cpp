// Prueba automática del plugin: genera, escucha (render de audio), guarda/recupera estado,
// exporta el MIDI y saca una captura de la ventana.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, msg) do { if (c) std::printf ("OK   %s\n", msg); else { std::printf ("FAIL %s\n", msg); ++fails; } } while (0)

static std::string sig (const zy::Composition& c)
{
    std::string s = c.hook.id + "|" + c.progressionName + "|";
    for (auto& n : c.notes) s += std::to_string (n.tick) + ":" + std::to_string (n.midi) + ",";
    return s;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto outDir = juce::File (argc > 1 ? argv[1] : "/tmp/zayto_test");
    outDir.createDirectory();

    ZaytoProcessor p;
    p.setPlayConfigDetails (0, 2, 44100, 512);
    p.prepareToPlay (44100, 512);

    // 1) el motor del plugin = prototipo (semilla 427, valores por defecto, La menor)
    auto first = sig (p.current());
    CHECK (! p.current().notes.empty(), "genera notas al abrir");
    CHECK (! p.current().score.rejected, "la generacion inicial pasa el validador");

    // 2) GENERATE / KEEP HOOK / REGENERATE / ANTERIOR
    p.generateNew();
    auto g1 = p.current();
    CHECK (sig (g1) != first, "GENERATE cambia la idea");
    p.keepHookToggle();
    CHECK (p.isHookLocked() && p.current().hook.id == g1.hook.id, "KEEP HOOK conserva el motivo");
    p.generateNew();
    CHECK (p.current().hook.id == g1.hook.id, "con HOOK FIJO, GENERATE mantiene el motivo");
    p.keepHookToggle();
    CHECK (! p.isHookLocked(), "KEEP HOOK otra vez lo suelta");
    auto before = p.current();
    p.regenerate();
    CHECK (p.current().hook.id == before.hook.id && p.current().progressionName == before.progressionName, "REGENERATE: mismo hook y progresion");
    auto afterRegen = sig (p.current());
    CHECK (p.goBack() && sig (p.current()) == sig (before), "ANTERIOR vuelve exacto");

    // 3) perillas: misma semilla, otra composicion; volver la perilla = misma composicion
    auto base = sig (p.current());
    auto* hook = p.apvts.getParameter ("hook");
    hook->setValueNotifyingHost (hook->convertTo0to1 (15.0f));
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    auto low = sig (p.current());
    hook->setValueNotifyingHost (hook->convertTo0to1 (80.0f));
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    CHECK (low != base && sig (p.current()) == base, "mover HOOK cambia y volver la perilla restaura");

    // 4) estado guardado (proyecto de FL) -> misma composicion al reabrir
    juce::MemoryBlock st;
    p.getStateInformation (st);
    ZaytoProcessor q;
    q.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (sig (q.current()) == sig (p.current()), "reabrir el proyecto recupera la misma idea");

    // 5) preview: suena y no explota
    p.togglePreview();
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    double peak = 0; int midiOut = 0;
    for (int i = 0; i < 400; ++i)
    {
        midi.clear();
        p.processBlock (buf, midi);
        peak = juce::jmax (peak, (double) buf.getMagnitude (0, 512));
        midiOut += midi.getNumEvents();
    }
    CHECK (peak > 0.01 && peak < 1.5, "el preview suena con nivel sano");
    CHECK (midiOut > 0, "el lead sale tambien por MIDI");

    // 6) MIDI exportado
    auto data = p.leadMidi();
    auto f = outDir.getChildFile (p.midiFileName());
    f.replaceWithData (data.getData(), data.getSize());
    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (mf.readFrom (in) && mf.getNumTracks() == 1, "LEAD.mid se lee bien");
    int ons = 0;
    for (auto* e : *mf.getTrack (0)) if (e->message.isNoteOn()) ++ons;
    CHECK (ons == (int) p.current().notes.size(), "LEAD.mid tiene todas las notas");

    // 7) CALL & RESPONSE
    auto* mode = p.apvts.getParameter ("mode");
    mode->setValueNotifyingHost (1.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    CHECK (p.callResponseMode() && p.currentView() == ZaytoProcessor::View::Call && ! p.current().notes.empty(), "C&R: al entrar hay un CALL");
    p.crToggleLockCall();
    CHECK (p.crCallLocked(), "C&R: FIJAR CALL");
    auto callSig = sig (p.current());
    p.crNewCall();
    CHECK (sig (p.current()) == callSig, "C&R: con el CALL fijo, NUEVO CALL no lo cambia");
    p.crPropose();
    CHECK (p.crOptions().size() == 10, "C&R: 10 respuestas");
    p.crSelect (3);
    CHECK (p.currentView() == ZaytoProcessor::View::Pair && p.current().params.bars == 2, "C&R: elegir una respuesta = CALL + respuesta");
    p.crDevelop();
    auto ph = p.current();
    CHECK (p.currentView() == ZaytoProcessor::View::Phrase && ph.params.bars == 8 && ! ph.score.rejected, "C&R: DESARROLLAR arma la frase de 8 compases");
    p.crToggleLock ("resolution");
    p.crOtherDevelopment();
    CHECK (sig (p.current()) != sig (ph), "C&R: OTRO DESARROLLO cambia la frase");
    juce::MemoryBlock st2;
    p.getStateInformation (st2);
    ZaytoProcessor q2;
    q2.setStateInformation (st2.getData(), (int) st2.getSize());
    CHECK (sig (q2.current()) == sig (p.current()) && q2.crLocked ("resolution") && q2.crCallLocked(), "C&R: reabrir el proyecto recupera la frase y los candados");
    p.crToggleLockCall();
    p.crAuto();
    CHECK (p.currentView() == ZaytoProcessor::View::Phrase && ! p.current().notes.empty(), "C&R: TODO AUTOMATICO");
    CHECK (p.goBack(), "C&R: ANTERIOR");

    // 8) ventanas
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream os (outDir.getChildFile ("ventana_call_response.png"));
        os.setPosition (0); os.truncate();
        png.writeImageToStream (img, os);
    }
    mode->setValueNotifyingHost (0.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream os (outDir.getChildFile ("ventana_hook.png"));
        os.setPosition (0); os.truncate();
        png.writeImageToStream (img, os);
        CHECK (img.isValid(), "captura de la ventana");
    }
    std::printf ("%s\n", fails == 0 ? "TODO OK" : "HAY FALLAS");
    return fails == 0 ? 0 : 1;
}
