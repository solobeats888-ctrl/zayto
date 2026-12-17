#pragma once
// Interpretación + exportación. Convierte la composición (grilla de 48 ticks por compás)
// en notas MIDI a 960 PPQ. El preview y el MIDI que arrastrás salen de ESTA MISMA lista.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine/Song.h"

namespace zy
{
constexpr int PPQ = 960;
constexpr int GRID_TO_PPQ = PPQ * 4 / TICKS_PER_BAR;   // 80

struct PNote { int pitch, start, len, vel; };

struct Playable
{
    std::vector<PNote> lead, chords;
    int bars = 4;
    int lengthPpq() const { return bars * 4 * PPQ; }
};

// SWING: las semicorcheas a contratiempo se atrasan (hasta un tresillo con 100).
// HUMANIZE: velocity ±8, timing ±12 ticks (unos 5 ms) y largo ±5 %; las notas ancla en
// tiempo fuerte se mueven la mitad. Ninguna nota sale del compás final.
inline std::vector<PNote> performLead (const Composition& c, double humanize, double swing)
{
    std::vector<PNote> out;
    const double h = juce::jlimit (0.0, 1.0, humanize / 100.0);
    const double sw = juce::jlimit (0.0, 1.0, swing / 100.0);
    const int end = c.params.bars * 4 * PPQ;
    PyRandom rng (c.params.seed * 31 + 7);
    for (auto& n : c.notes)
    {
        int start = n.tick * GRID_TO_PPQ, len = juce::jmax (1, n.dur * GRID_TO_PPQ - 2), vel = n.vel;
        if (sw > 0 && (pymod (n.tick, 6) == 3 || pymod (n.tick, 12) == 6))
        {
            // semicorchea a contratiempo: hasta 80 ticks; corchea a contratiempo: hasta 160
            const int d = (int) std::round (sw * (pymod (n.tick, 6) == 3 ? 80 : 160));
            start += d;
            len = juce::jmax (20, len - d);
        }
        const double r1 = rng.random() * 2 - 1, r2 = rng.random() * 2 - 1, r3 = rng.random() * 2 - 1;
        if (h > 0)
        {
            int lo = 55, hi = 115;
            if (n.func == "passing") { lo = 62; hi = 92; }
            else if (n.func == "ornament" || n.func == "chromatic") { lo = 50; hi = 78; }
            else if (n.func == "anchor" && isStrong (n.tick)) { lo = 92; hi = 118; }
            vel = juce::jlimit (lo, hi, vel + (int) std::round (r1 * 8 * h));
            const bool structural = n.func == "anchor" && isStrong (n.tick);
            start = juce::jmax (0, start + (int) std::round (r2 * 12 * h * (structural ? 0.5 : 1.0)));
            len = juce::jmax (1, (int) std::round (len * (1.0 + r3 * 0.05 * h)));
        }
        if (start >= end) continue;
        len = juce::jmin (len, end - start);
        out.push_back ({ n.midi, start, len, juce::jlimit (1, 127, vel) });
    }
    return out;
}

inline std::vector<PNote> performChords (const Song& s, double humanize)
{
    std::vector<PNote> out;
    const double h = juce::jlimit (0.0, 1.0, humanize / 100.0);
    PyRandom rng (s.melody.params.seed * 17 + 5);
    for (auto& c : s.harmony)
    {
        const int start = c.start * GRID_TO_PPQ, len = c.dur * GRID_TO_PPQ - 12;
        int k = 0;
        for (int m : c.lh) out.push_back ({ m, start, len, c.passing ? 64 : 74 });
        for (int m : c.rh)
        {
            // un piano "rompe" un poco el acorde: unos ms de diferencia entre notas
            const int spread = h > 0 ? (int) std::round (k++ * 6 * h + rng.random() * 4 * h) : 0;
            const int vel = (c.passing ? 56 : 62) + (int) std::round ((rng.random() * 2 - 1) * 6 * h);
            out.push_back ({ m, start + spread, juce::jmax (20, len - spread), juce::jlimit (1, 127, vel) });
        }
    }
    return out;
}

// La misma nota no puede pisarse a sí misma (con el humanize podía pasar): la anterior
// termina 1 tick antes de que empiece la siguiente. Así el MIDI y el preview son idénticos
// y FL no recibe notas superpuestas.
inline void trimOverlaps (std::vector<PNote>& v)
{
    std::stable_sort (v.begin(), v.end(), [] (const PNote& a, const PNote& b) { return a.start < b.start; });
    for (size_t i = 0; i < v.size(); ++i)
        for (size_t j = i + 1; j < v.size(); ++j)
            if (v[j].pitch == v[i].pitch)
            {
                if (v[j].start <= v[i].start) { v[i].len = 0; break; }   // duplicada
                if (v[i].start + v[i].len >= v[j].start) v[i].len = v[j].start - v[i].start - 1;
                break;
            }
    v.erase (std::remove_if (v.begin(), v.end(), [] (const PNote& n) { return n.len <= 0; }), v.end());
}

inline Playable makePlayable (const Song& s, double humanize, double swing)
{
    Playable pl;
    pl.bars = s.melody.params.bars;
    pl.lead = performLead (s.melody, humanize, swing);
    pl.chords = performChords (s, humanize);
    trimOverlaps (pl.lead);
    trimOverlaps (pl.chords);
    return pl;
}

inline juce::MidiMessageSequence toSequence (const std::vector<PNote>& notes, const juce::String& trackName, int channel)
{
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, trackName), 0);
    for (auto& n : notes)
    {
        seq.addEvent (juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) juce::jlimit (1, 127, n.vel)), n.start);
        seq.addEvent (juce::MidiMessage::noteOff (channel, n.pitch), n.start + n.len);
    }
    seq.sort();
    seq.updateMatchedPairs();
    return seq;
}

// kind: "full" (pistas CHORDS + LEAD), "chords", "lead"
inline juce::MemoryBlock toMidiFile (const Playable& pl, int bpm, const juce::String& kind)
{
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (PPQ);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::textMetaEvent (1, "Viszeversza - ZAYTO - instagram @1chiruu"), 0);
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jmax (1, bpm))), 0);
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    // el largo del clip = la composición entera (aunque termine en silencio)
    meta.addEvent (juce::MidiMessage::endOfTrack(), pl.lengthPpq());
    if (kind == "full")
    {
        mf.addTrack (meta);
        mf.addTrack (toSequence (pl.chords, "CHORDS", 1));
        mf.addTrack (toSequence (pl.lead, "LEAD", 1));
    }
    else
    {
        auto seq = toSequence (kind == "chords" ? pl.chords : pl.lead, kind == "chords" ? "CHORDS" : "LEAD", 1);
        for (int i = 0; i < meta.getNumEvents(); ++i) seq.addEvent (meta.getEventPointer (i)->message);
        seq.sort();
        mf.addTrack (seq);
    }
    juce::MemoryOutputStream out;
    mf.writeTo (out, 1);
    return out.getMemoryBlock();
}
}
