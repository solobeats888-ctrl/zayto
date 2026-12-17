// Port línea por línea del prototipo Python (zaytoven/*.py). Mismo orden de operaciones
// y mismo generador al azar: con la misma semilla da exactamente las mismas notas.
#include "Composition.h"
#include "MotifLibraryData.h"
#include <tuple>
#include <cmath>
#include <algorithm>

namespace zy
{
//==============================================================================
int chordShift (int root)
{
    int up = root, down = root - 7;
    return std::abs (up) <= std::abs (down) ? up : down;
}

static std::vector<Chord> P (std::initializer_list<std::pair<int, const char*>> l)
{
    std::vector<Chord> v;
    for (auto& [r, q] : l) v.push_back ({ r, q });
    return v;
}

const std::vector<std::pair<std::string, std::vector<Chord>>>& progressions()
{
    static const std::vector<std::pair<std::string, std::vector<Chord>>> all {
        { "i-iv",             P ({ { 0, "m" }, { 0, "m" }, { 3, "m" }, { 3, "m" } }) },
        { "i-iv alt",         P ({ { 0, "m" }, { 3, "m" }, { 0, "m" }, { 3, "m" } }) },
        { "i-VII",            P ({ { 0, "m" }, { 0, "m" }, { 6, "" }, { 6, "" } }) },
        { "i-VII alt",        P ({ { 0, "m" }, { 6, "" }, { 0, "m" }, { 6, "" } }) },
        { "i-VI",             P ({ { 0, "m" }, { 0, "m" }, { 5, "" }, { 5, "" } }) },
        { "i-VI alt",         P ({ { 0, "m" }, { 5, "" }, { 0, "m" }, { 5, "" } }) },
        { "i-iv-VII-i",       P ({ { 0, "m" }, { 3, "m" }, { 6, "" }, { 0, "m" } }) },
        { "i-VI-iv-i",        P ({ { 0, "m" }, { 5, "" }, { 3, "m" }, { 0, "m" } }) },
        { "i7-VImaj7-VII-i7", P ({ { 0, "m7" }, { 5, "maj7" }, { 6, "" }, { 0, "m7" } }) },
        { "i7-iv7-V7-i7",     P ({ { 0, "m7" }, { 3, "m7" }, { 4, "7" }, { 0, "m7" } }) },
        { "i7-VImaj7-iv7-V7", P ({ { 0, "m7" }, { 5, "maj7" }, { 3, "m7" }, { 4, "7" } }) },
        { "i-VII-VI-V7",      P ({ { 0, "m" }, { 6, "" }, { 5, "" }, { 4, "7" } }) },
        { "VImaj7-VII-i7-i7", P ({ { 5, "maj7" }, { 6, "" }, { 0, "m7" }, { 0, "m7" } }) },
        { "i-III-VII-VI",     P ({ { 0, "m" }, { 2, "" }, { 6, "" }, { 5, "" } }) },
        { "VI-III-VII-i",     P ({ { 5, "" }, { 2, "" }, { 6, "" }, { 0, "m" } }) },
        { "i-v-VI-iv",        P ({ { 0, "m" }, { 4, "m" }, { 5, "" }, { 3, "m" } }) },
        { "i-i-VI-v",         P ({ { 0, "m" }, { 0, "m" }, { 5, "" }, { 4, "m" } }) },
        { "i7-iv7-VImaj7-V7", P ({ { 0, "m7" }, { 3, "m7" }, { 5, "maj7" }, { 4, "7" } }) },
        { "iv7-V7-i7-VImaj7", P ({ { 3, "m7" }, { 4, "7" }, { 0, "m7" }, { 5, "maj7" } }) },
        { "i7-IIImaj7-VImaj7-V7", P ({ { 0, "m7" }, { 2, "maj7" }, { 5, "maj7" }, { 4, "7" } }) },
        { "VImaj7-iv7-i7-V7", P ({ { 5, "maj7" }, { 3, "m7" }, { 0, "m7" }, { 4, "7" } }) },
    };
    return all;
}

const std::vector<Chord>* findProgression (const std::string& name)
{
    for (auto& [n, c] : progressions())
        if (n == name) return &c;
    return nullptr;
}

//==============================================================================
MotifMemory MotifMemory::fromMotif (const Motif& m)
{
    std::vector<MotifNote> ns = m.notes;
    std::stable_sort (ns.begin(), ns.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    MotifMemory mem;
    for (auto& n : ns) mem.rhythm.push_back (n.start);
    for (size_t i = 0; i + 1 < ns.size(); ++i) mem.intervals.push_back (ns[i + 1].deg - ns[i].deg);
    return mem;
}

double MotifMemory::similarity (const std::vector<MotifNote>& notes) const
{
    std::set<int> on, rh (rhythm.begin(), rhythm.end());
    for (auto& n : notes) on.insert (n.start);
    int inter = 0;
    for (int x : on) if (rh.count (x)) ++inter;
    std::set<int> uni = on;
    uni.insert (rh.begin(), rh.end());
    double rhs = inter / (double) std::max ((int) uni.size(), 1);
    std::vector<MotifNote> ns = notes;
    std::stable_sort (ns.begin(), ns.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    std::vector<int> iv;
    for (size_t i = 0; i + 1 < ns.size(); ++i) iv.push_back (ns[i + 1].deg - ns[i].deg);
    size_t k = std::min (iv.size(), intervals.size());
    int same = 0, near = 0;
    for (size_t i = 0; i < k; ++i)
    {
        if (iv[i] == intervals[i]) ++same;
        else if (std::abs (iv[i] - intervals[i]) <= 1) ++near;
    }
    double ivs = (same + 0.5 * near) / (double) std::max ({ (int) iv.size(), (int) intervals.size(), 1 });
    return 0.5 * rhs + 0.5 * ivs;
}

//==============================================================================
CompositionEngine::CompositionEngine() : lib (buildLibrary()) {}

std::vector<const Motif*> CompositionEngine::byFunction (const std::string& fn, double lengthBars) const
{
    std::vector<const Motif*> out;
    for (auto& m : lib)
        if (m.function == fn && (lengthBars < 0 || std::abs (m.bars() - lengthBars) < 1e-6))
            out.push_back (&m);
    return out;
}

GrooveProfile CompositionEngine::profile (double b) const
{
    using A6 = std::array<std::pair<double, double>, 6>;
    using A5 = std::array<std::pair<double, double>, 5>;
    using A4 = std::array<std::pair<double, double>, 4>;
    GrooveProfile g;
    g.wStraight = interp (b, A6 { { { 0, 1.0 }, { 40, 1.0 }, { 55, 0.6 }, { 65, 0.85 }, { 80, 0.7 }, { 100, 0.3 } } });
    g.wSync = interp (b, A5 { { { 0, 0.15 }, { 30, 0.35 }, { 50, 1.0 }, { 65, 0.6 }, { 100, 0.55 } } });
    g.wTriplet = interp (b, A6 { { { 0, 0.0 }, { 40, 0.1 }, { 55, 0.3 }, { 65, 0.7 }, { 80, 0.9 }, { 100, 1.0 } } });
    g.minDurPref = (int) interp (b, A4 { { { 0, 6 }, { 25, 4 }, { 40, 3 }, { 100, 2 } } });
    g.displaceProb = interp (b, A4 { { { 0, 0.0 }, { 35, 0.05 }, { 55, 0.35 }, { 100, 0.4 } } });
    g.ornamentProb = interp (b, A5 { { { 0, 0.0 }, { 45, 0.0 }, { 60, 0.3 }, { 70, 0.45 }, { 100, 0.6 } } });
    g.anticipationProb = interp (b, A4 { { { 0, 0.0 }, { 78, 0.0 }, { 90, 0.35 }, { 100, 0.5 } } });
    return g;
}

double CompositionEngine::rhythmScore (const Motif& m, const GrooveProfile& prof) const
{
    double fw = prof.familyWeight (m.family);
    double durOk = m.minDur() >= prof.minDurPref ? 1.0 : 0.55;
    return fw * durOk;
}

double CompositionEngine::targetAttacks (double density) const
{
    using A5 = std::array<std::pair<double, double>, 5>;
    return interp (density, A5 { { { 0, 2.5 }, { 25, 3.5 }, { 50, 5.0 }, { 75, 7.0 }, { 100, 10.0 } } });
}

double CompositionEngine::harmonicFitOf (const Motif& m, const std::vector<Chord>& chords) const
{
    std::vector<const MotifNote*> strong;
    for (auto& n : m.notes) if (isExposed (n.start, n.dur)) strong.push_back (&n);
    if (strong.empty()) return 0.7;
    int ok = 0, tot = 0;
    std::set<int> seen;
    for (auto& r : chords)
    {
        if (! seen.insert (r.root).second) continue;
        int base = m.mode == "shift" ? chordShift (r.root) : 0;
        for (auto* n : strong) { ++tot; ok += semitoneClash (base + n->deg, r) ? 0 : 1; }
    }
    return ok / (double) tot;
}

double CompositionEngine::motifScore (const Motif& m, const GrooveProfile& prof, double target,
                                      const std::vector<Chord>& chords) const
{
    double densFit = std::exp (-std::abs (m.attacksPerBar() - target) / 3.0);
    double R = rhythmScore (m, prof) * (0.25 + 0.75 * densFit);
    auto c = m.contour();
    int turns = 0, zeros = 0;
    for (size_t i = 0; i + 1 < c.size(); ++i)
        if (c[i] && c[i + 1] && c[i] != c[i + 1]) ++turns;
    for (int x : c) if (x == 0) ++zeros;
    double flats = zeros / (double) std::max ((int) c.size(), 1);
    double C = (2 <= m.span() && m.span() <= 9 ? 1.0 : 0.6) * (turns >= 1 ? 1.0 : 0.7)
               * (1.0 - 0.4 * std::max (flats - 0.4, 0.0));
    double H = harmonicFitOf (m, chords);
    std::vector<MotifNote> ns = m.notes;
    std::stable_sort (ns.begin(), ns.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    bool repeated = false, neighbor = false;
    for (size_t i = 0; i + 1 < ns.size(); ++i) if (ns[i].deg == ns[i + 1].deg) repeated = true;
    for (size_t i = 0; i + 2 < ns.size(); ++i)
        if (ns[i].deg == ns[i + 2].deg && std::abs (ns[i + 1].deg - ns[i].deg) == 1) neighbor = true;
    double S = std::min (1.0, m.style * 0.8 + (repeated ? 0.15 : 0.0) + (neighbor ? 0.1 : 0.0)
                              + (m.notes[0].start < 0 ? 0.05 : 0.0));
    return 0.35 * R + 0.20 * C + 0.25 * H + 0.20 * S;
}

bool CompositionEngine::hookShapeOk (const Motif& m)
{
    std::set<int> s;
    int lo = 1 << 30, hi = -(1 << 30);
    for (auto& n : m.notes)
    {
        int v = degreeToSemitones (n.deg);
        s.insert (v); lo = std::min (lo, v); hi = std::max (hi, v);
    }
    return hi - lo <= 9 && 3 <= (int) s.size() && (int) s.size() <= 5;
}

Motif CompositionEngine::select (const std::vector<const Motif*>& pool, const GrooveProfile& prof, double target,
                                 const std::vector<Chord>& chords, PyRandom& rng, int k,
                                 const std::string& preferFamily, const std::set<std::string>& exclude,
                                 const MotifMemory* memory, bool hookRules) const
{
    std::vector<std::pair<double, const Motif*>> scored;
    for (auto* m : pool)
    {
        if (exclude.count (m->id)) continue;
        if (hookRules && ! hookShapeOk (*m)) continue;
        double s = motifScore (*m, prof, target, chords);
        if (! preferFamily.empty() && m->family == preferFamily) s += 0.15;
        if (hookRules && m->notes[0].start != 0) s += 0.08;
        if (memory != nullptr)
        {
            double sim = memory->similarity (m->notes);
            s += (0.15 <= sim && sim <= 0.6) ? 0.10 : (sim > 0.75 ? -0.15 : 0.0);
        }
        scored.push_back ({ s, m });
    }
    std::stable_sort (scored.begin(), scored.end(), [] (auto& a, auto& b) { return -a.first < -b.first; });
    if ((int) scored.size() > k) scored.resize ((size_t) k);
    std::vector<double> w;
    for (auto& [s, m] : scored) w.push_back (std::max (s, 0.01));
    return *scored[(size_t) rng.choicesIndex (w)].second;
}

//==============================================================================
static size_t firstEqualIndex (const std::vector<MotifNote>& v, const MotifNote& x)
{
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i].start == x.start && v[i].dur == x.dur && v[i].deg == x.deg && v[i].vel == x.vel
            && v[i].tag == x.tag && v[i].alt == x.alt)
            return i;
    return 0;
}

Motif CompositionEngine::shapeMotif (const Motif& m, double target, const GrooveProfile& prof, PyRandom& rng) const
{
    Motif out = m;
    const int grid = out.family == "triplet" ? 4 : 3;
    // --- adelgazar
    while (out.attacksPerBar() > target + (target >= 4 ? 1.25 : 0.75))
    {
        std::vector<MotifNote> removable;
        for (auto& n : out.notes) if (n.tag != "core") removable.push_back (n);
        if (removable.empty() && target < 3.2 && out.notes.size() > 2)
            removable.assign (out.notes.begin() + 1, out.notes.end() - 1);
        if (removable.empty()) break;
        auto cost = [&] (const MotifNote& n)
        {
            size_t i = firstEqualIndex (out.notes, n);
            int prevD = i > 0 ? out.notes[i - 1].deg : n.deg;
            int nextD = i + 1 < out.notes.size() ? out.notes[i + 1].deg : n.deg;
            bool repeated = (n.deg == prevD || n.deg == nextD) && ! (prevD == nextD && nextD == n.deg && i == 0);
            return (double) ((isStrong (n.start) ? 5 : 0) + std::abs (nextD - prevD)) + n.dur / 6.0 + (repeated ? 4 : 0);
        };
        size_t best = 0;
        double bestCost = cost (removable[0]);
        for (size_t j = 1; j < removable.size(); ++j)
        {
            double c = cost (removable[j]);
            if (c < bestCost) { bestCost = c; best = j; }
        }
        size_t idx = firstEqualIndex (out.notes, removable[best]);
        if (idx > 0) out.notes[idx - 1].dur += out.notes[idx].dur;
        out.notes.erase (out.notes.begin() + (long) idx);
    }
    // --- rellenar
    int guard = 0;
    while (out.attacksPerBar() < target - 0.75 && guard < 24)
    {
        ++guard;
        int bestIoi = -1;
        size_t bi = 0;
        for (size_t i = 0; i < out.notes.size(); ++i)
        {
            auto& n = out.notes[i];
            int nxt = i + 1 < out.notes.size() ? out.notes[i + 1].start : out.length;
            int ioi = nxt - n.start;
            if (ioi >= 2 * grid && n.dur >= grid && ioi > bestIoi) { bestIoi = ioi; bi = i; }
        }
        if (bestIoi < 0) break;
        auto& cur = out.notes[bi];
        int nxtDeg = bi + 1 < out.notes.size() ? out.notes[bi + 1].deg : out.notes[0].deg;
        int ins = cur.start + std::max (grid, pydiv (pydiv (bestIoi, 2), grid) * grid);
        int diff = nxtDeg - cur.deg;
        int deg;
        if (std::abs (diff) >= 2) deg = cur.deg + (diff > 0 ? 1 : -1);
        else if (diff == 0)
        {
            deg = cur.deg + 2;
            for (int d : { 0, 2, 4, 7, 9, 11, 14 }) if (d > cur.deg) { deg = d; break; }
        }
        else deg = cur.deg;
        MotifNote nn { ins, cur.start + cur.dur > ins ? cur.start + cur.dur - ins : grid, deg, cur.vel * 0.85, "conn", 0 };
        cur.dur = ins - cur.start;
        out.notes.insert (out.notes.begin() + (long) bi + 1, nn);
    }
    // --- adorno en tresillo (BOUNCE)
    if (rng.random() < prof.ornamentProb)
        out = addOrnament (out, rng);
    out.sortByStart();
    return out;
}

Motif CompositionEngine::addOrnament (const Motif& m, PyRandom& rng) const
{
    std::vector<MotifNote> longs;
    for (auto& n : m.notes) if (n.dur >= 6 && n.start >= 2 * T16) longs.push_back (n);
    if (longs.empty()) return m;
    MotifNote target = rng.choice (longs);
    Motif out = m;
    size_t ti = 0;
    for (size_t i = 0; i < out.notes.size(); ++i)
        if (out.notes[i].start == target.start && out.notes[i].deg == target.deg) { ti = i; break; }
    int ornStart = out.notes[ti].start - 2 * T16;
    for (size_t i = 0; i < out.notes.size(); ++i)
    {
        auto& n = out.notes[i];
        if (i != ti && n.start < out.notes[ti].start && n.start + n.dur > ornStart)
        {
            if (n.start >= ornStart) return m;
            n.dur = ornStart - n.start;
        }
    }
    int tdeg = out.notes[ti].deg;
    out.notes.push_back ({ ornStart, T16, tdeg + 1, 0.6, "orn", 0 });
    out.notes.push_back ({ ornStart + T16, T16, tdeg, 0.6, "orn", 0 });
    out.sortByStart();
    return out;
}

bool CompositionEngine::displaceOne (std::vector<MotifNote>& notes, PyRandom& rng, int step)
{
    std::vector<int> cands;
    for (size_t i = 0; i < notes.size(); ++i)
        if (notes[i].tag != "core" && notes[i].dur >= 2 * step) cands.push_back ((int) i);
    rng.shuffle (cands);
    for (int i : cands)
    {
        auto& n = notes[(size_t) i];
        for (int d : { step, -step })
        {
            int ns = n.start + d;
            long long prevEnd = i > 0 ? notes[(size_t) i - 1].start + notes[(size_t) i - 1].dur : -1000000000LL;
            long long nextStart = (size_t) i + 1 < notes.size() ? notes[(size_t) i + 1].start : 1000000000LL;
            if (ns >= prevEnd && ns + n.dur - std::max (d, 0) <= nextStart && ns >= 0)
            {
                n.start = ns;
                if (d > 0) n.dur -= d;
                return true;
            }
        }
    }
    return false;
}

Motif CompositionEngine::offbeatEntry (const Motif& m, PyRandom& rng, double prob) const
{
    if (m.notes.empty() || m.notes[0].start != 0 || rng.random() >= prob) return m;
    Motif out = m;
    auto& first = out.notes[0];
    int nxt = out.notes.size() > 1 ? out.notes[1].start : out.length;
    int shift = nxt - first.start > 6 + 2 ? 6 : 3;
    if (nxt - first.start <= shift) return m;
    first.start += shift;
    first.dur = std::max (2, first.dur - shift);
    out.id = m.id + "+entrada";
    return out;
}

//==============================================================================
std::string CompositionEngine::chooseForm (const Params& p, PyRandom& rng) const
{
    if (! p.form.empty()) return p.form;
    double h = p.hook / 100;
    if (h >= 0.7) return rng.random() < 0.7 ? "AAAB" : "AABA";
    if (h >= 0.35) return rng.choiceCopy (std::vector<std::string> { "AAAB", "AABA", "ABAB" });
    return rng.random() < 0.6 ? "ABAB" : "AABA";
}

std::vector<Slot> CompositionEngine::buildFormPlan (const std::string& form, int hookBars, int bars, double h, double v) const
{
    if (form == "clasico") return buildClassicPlan (hookBars, h, v);
    const int unit = hookBars;
    const int slots = std::max (1, pydiv (bars, unit));
    std::vector<Slot> plan;
    for (int i = 0; i < slots; ++i)
    {
        int phrase = pydiv (i, 4), pos = pymod (i, 4);
        char src = form[(size_t) pymod (pos, (int) form.size())];
        if (h < 0.25 && phrase == 1 && src == 'B') src = 'C';
        bool firstTime = true;
        for (auto& s : plan) if (s.src == src) { firstTime = false; break; }
        int level = firstTime ? 0 : (pos >= 2 ? 1 : 0) + (phrase >= 1 && v >= 0.4 ? 1 : 0);
        if (h >= 0.8) level = std::min (level, 1);
        bool lastOfPhrase = pos == 3 || i == slots - 1;
        std::string tail;
        if (lastOfPhrase) tail = i == slots - 1 ? "final" : "partial";
        Slot s;
        s.bar = i * unit; s.src = src; s.level = level; s.tail = tail; s.form = form;
        plan.push_back (s);
    }
    return plan;
}

std::vector<Slot> CompositionEngine::buildClassicPlan (int hookBars, double h, double v) const
{
    std::vector<Slot> plan;
    auto mk = [] (int b, int l, const char* t) { Slot s; s.bar = b; s.src = 'A'; s.level = l; s.tail = t; s.form = "clasico"; return s; };
    if (hookBars == 1)
    {
        int lv[8] { 0, 0, 1, 1, 0, 2, 3, 1 };
        const char* tl[8] { "", "", "", "partial", "", "", "", "final" };
        for (int b = 0; b < 8; ++b) plan.push_back (mk (b, lv[b], tl[b]));
        if (h >= 0.8) { plan[2].level = 1; plan[5].level = 1; }
        if (h < 0.6) { plan[2].src = 'B'; plan[2].level = 0; plan[6].src = 'B'; plan[6].level = 2; }
        if (h < 0.4) { plan[1].src = 'B'; plan[1].level = 0; plan[5].src = 'B'; plan[5].level = 1; }
        if (h < 0.2) { plan[2].src = 'C'; plan[6].src = 'C'; }
        if (v >= 0.6 && h < 0.8)
        {
            plan[1].level = std::max (plan[1].level, 1);
            plan[5].level = std::min (3, plan[5].level + 1);
            plan[2].level = std::max (plan[2].level, 1);
        }
    }
    else
    {
        int bs[4] { 0, 2, 4, 6 }, lv[4] { 0, 1, 0, 3 };
        const char* tl[4] { "", "partial", "", "final" };
        for (int i = 0; i < 4; ++i) plan.push_back (mk (bs[i], lv[i], tl[i]));
        if (h >= 0.8) plan[3].level = 2;
        if (h < 0.5) { plan[1].src = 'B'; plan[1].level = 1; }
        if (h < 0.25) { plan[3].src = 'B'; plan[3].level = 2; }
        if (v >= 0.6 && h < 0.8) plan[2].level = 1;
    }
    return plan;
}

std::pair<std::string, std::vector<Chord>> CompositionEngine::pickProgression (double cm, PyRandom& rng,
                                                                               const std::string& level,
                                                                               const std::string& forced) const
{
    if (! forced.empty())
        if (auto* c = findProgression (forced)) return { forced, *c };
    static const std::vector<std::pair<int, std::vector<std::string>>> foundation {
        { 20, { "i-iv", "i-VII", "i-VI" } },
        { 40, { "i-iv", "i-VII", "i-VI", "i-iv alt", "i-VII alt", "i-VI alt" } },
        { 60, { "i-iv alt", "i-VII alt", "i-VI alt", "i-iv-VII-i", "i-VI-iv-i" } },
        { 100, { "i-iv-VII-i", "i-VI-iv-i" } } };
    static const std::vector<std::pair<int, std::vector<std::string>>> gospel {
        { 20, { "i7-VImaj7-VII-i7", "VImaj7-VII-i7-i7", "i-VI", "i-VII" } },
        { 40, { "i7-VImaj7-VII-i7", "VImaj7-VII-i7-i7", "i7-iv7-V7-i7", "i7-VImaj7-iv7-V7" } },
        { 60, { "i7-iv7-V7-i7", "i7-VImaj7-iv7-V7", "i-VII-VI-V7", "i7-VImaj7-VII-i7" } },
        { 100, { "i7-VImaj7-iv7-V7", "i-VII-VI-V7", "i7-iv7-V7-i7" } } };
    auto& pools = (level == "GOSPEL" || level == "ADVANCED") ? gospel : foundation;
    const std::vector<std::string>* pool = &pools.back().second;
    for (auto& [lim, pl] : pools)
        if (cm <= lim) { pool = &pl; break; }
    std::string name = rng.choiceCopy (*pool);
    return { name, *findProgression (name) };
}

//==============================================================================
std::vector<std::string> CompositionEngine::chooseTransforms (double budget, PyRandom& rng, bool allowPickup) const
{
    static const std::vector<std::pair<std::string, int>> COST {
        { "Repeat", 0 }, { "ChangeLastNote", 1 }, { "AddPickup", 1 }, { "ChangeOneInterval", 2 },
        { "RhythmicVariation", 2 }, { "OctaveShift", 2 }, { "AddResponse", 3 }, { "ReverseContour", 4 } };
    auto cost = [&] (const std::string& n) { for (auto& [k, c] : COST) if (k == n) return c; return 0; };
    if (budget < 1) return { "Repeat" };
    std::vector<std::string> names;
    for (auto& [n, c] : COST)
        if (n != "Repeat" && c <= budget) names.push_back (n);
    if (! allowPickup) names.erase (std::remove (names.begin(), names.end(), "AddPickup"), names.end());
    if (names.empty()) return { "Repeat" };
    std::vector<double> w;
    for (auto& n : names) w.push_back (1 + cost (n));
    std::string first = names[(size_t) rng.choicesIndex (w)];
    std::vector<std::string> chosen { first };
    double rest = budget - cost (first);
    std::vector<std::string> second;
    for (auto& n : names)
        if (n != first && cost (n) <= rest && n != "AddResponse" && n != "ReverseContour") second.push_back (n);
    if (! second.empty() && rest >= 1.5 && rng.random() < 0.5)
        chosen.push_back (rng.choiceCopy (second));
    return chosen;
}

static void stableSortStart (std::vector<MotifNote>& v)
{
    std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.start < b.start; });
}

