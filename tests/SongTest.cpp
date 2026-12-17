// Prueba de la composición completa (sin JUCE).
// g++ -std=c++17 -O2 -I Source tests/SongTest.cpp Source/Engine/*.cpp
#include "Engine/Song.h"
#include <cstdio>
#include <map>
#include <cmath>

using namespace zy;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FALLA "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<int> fp (const Song& s, bool chords)
{
    std::vector<int> v;
    if (chords) for (auto& h : s.harmony) { v.push_back (h.start); v.push_back (h.rootPc); for (int x : h.rh) v.push_back (x); }
    else for (auto& n : s.melody.notes) { v.push_back (n.tick); v.push_back (n.midi); v.push_back (n.dur); }
    return v;
}
static std::vector<int> fpBars (const Song& s, int b0, int b1, bool callOnly = true)
{
    std::vector<int> v;
    std::vector<const LeadNote*> ns;
    for (auto& n : s.melody.notes) if (n.tick >= b0 * 48 && n.tick < b1 * 48 && n.tag != "run" && ! (callOnly && n.tag.find ("resp") != std::string::npos)) ns.push_back (&n);
    // la última nota del CALL puede moverse un tono para enlazar con la respuesta nueva
    for (size_t i = 0; i < ns.size(); ++i) { v.push_back (ns[i]->tick); v.push_back (callOnly && i + 1 == ns.size() ? -1 : ns[i]->midi); }
    return v;
}

