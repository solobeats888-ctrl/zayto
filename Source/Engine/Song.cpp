#include "Song.h"
#include <cmath>

namespace zy
{
const std::vector<Profile>& profiles()
{
    static const std::vector<Profile> all = [] {
        std::vector<Profile> v;
        auto mk = [&] (std::string id, std::string name, std::string desc, std::map<std::string, double> k, HarmonyStyle h,
                       std::vector<std::string> pr, std::map<std::string, double> rw, double runs) {
            v.push_back ({ id, name, desc, k, h, pr, rw, runs });
        };
        HarmonyStyle gospel { "gospel", 1.25, 1.0, { 3, 2, 1, 2, 0.6 } };
        HarmonyStyle zay { "gospel", 0.8, 0.9, { 3, 2, 0.4, 1, 1 } };
        HarmonyStyle dark { "dark", 0.6, 0.8, { 1, 3, 0, 0.4, 0 } };
        HarmonyStyle soul { "soul", 1.0, 1.15, { 2, 1.5, 2, 1, 2 } };
        HarmonyStyle pop { "pop", 0.6, 0.85, { 2, 1, 0, 0.5, 1 } };
        mk ("gospel", "GOSPEL PIANO", "acordes extendidos, pasos gospel, runs y respuestas expresivas",
            { { "density", 55 }, { "hook", 55 }, { "register", 60 }, { "bounce", 70 }, { "swing", 30 }, { "humanize", 35 },
              { "extensions", 80 }, { "complexity", 70 }, { "chordMovement", 70 }, { "ornament", 70 }, { "tension", 60 }, { "variation", 40 } },
            gospel, { "i7-iv7-V7-i7", "i7-VImaj7-iv7-V7", "i7-iv7-VImaj7-V7", "iv7-V7-i7-VImaj7", "VImaj7-iv7-i7-V7" },
            { { "GOSPEL_FILL", 2.0 }, { "TENSION_RELEASE", 1.6 }, { "ANSWER_UP", 1.2 }, { "MELODIC_VARIATION", 1.2 } }, 1.4);
        mk ("zaytoven", "ZAYTOVEN", "motivo de piano que se te queda, respuestas cortas, armonía gospel sin exagerar",
            { { "density", 50 }, { "hook", 80 }, { "register", 62 }, { "bounce", 65 }, { "swing", 15 }, { "humanize", 20 },
              { "extensions", 55 }, { "complexity", 30 }, { "chordMovement", 40 }, { "ornament", 45 }, { "tension", 35 }, { "variation", 25 } },
            zay, { "i7-VImaj7-VII-i7", "VImaj7-VII-i7-i7", "i-VI", "i-VII alt", "i-iv-VII-i", "i7-VImaj7-iv7-V7", "i-VI-iv-i" },
            { { "ECHO", 1.5 }, { "ANSWER_UP", 1.4 }, { "ANSWER_DOWN", 1.3 }, { "RHYTHMIC_FLIP", 1.3 } }, 1.0);
        mk ("dark", "DARK TRAP", "pocos acordes, motivos oscuros, frases cortas y mucho espacio",
            { { "density", 30 }, { "hook", 75 }, { "register", 40 }, { "bounce", 45 }, { "swing", 0 }, { "humanize", 15 },
              { "extensions", 25 }, { "complexity", 15 }, { "chordMovement", 15 }, { "ornament", 20 }, { "tension", 55 }, { "variation", 20 } },
            dark, { "i-iv", "i-VI", "i-i-VI-v", "i-iv alt", "i-v-VI-iv" },
            { { "SPARSE_ANSWER", 2.0 }, { "QUESTION_QUESTION", 1.5 }, { "ECHO", 1.3 }, { "TENSION_RELEASE", 1.2 } }, 0.3);
        mk ("soul", "SOUL / R&B", "acordes con 9nas, voicings abiertos, frases suaves y continuas",
            { { "density", 45 }, { "hook", 45 }, { "register", 55 }, { "bounce", 55 }, { "swing", 45 }, { "humanize", 45 },
              { "extensions", 90 }, { "complexity", 55 }, { "chordMovement", 75 }, { "ornament", 50 }, { "tension", 50 }, { "variation", 45 } },
            soul, { "i7-iv7-VImaj7-V7", "iv7-V7-i7-VImaj7", "i7-IIImaj7-VImaj7-V7", "VImaj7-iv7-i7-V7", "i7-VImaj7-VII-i7" },
            { { "MELODIC_VARIATION", 1.8 }, { "ANSWER_DOWN", 1.4 }, { "GOSPEL_FILL", 1.3 } }, 0.8);
        mk ("melodic", "MELODIC TRAP", "lead pegadizo, repeticiones, saltos y variaciones de ritmo",
            { { "density", 55 }, { "hook", 85 }, { "register", 68 }, { "bounce", 75 }, { "swing", 10 }, { "humanize", 15 },
              { "extensions", 40 }, { "complexity", 20 }, { "chordMovement", 50 }, { "ornament", 35 }, { "tension", 30 }, { "variation", 35 } },
            pop, { "i-III-VII-VI", "VI-III-VII-i", "i-VI-iv-i", "i-VII-VI-V7", "i-v-VI-iv" },
            { { "ECHO", 1.6 }, { "ANSWER_UP", 1.5 }, { "RHYTHMIC_FLIP", 1.5 }, { "MELODIC_VARIATION", 1.2 } }, 0.5);
        return v;
    }();
    return all;
}

namespace
{
const Profile& prof (int i) { return profiles()[(size_t) std::clamp (i, 0, (int) profiles().size() - 1)]; }

// con EXTENSIONES bajo, la base es de tríadas (la capa armónica agrega color después)
std::vector<Chord> foundation (std::vector<Chord> c)
{
    for (auto& x : c)
    {
        if (x.quality == "m7") x.quality = "m";
        else if (x.quality == "maj7") x.quality = "";
    }
    return c;
}

int movementOf (const std::vector<Chord>& c)
{
    int m = 0;
    for (size_t i = 1; i < c.size(); ++i) if (c[i].root != c[i - 1].root) ++m;
    if (c.back().root != c.front().root) ++m;
    for (auto& x : c) if (x.quality == "7") ++m;
    return m;
}

std::vector<int> fingerprintOf (const Motif& m)
{
    std::vector<int> v;
    for (auto& n : m.notes) { v.push_back (n.start); v.push_back (n.dur); v.push_back (n.deg); }
    return v;
}
}

std::pair<std::string, std::vector<Chord>> SongComposer::pickProgression (const Params& p) const
{
    const auto& pr = prof (s.profile);
    std::string name = s.forcedProgression;
    if (name.empty() || findProgression (name) == nullptr)
    {
        PyRandom r (seeds.chords * 131 + 7);
        // MOVIMIENTO: bajo = pocos cambios de acorde, alto = más acordes y dominantes
        const double cm = p.chordMovement / 100.0;
        std::vector<double> w;
        for (auto& n : pr.progressions)
        {
            double mv = std::min (1.0, movementOf (*findProgression (n)) / 5.0);
            w.push_back (0.05 + std::exp (-std::pow (mv - cm, 2) / 0.06));
        }
        name = pr.progressions[(size_t) r.choicesIndex (w)];
    }
    auto c = *findProgression (name);
    if (s.extensions < 35) c = foundation (c);
    return { name, c };
}

Song SongComposer::compose()
{
    Params p = s.p;
    p.bars = s.bars;
    p.harmonyLevel = s.extensions < 35 ? "FOUNDATION" : "GOSPEL";
    const auto& pr = prof (s.profile);

    if (! prog || ! keep ("chords")) prog = pickProgression (p);
    p.progression = prog->first;

    Song song;
    song.progressionName = prog->first;

    if (s.structure == "AAAB")
    {
        Params q = p;
        q.seed = seeds.call;
        const bool keepHook = keep ("call") && callM;
        auto c = engine.generate (q, keepHook ? &*callM : nullptr);
        callM = c.hook;
        song.melody = c;

    }
    else
    {
        Params q = p;
        q.seed = seeds.chords;
        CallResponseComposer cr (q);
        cr.progression = *prog;
        // CALL
        if (keep ("call") && callM) cr.call = *callM;
        else cr.newCall (seeds.call);
        // RESPONSE
        if (keep ("response") && respM) { cr.response = *respM; cr.responseMode = lastResponseMode; }
        else
        {
            auto opts = proposeResponsesRaw (*cr.call, q, 27, seeds.response, cr.respShift());
            std::vector<ResponseOption> ok;
            for (auto& o : opts) if (! cr.pair (o.motif).score.rejected) ok.push_back (o);
            if (ok.empty()) ok = opts;
            std::vector<ResponseOption> pool;
            if (! responseMode.empty())
                for (auto& o : ok) if (o.mode == responseMode) pool.push_back (o);
            if (pool.empty()) pool = ok;
            PyRandom r (seeds.response * 17 + 3);
            std::vector<double> w;
            for (size_t i = 0; i < pool.size(); ++i)
            {
                auto it = pr.responseWeights.find (pool[i].mode);
                double mw = it == pr.responseWeights.end() ? 0.6 : it->second;
                // REPETICIÓN: alto = respuestas que repiten el CALL (eco, otro ritmo, arriba/abajo);
                // bajo = respuestas que contrastan (otro dibujo, relleno, pocas notas, tensión, pregunta)
                const double h = std::clamp (p.hook / 100.0, 0.0, 1.0);
                static const std::set<std::string> repeating { "ECHO", "RHYTHMIC_FLIP", "ANSWER_UP", "ANSWER_DOWN" };
                const double hw = repeating.count (pool[i].mode) ? 0.15 + 1.7 * h : 1.85 - 1.7 * h;
                w.push_back (mw * hw * (1.0 + pool[i].total) / (1.0 + 0.35 * (double) i));
            }
            const auto& o = pool[(size_t) r.choicesIndex (w)];
            cr.response = o.motif;
            cr.responseMode = o.mode;
        }
        lastResponseMode = cr.responseMode;
        // DEVELOPMENT / RESOLUTION
        cr.devSeed = seeds.development;
        cr.resSeed = seeds.resolution;
        if (keep ("development") && devM) { cr.development = *devM; cr.locked.insert ("development"); }
        if (keep ("resolution") && resM) { cr.resolution = *resM; cr.locked.insert ("resolution"); }
        song.melody = cr.develop (p.bars);
        // el CALL que se conserva queda en su misma octava (el registro se calcula sobre
        // toda la frase y podía saltar de octava al cambiar la respuesta)
        if (keep ("call") && callOctaveRef && ! song.melody.notes.empty())
        {
            int first = song.melody.notes.front().midi;
            int d = *callOctaveRef - first;
            if (d != 0 && d % 12 == 0)
            {
                int lo = 200, hi = 0;
                for (auto& n : song.melody.notes) { lo = std::min (lo, n.midi + d); hi = std::max (hi, n.midi + d); }
                if (lo >= 36 && hi <= 100) for (auto& n : song.melody.notes) n.midi += d;
            }
        }
        if (! song.melody.notes.empty()) callOctaveRef = song.melody.notes.front().midi;
        callM = *cr.call; respM = *cr.response; devM = *cr.development; resM = *cr.resolution;
        song.responseMode = cr.responseMode;
    }
    // sección de cada compás (un motivo puede durar más de un compás)
    for (int b = 0; b < p.bars; ++b)
    {
        char src = 'A';
        for (auto& sl : song.melody.plan) if (sl.bar <= b) src = sl.src;
        if (s.structure == "AAAB") song.sections.push_back (src == 'A' ? "A" : "B");
        else song.sections.push_back (src == 'A' ? "CALL" : src == 'R' ? "RESP" : src == 'Z' ? "FINAL" : "DES");
    }

    // fraseo gospel (ADORNOS x perfil), después la armonía completa sobre la melodía final
    gospelPhrasing (song.melody, std::clamp ((s.p.ornament < 0 ? 40 : s.p.ornament) / 100.0 * pr.runs, 0.0, 1.0), seeds.phrasing);
    HarmonyParams hp;
    hp.extensions = s.extensions;
    hp.complexity = s.complexity;
    hp.rootNote = p.rootNote;
    hp.seed = seeds.chords;
    hp.style = pr.harmony;
    song.harmony = buildHarmony (song.melody, hp);
    return song;
}

void SongComposer::generate (PyRandom& r)
{
    pinned.clear();
    auto nx = [&] { return (long long) r.randbelow (1 << 30) + 1; };
    if (! locks.count ("chords")) { seeds.chords = nx(); prog.reset(); }
    if (! locks.count ("call")) seeds.call = nx();
    if (! locks.count ("response")) seeds.response = nx();
    if (! locks.count ("development")) seeds.development = nx();
    if (! locks.count ("resolution")) seeds.resolution = nx();
    seeds.phrasing = nx();
}

void SongComposer::regenCall (PyRandom& r)
{
    pinned.clear();
    if (locks.count ("call")) return;
    auto old = callM ? fingerprintOf (*callM) : std::vector<int>();
    for (int k = 0; k < 6; ++k)
    {
        seeds.call = (long long) r.randbelow (1 << 30) + 1;
        auto save = *this;
        compose();
        bool same = callM && fingerprintOf (*callM) == old;
        *this = save;
        if (! same) break;
    }
}

void SongComposer::regenResponse (PyRandom& r)
{
    // solo cambia la semilla de la respuesta: el CALL y el desarrollo quedan iguales;
    // el final, si no está bloqueado, se adapta a la respuesta nueva
    if (locks.count ("response")) return;
    pinned.erase ("response");
    pinned.erase ("resolution");
    auto old = respM ? fingerprintOf (*respM) : std::vector<int>();
    for (int k = 0; k < 8; ++k)
    {
        seeds.response = (long long) r.randbelow (1 << 30) + 1;
        if (! respM) break;
        auto save = *this;
        compose();
        bool same = respM && fingerprintOf (*respM) == old;
        *this = save;
        if (! same) break;
    }
}

void SongComposer::regenChords (PyRandom& r)
{
    if (locks.count ("chords")) return;
    const std::string old = prog ? prog->first : "";
    for (int k = 0; k < 8; ++k)
    {
        seeds.chords = (long long) r.randbelow (1 << 30) + 1;
        Params p = s.p;
        auto np = pickProgression (p);
        if (np.first != old || ! s.forcedProgression.empty()) { prog = np; break; }
    }
    // la melodía se conserva: mismos motivos, adaptados a los acordes nuevos
    pinned = { "chords" };
    if (callM) pinned.insert ({ "call", "response", "development", "resolution" });
}

void SongComposer::regenMelody (PyRandom& r)
{
    pinned.clear();
    auto nx = [&] { return (long long) r.randbelow (1 << 30) + 1; };
    if (! locks.count ("call")) seeds.call = nx();
    if (! locks.count ("response")) seeds.response = nx();
    if (! locks.count ("development")) seeds.development = nx();
    if (! locks.count ("resolution")) seeds.resolution = nx();
    seeds.phrasing = nx();
}

void SongComposer::toggleLock (const std::string& part)
{
    if (locks.count (part)) locks.erase (part);
    else locks.insert (part);
}

//==============================================================================
void gospelPhrasing (Composition& c, double amount, long long seed)
{
    if (amount <= 0.02 || c.notes.empty()) return;
    CompositionEngine eng;
    const auto original = c.notes;
    auto& notes = c.notes;
    std::stable_sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.tick < b.tick; });
    const int key = c.params.rootNote;
    auto inScale = [&] (int midi, const Chord& ch) {
        for (int x : chordScale (ch)) if (pymod (x + key, 12) == pymod (midi, 12)) return true;
        return false;
    };
    auto step = [&] (int midi, int dir, const Chord& ch) {
        int m = midi + dir;
        while (! inScale (m, ch)) m += dir;
        return m;
    };
    std::vector<LeadNote> added;
    int lastRunBar = -9, lastGraceBar = -9;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& t = notes[i];
        if (t.func != "anchor" || ! isStrong (t.tick) || t.dur < 3) continue;
        // cada decisión depende solo de esta nota: cambiar otra parte no mueve estos adornos
        PyRandom rng (seed * 613 + t.tick * 7919 + t.midi);
        const int prevEnd = i > 0 ? notes[i - 1].tick + notes[i - 1].dur : 0;
        const int gap = t.tick - prevEnd;
        const int bar = pydiv (t.tick, TICKS_PER_BAR);
        const Chord& ch = c.chords[(size_t) std::min (bar, (int) c.chords.size() - 1)];
        // RUN gospel: llena un silencio y cae en la nota del acorde (más en los cambios de sección)
        const bool atJoint = pymod (t.tick, TICKS_PER_BAR) == 0 || pymod (t.tick, 24) == 0;
        if (gap >= 6 && t.tick >= 6 && atJoint && bar - lastRunBar >= 2 && rng.random() < 0.55 * amount)
        {
            const int k = gap >= 10 ? (amount > 0.6 ? 5 : 4) : 3;
            int dir = (i > 0 && notes[i - 1].midi > t.midi) ? -1 : 1;   // de arriba si venía de arriba
            if (rng.random() < 0.3) dir = -dir;
            std::vector<int> ps;
            int m = t.midi;
            const int prevBar = pydiv (t.tick - 2 * k, TICKS_PER_BAR);
            const Chord& chRun = c.chords[(size_t) std::clamp (prevBar, 0, (int) c.chords.size() - 1)];
            for (int j = 0; j < k; ++j) { m = step (m, -dir, chRun); ps.push_back (m); }
            std::reverse (ps.begin(), ps.end());
            if (ps.front() < 48 || ps.front() > 96) continue;
            for (int j = 0; j < k; ++j)
            {
                LeadNote n;
                n.tick = t.tick - 2 * (k - j);
                n.dur = 2;
                n.midi = ps[(size_t) j];
                n.deg = t.deg + (dir > 0 ? -(k - j) : (k - j));
                n.vel = 66 + 3 * j;
                n.bar = prevBar;
                n.func = "passing";
                n.tag = "run";
                added.push_back (n);
            }
            lastRunBar = bar;
            continue;
        }
        // GRACE NOTE: medio tono (o un grado) abajo, justo antes de la nota importante
        if (gap >= 1 && t.dur >= 6 && bar != lastGraceBar && rng.random() < 0.3 * amount)
        {
            LeadNote n;
            n.tick = t.tick - 1;
            n.dur = 1;
            const bool chrom = amount > 0.45 && rng.random() < 0.5;
            n.midi = chrom ? t.midi - 1 : step (t.midi, -1, ch);
            n.alt = chrom && ! inScale (n.midi, ch) ? 1 : 0;
            n.deg = t.deg - 1;
            n.vel = 62;
            n.bar = pydiv (n.tick, TICKS_PER_BAR);
            n.func = "ornament";
            n.tag = "grace";
            added.push_back (n);
            lastGraceBar = bar;
        }
    }
    if (added.empty()) return;
    notes.insert (notes.end(), added.begin(), added.end());
    std::stable_sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.tick < b.tick; });
    auto sc = eng.evaluate (c);
    if (sc.rejected && ! c.score.rejected) { c.notes = original; return; }   // nunca empeora la frase
    c.score = sc;
}
}