static std::vector<MotifNote> changeLastNote (std::vector<MotifNote> out, PyRandom& rng)
{
    out.back().deg += rng.choiceCopy (std::vector<int> { -2, 2 });
    return out;
}

std::vector<MotifNote> CompositionEngine::changeLastNotePublic (std::vector<MotifNote> n, PyRandom& r) { return changeLastNote (n, r); }

std::vector<MotifNote> CompositionEngine::applyTransform (const std::string& name, const std::vector<MotifNote>& notes,
                                                          PyRandom& rng, int length, const Motif* pickup,
                                                          const Motif* response) const
{
    std::vector<MotifNote> out = notes;
    if (name == "Repeat") return out;
    if (name == "ChangeLastNote") return changeLastNote (out, rng);
    if (name == "ChangeOneInterval")
    {
        std::vector<size_t> inner;
        for (size_t i = 1; i + 1 < out.size(); ++i) if (out[i].tag != "core") inner.push_back (i);
        if (inner.empty()) for (size_t i = 1; i + 1 < out.size(); ++i) inner.push_back (i);
        if (inner.empty()) return changeLastNote (notes, rng);
        size_t idx = rng.choiceCopy (inner);
        out[idx].deg += rng.choiceCopy (std::vector<int> { -1, 1, -2, 2 });
        return out;
    }
    if (name == "OctaveShift")
    {
        if (out.empty()) return out;
        int len = 0;
        for (auto& n : out) len = std::max (len, n.start + n.dur);
        int sign = rng.choiceCopy (std::vector<int> { 1, -1 });
        for (auto& n : out) if (n.start >= pydiv (len, 2)) n.deg += 7 * sign;
        return out;
    }
    if (name == "RhythmicVariation")
    {
        if (displaceOne (out, rng)) return out;
        std::vector<size_t> longs;
        for (size_t i = 0; i < out.size(); ++i) if (out[i].dur >= 6) longs.push_back (i);
        if (longs.empty()) return out;
        size_t i = rng.choiceCopy (longs);
        int half = pydiv (out[i].dur, 2);
        MotifNote nn { out[i].start + half, out[i].dur - half, out[i].deg, out[i].vel * 0.9, "var", out[i].alt };
        out[i].dur = half;
        out.push_back (nn);
        stableSortStart (out);
        return out;
    }
    if (name == "AddPickup")
    {
        if (pickup == nullptr) return out;
        int first = out.empty() ? 0 : out[0].deg;
        for (auto& pn : pickup->notes) out.push_back ({ pn.start, pn.dur, first + pn.deg, 0.65, "pickup", 0 });
        stableSortStart (out);
        return out;
    }
    if (name == "AddResponse")
    {
        if (response == nullptr) return out;
        int cut = length - response->length;
        std::vector<MotifNote> o;
        for (auto& n : out) if (n.start < cut) o.push_back (n);
        for (auto& n : o) if (n.start + n.dur > cut) n.dur = std::max (2, cut - n.start);
        int anchor = o.empty() ? 0 : o.back().deg;
        int base = (int) pyround ((anchor - response->notes[0].deg) / 7.0) * 7;
        for (auto& r : response->notes) o.push_back ({ cut + r.start, r.dur, base + r.deg, 0.75, "resp", 0 });
        return o;
    }
    if (name == "ReverseContour")
    {
        int d0 = out[0].deg;
        for (auto& n : out) n.deg = 2 * d0 - n.deg;
        int lo = out[0].deg;
        for (auto& n : out) lo = std::min (lo, n.deg);
        if (lo < -5) for (auto& n : out) n.deg += 7;
        return out;
    }
    return out;
}

