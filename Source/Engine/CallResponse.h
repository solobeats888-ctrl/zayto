#pragma once
// CALL & RESPONSE (port de zaytoven/call_response.py y zaytoven/session.py).
// Flujo manual: CALL -> fijar -> 10 respuestas -> elegir una -> desarrollar.
// Flujo automático: auto() hace todo. Cada sección se regenera sola; lo bloqueado no se toca.
#include "Composition.h"
#include <optional>

namespace zy
{
struct CallAnalysis
{
    int length = 48;
    std::vector<int> onsets, durs, degs, intervals, important;
    int lo = 0, hi = 0, peakIdx = 0, endDeg = 0;
    bool endOpen = false;
    std::string family;
};

struct ResponseOption
{
    std::string mode;
    Motif motif;
    double total = 0, relation = 0;
    long long seed = 0;
};

const std::vector<std::string>& responseModes();
std::string modeLabel (const std::string& mode);    // nombre en castellano

class CallResponseComposer
{
public:
    explicit CallResponseComposer (const Params& p);

    Params p;
    std::pair<std::string, std::vector<Chord>> progression;
    std::optional<Motif> call, response, development, resolution;
    std::set<std::string> locked;                    // "call" "response" "development" "resolution"
    long long counter = 0;
    std::optional<long long> devSeed, resSeed;
    std::string responseMode;
    std::vector<ResponseOption> options;

    std::vector<Chord> chords (int bars) const;
    const Motif& newCall (std::optional<long long> seed = {});
    const std::vector<ResponseOption>& proposeResponses (int n = 10, std::optional<long long> seed = {});
    void chooseResponse (int k, bool lock = true);
    void regenerate (const std::string& name, std::optional<long long> seed = {});
    Composition develop (int bars = 8);
    Composition autoCompose (int bars = 8);
    Composition pair (const Motif& resp) const;
    Composition callOnly() const;

    // perillas nuevas: la progresión se recalcula con la misma semilla
    void setParams (const Params& np)
    {
        p = np;
        PyRandom r (p.seed);
        progression = engine.pickProgression (p.chordMovement, r, p.harmonyLevel, p.progression);
    }

    int respShift() const { return chordShift (chords (2)[1].root); }
    CompositionEngine engine;
private:
    long long nextSeed (int salt) { ++counter; return p.seed * 100003 + salt * 7919 + counter; }
    std::vector<std::pair<std::string, int>> structure (int bars, PyRandom& rng) const;
    std::tuple<Motif, Motif, Motif> buildDev (PyRandom& rng) const;
    Composition realize (int bars, PyRandom& rng, PyRandom& rrng, int k, Motif& devOut, Motif& resOut) const;
};

// funciones del motor de respuestas (expuestas para las pruebas)
CallAnalysis analyzeCall (const Motif& call);
std::vector<ResponseOption> proposeResponsesRaw (const Motif& call, const Params& p, int n, long long seed,
                                                 int respRootShift, const std::set<std::vector<int>>& excludeFp = {});
Motif developMotif (const Motif& call, const std::string& technique, PyRandom& rng);
Motif resolutionMotif (const Motif& response, const Motif& call, const Params& p, PyRandom& rng, const Chord& chordRoot);
double relationOf (const CallAnalysis& c, const std::vector<MotifNote>& notes);
}
