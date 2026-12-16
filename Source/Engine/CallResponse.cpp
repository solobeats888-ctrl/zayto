// Port línea por línea de zaytoven/call_response.py + zaytoven/session.py.
#include "CallResponse.h"
#include <algorithm>
#include <cmath>

namespace zy
{
namespace
{
inline int rel (int d) { return pymod (d, 7); }
inline bool isChordRel (int d) { int r = rel (d); return r == 0 || r == 2 || r == 4; }
inline bool isStable (int d) { int r = rel (d); return r == 0 || r == 1 || r == 2 || r == 4; }

int snapChord (int d, int direction = 0)
{
    if (isChordRel (d)) return d;
    int order[2] = { direction ? direction : -1, direction ? -direction : 1 };
    for (int step : { 1, 2 })
        for (int s : order)
            if (s && isChordRel (d + s * step)) return d + s * step;
    return d;
}

MotifNote N (int start, int dur, int deg, const char* tag = "resp", double vel = 0.78, int alt = 0)
{
    return { start, dur, deg, vel, tag, alt };
}

std::vector<MotifNote> fit (std::vector<MotifNote> notes, int length)
{
    std::stable_sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    std::vector<MotifNote> out;
    for (auto n : notes)
    {
        if (! out.empty() && n.start <= out.back().start) continue;
        if (! out.empty() && out.back().start + out.back().dur > n.start) out.back().dur = std::max (2, n.start - out.back().start);
        if (n.start >= length) break;
        n.dur = std::max (2, std::min (n.dur, length - n.start));
        out.push_back (n);
    }
    return out;
}

void snapExposed (std::vector<MotifNote>& notes, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        auto& n = notes[i];
        if (contains (n.tag, "tension") || n.alt) continue;
        if (isExposed (n.start, n.dur) && ! isStable (n.deg))
        {
            int nxt = i + 1 < count ? notes[i + 1].deg : n.deg;
            n.deg = snapChord (n.deg, nxt > n.deg ? 1 : -1);
        }
    }
}
void snapExposed (std::vector<MotifNote>& notes) { snapExposed (notes, notes.size()); }

void endOn (std::vector<MotifNote>& notes, std::vector<int> choices, PyRandom& rng)
{
    auto& last = notes.back();
    std::vector<int> opts;
    for (int c : choices) if (c != rel (last.deg)) opts.push_back (c);
    if (opts.empty()) opts = choices;
    int c = rng.choiceCopy (opts);
    int base = last.deg - rel (last.deg);
    int cand[3] { base + c - 7, base + c, base + c + 7 };
    int best = cand[0];
    for (int d : cand) if (std::abs (d - last.deg) < std::abs (best - last.deg)) best = d;
    last.deg = best;
}

using ModeFn = std::vector<MotifNote> (*) (const CallAnalysis&, PyRandom&, double);

std::vector<MotifNote> fromCall (const CallAnalysis& c)
{
    std::vector<MotifNote> ns;
    for (size_t i = 0; i < c.onsets.size(); ++i) ns.push_back (N (c.onsets[i], c.durs[i], c.degs[i]));
    return ns;
}

std::vector<MotifNote> modeEcho (const CallAnalysis& c, PyRandom& rng, double)
{
    auto ns = fromCall (c);
    std::vector<int> inner;
    for (int i = 1; i < (int) ns.size() - 1; ++i)
        if (std::find (c.important.begin(), c.important.end(), i) == c.important.end()) inner.push_back (i);
    if (! inner.empty() && rng.random() < 0.6)
    {
        int drop = rng.choiceCopy (inner);
        ns[(size_t) drop - 1].dur += ns[(size_t) drop].dur;
        ns.erase (ns.begin() + drop);
    }
    endOn (ns, c.endOpen ? std::vector<int> { 0, 2 } : std::vector<int> { 4, 1 }, rng);
    if (rng.random() < 0.4 && pymod (ns.back().start, TICKS_PER_BEAT) == 0 && ns.back().start >= 6)
    {
        ns.back().start -= 3;
        ns.back().dur += 3;
    }
    return ns;
}

std::vector<MotifNote> answerShift (const CallAnalysis& c, PyRandom& rng, std::vector<int> shiftOpts, std::vector<int> endChoices)
{
    int k = rng.choiceCopy (shiftOpts);
    int half = pydiv (c.length, 2);
    std::vector<size_t> idx;
    if (c.onsets.size() >= 5) { for (size_t i = 0; i < c.onsets.size(); ++i) if (c.onsets[i] >= half) idx.push_back (i); }
    else for (size_t i = 0; i < c.onsets.size(); ++i) idx.push_back (i);
    if (idx.size() < 2) { idx.clear(); for (size_t i = 0; i < c.onsets.size(); ++i) idx.push_back (i); }
    int first = c.onsets[idx[0]];
    int start = first >= half ? rng.choiceCopy (std::vector<int> { 0, 3, 6 }) : c.onsets[idx[0]];
    std::vector<MotifNote> ns;
    for (auto i : idx) ns.push_back (N (c.onsets[i] - first + start, c.durs[i], c.degs[i] + k));
    if (ns.back().start + ns.back().dur < c.length - 12 && ns.size() >= 2)
    {
        int off = pydiv (c.length, 2);
        std::vector<MotifNote> add;
        for (auto& n : ns)
            if (n.start + off < c.length)
                add.push_back (N (n.start + off, n.dur, n.deg + (rng.random() < 0.5 ? 1 : -1)));
        ns.insert (ns.end(), add.begin(), add.end());
    }
    ns = fit (ns, c.length);
    snapExposed (ns);
    endOn (ns, endChoices, rng);
    return ns;
}

std::vector<MotifNote> modeAnswerUp (const CallAnalysis& c, PyRandom& rng, double) { return answerShift (c, rng, { 2, 4, 7 }, { 2, 4 }); }
std::vector<MotifNote> modeAnswerDown (const CallAnalysis& c, PyRandom& rng, double) { return answerShift (c, rng, { -2, -3, -5 }, { 0, 2, 4 }); }

std::vector<MotifNote> modeRhythmicFlip (const CallAnalysis& c, PyRandom& rng, double)
{
    std::vector<int> degs;
    for (int i : c.important) degs.push_back (c.degs[(size_t) i]);
    if (degs.size() < 3) degs = c.degs;
    std::string style = rng.choiceCopy (std::vector<std::string> { "desplazado", "tresillo_332", "largo_corto" });
    const int L = c.length;
    std::vector<int> onsets;
    if (style == "desplazado")
    {
        int step = std::max (6, pydiv (L - 6, (int) degs.size()));
        for (size_t i = 0; i < degs.size(); ++i) onsets.push_back (3 + (int) i * step);
    }
    else if (style == "tresillo_332")
    {
        std::vector<int> grid { 0, 9, 18, 24, 33, 42 };
        if (degs.size() <= 6) onsets.assign (grid.begin(), grid.begin() + (long) degs.size());
        else onsets = grid;
        degs.resize (onsets.size());
    }
    else
    {
        int pos = 0;
        for (size_t i = 0; i < degs.size(); ++i) { onsets.push_back (pos); pos += i % 2 == 0 ? 9 : 3; }
    }
    std::vector<MotifNote> ns;
    size_t m = std::min (onsets.size(), degs.size());
    for (size_t i = 0; i < m; ++i)
    {
        int nxt = i + 1 < onsets.size() ? onsets[i + 1] : L;
        if (onsets[i] >= L) break;
        ns.push_back (N (onsets[i], std::max (2, nxt - onsets[i]), degs[i]));
    }
    ns = fit (ns, L);
    snapExposed (ns);
    return ns;
}

std::vector<MotifNote> modeMelodicVariation (const CallAnalysis& c, PyRandom& rng, double)
{
    int d0 = c.degs[0] + rng.choiceCopy (std::vector<int> { 0, 2, -2 });
    std::vector<MotifNote> ns;
    for (size_t i = 0; i < c.onsets.size(); ++i) ns.push_back (N (c.onsets[i], c.durs[i], 2 * d0 - c.degs[i]));
    int lo = ns[0].deg;
    for (auto& n : ns) lo = std::min (lo, n.deg);
    if (lo < c.lo - 4) for (auto& n : ns) n.deg += 7;
    snapExposed (ns);
    endOn (ns, { 0, 2, 4 }, rng);
    return ns;
}

std::vector<MotifNote> modeGospelFill (const CallAnalysis& c, PyRandom& rng, double t)
{
    const int L = c.length;
    int T = snapChord (rng.random() < 0.5 ? c.endDeg : c.degs[(size_t) c.peakIdx] - 2);
    int s = L >= 48 ? rng.choiceCopy (std::vector<int> { 12, 18 }) : 3;
    std::vector<MotifNote> ns { N (s, 3, T + 1, "grace", 0.62), N (s + 3, 3, T, "resp", 0.7) };
    if (t >= 0.5) ns.push_back (N (s + 6, 3, T, "chrom", 0.6, -1));
    else ns.push_back (N (s + 6, 3, T - 1, "grace", 0.6));
    ns.push_back (N (s + 9, 6, T));
    int pos = s + 15;
    std::vector<int> run = rng.random() < 0.6 ? std::vector<int> { T + 2, T + 4, T + 7 } : std::vector<int> { T - 1, T - 3, T - 5 };
    int step = c.family == "triplet" ? 4 : 3;
    for (int g : run)
    {
        if (pos + step > L) break;
        ns.push_back (N (pos, step, g, "run", 0.68));
        pos += step;
    }
    if (pos < L) ns.back().dur = L - ns.back().start;
    ns = fit (ns, L);
    ns.back().deg = snapChord (ns.back().deg);
    return ns;
}

std::vector<MotifNote> modeSparse (const CallAnalysis& c, PyRandom& rng, double)
{
    std::vector<int> all;
    for (int i : c.important) all.push_back (c.degs[(size_t) i]);
    std::vector<int> pick (all.size() > 3 ? all.end() - 3 : all.begin(), all.end());
    if (rng.random() < 0.5 && pick.size() == 3) pick.erase (pick.begin());
    auto starts = rng.choiceCopy (std::vector<std::vector<int>> { { 6, 24, 36 }, { 12, 30 }, { 3, 18, 33 }, { 9, 24 } });
    std::vector<MotifNote> ns;
    for (size_t i = 0; i < std::min (pick.size(), starts.size()); ++i)
    {
        int st = starts[i];
        int nxt = i + 1 < starts.size() ? starts[i + 1] : c.length;
        ns.push_back (N (st, std::max (3, std::min (12, nxt - st - 3)), pick[i], "resp", 0.74));
    }
    ns = fit (ns, c.length);
    snapExposed (ns);
    return ns;
}

std::vector<MotifNote> modeTensionRelease (const CallAnalysis& c, PyRandom& rng, double t)
{
    std::vector<MotifNote> ns;
    for (size_t i = 0; i < std::min<size_t> (2, c.onsets.size()); ++i)
        if (c.onsets[i] < 12) ns.push_back (N (c.onsets[i], c.durs[i], c.degs[i]));
    int beat = rng.choiceCopy (std::vector<int> { 12, 24 });
    int base = c.endDeg < 4 ? 0 : 7;
    auto tr = rng.choiceCopy (std::vector<std::pair<int, int>> { { base + 3, base + 2 }, { base + 1, base + 0 }, { base + 5, base + 4 } });
    for (auto& n : ns) n.dur = n.start < beat - 3 ? std::min (n.dur, beat - 3 - n.start) : n.dur;
    std::vector<MotifNote> kept;
    for (auto& n : ns) if (n.start < beat - 3 && n.dur > 0) kept.push_back (n);
    ns = kept;
    auto ten = N (beat, 9, tr.first, "tension", 0.86);
    if (t >= 0.55) ns.push_back (N (ten.start - 3, 3, ten.deg, "chrom", 0.6, -1));
    ns.push_back (ten);
    ns.push_back (N (beat + 9, 9, tr.second, "resolve", 0.72));
    if (beat + 18 < c.length - 3)
        ns.push_back (N (beat + 21, c.length - beat - 21, tr.second + rng.choiceCopy (std::vector<int> { 2, -3 }), "resp", 0.66));
    return fit (ns, c.length);
}

std::vector<MotifNote> modeQuestion (const CallAnalysis& c, PyRandom& rng, double)
{
    int half = pydiv (c.length, 2);
    std::vector<MotifNote> ns;
    for (size_t i = 0; i < c.onsets.size(); ++i) if (c.onsets[i] < half) ns.push_back (N (c.onsets[i], c.durs[i], c.degs[i]));
    if (ns.empty()) ns.push_back (N (c.onsets[0], c.durs[0], c.degs[0]));
    auto& last = ns.back();
    last.dur = last.start < half ? std::min (last.dur, half - last.start) : last.dur;
    bool up = rng.random() < 0.5;
    int cur = last.deg, pos = half;
    int reps = rng.choiceCopy (std::vector<int> { 2, 3 });
    for (int i = 0; i < reps; ++i)
    {
        cur += up ? 1 : -1;
        ns.push_back (N (pos, 3, cur, "resp", 0.7));
        pos += rng.random() < 0.6 ? 3 : 6;
    }
    int end = snapChord (cur);
    if (rng.random() < 0.8) end = end - rel (end) + rng.choiceCopy (std::vector<int> { 4, 1, 6 });
    int endStart = std::min (c.length - 6, pos + (pymod (pos, 6) == 0 ? 3 : 0));
    if (pymod (endStart, 6) == 0) endStart += 3;
    ns.push_back (N (endStart, c.length - endStart, end, "open", 0.76));
    ns = fit (ns, c.length);
    if (! ns.empty()) snapExposed (ns, ns.size() - 1);
    return ns;
}

const std::vector<std::pair<std::string, ModeFn>>& modeTable()
{
    static const std::vector<std::pair<std::string, ModeFn>> t {
        { "ECHO", modeEcho }, { "ANSWER_UP", modeAnswerUp }, { "ANSWER_DOWN", modeAnswerDown },
        { "RHYTHMIC_FLIP", modeRhythmicFlip }, { "MELODIC_VARIATION", modeMelodicVariation },
        { "GOSPEL_FILL", modeGospelFill }, { "SPARSE_ANSWER", modeSparse },
        { "TENSION_RELEASE", modeTensionRelease }, { "QUESTION_QUESTION", modeQuestion } };
    return t;
}

double jacc (const std::vector<int>& a, const std::vector<int>& b)
{
    std::set<int> A (a.begin(), a.end()), B (b.begin(), b.end());
    int inter = 0;
    for (int x : A) if (B.count (x)) ++inter;
    std::set<int> U = A;
    U.insert (B.begin(), B.end());
    return inter / (double) std::max ((int) U.size(), 1);
}

double ivSim (const std::vector<int>& a, const std::vector<int>& b)
{
    if (a.empty() || b.empty()) return 0.0;
    size_t n = std::min (a.size(), b.size());
    int same = 0, near = 0;
    for (size_t i = 0; i < n; ++i)
    {
        if (a[i] == b[i]) ++same;
        else if (std::abs (a[i] - b[i]) <= 1) ++near;
    }
    return (same + 0.5 * near) / (double) std::max (a.size(), b.size());
}

std::map<std::string, double> modeWeights (const Params& p)
{
    double h = p.hook / 100, b = p.bounce / 100, d = p.density / 100, v = p.variation / 100, t = p.tension / 100;
    return { { "ECHO", 0.45 + 0.35 * h - 0.3 * v }, { "ANSWER_UP", 0.8 }, { "ANSWER_DOWN", 0.8 },
             { "RHYTHMIC_FLIP", 0.5 + 0.7 * b }, { "MELODIC_VARIATION", 0.5 + 0.6 * v },
             { "GOSPEL_FILL", 0.4 + 0.5 * t + 0.3 * d }, { "SPARSE_ANSWER", 0.4 + 0.8 * (1 - d) },
             { "TENSION_RELEASE", 0.2 + 1.0 * t }, { "QUESTION_QUESTION", 0.7 } };
}

std::pair<double, double> scoreResponse (const CallAnalysis& c, const std::vector<MotifNote>& notes,
                                         const std::string& mode, const std::map<std::string, double>& weights)
{
    double r = relationOf (c, notes);
    double loB = 0.25, hiB = 0.7;
    if (mode == "ECHO") { loB = 0.45; hiB = 0.8; }
    else if (mode == "GOSPEL_FILL") { loB = 0.08; hiB = 0.45; }
    else if (mode == "SPARSE_ANSWER" || mode == "TENSION_RELEASE") { loB = 0.1; hiB = 0.5; }
    else if (mode == "RHYTHMIC_FLIP") { loB = 0.15; hiB = 0.55; }
    double relS = (loB <= r && r <= hiB) ? 1.0 : std::max (0.0, r < loB ? 1 - (loB - r) * 3 : 1 - (r - hiB) * 3);
    int ex = 0, st = 0;
    for (auto& n : notes)
        if (isExposed (n.start, n.dur) && ! contains (n.tag, "tension") && ! n.alt) { ++ex; if (isStable (n.deg)) ++st; }
    double harm = st / (double) std::max (ex, 1);
    bool endOpen = rel (notes.back().deg) != 0;
    double endS;
    if (mode == "QUESTION_QUESTION") endS = endOpen ? 1.0 : 0.3;
    else
    {
        endS = isStable (notes.back().deg) ? 1.0 : 0.5;
        if (! endOpen && ! c.endOpen) endS -= 0.3;
    }
    int lo = notes[0].deg, hi = lo;
    for (auto& n : notes) { lo = std::min (lo, n.deg); hi = std::max (hi, n.deg); }
    double regS = (lo >= c.lo - 6 && hi <= c.hi + 7) ? 1.0 : 0.6;
    double okRes = 1.0;
    for (size_t i = 0; i < notes.size(); ++i)
        if ((contains (notes[i].tag, "tension") || notes[i].alt) && i + 1 < notes.size())
            if (std::abs (notes[i + 1].deg - notes[i].deg) > 1) okRes = 0.0;
    std::set<int> pcs;
    for (auto& n : notes) pcs.insert (rel (n.deg));
    double color = pcs.size() >= 3 ? 1.0 : (pcs.size() == 2 ? 0.6 : 0.2);
    double total = (0.25 * relS + 0.05 * color + 0.20 * harm + 0.15 * endS + 0.10 * regS + 0.10 * okRes
                    + 0.15 * std::min (1.0, weights.at (mode) / 1.2));
    char b[32];
    std::snprintf (b, sizeof b, "%.3f", r);
    return { std::strtod (b, nullptr), pyround4 (total) };
}

Motif toCallSpace (const Motif& call, int shift)
{
    Motif m = call;
    if (call.mode == "hold")
    {
        for (auto& n : m.notes) n.deg -= shift;
        m.mode = "shift";
    }
    return m;
}

Motif makeResponse (const Motif& call, const std::string& mode, ModeFn fn, const Params& p, long long seed, int shift)
{
    PyRandom rng (seed);
    auto c = analyzeCall (toCallSpace (call, shift));
    auto notes = fn (c, rng, p.tension / 100);
    if (! notes.empty() && notes[0].start == 0 && rng.random() < 0.15 + 0.3 * p.bounce / 100)
    {
        notes[0].start = -3;
        notes[0].dur += 3;
    }
    Motif m;
    m.id = "R_" + mode + "_" + std::to_string (seed);
    m.function = "RESPONSE"; m.family = call.family; m.mode = "shift"; m.length = call.length; m.notes = notes;
    return m;
}

std::vector<int> fingerprint (const Motif& m)
{
    std::vector<int> v;
    for (auto& x : m.notes) { v.push_back (x.start); v.push_back (x.deg); v.push_back (x.alt); }
    return v;
}
} // namespace