//==============================================================================
Composition CompositionEngine::generate (const Params& p, const Motif* keepHook,
                                         const std::vector<std::string>& avoidHooks) const
{
    PyRandom rng0 (p.seed);
    auto prof = profileFor (p);
    double target = targetAttacks (p.density);
    auto prog = pickProgression (p.chordMovement, rng0, p.harmonyLevel, p.progression);
    std::vector<Chord> chords;
    for (int i = 0; i < p.bars; ++i) chords.push_back (prog.second[(size_t) (i % (int) prog.second.size())]);
    Motif hook;
    if (keepHook != nullptr) hook = *keepHook;
    else
    {
        std::set<std::string> ex (avoidHooks.begin(), avoidHooks.end());
        Motif raw = select (byFunction ("HOOK"), prof, target, chords, rng0, 12, "", ex, nullptr, true);
        hook = shapeMotif (raw, target, prof, rng0);
        hook = offbeatEntry (hook, rng0, 0.25 + 0.35 * p.bounce / 100);
    }
    Composition best;
    bool have = false;
    for (int k = 0; k < 8; ++k)
    {
        PyRandom rng (p.seed * 1009 + k);
        Composition c = compose (p, rng, hook, prog);
        c.candidate = k;
        c.score = evaluate (c);
        if (c.score.rejected && have) continue;
        if (! have || best.score.rejected || c.score.total > best.score.total) { best = c; have = true; }
    }
    return best;
}

