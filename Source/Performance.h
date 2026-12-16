#pragma once
// Interpretación + exportación. Convierte la composición (grilla de 48 ticks por compás)
// en notas MIDI a 960 PPQ, aplica HUMANIZE y arma las guías de acordes/bajo del preview.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine/Composition.h"

namespace zy
{
constexpr int PPQ = 960;
constexpr int GRID_TO_PPQ = PPQ * 4 / TICKS_PER_BAR;   // 80

struct PNote { int pitch, start, len, vel; };

struct Playable
{
    std::vector<PNote> lead, chords, bass;
    int bars = 8;
    int lengthPpq() const { return bars * 4 * PPQ; }
};

// HUMANIZE (interpretación, no composición): velocity ±(hasta 8) dentro del rango de
// cada función, timing de hasta ±12 ticks (a 960 PPQ, unos 5 ms) y largo ±5 %.
// Las notas ancla en tiempo fuerte se mueven la mitad: la cuantización estructural queda.
inline std::vector<PNote> humanizeLead (const Composition& c, double humanize)
{
    std::vector<PNote> out;
    const double h = juce::jlimit (0.0, 1.0, humanize / 100.0);
    PyRandom rng (c.params.seed * 31 + 7);
    for (auto& n : c.notes)
    {
        int start = n.tick * GRID_TO_PPQ, len = juce::jmax (1, n.dur * GRID_TO_PPQ - 2), vel = n.vel;
        if (h > 0)
        {
            const double r1 = rng.random() * 2 - 1, r2 = rng.random() * 2 - 1, r3 = rng.random() * 2 - 1;
            int lo = 55, hi = 115;
            if (n.func == "passing") { lo = 72; hi = 92; }
            else if (n.func == "ornament" || n.func == "chromatic") { lo = 55; hi = 78; }
            else if (n.func == "anchor" && isStrong (n.tick)) { lo = 92; hi = 118; }
            vel = juce::jlimit (lo, hi, vel + (int) std::round (r1 * 8 * h));
            const bool structural = n.func == "anchor" && isStrong (n.tick);
            int shift = (int) std::round (r2 * 12 * h * (structural ? 0.5 : 1.0));
            start = juce::jmax (0, start + shift);
            len = juce::jmax (1, (int) std::round (len * (1.0 + r3 * 0.05 * h)));
        }
        out.push_back ({ n.midi, start, len, juce::jlimit (1, 127, vel) });
    }
    return out;
}

inline Playable makePlayable (const Composition& c, double humanize)
{
    Playable pl;
    pl.bars = c.params.bars;
    pl.lead = humanizeLead (c, humanize);
    const int rootPc = c.params.rootNote;
    for (int b = 0; b < (int) c.chords.size(); ++b)
    {
        const auto& ch = c.chords[(size_t) b];
        std::vector<int> degs { ch.root, ch.root + 2, ch.root + 4 };
        if (ch.hasSeventh()) degs.push_back (ch.root + 6);
        for (int d : degs)
        {
            int m = 48 + rootPc + degSemi (d, ch);
            while (m > 62) m -= 12;
            pl.chords.push_back ({ m, b * 4 * PPQ, 4 * PPQ - 10, 62 });
        }
        int mb = 36 + rootPc + degSemi (ch.root, ch);
        while (mb > 43) mb -= 12;
        pl.bass.push_back ({ mb, b * 4 * PPQ, 4 * PPQ - 40, 90 });
    }
    return pl;
}

inline juce::MemoryBlock toMidiFile (const std::vector<PNote>& notes, int bpm, const juce::String& trackName)
{
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, trackName), 0);
    seq.addEvent (juce::MidiMessage::textMetaEvent (1, "Viszeversza - ZAYTO - instagram @1chiruu"), 0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jmax (1, bpm))), 0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    for (auto& n : notes)
    {
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) juce::jlimit (1, 127, n.vel)), n.start);
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), n.start + n.len);
    }
    seq.sort();
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (PPQ);
    mf.addTrack (seq);
    juce::MemoryOutputStream out;
    mf.writeTo (out, 1);
    return out.getMemoryBlock();
}
}