int main (int argc, char** argv)
{
    const bool verbose = argc > 1;
    PyRandom r (99);
    int total = 0, rejected = 0, passing = 0, chordsN = 0, clash = 0;
    double moveSum = 0; int moveN = 0;
    std::map<std::string, int> names, modes, clashBy;
    for (size_t pi = 0; pi < profiles().size(); ++pi)
        for (int bars : { 4, 8, 16 })
            for (int k = 0; k < 12; ++k)
            {
                SongComposer sc;
                sc.s.profile = (int) pi;
                sc.s.bars = bars;
                auto& pr = profiles()[pi];
                auto kv = [&] (const char* id) { return pr.knobs.at (id); };
                sc.s.p.density = kv ("density"); sc.s.p.hook = kv ("hook"); sc.s.p.registerAmount = kv ("register");
                sc.s.p.bounce = kv ("bounce"); sc.s.p.chordMovement = kv ("chordMovement"); sc.s.p.ornament = kv ("ornament");
                sc.s.p.tension = kv ("tension"); sc.s.p.variation = kv ("variation");
                sc.s.extensions = kv ("extensions"); sc.s.complexity = kv ("complexity");
                sc.s.p.rootNote = k % 12;
                sc.generate (r);
                auto song = sc.compose();
                ++total;
                if (song.melody.score.rejected) ++rejected;
                CHECK ((int) song.sections.size() == bars, "secciones %zu != %d", song.sections.size(), bars);
                CHECK (! song.harmony.empty() && ! song.melody.notes.empty(), "composicion vacia");
                // la armonía cubre todos los compases sin huecos
                int cover = 0;
                for (auto& h : song.harmony) { cover += h.dur; ++chordsN; if (h.passing) ++passing; }
                CHECK (cover == bars * 48, "acordes cubren %d de %d", cover, bars * 48);
                // conducción de voces: movimiento medio por voz
                for (size_t i = 1; i < song.harmony.size(); ++i)
                {
                    auto& a = song.harmony[i - 1].rh; auto& b = song.harmony[i].rh;
                    for (int x : b) { int d = 99; for (int y : a) d = std::min (d, std::abs (x - y)); moveSum += d; ++moveN; }
                }
                // choques melodía-acorde en notas importantes
                for (auto& n : song.melody.notes)
                {
                    if (n.dur < 6 || n.func == "ornament" || n.func == "chromatic" || n.func == "passing") continue;
                    const bool tens = n.func == "tension";
                    for (auto& h : song.harmony)
                        if (n.tick >= h.start && n.tick < h.start + h.dur)
                        {
                            std::set<int> pcs; for (int i : h.iv) pcs.insert ((h.rootPc + i) % 12);
                            int m = n.midi % 12;
                            if (pcs.count (m)) break;
                            for (int c : pcs) { int d = (m - c + 12) % 12; if (d == 1 || d == 11) { ++clash; clashBy[n.func + (h.passing ? "/paso" : "")]++; break; } }
                            break;
                        }
                }
                for (auto& h : song.harmony) names[h.name()]++;
                modes[song.responseMode]++;
                if (verbose && k == 0 && bars == 4)
                {
                    std::printf ("\n[%s] %s  resp=%s  score=%.3f %s\n", pr.name.c_str(), song.progressionName.c_str(),
                                 song.responseMode.c_str(), song.melody.score.total, song.melody.score.rejected ? "RECHAZADA" : "");
                    for (auto& h : song.harmony)
                    {
                        std::printf ("  %5.2f %-9s%s RH", h.start / 48.0 + 1, h.name().c_str(), h.passing ? "(paso)" : "      ");
                        for (int x : h.rh) std::printf (" %s", noteName (x).c_str());
                        std::printf ("  LH");
                        for (int x : h.lh) std::printf (" %s", noteName (x).c_str());
                        std::printf ("\n");
                    }
                    std::printf ("  secciones:"); for (auto& s : song.sections) std::printf (" %s", s.c_str());
                    std::printf ("\n  melodia:");
                    for (auto& n : song.melody.notes) std::printf (" %s@%d%s", noteName (n.midi).c_str(), n.tick, n.tag == "run" ? "r" : n.tag == "grace" ? "g" : "");
                    std::printf ("\n");
                }

                // flujo: regenerar partes
                auto before = song;
                sc.regenCall (r);
                auto a = sc.compose();
                CHECK (fpBars (a, 0, 1) != fpBars (before, 0, 1), "REGEN CALL no cambio el call");
                CHECK (a.progressionName == before.progressionName, "REGEN CALL cambio los acordes");

                sc.toggleLock ("call");
                auto b0 = sc.compose();
                sc.regenResponse (r);
                auto b = sc.compose();
                if (fpBars (b, 0, 1) != fpBars (b0, 0, 1) && fails < 3)
                {
                    std::printf ("call antes:"); for (auto& n : b0.melody.notes) if (n.tick < 48) std::printf (" %d@%d/%d%s", n.midi, n.tick, n.dur, n.tag.c_str());
                    std::printf ("\ncall despues:"); for (auto& n : b.melody.notes) if (n.tick < 48) std::printf (" %d@%d/%d%s", n.midi, n.tick, n.dur, n.tag.c_str());
                    std::printf ("\n");
                }
                CHECK (fpBars (b, 0, 1) == fpBars (b0, 0, 1), "REGEN RESPONSE cambio el CALL");
                CHECK (fpBars (b, 1, 2, false) != fpBars (b0, 1, 2, false), "REGEN RESPONSE no cambio la respuesta");

                sc.regenChords (r);
                auto c = sc.compose();
                CHECK (c.progressionName != b.progressionName, "REGEN CHORDS no cambio la progresion");
                {
                    std::vector<int> rb, rc;   // ritmo del call (sin pickups de la respuesta ni adornos)
                    for (auto& n : b.melody.notes) if (n.tick < 48 && n.tag.find ("core") != std::string::npos) rb.push_back (n.tick);
                    for (auto& n : c.melody.notes) if (n.tick < 48 && n.tag.find ("core") != std::string::npos) rc.push_back (n.tick);
                    if (rb != rc && fails < 2)
                    {
                        std::printf ("antes:"); for (auto& n : b.melody.notes) if (n.tick < 48) std::printf (" %d@%d/%d%s", n.midi, n.tick, n.dur, n.tag.c_str());
                        std::printf ("\ndespues:"); for (auto& n : c.melody.notes) if (n.tick < 48) std::printf (" %d@%d/%d%s", n.midi, n.tick, n.dur, n.tag.c_str());
                        std::printf ("\n");
                    }
                    CHECK (rb == rc, "REGEN CHORDS cambio el ritmo del call");
                }

                sc.toggleLock ("chords");
                sc.regenMelody (r);
                auto d = sc.compose();
                CHECK (d.progressionName == c.progressionName, "REGEN MELODY con acordes bloqueados cambio los acordes");
                
                sc.toggleLock ("call");
                sc.regenMelody (r);
                auto e = sc.compose();
                CHECK (fp (e, false) != fp (d, false), "REGEN MELODY no cambio la melodia");
                // determinismo
                auto e2 = sc.compose();
                CHECK (fp (e, false) == fp (e2, false) && fp (e, true) == fp (e2, true), "compose no es determinista");
            }
    std::printf ("\n%d composiciones · rechazadas por el validador %d · acordes %d (de paso %d) · choques melodia/acorde %d · movimiento medio por voz %.2f semitonos\n",
                 total, rejected, chordsN, passing, clash, moveSum / std::max (1, moveN));
    std::printf ("choques por tipo:"); for (auto& [n, c] : clashBy) std::printf (" %s(%d)", n.c_str(), c); std::printf ("\n");
    std::printf ("acordes usados:");
    for (auto& [n, c] : names) std::printf (" %s(%d)", n.c_str(), c);
    std::printf ("\nrespuestas:");
    for (auto& [n, c] : modes) std::printf (" %s(%d)", n.c_str(), c);
    std::printf ("\n%s\n", fails ? "HAY FALLAS" : "COMPOSICION: TODO OK");
    return fails ? 1 : 0;
}