Composition CompositionEngine::compose (const Params& p, PyRandom& rng, const Motif& hook,
                                        const std::pair<std::string, std::vector<Chord>>& prog) const
{
    const double h = p.hook / 100.0;
    auto prof = profileFor (p);
    double target = targetAttacks (p.density);
    std::vector<Chord> chords;
    for (int i = 0; i < p.bars; ++i) chords.push_back (prog.second[(size_t) (i % (int) prog.second.size())]);
    const int hookBars = hook.bars() >= 2 ? 2 : 1;
    const std::string fam = hook.family;
    MotifMemory mem = MotifMemory::fromMotif (hook);
    const std::string hookBase = hook.id.substr (0, hook.id.find ('+'));

    auto secPool = byFunction ("HOOK", 1);
    Motif B = shapeMotif (select (secPool, prof, target, chords, rng, 12, fam, { hookBase }, &mem, true), target, prof, rng);
    Motif Cm = shapeMotif (select (secPool, prof, target, chords, rng, 12, fam, { hookBase, B.id }, &mem, true), target, prof, rng);

    const double effVar = (p.variation / 100.0) * (1.0 - 0.85 * h);
    const double perLevel = 0.4 + 3.0 * effVar;

    PyRandom formRng (p.seed * 7 + 3);
    std::string form = chooseForm (p, formRng);
    PyRandom treatRng (p.seed * 7919 + 101);
    std::string treatment = treatRng.random() < 0.65 ? "pedal" : "secuencia";
    auto plan = buildFormPlan (form, hookBars, p.bars, h, p.variation / 100.0);

    std::vector<std::tuple<int, int, std::string, std::vector<MotifNote>>> placed;
    for (size_t inst = 0; inst < plan.size(); ++inst)
    {
        auto& slot = plan[inst];
        const int bar = slot.bar;
        const Motif& src = slot.src == 'A' ? hook : (slot.src == 'B' ? B : Cm);
        int span = slot.src == 'A' ? hookBars : 1;
        std::vector<MotifNote> base;
        if (slot.src != 'A' && hookBars == 2)
        {
            base = src.notes;
            auto second = changeLastNote (base, rng);
            for (auto& n : second) n.start += TICKS_PER_BAR;
            base.insert (base.end(), second.begin(), second.end());
            span = 2;
        }
        else base = src.notes;
        double budget = slot.level ? std::min (5.0, slot.level * perLevel) : 0.0;
        auto names = chooseTransforms (budget, rng, bar > 0);
        std::vector<MotifNote> mnotes = base;
        for (auto& name : names)
        {
            Motif pick, resp;
            const Motif* pp = nullptr;
            const Motif* rp = nullptr;
            if (name == "AddPickup") { pick = select (byFunction ("PICKUP"), prof, target, chords, rng, 12, fam); pp = &pick; }
            if (name == "AddResponse")
            {
                auto pool = byFunction ("RESPONSE");
                if (p.density >= 65) { auto a = byFunction ("ARPEGGIO"); pool.insert (pool.end(), a.begin(), a.end()); }
                resp = select (pool, prof, target, chords, rng, 12, fam);
                rp = &resp;
            }
            mnotes = applyTransform (name, mnotes, rng, span * TICKS_PER_BAR, pp, rp);
            slot.transforms.push_back (name);
        }
        if (! slot.tail.empty())
        {
            std::vector<const Motif*> pool;
            for (auto* m : byFunction ("ENDING")) if (m->ending == slot.tail) pool.push_back (m);
            Motif end = select (pool, prof, target, chords, rng, 12, fam);
            slot.tailMotif = end.id;
            int cut = span * TICKS_PER_BAR - end.length;
            std::vector<MotifNote> kept;
            for (auto& n : mnotes) if (n.start < cut) kept.push_back (n);
            for (auto& n : kept) if (n.start + n.dur > cut) n.dur = std::max (2, cut - n.start);
            for (auto& e : end.notes) kept.push_back ({ cut + e.start, e.dur, e.deg, e.vel, "end:" + end.mode, 0 });
            mnotes = kept;
        }
        if (bar > 0 && ! mnotes.empty() && mnotes[0].start == 0 && rng.random() < prof.anticipationProb)
        {
            mnotes[0].start -= 3;
            mnotes[0].dur += 3;
            slot.transforms.push_back ("Anticipation");
        }
        slot.motif = src.id;
        slot.treatment = treatment;
        placed.push_back ({ bar, (int) inst, treatment == "pedal" ? std::string ("hold") : src.mode, mnotes });
    }

    Composition c;
    c.params = p;
    c.progressionName = prog.first;
    c.chords = chords;
    c.hook = hook;
    c.plan = plan;
    c.form = form;
    c.treatment = treatment;
    c.notes = render (p, chords, placed, plan);
    return c;
}

