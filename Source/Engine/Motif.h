#pragma once
// Motivos (port de zaytoven/motif_library.py). Se guardan en grados, no en notas MIDI.
//   mode "shift": grado relativo a la raíz del acorde (el motivo sigue al acorde)
//   mode "hold":  grado relativo a la tónica (la melodía queda quieta)
#include <string>
#include <vector>
#include <algorithm>
#include "Theory.h"

namespace zy
{
struct MotifNote
{
    int start = 0;      // ticks (48 por compás), relativo al motivo
    int dur = 0;
    int deg = 0;
    double vel = 0.8;
    std::string tag;    // "core" = nota protagonista
    int alt = 0;        // alteración cromática en semitonos
};

struct Motif
{
    std::string id, function, family, mode;
    int length = 48;
    std::vector<MotifNote> notes;
    double style = 1.0;
    std::string ending;

    double bars() const { return length / (double) TICKS_PER_BAR; }
    double attacksPerBar() const
    {
        int c = 0;
        for (auto& n : notes) if (n.start >= 0) ++c;
        return c / std::max (bars(), 0.5);
    }
    int minDur() const
    {
        int m = notes.front().dur;
        for (auto& n : notes) m = std::min (m, n.dur);
        return m;
    }
    std::vector<int> contour() const
    {
        std::vector<int> c;
        for (size_t i = 0; i + 1 < notes.size(); ++i)
        {
            int a = notes[i].deg, b = notes[i + 1].deg;
            c.push_back ((b > a) - (b < a));
        }
        return c;
    }
    int span() const
    {
        int lo = notes.front().deg, hi = lo;
        for (auto& n : notes) { lo = std::min (lo, n.deg); hi = std::max (hi, n.deg); }
        return hi - lo;
    }
    void sortByStart() { std::stable_sort (notes.begin(), notes.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; }); }
};
}
