#pragma once
// ZaytovenCompositionEngine (port de zaytoven/composition.py, groove.py, transforms.py,
// context.py y validator.py). Es C++ puro, sin JUCE: el plugin lo llama desde un hilo
// aparte, nunca desde processBlock().
#include <string>
#include <vector>
#include <set>
#include <map>
#include <tuple>
#include "Theory.h"
#include "Motif.h"
#include "PyRandom.h"

namespace zy
{
struct Params
{
    double hook = 80, bounce = 65, density = 45, variation = 25;
    double registerAmount = 55, tension = 30, chordMovement = 35, humanize = 20;
    int rootNote = 2;       // 0 = C ... 9 = A
    int bars = 8;
    int bpm = 145;
    long long seed = 427;
    std::string harmonyLevel = "GOSPEL";   // FOUNDATION | GOSPEL
    std::string progression;               // "" = la elige el motor
    std::string form;                      // "" | AAAB | AABA | ABAB | clasico
    double ornament = -1;                  // ADORNOS 0..100 (-1 = lo decide BOUNCE)
};

struct LeadNote
{
    int tick = 0, dur = 0, deg = 0, vel = 0, midi = 0;
    std::string tag;
    int bar = 0, inst = 0, alt = 0;
    std::string func;
};

struct Slot
{
    int bar = 0;
    char src = 'A';
    int level = 0;
    std::string tail, form, motif, tailMotif, treatment;
    std::vector<std::string> transforms;
};

struct Score
{
    bool rejected = false;
    std::vector<std::string> problems;
    double total = 0;
    double motifConsistency = 0, rhythmicIdentity = 0, harmonicFit = 0, phraseDirection = 0,
           repetitionQuality = 0, endingQuality = 0, registerBalance = 0;
};

struct Composition
{
    Params params;
    std::string progressionName;
    std::vector<Chord> chords;
    Motif hook;
    std::vector<Slot> plan;
    std::vector<LeadNote> notes;
    Score score;
    int candidate = 0;
    std::string form, treatment;
};

struct GrooveProfile
{
    double wStraight, wSync, wTriplet;
    int minDurPref;
    double displaceProb, ornamentProb, anticipationProb;
    double familyWeight (const std::string& f) const
    {
        return f == "straight" ? wStraight : (f == "sync" ? wSync : wTriplet);
    }
};

struct MotifMemory
{
    std::vector<int> rhythm, intervals;
    static MotifMemory fromMotif (const Motif& m);
    double similarity (const std::vector<MotifNote>& notes) const;
};

// Progresiones: nombre -> acordes de un loop de 4 compases
const std::vector<std::pair<std::string, std::vector<Chord>>>& progressions();
const std::vector<Chord>* findProgression (const std::string& name);

class CompositionEngine
{
public:
    CompositionEngine();

    // GENERATE / REGENERATE / KEEP HOOK
    //   keepHook != nullptr: usa ese hook (KEEP HOOK).
    //   avoidHooks: hooks de las últimas generaciones, para no repetir seguido.
    Composition generate (const Params& p, const Motif* keepHook = nullptr,
                          const std::vector<std::string>& avoidHooks = {}) const;

    const std::vector<Motif>& library() const { return lib; }

    // (públicos para que los use el motor de Call & Response)
    std::vector<Motif> lib;

    std::vector<const Motif*> byFunction (const std::string& fn, double lengthBars = -1) const;
    GrooveProfile profile (double bounce) const;
    GrooveProfile profileFor (const Params& p) const
    {
        auto g = profile (p.bounce);
        if (p.ornament >= 0) g.ornamentProb = 0.7 * p.ornament / 100.0;
        return g;
    }
    double rhythmScore (const Motif& m, const GrooveProfile& prof) const;
    double targetAttacks (double density) const;
    double motifScore (const Motif& m, const GrooveProfile& prof, double target, const std::vector<Chord>& chords) const;
    double harmonicFitOf (const Motif& m, const std::vector<Chord>& chords) const;
    static bool hookShapeOk (const Motif& m);
    Motif select (const std::vector<const Motif*>& pool, const GrooveProfile& prof, double target,
                  const std::vector<Chord>& chords, PyRandom& rng, int k = 12,
                  const std::string& preferFamily = "", const std::set<std::string>& exclude = {},
                  const MotifMemory* memory = nullptr, bool hookRules = false) const;
    Motif shapeMotif (const Motif& m, double target, const GrooveProfile& prof, PyRandom& rng) const;
    Motif addOrnament (const Motif& m, PyRandom& rng) const;
    static bool displaceOne (std::vector<MotifNote>& notes, PyRandom& rng, int step = 3);
    Motif offbeatEntry (const Motif& m, PyRandom& rng, double prob) const;
    std::string chooseForm (const Params& p, PyRandom& rng) const;
    std::vector<Slot> buildFormPlan (const std::string& form, int hookBars, int bars, double h, double v) const;
    std::vector<Slot> buildClassicPlan (int hookBars, double h, double v) const;
    std::pair<std::string, std::vector<Chord>> pickProgression (double cm, PyRandom& rng, const std::string& level,
                                                                const std::string& forced) const;
    Composition compose (const Params& p, PyRandom& rng, const Motif& hook,
                         const std::pair<std::string, std::vector<Chord>>& prog) const;
    static std::vector<MotifNote> changeLastNotePublic (std::vector<MotifNote> n, PyRandom& r);

    // transformaciones de VARIATION
    std::vector<std::string> chooseTransforms (double budget, PyRandom& rng, bool allowPickup) const;
    std::vector<MotifNote> applyTransform (const std::string& name, const std::vector<MotifNote>& notes, PyRandom& rng,
                                           int length, const Motif* pickup, const Motif* response) const;

    // render compartido
    std::vector<LeadNote> render (const Params& p, const std::vector<Chord>& chords,
                                  const std::vector<std::tuple<int, int, std::string, std::vector<MotifNote>>>& placed,
                                  const std::vector<Slot>& plan) const;
    static std::vector<LeadNote> cleanOverlaps (std::vector<LeadNote> notes, int bars);
    void noteHierarchy (std::vector<LeadNote>& notes, const std::vector<Chord>& chords, const Params& p) const;
    static void attachOrnaments (std::vector<LeadNote>& notes);
    static void snapToAnchor (std::vector<LeadNote>& notes, size_t i, const Chord& chord);
    void placeRegister (std::vector<LeadNote>& notes, const Params& p, const std::vector<Chord>& chords) const;
    static void bindOrnaments (std::vector<LeadNote>& notes);
    static void velocities (std::vector<LeadNote>& notes, const std::vector<Slot>& plan);

public:
    Score evaluate (const Composition& c) const;   // MusicalValidator
};

int chordShift (int root);
}