//==============================================================================
std::vector<LeadNote> CompositionEngine::render (const Params& p, const std::vector<Chord>& chords,
                                                 const std::vector<std::tuple<int, int, std::string, std::vector<MotifNote>>>& placed,
                                                 const std::vector<Slot>& plan) const
{
    std::vector<LeadNote> notes;
    const int nChords = (int) chords.size();
    for (auto& [bar, inst, defMode, mnotes] : placed)
        for (auto& n : mnotes)
        {
            int tick = bar * TICKS_PER_BAR + n.start;
            int hbar = std::min (std::max (0, pydiv (bar * TICKS_PER_BAR + std::max (n.start, 0), TICKS_PER_BAR)), nChords - 1);
            const Chord& root = chords[(size_t) hbar];
            std::string mode = defMode;
            if (startsWith (n.tag, "end:"))
            {
                mode = n.tag.substr (4);
                mode = mode.substr (0, mode.find ('|'));
            }
            if (contains (n.tag, "@hold")) mode = "hold";
            else if (contains (n.tag, "@shift")) mode = "shift";
            int deg = n.deg + (mode == "shift" ? chordShift (root.root) : 0);
            LeadNote ln;
            ln.tick = tick; ln.dur = n.dur; ln.deg = deg; ln.tag = n.tag; ln.bar = hbar; ln.inst = inst; ln.alt = n.alt;
            notes.push_back (ln);
        }
    notes = cleanOverlaps (notes, nChords);
    noteHierarchy (notes, chords, p);
    attachOrnaments (notes);
    placeRegister (notes, p, chords);
    bindOrnaments (notes);
    velocities (notes, plan);
    return notes;
}

