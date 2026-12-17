#pragma once
// Composición completa: progresión + voicings + melodía (CALL, RESPONSE, DEVELOPMENT,
// RESOLUTION). Todo sale de semillas guardadas por parte: mover una perilla vuelve a
// componer las partes NO bloqueadas con las mismas semillas (se oye qué hace la perilla),
// y regenerar una parte solo cambia su semilla. Lo bloqueado se guarda tal cual.
#include "CallResponse.h"
#include "Harmony.h"
#include <optional>

namespace zy
{
struct Profile
{
    std::string id, name, description;
    std::map<std::string, double> knobs;           // valores de perillas al elegirlo
    HarmonyStyle harmony;
    std::vector<std::string> progressions;         // progresiones típicas
    std::map<std::string, double> responseWeights; // modos de respuesta preferidos
    double runs = 1.0;                             // cuántos fills/runs gospel
};
const std::vector<Profile>& profiles();

struct SongSettings
{
    Params p;                       // perillas de melodía/groove/expresión + tonalidad
    int profile = 1;
    std::string structure = "CR";   // CR | AAAB
    int bars = 4;
    double extensions = 55, complexity = 35;
    std::string forcedProgression;  // "" = la elige el motor
};

struct Seeds { long long chords = 1, call = 2, response = 3, development = 4, resolution = 5, phrasing = 6; };

struct Song
{
    Composition melody;
    std::vector<HChord> harmony;
    std::vector<std::string> sections;   // por compás: CALL RESP DES FINAL (o A / B)
    std::string progressionName, responseMode;
};

class SongComposer
{
public:
    SongSettings s;
    Seeds seeds;
    std::string responseMode;                       // "" = automático (según el perfil)
    std::set<std::string> locks;                    // chords call response development resolution
    // lo que sonó en la última composición (se usa para bloquear)
    std::optional<Motif> callM, respM, devM, resM;
    std::optional<std::pair<std::string, std::vector<Chord>>> prog;
    // partes que se conservan sin estar bloqueadas (después de REGEN CHORDS la melodía queda
    // igual sobre los acordes nuevos; mover una perilla de melodía las libera)
    std::set<std::string> pinned;
    bool keep (const std::string& part) const { return locks.count (part) || pinned.count (part); }
    std::string lastResponseMode;
    std::optional<int> callOctaveRef;

    Song compose();

    void generate (PyRandom& r);       // todo nuevo salvo lo bloqueado
    void regenCall (PyRandom& r);
    void regenResponse (PyRandom& r);
    void regenChords (PyRandom& r);
    void regenMelody (PyRandom& r);
    void toggleLock (const std::string& part);
    bool isLocked (const std::string& part) const { return locks.count (part) > 0; }

private:
    CompositionEngine engine;
    std::pair<std::string, std::vector<Chord>> pickProgression (const Params& p) const;
};

// fraseo gospel: runs, grace notes (después de la melodía, antes de los acordes)
void gospelPhrasing (Composition& c, double amount, long long seed);
}
