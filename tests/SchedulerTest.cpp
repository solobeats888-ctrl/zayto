// Prueba del reproductor: todas las notas suenan, con su largo, en orden, sin notas
// colgadas, con cualquier tamaño de bloque, 2/4/8/16 compases, acordes, notas muy cortas,
// silencios, LOOP prendido y apagado. g++ -std=c++17 -I Source tests/SchedulerTest.cpp
#include "Scheduler.h"
#include <cstdio>
#include <random>
#include <map>

using namespace zy;
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { ++fails; std::printf ("FALLA %s\n", msg); } } while (0)

struct Played { long long on, off; int part, pitch; };

// simula el host: corre "loops" vueltas en bloques de tamaño variable
static std::vector<Played> run (const std::vector<NoteIn>& notes, int bars, double bpm, double sr,
                                int block, bool loop, int loops, std::mt19937& rng, int& hung, bool variable)
{
    auto s = buildSchedule (notes, 0, bars * 3840);
    Scheduler sc;
    std::vector<Scheduler::Out> out;
    sc.setSchedule (s, out);
    out.clear();
    const double rate = bpm * 960.0 / (60.0 * sr);
    const long long total = (long long) std::ceil (s->length / rate * loops) + 10;
    std::map<std::pair<int, int>, long long> open;
    std::vector<Played> res;
    long long t = 0;
    while (t < total)
    {
        int n = variable ? (int) (rng() % (unsigned) block) + 1 : block;
        out.clear();
        sc.process (n, rate, loop, out);
        for (auto& o : out)
        {
            auto key = std::make_pair (o.part, o.pitch);
            if (o.vel > 0)
            {
                if (open.count (key)) { ++hung; }
                open[key] = t + o.sample;
            }
            else if (open.count (key))
            {
                res.push_back ({ open[key], t + o.sample, o.part, o.pitch });
                open.erase (key);
            }
        }
        t += n;
        if (! loop && sc.isFinished()) break;
    }
    if (loop) { out.clear(); sc.stop (out); for (auto& o : out) { auto k = std::make_pair (o.part, o.pitch); if (open.count (k)) open.erase (k); } }
    hung += (int) open.size();
    return res;
}

int main()
{
    std::mt19937 rng (7);
    for (int bars : { 2, 4, 8, 16 })
        for (int block : { 32, 256, 512, 1024, 4096, 8192 })
            for (bool variable : { false, true })
                for (double bpm : { 70.0, 145.0, 200.0 })
                {
                    // melodía con notas muy cortas (80 ticks = 1/48 de compás), silencios,
                    // y acordes de 4-5 notas por compás
                    std::vector<NoteIn> notes;
                    int t = 0;
                    for (int b = 0; b < bars; ++b)
                    {
                        t = std::max (t, b * 3840 + (b % 3 == 1 ? 960 : 0));   // silencios
                        while (t < (b + 1) * 3840 && t < bars * 3840)
                        {
                            int len = std::vector<int> { 78, 158, 238, 478, 958 }[rng() % 5];
                            notes.push_back ({ 0, 60 + (int) (rng() % 24), t, len, 90 });
                            t += len + 2 + (rng() % 4 == 0 ? 480 : 0);
                        }
                        for (int k = 0; k < 5; ++k) notes.push_back ({ 1, 40 + k * 5, b * 3840, 3830, 62 });
                    }
                    // limpia superposiciones de la melodía como hace el motor
                    for (int loop = 0; loop < 2; ++loop)
                    {
                        int hung = 0;
                        const int loops = loop ? 3 : 1;
                        auto res = run (notes, bars, bpm, 48000, block, loop, loops, rng, hung, variable);
                        {   // el host puede seguir un poco después de la última vuelta: no se cuenta
                            const double lim = loops * bars * 3840 * (60.0 * 48000 / (bpm * 960.0)) - 1;
                            res.erase (std::remove_if (res.begin(), res.end(), [&] (auto& r) { return r.on >= lim; }), res.end());
                        }
                        char msg[200];
                        std::snprintf (msg, sizeof msg, "%d compases, bloque %d%s, %.0f bpm, loop %d: notas colgadas (%d)",
                                       bars, block, variable ? " variable" : "", bpm, loop, hung);
                        CHECK (hung == 0, msg);
                        std::snprintf (msg, sizeof msg, "%d compases, bloque %d%s, %.0f bpm, loop %d: suenan %zu de %zu",
                                       bars, block, variable ? " variable" : "", bpm, loop, res.size(), notes.size() * loops);
                        CHECK (res.size() == notes.size() * (size_t) loops, msg);
                        // cada nota en su lugar y con su largo (±1 muestra)
                        const double spt = 60.0 * 48000 / (bpm * 960.0);
                        const double loopS = bars * 3840 * spt;
                        std::sort (res.begin(), res.end(), [] (auto& a, auto& b) { return a.on != b.on ? a.on < b.on : (a.part != b.part ? a.part < b.part : a.pitch < b.pitch); });
                        auto sorted = notes;
                        std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : (a.part != b.part ? a.part < b.part : a.pitch < b.pitch); });
                        int bad = 0;
                        for (size_t i = 0; i < res.size() && i < sorted.size() * loops; ++i)
                        {
                            const auto& e = sorted[i % sorted.size()];
                            const double expOn = (double) (i / sorted.size()) * loopS + e.start * spt;
                            const double expLen = (std::min (e.start + e.len, bars * 3840) - e.start) * spt;
                            if ((std::abs (res[i].on - expOn) > 2 || std::abs ((res[i].off - res[i].on) - expLen) > 2 || res[i].pitch != e.pitch) && bad < 2)
                                std::printf ("   i=%zu on %lld exp %.1f len %lld exp %.1f pitch %d/%d part %d/%d\n", i, res[i].on, expOn, res[i].off - res[i].on, expLen, res[i].pitch, e.pitch, res[i].part, e.part);
                            if (std::abs (res[i].on - expOn) > 2 || std::abs ((res[i].off - res[i].on) - expLen) > 2 || res[i].pitch != e.pitch) ++bad;
                        }
                        std::snprintf (msg, sizeof msg, "%d compases, bloque %d, loop %d: %d notas fuera de lugar o de largo", bars, block, loop, bad);
                        CHECK (bad == 0, msg);
                    }
                }
    // rango de una sección (compás 2 de 4) y stop a mitad
    {
        std::vector<NoteIn> notes { { 0, 60, 0, 900, 90 }, { 0, 62, 3840, 900, 90 }, { 0, 64, 3840 + 3000, 1500, 90 }, { 1, 48, 3840, 3830, 60 } };
        auto s = buildSchedule (notes, 3840, 7680);
        CHECK (s->events.size() == 6, "seccion: solo las notas del compas 2");
        CHECK (s->events.back().tick <= 3840, "seccion: la nota larga se corta al final de la seccion");
        Scheduler sc; std::vector<Scheduler::Out> out;
        sc.setSchedule (s, out); out.clear();
        sc.process (100, 1.0, true, out);
        CHECK (sc.heldCount() == 2, "seccion: suenan melodia y acorde");
        out.clear(); sc.stop (out);
        CHECK (sc.heldCount() == 0 && out.size() == 2, "STOP apaga todo");
    }
    std::printf (fails ? "\n%d FALLAS\n" : "REPRODUCTOR: TODO OK (2/4/8/16 compases, 6 tamaños de bloque, fijos y variables, 3 tempos, loop si/no)\n", fails);
    return fails ? 1 : 0;
}