std::vector<LeadNote> CompositionEngine::cleanOverlaps (std::vector<LeadNote> notes, int bars)
{
    std::stable_sort (notes.begin(), notes.end(), [] (const LeadNote& a, const LeadNote& b)
    {
        if (a.tick != b.tick) return a.tick < b.tick;
        return -a.inst < -b.inst;
    });
    std::vector<LeadNote> out;
    for (auto& n : notes)
    {
        if (n.tick < 0) continue;
        while (! out.empty() && out.back().tick >= n.tick) out.pop_back();
        if (! out.empty() && out.back().tick + out.back().dur > n.tick) out.back().dur = n.tick - out.back().tick;
        out.push_back (n);
    }
    const int end = bars * TICKS_PER_BAR;
    std::vector<LeadNote> res;
    for (auto& n : out) if (n.tick < end && n.dur > 0) res.push_back (n);
    for (auto& n : res) n.dur = std::min (n.dur, end - n.tick);
    return res;
}

void CompositionEngine::noteHierarchy (std::vector<LeadNote>& notes, const std::vector<Chord>& chords, const Params& p) const
{
    auto chordAt = [&] (int bar) -> const Chord& { return chords[(size_t) std::max (0, std::min (bar, (int) chords.size() - 1))]; };
    const bool tensionOk = p.tension >= 26 && p.harmonyLevel != "FOUNDATION";
    const int perWindow = p.tension > 60 ? 2 : 1;
    std::map<int, int> used, lastOfInst;
    for (size_t i = 0; i < notes.size(); ++i) lastOfInst[notes[i].inst] = (int) i;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        auto& n = notes[i];
        const Chord& chord = chordAt (n.bar);
        LeadNote* prv = i > 0 ? &notes[i - 1] : nullptr;
        LeadNote* nxt = i + 1 < notes.size() ? &notes[i + 1] : nullptr;
        if (n.alt || contains (n.tag, "chrom")) { n.func = "chromatic"; continue; }
        if (contains (n.tag, "orn") || contains (n.tag, "grace")) { n.func = "ornament"; continue; }
        bool anchor = isAnchor (n.deg, chord);
        bool exposed = isExposed (n.tick, n.dur) || lastOfInst[n.inst] == (int) i;
        if (exposed)
        {
            if (anchor) { n.func = "anchor"; continue; }
            bool resolves = nxt != nullptr && std::abs (nxt->deg - n.deg) == 1 && nxt->tick - n.tick <= 24
                            && isAnchor (nxt->deg, chordAt (nxt->bar));
            int win = pydiv (n.tick, 2 * TICKS_PER_BAR);
            bool intended = contains (n.tag, "tension");
            bool allowed = intended || (tensionOk && used[win] < perWindow && ! semitoneClash (n.deg, chord, true));
            if (resolves && allowed) { n.func = "tension"; used[win] += 1; continue; }
            snapToAnchor (notes, i, chord);
            n.func = "anchor";
            continue;
        }
        if (anchor) { n.func = "passing"; continue; }
        bool stepIn = prv != nullptr && std::abs (n.deg - prv->deg) <= 1;
        bool stepOut = nxt != nullptr && std::abs (nxt->deg - n.deg) <= 1;
        if ((stepIn || stepOut) && ! (semitoneClash (n.deg, chord) && n.dur >= 6)) { n.func = "passing"; continue; }
        snapToAnchor (notes, i, chord);
        n.func = "passing";
    }
}

void CompositionEngine::attachOrnaments (std::vector<LeadNote>& notes)
{
    for (int i = (int) notes.size() - 2; i >= 0; --i)
    {
        auto& n = notes[(size_t) i];
        if (n.func != "ornament") continue;
        auto& nxt = notes[(size_t) i + 1];
        int d = std::max (-1, std::min (1, n.deg - nxt.deg));
        n.deg = nxt.deg + d;
    }
}

void CompositionEngine::snapToAnchor (std::vector<LeadNote>& notes, size_t i, const Chord& chord)
{
    auto& n = notes[i];
    const LeadNote* nxt = i + 1 < notes.size() ? &notes[i + 1] : nullptr;
    int dir = (nxt != nullptr && nxt->deg > n.deg) ? 1 : -1;
    for (int d : { dir, -dir, 2 * dir, -2 * dir })
        if (isAnchor (n.deg + d, chord))
        {
            n.deg += d;
            n.tag += "|fix";
            if (i > 0 && notes[i - 1].alt && contains (notes[i - 1].tag, "chrom")) notes[i - 1].deg += d;
            return;
        }
}