//==============================================================================
const std::vector<std::string>& responseModes()
{
    static std::vector<std::string> m;
    if (m.empty()) for (auto& [k, f] : modeTable()) m.push_back (k);
    return m;
}

std::string modeLabel (const std::string& mode)
{
    static const std::map<std::string, std::string> L {
        { "ECHO", "eco" }, { "ANSWER_UP", "responde arriba" }, { "ANSWER_DOWN", "responde abajo" },
        { "RHYTHMIC_FLIP", "mismo dibujo, otro ritmo" }, { "MELODIC_VARIATION", "mismo ritmo, otro dibujo" },
        { "GOSPEL_FILL", "relleno gospel" }, { "SPARSE_ANSWER", "pocas notas y silencio" },
        { "TENSION_RELEASE", "tensión y resolución" }, { "QUESTION_QUESTION", "pregunta abierta" } };
    auto it = L.find (mode);
    return it == L.end() ? mode : it->second;
}

CallAnalysis analyzeCall (const Motif& call)
{
    std::vector<MotifNote> ns = call.notes;
    std::stable_sort (ns.begin(), ns.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    CallAnalysis c;
    c.length = call.length;
    c.family = call.family;
    for (auto& n : ns) { c.onsets.push_back (n.start); c.durs.push_back (n.dur); c.degs.push_back (n.deg); }
    const int len = (int) ns.size();
    int peak = 0, longest = 0;
    for (int i = 0; i < len; ++i)
    {
        if (c.degs[(size_t) i] > c.degs[(size_t) peak]) peak = i;   // más aguda; empate: la primera
        if (c.durs[(size_t) i] > c.durs[(size_t) longest]) longest = i;
    }
    std::set<int> imp { 0, peak, longest, len - 1 };
    if (len > 2)
    {
        int leap = 1;
        for (int i = 1; i < len; ++i)
            if (std::abs (c.degs[(size_t) i] - c.degs[(size_t) i - 1]) > std::abs (c.degs[(size_t) leap] - c.degs[(size_t) leap - 1])) leap = i;
        imp.insert (leap);
    }
    auto pcsOf = [&] { std::set<int> s; for (int i : imp) s.insert (rel (c.degs[(size_t) i])); return s; };
    while ((int) pcsOf().size() < 3 && (int) imp.size() < len)
    {
        auto have = pcsOf();
        int best = -1;
        std::pair<int, int> bestKey { -1, -1 };
        for (int i = 0; i < len; ++i)
        {
            if (imp.count (i)) continue;
            std::pair<int, int> key { have.count (rel (c.degs[(size_t) i])) ? 0 : 1, c.durs[(size_t) i] };
            if (best < 0 || key > bestKey) { best = i; bestKey = key; }
        }
        imp.insert (best);
    }
    c.important.assign (imp.begin(), imp.end());
    c.peakIdx = peak;
    c.lo = *std::min_element (c.degs.begin(), c.degs.end());
    c.hi = *std::max_element (c.degs.begin(), c.degs.end());
    c.endDeg = c.degs.back();
    c.endOpen = rel (c.endDeg) != 0;
    for (size_t i = 0; i + 1 < c.degs.size(); ++i) c.intervals.push_back (c.degs[i + 1] - c.degs[i]);
    return c;
}

double relationOf (const CallAnalysis& c, const std::vector<MotifNote>& notes)
{
    std::vector<int> on, iv;
    for (auto& n : notes) on.push_back (n.start);
    for (size_t i = 0; i + 1 < notes.size(); ++i) iv.push_back (notes[i + 1].deg - notes[i].deg);
    return 0.5 * jacc (c.onsets, on) + 0.5 * ivSim (c.intervals, iv);
}

std::vector<ResponseOption> proposeResponsesRaw (const Motif& call, const Params& p, int n, long long seed,
                                                 int shift, const std::set<std::vector<int>>& excludeFp)
{
    auto weights = modeWeights (p);
    auto c = analyzeCall (toCallSpace (call, shift));
    std::set<std::vector<int>> seen = excludeFp;
    std::vector<std::vector<ResponseOption>> perMode;
    int mi = 0;
    for (auto& [mode, fn] : modeTable())
    {
        std::vector<ResponseOption> opts;
        for (int k = 0; k < 3; ++k)
        {
            long long sd = seed * 7919 + mi * 101 + k;
            auto m = makeResponse (call, mode, fn, p, sd, shift);
            auto fp = fingerprint (m);
            if (seen.count (fp) || m.notes.size() < 2) continue;
            seen.insert (fp);
            auto [r, tot] = scoreResponse (c, m.notes, mode, weights);
            opts.push_back ({ mode, m, tot, r, sd });
        }
        std::stable_sort (opts.begin(), opts.end(), [] (auto& a, auto& b) { return -a.total < -b.total; });
        perMode.push_back (opts);
        ++mi;
    }
    std::vector<ResponseOption> firsts, seconds;
    for (auto& o : perMode) if (! o.empty()) firsts.push_back (o[0]);
    for (auto& o : perMode) if (o.size() > 1) seconds.push_back (o[1]);
    auto byTotal = [] (auto& a, auto& b) { return -a.total < -b.total; };
    std::stable_sort (firsts.begin(), firsts.end(), byTotal);
    std::stable_sort (seconds.begin(), seconds.end(), byTotal);
    std::vector<ResponseOption> chosen = firsts;
    chosen.insert (chosen.end(), seconds.begin(), seconds.end());
    if ((int) chosen.size() > n) chosen.resize ((size_t) n);
    std::stable_sort (chosen.begin(), chosen.end(), byTotal);
    return chosen;
}

Motif developMotif (const Motif& call, const std::string& tech, PyRandom& rng)
{
    std::vector<MotifNote> ns = call.notes;
    std::stable_sort (ns.begin(), ns.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    const int L = call.length;
    for (auto& n : ns) n.tag = "dev";
    if (tech == "Transposition")
    {
        int k = rng.choiceCopy (std::vector<int> { 1, -1, 2, -2 });
        for (auto& n : ns) n.deg += k;
    }
    else if (tech == "Augmentation")
    {
        std::vector<MotifNote> o;
        for (auto& n : ns) if (n.start * 2 < L) o.push_back ({ n.start * 2, n.dur * 2, n.deg, n.vel, "dev", n.alt });
        ns = o;
    }
    else if (tech == "Diminution")
    {
        std::vector<MotifNote> frag, second;
        for (auto& n : ns) frag.push_back ({ pydiv (n.start, 2), std::max (2, pydiv (n.dur, 2)), n.deg, n.vel, "dev", n.alt });
        for (auto& n : frag) second.push_back ({ n.start + pydiv (L, 2), n.dur, n.deg + rng.choiceCopy (std::vector<int> { 1, 2, -1 }), n.vel, "dev", n.alt });
        ns = frag;
        ns.insert (ns.end(), second.begin(), second.end());
    }
    else if (tech == "Inversion")
    {
        int d0 = ns[0].deg;
        for (auto& n : ns) n.deg = 2 * d0 - n.deg;
        int lo = ns[0].deg;
        for (auto& n : ns) lo = std::min (lo, n.deg);
        if (lo < -5) for (auto& n : ns) n.deg += 7;
    }
    else if (tech == "Fragmentation")
    {
        size_t k = ns.size() >= 4 ? 3 : 2;
        std::vector<MotifNote> frag (ns.begin(), ns.begin() + (long) std::min (k, ns.size()));
        int span = frag.back().start + frag.back().dur - frag[0].start;
        span = span <= 24 ? std::max (span, 12) : 24;
        int step = rng.choiceCopy (std::vector<int> { 1, -1, 2 });
        std::vector<MotifNote> o;
        for (int r = 0; r < pydiv (L, span); ++r)
            for (auto& f : frag)
            {
                int st = f.start - frag[0].start + r * span;
                if (st < L) o.push_back ({ st, std::min (f.dur, span), f.deg + r * step, f.vel, "dev", f.alt });
            }
        ns = o;
    }
    else if (tech == "OctaveDisplacement")
    {
        for (size_t i = 0; i < ns.size(); ++i)
            if (i % 2 == 1 && ! contains (ns[i].tag, "core")) ns[i].deg += 7;
    }
    else if (tech == "Extension")
    {
        std::vector<MotifNote> half;
        for (auto& n : ns) if (n.start < pydiv (L, 2)) half.push_back (n);
        if (half.size() >= 2)
        {
            int dir = half.back().deg >= half[0].deg ? 1 : -1;
            int pos = pydiv (L, 2), cur = half.back().deg;
            std::vector<MotifNote> ext;
            while (pos < L - 6) { cur += dir; ext.push_back ({ pos, 6, cur, 0.74, "dev", 0 }); pos += 6; }
            ext.push_back ({ pos, L - pos, snapChord (cur + dir), 0.8, "dev", 0 });
            ns = half;
            ns.insert (ns.end(), ext.begin(), ext.end());
        }
    }
    else if (tech == "RhythmicVariation")
    {
        for (size_t i = 1; i < ns.size(); ++i)
            if (rng.random() < 0.5 && ns[i].start + 3 < L && ! isStrong (ns[i].start)) ns[i].start += 3;
    }
    ns = fit (ns, L);
    snapExposed (ns);
    Motif m;
    m.id = "D_" + tech; m.function = "DEVELOPMENT"; m.family = call.family; m.mode = call.mode; m.length = L; m.notes = ns;
    return m;
}

Motif resolutionMotif (const Motif& response, const Motif& call, const Params& p, PyRandom& rng, const Chord& chordRoot)
{
    const int L = call.length;
    int land = L >= 48 ? rng.choiceCopy (std::vector<int> { 24, 36 }) : pydiv (L, 2);
    std::vector<MotifNote> head;
    for (auto& n : response.notes) if (0 <= n.start && n.start < land - 6) head.push_back (n);
    while (! head.empty() && (head.back().alt || contains (head.back().tag, "tension"))) head.pop_back();
    for (auto& n : head)
    {
        n.tag += "|res";
        n.dur = n.start + n.dur > land - 6 ? std::min (n.dur, land - 6 - n.start) : n.dur;
    }
    std::vector<MotifNote> ns;
    for (auto& n : head) if (n.dur > 0) ns.push_back (n);
    double t = p.tension / 100;
    int r7 = pymod (chordRoot.root, 7);
    if (t >= 0.5 && (r7 == 0 || r7 == 5 || chordRoot.quality == "7"))
    {
        ns.push_back ({ land - 6, 3, 1, 0.72, "res@hold", 0 });
        ns.push_back ({ land - 3, 3, -1, 0.7, "res@hold|chrom", 1 });
    }
    else
    {
        ns.push_back ({ land - 6, 3, 2, 0.72, "res@hold", 0 });
        ns.push_back ({ land - 3, 3, 1, 0.7, "res@hold", 0 });
    }
    ns.push_back ({ land, L - land, 0, 0.9, "res@hold|core", 0 });
    Motif m;
    m.id = "Z_resolution"; m.function = "RESOLUTION"; m.family = call.family; m.mode = "shift"; m.length = L;
    m.notes = fit (ns, L);
    return m;
}

//==============================================================================
CallResponseComposer::CallResponseComposer (const Params& params) : p (params)
{
    PyRandom r (p.seed);
    progression = engine.pickProgression (p.chordMovement, r, p.harmonyLevel, p.progression);
}

std::vector<Chord> CallResponseComposer::chords (int bars) const
{
    std::vector<Chord> v;
    for (int i = 0; i < bars; ++i) v.push_back (progression.second[(size_t) (i % (int) progression.second.size())]);
    return v;
}

const Motif& CallResponseComposer::newCall (std::optional<long long> seed)
{
    if (locked.count ("call") && call) return *call;
    PyRandom rng (seed ? *seed : nextSeed (1));
    auto prof = engine.profile (p.bounce);
    double target = engine.targetAttacks (p.density);
    Motif raw = engine.select (engine.byFunction ("HOOK", 1), prof, target, chords (4), rng);
    call = engine.shapeMotif (raw, target, prof, rng);
    return *call;
}

Composition CallResponseComposer::pair (const Motif& resp) const
{
    Params pp = p;
    pp.bars = 2;
    auto ch = chords (2);
    std::vector<std::tuple<int, int, std::string, std::vector<MotifNote>>> placed {
        { 0, 0, call->mode, call->notes }, { 1, 1, resp.mode, resp.notes } };
    std::vector<Slot> plan (2);
    plan[0].bar = 0; plan[0].src = 'A';
    plan[1].bar = 1; plan[1].src = 'R';
    Composition c;
    c.params = pp; c.progressionName = progression.first; c.chords = ch; c.hook = *call; c.plan = plan;
    c.notes = engine.render (pp, ch, placed, plan);
    c.score = engine.evaluate (c);
    c.form = "CALL + RESPUESTA";
    return c;
}

Composition CallResponseComposer::callOnly() const
{
    Params pp = p;
    pp.bars = 2;
    auto ch = chords (2);
    std::vector<std::tuple<int, int, std::string, std::vector<MotifNote>>> placed { { 0, 0, call->mode, call->notes } };
    std::vector<Slot> plan (1);
    Composition c;
    c.params = pp; c.progressionName = progression.first; c.chords = ch; c.hook = *call; c.plan = plan;
    c.notes = engine.render (pp, ch, placed, plan);
    c.form = "CALL";
    return c;
}

const std::vector<ResponseOption>& CallResponseComposer::proposeResponses (int n, std::optional<long long> seed)
{
    if (! call) newCall();
    long long sd = seed ? *seed : nextSeed (2);
    auto many = proposeResponsesRaw (*call, p, 27, sd, respShift());
    std::vector<ResponseOption> ok, bad;
    for (auto& o : many) (pair (o.motif).score.rejected ? bad : ok).push_back (o);
    ok.insert (ok.end(), bad.begin(), bad.end());
    std::stable_sort (ok.begin(), ok.end(), [] (auto& a, auto& b) { return -a.total < -b.total; });
    std::vector<ResponseOption> firsts, rest;
    std::set<std::string> seenModes;
    for (auto& o : ok)
    {
        (seenModes.count (o.mode) ? rest : firsts).push_back (o);
        seenModes.insert (o.mode);
    }
    firsts.insert (firsts.end(), rest.begin(), rest.end());
    if ((int) firsts.size() > n) firsts.resize ((size_t) n);
    std::stable_sort (firsts.begin(), firsts.end(), [] (auto& a, auto& b) { return -a.total < -b.total; });
    options = firsts;
    return options;
}

void CallResponseComposer::chooseResponse (int k, bool lock)
{
    response = options[(size_t) k].motif;
    responseMode = options[(size_t) k].mode;
    if (lock) locked.insert ("response");
}

void CallResponseComposer::regenerate (const std::string& name, std::optional<long long> seed)
{
    if (locked.count (name)) return;
    if (name == "call") { newCall (seed); return; }
    if (name == "response")
    {
        std::set<std::vector<int>> fps;
        if (response) fps.insert (fingerprint (*response));
        long long s1 = seed ? *seed : nextSeed (3);
        auto opts = proposeResponsesRaw (*call, p, 3, s1, respShift(), fps);
        PyRandom rng (seed ? *seed : nextSeed (4));
        auto& o = opts[(size_t) rng.randbelow ((int) opts.size())];
        response = o.motif;
        responseMode = o.mode;
        return;
    }
    if (name == "development") { development.reset(); devSeed = seed ? *seed : nextSeed (5); return; }
    if (name == "resolution") { resolution.reset(); resSeed = seed ? *seed : nextSeed (6); return; }
}

std::vector<std::pair<std::string, int>> CallResponseComposer::structure (int bars, PyRandom& rng) const
{
    const double h = p.hook / 100;
    if (bars <= 2) return { { "C", 0 }, { "R", 0 } };
    if (bars <= 4) return { { "C", 0 }, { "R", 0 }, { "C", 1 }, { "Z", 0 } };
    std::vector<std::pair<std::string, int>> a { { "C", 0 }, { "R", 0 }, { "C", 0 }, { "R", 1 }, { "D", 0 }, { "D2", 0 }, { "C", 1 }, { "Z", 0 } };
    std::vector<std::pair<std::string, int>> b { { "C", 0 }, { "R", 0 }, { "C", 0 }, { "D", 0 }, { "C", 1 }, { "R", 1 }, { "D2", 0 }, { "Z", 0 } };
    if (h >= 0.8) { a[5] = { "C", 2 }; b[6] = { "C", 2 }; }
    if (h < 0.4) { a[6] = { "D3", 0 }; b[4] = { "D3", 0 }; }
    auto first = rng.choiceCopy (std::vector<std::vector<std::pair<std::string, int>>> { a, b });
    if (bars <= 8) return first;
    std::vector<std::pair<std::string, int>> second { { "C", 0 }, { "R", 2 }, { "C", 1 }, { "R", 1 }, { "D2", 1 }, { "D3", 0 }, { "C", 1 }, { "Z", 1 } };
    first.insert (first.end(), second.begin(), second.end());
    return first;
}

std::tuple<Motif, Motif, Motif> CallResponseComposer::buildDev (PyRandom& rng) const
{
    static const std::vector<std::string> techs { "Transposition", "Augmentation", "Diminution", "Inversion",
                                                  "Fragmentation", "OctaveDisplacement", "Extension", "RhythmicVariation" };
    static const std::set<std::string> mild { "Transposition", "Fragmentation", "RhythmicVariation", "OctaveDisplacement", "Extension" };
    const double v = p.variation / 100;
    std::vector<double> w;
    for (auto& t : techs) w.push_back (1.0 + (mild.count (t) ? 0.8 * (1 - v) : 0.3 + 1.2 * v));
    auto c = analyzeCall (*call);
    std::vector<std::pair<double, Motif>> best;
    for (int k = 0; k < 6; ++k)
    {
        const auto& t = techs[(size_t) rng.choicesIndex (w)];
        auto d = developMotif (*call, t, rng);
        double r = relationOf (c, d.notes);
        double f = (0.2 <= r && r <= 0.65) ? 1.0 : 0.5;
        best.push_back ({ f + rng.random() * 0.2, d });
    }
    std::stable_sort (best.begin(), best.end(), [] (auto& a, auto& b) { return -a.first < -b.first; });
    return { best[0].second, best[1].second, best[2].second };
}

Composition CallResponseComposer::realize (int bars, PyRandom& rng, PyRandom& rrng, int k, Motif& devOut, Motif& resOut) const
{
    Params pp = p;
    pp.bars = bars;
    auto ch = chords (bars);
    Motif D, D2, D3, Z;
    if (development && locked.count ("development"))
    {
        D = *development;
        D2 = developMotif (D, "Transposition", rng);
        D3 = developMotif (*call, "Fragmentation", rng);
    }
    else std::tie (D, D2, D3) = buildDev (rng);
    if (resolution && locked.count ("resolution")) Z = *resolution;
    else Z = resolutionMotif (*response, *call, pp, rrng, ch.back());
    std::map<std::string, const Motif*> roles { { "C", &*call }, { "R", &*response }, { "D", &D }, { "D2", &D2 }, { "D3", &D3 }, { "Z", &Z } };
    auto form = structure (bars, rng);
    const double h = pp.hook / 100;
    const double effVar = (pp.variation / 100) * (1 - 0.85 * h);
    const double perLevel = 0.4 + 3.0 * effVar;
    std::vector<Slot> plan;
    std::vector<std::tuple<int, int, std::string, std::vector<MotifNote>>> placed;
    for (int bar = 0; bar < (int) form.size(); ++bar)
    {
        auto& [role, level] = form[(size_t) bar];
        const Motif& m = *roles[role];
        auto notes = m.notes;
        Slot s;
        if (level)
        {
            double budget = std::min (5.0, level * perLevel);
            for (auto& name : engine.chooseTransforms (budget, rng, bar > 0))
            {
                if (name == "AddResponse" || name == "AddPickup") continue;
                notes = engine.applyTransform (name, notes, rng, m.length, nullptr, nullptr);
                s.transforms.push_back (name);
            }
        }
        s.bar = bar;
        s.src = role == "C" ? 'A' : (role == "R" ? 'R' : (role == "Z" ? 'Z' : 'D'));
        s.level = level;
        s.motif = role;
        plan.push_back (s);
        placed.push_back ({ bar, bar, m.mode, notes });
    }
    Composition c;
    c.params = pp; c.progressionName = progression.first; c.chords = ch; c.hook = *call; c.plan = plan;
    c.notes = engine.render (pp, ch, placed, plan);
    c.score = engine.evaluate (c);
    c.candidate = k;
    std::string f;
    for (auto& [r, l] : form) f += (f.empty() ? "" : " ") + r;
    c.form = f;
    devOut = D;
    resOut = Z;
    return c;
}

Composition CallResponseComposer::develop (int bars)
{
    if (! call) newCall();
    if (! response)
    {
        proposeResponses();
        chooseResponse (0, false);
    }
    long long ds = devSeed ? *devSeed : p.seed * 31 + 7;
    long long rs = resSeed ? *resSeed : p.seed * 37 + 11;
    Composition best;
    Motif bestDev, bestRes;
    bool have = false;
    for (int k = 0; k < 12; ++k)
    {
        if (k >= 6 && have && ! best.score.rejected) break;
        PyRandom rng (ds * 1013 + k), rrng (rs * 17 + k);
        Motif dOut, zOut;
        auto c = realize (bars, rng, rrng, k, dOut, zOut);
        if (! have || (best.score.rejected && ! c.score.rejected)
            || (c.score.rejected == best.score.rejected && c.score.total > best.score.total))
        {
            best = c; bestDev = dOut; bestRes = zOut; have = true;
        }
    }
    development = bestDev;
    resolution = bestRes;
    return best;
}

Composition CallResponseComposer::autoCompose (int bars)
{
    if (! call || ! locked.count ("call")) newCall();
    if (! locked.count ("response"))
    {
        auto& opts = proposeResponses();
        PyRandom rng (nextSeed (9));
        int m = std::min (3, (int) opts.size());
        std::vector<double> w { 3, 2, 1 };
        w.resize ((size_t) m);
        int k = rng.choicesIndex (w);
        chooseResponse (k, false);
    }
    return develop (bars);
}
}
