#include "Harmony.h"
#include <algorithm>
#include <functional>

namespace zy
{
namespace
{
int pc (int x) { return pymod (x, 12); }

std::vector<int> pcsOf (const HChord& h)
{
    std::vector<int> v;
    for (int i : h.iv) v.push_back (pc (h.rootPc + i));
    std::sort (v.begin(), v.end());
    v.erase (std::unique (v.begin(), v.end()), v.end());
    return v;
}

bool hasIv (const HChord& h, int i) { return std::find (h.iv.begin(), h.iv.end(), i) != h.iv.end(); }

// notas de la melodía que suenan en [a, b)
struct MelNote { int pc, start, end; bool important; };
std::vector<MelNote> melodyIn (const std::vector<MelNote>& mel, int a, int b)
{
    std::vector<MelNote> v;
    for (auto& m : mel) if (m.start < b && m.end > a) v.push_back (m);
    return v;
}

// choque: una nota de la melodía a medio tono de una nota del acorde que no está en el acorde.
// Las notas cortas de paso/adorno se perdonan salvo que pisen exactamente el tiempo del acorde.
bool clashes (const std::vector<int>& chordPcs, const std::vector<MelNote>& mel, int chordStart)
{
    for (auto& m : mel)
    {
        if (std::find (chordPcs.begin(), chordPcs.end(), m.pc) != chordPcs.end()) continue;
        if (! m.important && m.start != chordStart) continue;
        for (int c : chordPcs)
        {
            int d = pc (m.pc - c);
            if (d == 1 || d == 11) return true;
        }
    }
    return false;
}
}

std::string chordName (int rootPc, const std::vector<int>& ivIn)
{
    std::set<int> s;
    for (int i : ivIn) s.insert (i % 12 == 0 ? 0 : (i >= 12 ? i : i));
    auto has = [&] (int i) { return s.count (i) > 0 || s.count (i + 12) > 0; };
    std::string r = NOTE_NAMES[pc (rootPc)];
    const bool min3 = has (3), maj3 = has (4), sus4 = ! min3 && ! maj3 && has (5), sus2 = ! min3 && ! maj3 && ! sus4 && has (2);
    const bool b5 = has (6) && ! has (7), dim7 = b5 && has (9) && min3;
    const bool m7 = has (10), M7 = has (11);
    const bool nine = s.count (14) > 0, b9 = s.count (13) > 0;
    if (dim7) return r + "dim7";
    if (b5 && min3) return r + (m7 ? "m7b5" : "dim");
    std::string q;
    if (min3) q = "m";
    std::string sev;
    if (M7) sev = nine ? "maj9" : "maj7";
    else if (m7) sev = nine ? "9" : "7";
    else if (nine) sev = "add9";
    if (sus4) return r + q + (sev.empty() ? "sus4" : sev + "sus4") + (b9 ? "b9" : "");
    if (sus2) return r + q + (sev.empty() ? "sus2" : sev + "sus2");
    if (min3 && sev == "add9") return r + "m(add9)";
    return r + q + sev + (b9 ? "b9" : "");
}

std::string HChord::name() const { return chordName (rootPc, iv); }

std::vector<HChord> buildHarmony (const Composition& comp, const HarmonyParams& hp)
{
    PyRandom rng (hp.seed * 4099 + 17);
    const int bars = comp.params.bars;
    const double e = std::clamp (hp.extensions / 100.0 * hp.style.extMul, 0.0, 1.0);
    const double cx = std::clamp (hp.complexity / 100.0 * hp.style.passingMul, 0.0, 1.0);
    const int key = hp.rootNote;

    std::vector<MelNote> mel;
    for (auto& n : comp.notes)
        mel.push_back ({ pc (n.midi), n.tick, n.tick + n.dur,
                         ! (n.func == "ornament" || n.func == "chromatic" || n.func == "passing") || n.dur >= 6 });

    // 1) acorde estructural de cada compás (el que conoce la melodía)
    std::vector<HChord> out;
    for (int b = 0; b < bars; ++b)
    {
        const Chord& ch = comp.chords[(size_t) b];
        HChord h;
        h.start = b * TICKS_PER_BAR;
        h.dur = TICKS_PER_BAR;
        h.rootPc = pc (key + degSemi (ch.root, ch));
        const int r = degSemi (ch.root, ch);
        for (int k : { 0, 2, 4 }) h.iv.push_back (pymod (degSemi (ch.root + k, ch) - r, 12));
        if (ch.hasSeventh()) h.iv.push_back (pymod (degSemi (ch.root + 6, ch) - r, 12));
        auto win = melodyIn (mel, h.start, h.start + h.dur);

        // 2) color: 7ma, 9na, sus (solo si la melodía lo permite)
        auto tryAdd = [&] (std::vector<int> iv) {
            HChord t = h; t.iv = iv;
            if (! clashes (pcsOf (t), win, h.start)) { h.iv = iv; return true; }
            return false;
        };
        const bool isDim = hasIv (h, 6) && ! hasIv (h, 7);
        if (! ch.hasSeventh() && ! isDim && e >= 0.3 && rng.random() < 0.35 + 0.6 * e)
        {
            auto iv = h.iv; iv.push_back (pymod (degSemi (ch.root + 6, ch) - r, 12));
            tryAdd (iv);
        }
        const int ninth = pymod (degSemi (ch.root + 1, ch) - r, 12) + 12;
        if (! isDim && ninth == 14 && e >= 0.5 && rng.random() < (e - 0.4) * 1.3)
        {
            auto iv = h.iv; iv.push_back (14);
            tryAdd (iv);
        }
        if (! isDim && e >= 0.45 && rng.random() < 0.12 + 0.2 * e)
        {
            // sus: la 3ra se cambia por la 4ta (o la 2da) si la melodía no canta la 3ra
            const int third = hasIv (h, 3) ? 3 : 4;
            bool melodyHasThird = false;
            for (auto& m : win) if (m.pc == pc (h.rootPc + third)) melodyHasThird = true;
            if (! melodyHasThird)
                for (int s : { 5, 2 })
                {
                    if (! (s == 5 ? pymod (degSemi (ch.root + 3, ch) - r, 12) == 5 : pymod (degSemi (ch.root + 1, ch) - r, 12) == 2)) continue;
                    std::vector<int> iv;
                    for (int i : h.iv) if (i != third && ! (s == 2 && i == 14)) iv.push_back (i);
                    iv.push_back (s);
                    std::sort (iv.begin(), iv.end());
                    if (tryAdd (iv)) break;
                }
        }
        std::sort (h.iv.begin(), h.iv.end());
        out.push_back (h);
    }

    // 3) acordes de paso: al final del compás, preparan el acorde que viene
    if (cx > 0.05)
    {
        std::vector<HChord> withPassing;
        for (int b = 0; b < bars; ++b)
        {
            HChord cur = out[(size_t) b];
            const HChord& nxt = out[(size_t) ((b + 1) % bars)];
            const bool change = nxt.rootPc != cur.rootPc;
            double prob = std::min (0.97, cx * (change ? 1.15 : 0.8) + (b == bars - 1 ? 0.15 : 0.0));
            if (rng.random() < prob)
            {
                struct Opt { std::string kind; int root; std::vector<int> iv; int len; };
                const int T = nxt.rootPc;
                std::vector<Opt> opts {
                    { "V7/", pc (T + 7), cx > 0.7 && rng.random() < 0.5 ? std::vector<int> { 0, 4, 7, 10, 13 } : std::vector<int> { 0, 4, 7, 10 }, 12 },
                    { "dim/", pc (T - 1), { 0, 3, 6, 9 }, 12 },
                    { "subV/", pc (T + 1), { 0, 4, 7, 10 }, 12 },
                    { "slide", pc (T + 1), nxt.iv, 6 },
                    { "bVII7", pc (T + 10), { 0, 4, 7, 10 }, 12 } };
                std::vector<double> w = hp.style.passingWeights;
                w.resize (5, 0.0);
                if (cx < 0.55) { w[2] = 0; w[3] *= 0.3; }
                if (! (pc (T - key) == 0)) w[4] = 0;               // bVII7 solo para volver a la tónica
                if (pc (cur.rootPc - pc (T + 7)) == 0) w[0] = 0;   // ya es el dominante
                if (rng.random() < 0.5) for (auto& o : opts) if (o.len == 12) o.len = 24;   // a veces medio compás
                std::vector<int> order;
                std::vector<double> ww = w;
                for (int k = 0; k < 5; ++k)
                {
                    double tot = 0;
                    for (double x : ww) tot += x;
                    if (tot <= 0) break;
                    int i = rng.choicesIndex (ww);
                    order.push_back (i);
                    ww[(size_t) i] = 0;
                }
                // si choca con la melodía, se prueba otra vez en la última corchea
                std::vector<int> tries = order;
                for (int i : order) if (opts[(size_t) i].len > 6) tries.push_back (i + 100);
                for (int ti : tries)
                {
                    const int i = ti % 100;
                    auto o = opts[(size_t) i];
                    if (ti >= 100) o.len = 6;
                    HChord p;
                    p.start = cur.start + cur.dur - o.len;
                    p.dur = o.len;
                    p.rootPc = o.root;
                    p.iv = o.iv;
                    p.kind = o.kind;
                    p.passing = true;
                    auto win = melodyIn (mel, p.start, p.start + p.dur);
                    if (clashes (pcsOf (p), win, p.start)) continue;
                    if (p.rootPc == cur.rootPc && p.iv == cur.iv) continue;
                    cur.dur -= o.len;
                    withPassing.push_back (cur);
                    withPassing.push_back (p);
                    goto placed;
                }
            }
            withPassing.push_back (cur);
        placed:;
        }
        out = withPassing;
    }

    // 4) voicings con conducción de voces
    const std::string style = hp.style.voicing;
    std::vector<int> prev;
    for (auto& h : out)
    {
        // notas para la mano derecha: sin la raíz si ya hay 7ma y 9na (voicing sin fundamental)
        std::vector<int> ivs = h.iv;
        const bool rootless = (style == "gospel" || style == "soul") && hasIv (h, 14) && (hasIv (h, 10) || hasIv (h, 11));
        std::vector<int> pcs;
        for (int i : ivs)
        {
            if (rootless && i == 0) continue;
            pcs.push_back (pc (h.rootPc + i));
        }
        // como mucho 4 notas: se saca la 5ta primero
        if (pcs.size() > 4 || ((style == "dark" || style == "pop") && pcs.size() > 3 && hasIv (h, 7)))
            pcs.erase (std::remove (pcs.begin(), pcs.end(), pc (h.rootPc + 7)), pcs.end());
        std::sort (pcs.begin(), pcs.end());
        pcs.erase (std::unique (pcs.begin(), pcs.end()), pcs.end());

        int melLow = 200;
        for (auto& n : comp.notes)
            if (n.tick < h.start + h.dur && n.tick + n.dur > h.start) melLow = std::min (melLow, n.midi);
        const int lo = style == "dark" ? 50 : 52;
        int hi = style == "soul" ? 74 : 72;
        if (melLow < 200 && melLow - 1 >= lo + 9) hi = std::min (hi, melLow - 1);
        const int maxSpan = (style == "soul" || style == "gospel") ? 19 : 12;

        std::vector<int> best;
        double bestCost = 1e9;
        std::vector<int> cur;
        std::function<void (size_t)> rec = [&] (size_t i) {
            if (i == pcs.size())
            {
                auto v = cur;
                std::sort (v.begin(), v.end());
                if (std::adjacent_find (v.begin(), v.end()) != v.end()) return;
                if (v.back() - v.front() > maxSpan) return;
                double cost = 0;
                for (size_t k = 0; k + 1 < v.size(); ++k)
                {
                    const int d = v[k + 1] - v[k];
                    if (d <= 2 && v[k] < 58) cost += 6;              // barro en el grave
                    if (d == 1 && style != "gospel") cost += 3;
                }
                if (style == "close" || style == "pop" || style == "dark") cost += 0.4 * (v.back() - v.front());
                if (style == "soul") cost += 0.25 * std::abs ((v.back() - v.front()) - 15);
                if (prev.empty()) cost += 0.6 * std::abs ((v.front() + v.back()) / 2.0 - 62);
                else
                {
                    // conducción de voces: cada voz busca la nota más cercana del acorde anterior
                    for (int x : v)
                    {
                        int dmin = 99;
                        for (int y : prev) dmin = std::min (dmin, std::abs (x - y));
                        cost += dmin == 0 ? -0.5 : dmin;   // nota común: premio
                    }
                    cost += 0.15 * std::abs ((v.front() + v.back()) / 2.0 - 62);
                }
                if (cost < bestCost) { bestCost = cost; best = v; }
                return;
            }
            for (int m = lo; m <= hi; ++m)
                if (pc (m) == pcs[i]) { cur.push_back (m); rec (i + 1); cur.pop_back(); }
        };
        rec (0);
        if (best.empty())
        {
            for (int p : pcs) { int m = 60 + pc (p - 60); best.push_back (m); }
            std::sort (best.begin(), best.end());
        }
        h.rh = best;
        prev = best;
        // mano izquierda: la fundamental grave (y la octava en gospel/soul si hay lugar)
        int bass = 36 + pc (h.rootPc - 36);
        if (bass > 45) bass -= 12;
        h.lh = { bass };
        if ((style == "gospel" || style == "soul") && ! h.passing && bass + 12 < best.front() - 2) h.lh.push_back (bass + 12);
        if (style == "dark" && bass + 7 < best.front() - 3 && ! h.passing) h.lh.push_back (bass + 7);
    }
    return out;
}
}