void CompositionEngine::placeRegister (std::vector<LeadNote>& notes, const Params& p, const std::vector<Chord>& chords) const
{
    if (notes.empty()) return;
    using A6 = std::array<std::pair<double, double>, 6>;
    double center = interp (p.registerAmount, A6 { { { 0, 54 }, { 20, 54 }, { 30, 59 }, { 50, 66 }, { 70, 71 }, { 100, 78 } } });
    PyRandom jr (p.seed * 17 + 1);
    center += jr.choiceCopy (std::vector<int> { -3, -2, 0, 2, 3 });
    const int base = 60 + p.rootNote;
    auto sounding = [&] (const LeadNote& n) -> const Chord&
    { return chords[(size_t) std::min (std::max (pydiv (n.tick, TICKS_PER_BAR), 0), (int) chords.size() - 1)]; };
    std::vector<int> mids;
    long long sum = 0;
    for (auto& n : notes) { int m = base + degSemi (n.deg, sounding (n)) + n.alt; mids.push_back (m); sum += m; }
    double mean = (double) sum / (double) mids.size();
    int shift = 12 * (int) pyround ((center - mean) / 12);
    for (size_t i = 0; i < notes.size(); ++i) notes[i].midi = mids[i] + shift;

    std::map<int, std::vector<size_t>> byInst;
    for (size_t i = 0; i < notes.size(); ++i) byInst[notes[i].inst].push_back (i);
    for (auto& [inst, g] : byInst)
    {
        int hi = notes[g[0]].midi, lo = hi;
        for (auto i : g) { hi = std::max (hi, notes[i].midi); lo = std::min (lo, notes[i].midi); }
        if (hi > center + 14) { for (auto i : g) notes[i].midi -= 12; }
        else if (lo < center - 16) { for (auto i : g) notes[i].midi += 12; }
    }
    for (size_t i = 0; i + 1 < notes.size(); ++i)
    {
        auto& a = notes[i];
        auto& b = notes[i + 1];
        while (b.midi - a.midi > 12) b.midi -= 12;
        while (a.midi - b.midi > 12) b.midi += 12;
    }
    // costura del loop
    std::vector<size_t> tail;
    for (size_t i = 0; i < notes.size(); ++i)
        if (notes[i].inst == notes.back().inst && startsWith (notes[i].tag, "end:")) tail.push_back (i);
    if (! tail.empty() && notes.size() > tail.size())
    {
        auto& before = notes[notes.size() - tail.size() - 1];
        int best = 0;
        for (int k : { 0, -12, 12 })
        {
            int seam = std::abs (notes[tail.back()].midi + k - notes[0].midi);
            int join = std::abs (notes[tail.front()].midi + k - before.midi);
            if (seam <= 12 && join <= 12)
            {
                if (best == 0 && std::abs (notes[tail.back()].midi - notes[0].midi) <= 12) break;
                best = k;
                break;
            }
        }
        for (auto i : tail) notes[i].midi += best;
    }
    if (std::abs (notes.back().midi - notes[0].midi) > 12)
    {
        std::vector<size_t> last;
        for (size_t i = 0; i < notes.size(); ++i) if (notes[i].inst == notes.back().inst) last.push_back (i);
        if (notes.size() > last.size())
        {
            const int beforeMidi = notes[notes.size() - last.size() - 1].midi;
            for (int k : { -12, 12, -24, 24 })
                if (std::abs (notes[last.back()].midi + k - notes[0].midi) <= 12
                    && std::abs (notes[last.front()].midi + k - beforeMidi) <= 12)
                {
                    for (auto i : last) notes[i].midi += k;
                    break;
                }
        }
    }
}

void CompositionEngine::bindOrnaments (std::vector<LeadNote>& notes)
{
    for (int i = (int) notes.size() - 2; i >= 0; --i)
    {
        auto& n = notes[(size_t) i];
        if (! (n.alt || contains (n.tag, "tension") || n.func == "tension" || n.func == "ornament")) continue;
        auto& nxt = notes[(size_t) i + 1];
        while (n.midi - nxt.midi > 6) n.midi -= 12;
        while (nxt.midi - n.midi > 6) n.midi += 12;
    }
    for (size_t i = 0; i < notes.size(); ++i)
    {
        auto& n = notes[i];
        if (n.func != "tension" && ! contains (n.tag, "tension")) continue;
        size_t start = i;
        while (start > 0 && (notes[start - 1].alt || notes[start - 1].func == "chromatic" || notes[start - 1].func == "ornament"))
            --start;
        size_t end = std::min (i + 1, notes.size() - 1);
        if (start == 0) continue;
        int gap = notes[start].midi - notes[start - 1].midi;
        int k = gap > 12 ? -12 : (gap < -12 ? 12 : 0);
        if (k) for (size_t j = start; j <= end; ++j) notes[j].midi += k;
    }
}

void CompositionEngine::velocities (std::vector<LeadNote>& notes, const std::vector<Slot>& plan)
{
    std::set<int> firstTicks;
    for (auto& s : plan) firstTicks.insert (s.bar * TICKS_PER_BAR);
    for (auto& n : notes)
    {
        int v;
        if (n.func == "anchor")
        {
            v = isStrong (n.tick) ? 100 : 92;
            if (pymod (n.tick, TICKS_PER_BAR) == 0) v += 6;
            if (firstTicks.count (n.tick)) v += 5;
        }
        else if (n.func == "tension") v = 102;
        else if (n.func == "chromatic") v = 70;
        else if (n.func == "ornament") v = 64;
        else v = pymod (n.tick, 6) == 0 ? 86 : 80;
        if (contains (n.tag, "pickup")) v = std::min (v, 84);
        n.vel = std::max (55, std::min (115, v));
    }
}

//==============================================================================
// MusicalValidator
static std::set<int> barOnsets (const std::vector<LeadNote>& notes, int bar)
{
    std::set<int> s;
    int lo = bar * TICKS_PER_BAR, hi = (bar + 1) * TICKS_PER_BAR;
    for (auto& n : notes) if (lo <= n.tick && n.tick < hi) s.insert (n.tick - lo);
    return s;
}

static std::vector<int> barIntervals (const std::vector<LeadNote>& notes, int bar)
{
    std::vector<int> ms, iv;
    int lo = bar * TICKS_PER_BAR, hi = (bar + 1) * TICKS_PER_BAR;
    for (auto& n : notes) if (lo <= n.tick && n.tick < hi) ms.push_back (n.midi);
    for (size_t i = 0; i + 1 < ms.size(); ++i) iv.push_back (ms[i + 1] - ms[i]);
    return iv;
}

template <typename T>
static double jaccard (const std::set<T>& a, const std::set<T>& b)
{
    if (a.empty() && b.empty()) return 1.0;
    int inter = 0;
    for (auto& x : a) if (b.count (x)) ++inter;
    std::set<T> u = a;
    u.insert (b.begin(), b.end());
    return inter / (double) std::max ((int) u.size(), 1);
}

static double intervalSim (const std::vector<int>& a, const std::vector<int>& b)
{
    if (a.empty() || b.empty()) return 0.0;
    size_t n = std::min (a.size(), b.size());
    int same = 0, close = 0;
    for (size_t i = 0; i < n; ++i)
    {
        if (a[i] == b[i]) ++same;
        else if (std::abs (a[i] - b[i]) <= 2) ++close;
    }
    return (same + 0.5 * close) / (double) std::max (a.size(), b.size());
}

Score CompositionEngine::evaluate (const Composition& comp) const
{
    const auto& notes = comp.notes;
    const auto& chords = comp.chords;
    const int bars = comp.params.bars;
    Score sc;
    // --- controles duros
    int clashes = 0, unresolved = 0;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        auto& n = notes[i];
        const LeadNote* nxt = i + 1 < notes.size() ? &notes[i + 1] : nullptr;
        bool resolves = nxt != nullptr && std::abs (nxt->midi - n.midi) >= 1 && std::abs (nxt->midi - n.midi) <= 2
                        && nxt->tick - n.tick <= 24;
        if (n.func == "ornament" && n.dur <= 3)
        {
            bool ok = nxt != nullptr && std::abs (nxt->midi - n.midi) <= 2 && nxt->tick - n.tick <= 12;
            if (! ok) ++unresolved;
            continue;
        }
        if (n.alt || contains (n.tag, "tension") || n.func == "tension")
        {
            if (! resolves) ++unresolved;
            continue;
        }
        if (isExposed (n.tick, n.dur) && semitoneClash (n.deg, chords[(size_t) n.bar])) ++clashes;
    }
    if (unresolved) sc.problems.push_back (std::to_string (unresolved) + " tensiones o cromatismos sin resolver");
    int outside = 0;
    for (auto& n : notes)
    {
        if (n.alt) continue;
        auto& snd = chords[(size_t) std::min (pydiv (n.tick, TICKS_PER_BAR), (int) chords.size() - 1)];
        auto s = chordScale (snd);
        bool in = false;
        for (int x : s) if (pymod (x + comp.params.rootNote, 12) == pymod (n.midi, 12)) in = true;
        if (! in) ++outside;
    }
    if (outside) sc.problems.push_back (std::to_string (outside) + " notas fuera de la escala del acorde");
    if (clashes) sc.problems.push_back (std::to_string (clashes) + " choques de semitono en tiempo fuerte");
    std::vector<const LeadNote*> st;
    for (auto& n : notes) if (n.func != "ornament" && n.func != "chromatic") st.push_back (&n);
    if (st.empty()) for (auto& n : notes) st.push_back (&n);
    int leaps = 0;
    for (size_t i = 0; i + 1 < st.size(); ++i) if (std::abs (st[i + 1]->midi - st[i]->midi) > 12) ++leaps;
    if (leaps) sc.problems.push_back (std::to_string (leaps) + " saltos de mas de una octava");
    int seam = notes.empty() ? 0 : std::abs (notes.front().midi - notes.back().midi);
    if (seam > 12 && bars >= 4) sc.problems.push_back ("costura del loop de " + std::to_string (seam) + " semitonos");
    int empty = 0;
    for (int b = 0; b < bars; ++b) if (barOnsets (notes, b).empty()) ++empty;
    if (empty > 1) sc.problems.push_back (std::to_string (empty) + " compases vacios");
    sc.rejected = ! sc.problems.empty();

    // --- puntaje
    std::vector<int> aBars;
    for (auto& s : comp.plan) if (s.src == 'A') aBars.push_back (s.bar);
    int ref = aBars.empty() ? 0 : aBars[0];
    std::vector<double> sims;
    for (size_t i = 1; i < aBars.size(); ++i)
        sims.push_back (0.5 * jaccard (barOnsets (notes, ref), barOnsets (notes, aBars[i]))
                        + 0.5 * intervalSim (barIntervals (notes, ref), barIntervals (notes, aBars[i])));
    double targetSim = 0.55 + 0.4 * comp.params.hook / 100;
    double meanSim = 1.0;
    if (! sims.empty()) { double s = 0; for (double x : sims) s += x; meanSim = s / (double) sims.size(); }
    sc.motifConsistency = std::max (0.0, 1 - std::abs (meanSim - targetSim) * 1.6);

    std::vector<std::set<int>> seen;
    int reused = 0;
    for (int b = 0; b < bars; ++b)
    {
        auto on = barOnsets (notes, b);
        for (auto& o : seen) if (jaccard (on, o) >= 0.7) { ++reused; break; }
        seen.push_back (on);
    }
    sc.rhythmicIdentity = std::min (1.0, reused / std::max (bars * 0.5, 1.0));

    int strong = 0, ct = 0;
    for (auto& n : notes)
        if (isStrong (n.tick)) { ++strong; if (inChordToneDegrees (n.deg, chords[(size_t) n.bar])) ++ct; }
    sc.harmonicFit = ct / (double) std::max (strong, 1);

    std::vector<double> ph;
    for (int start = 0; start < bars; start += 4)
    {
        std::vector<const LeadNote*> seg;
        for (auto& n : notes) if (start * TICKS_PER_BAR <= n.tick && n.tick < (start + 4) * TICKS_PER_BAR) seg.push_back (&n);
        if (seg.empty()) continue;
        const LeadNote* peak = seg[0];
        for (auto* n : seg) if (n->midi > peak->midi) peak = n;
        int peakBar = pydiv (peak->tick, TICKS_PER_BAR) - start;
        ph.push_back (0.5 + (peakBar >= 1 ? 0.25 : 0.0) + (seg.back()->midi < peak->midi ? 0.25 : 0.0));
    }
    if (! ph.empty()) { double s = 0; for (double x : ph) s += x; sc.phraseDirection = s / (double) ph.size(); }

    std::set<std::pair<int, int>> first, second;
    for (auto& n : notes)
    {
        if (n.tick < 4 * TICKS_PER_BAR) first.insert ({ n.tick, n.midi });
        else second.insert ({ n.tick - 4 * TICKS_PER_BAR, n.midi });
    }
    double same;
    {
        int inter = 0;
        for (auto& x : first) if (second.count (x)) ++inter;
        auto u = first; u.insert (second.begin(), second.end());
        same = inter / (double) std::max ((int) u.size(), 1);
    }
    sc.repetitionQuality = std::max (0.0, std::min (1.0, 1.0 - std::abs (same - 0.65) * 1.5));

    double e = 0.0;
    if (! notes.empty())
    {
        auto& last = notes.back();
        if (pymod (last.deg, 7) == 0) e += 0.6;
        else if (pymod (last.deg, 7) == 2 || pymod (last.deg, 7) == 4) e += 0.5;
        if (isStrong (last.tick) || last.dur >= 6) e += 0.25;
        if (notes.size() > 1 && std::abs (last.midi - notes[notes.size() - 2].midi) <= 4) e += 0.15;
    }
    sc.endingQuality = std::min (1.0, e);

    int rangeSemis = 0;
    if (! notes.empty())
    {
        int lo = notes[0].midi, hi = lo;
        for (auto& n : notes) { lo = std::min (lo, n.midi); hi = std::max (hi, n.midi); }
        rangeSemis = hi - lo;
    }
    sc.registerBalance = (7 <= rangeSemis && rangeSemis <= 19) ? 1.0 : std::max (0.0, 1 - std::abs (rangeSemis - 13) / 13.0);

    double total = 0;
    total += 0.20 * sc.motifConsistency;
    total += 0.18 * sc.rhythmicIdentity;
    total += 0.16 * sc.harmonicFit;
    total += 0.12 * sc.phraseDirection;
    total += 0.12 * sc.repetitionQuality;
    total += 0.12 * sc.endingQuality;
    total += 0.10 * sc.registerBalance;
    sc.total = pyround4 (total);
    return sc;
}
}
