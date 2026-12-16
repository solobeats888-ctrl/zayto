#pragma once
// Teoría compartida (port de zaytoven/theory.py).
// Grilla: 48 ticks por compás (12 por negra): semicorchea = 3, tresillo de corchea = 4,
// tresillo de semicorchea = 2. Rectas y tresillos conviven sin redondeos.
#include <array>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cmath>

namespace zy
{
constexpr int TICKS_PER_BAR = 48;
constexpr int TICKS_PER_BEAT = 12;
constexpr int T16 = 2;
constexpr int LONG_NOTE = 9;

inline int pymod (int a, int b) { int r = a % b; return (r != 0 && ((r < 0) != (b < 0))) ? r + b : r; }
inline int pydiv (int a, int b) { return (a - pymod (a, b)) / b; }
// round() de Python (mitad a par) y round(x, 4)
inline double pyround (double x) { return std::nearbyint (x); }
inline double pyround4 (double x) { char b[64]; std::snprintf (b, sizeof b, "%.4f", x); return std::strtod (b, nullptr); }

static const std::array<int, 7> MINOR { 0, 2, 3, 5, 7, 8, 10 };
static const char* const NOTE_NAMES[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

// Un acorde = su raíz (grado 0..6 de la escala menor) + calidad: "", "m", "m7", "maj7", "7".
struct Chord
{
    int root = 0;
    std::string quality;
    bool hasSeventh() const { return quality == "m7" || quality == "maj7" || quality == "7"; }
    std::string symbol() const
    {
        static const char* base[] { "i", "ii", "III", "iv", "v", "VI", "VII" };
        std::string b = (pymod (root, 7) == 4 && quality == "7") ? "V" : base[pymod (root, 7)];
        if (quality == "m7") return b + "7";
        if (quality == "maj7") return b + "maj7";
        if (quality == "7") return b + "7";
        return b;
    }
};

// Escala POR ACORDE: menor natural; sobre V7, menor armónica (el 7° grado sube: G#).
inline std::array<int, 7> chordScale (const Chord& c)
{
    auto sc = MINOR;
    if (c.quality == "7" && pymod (c.root, 7) == 4) sc[6] = 11;
    return sc;
}

inline int degreeToSemitones (int deg)
{
    return MINOR[(size_t) pymod (deg, 7)] + 12 * pydiv (deg, 7);
}

inline int degSemi (int deg, const Chord& c)
{
    auto sc = chordScale (c);
    return sc[(size_t) pymod (deg, 7)] + 12 * pydiv (deg, 7);
}

// Notas ancla (mod 7): raíz, 3ra, 5ta y la 7ma si el acorde la tiene. Bitmask de 7 bits.
inline unsigned anchorDegrees (const Chord& c)
{
    int r = pymod (c.root, 7);
    unsigned m = (1u << r) | (1u << pymod (r + 2, 7)) | (1u << pymod (r + 4, 7));
    if (c.hasSeventh()) m |= 1u << pymod (r + 6, 7);
    return m;
}

inline unsigned anchorPcs (const Chord& c)
{
    unsigned m = 0, d = anchorDegrees (c);
    for (int i = 0; i < 7; ++i)
        if (d & (1u << i)) m |= 1u << pymod (degSemi (i, c), 12);
    return m;
}

inline bool inChordToneDegrees (int deg, const Chord& c) { return (anchorDegrees (c) >> pymod (deg, 7)) & 1u; }

inline bool isStrong (int tick) { return pymod (tick, TICKS_PER_BEAT) == 0; }
inline bool isExposed (int tick, int dur) { return isStrong (tick) || dur >= LONG_NOTE; }

inline bool semitoneClash (int deg, const Chord& c, bool allowNinth = false)
{
    int pc = pymod (degSemi (deg, c), 12);
    unsigned cps = anchorPcs (c);
    if ((cps >> pc) & 1u) return false;
    int rootPc = pymod (degSemi (c.root, c), 12);
    if (allowNinth && pymod (pc - rootPc, 12) == 2) return false;
    for (int x = 0; x < 12; ++x)
        if ((cps >> x) & 1u)
        {
            int d = pymod (pc - x, 12);
            if (d == 1 || d == 11) return true;
        }
    return false;
}

inline bool isAnchor (int deg, const Chord& c) { return (anchorPcs (c) >> pymod (degSemi (deg, c), 12)) & 1u; }

inline std::string noteName (int midi) { return std::string (NOTE_NAMES[pymod (midi, 12)]) + std::to_string (pydiv (midi, 12) - 1); }

inline bool contains (const std::string& s, const char* sub) { return s.find (sub) != std::string::npos; }
inline bool startsWith (const std::string& s, const char* p) { return s.rfind (p, 0) == 0; }

// Interpolación lineal sobre puntos (x, y)
template <size_t N>
inline double interp (double x, const std::array<std::pair<double, double>, N>& pts)
{
    for (size_t i = 0; i + 1 < N; ++i)
    {
        auto [x0, y0] = pts[i];
        auto [x1, y1] = pts[i + 1];
        if (x0 <= x && x <= x1)
        {
            double t = x1 > x0 ? (x - x0) / (x1 - x0) : 0.0;
            return y0 + t * (y1 - y0);
        }
    }
    return x < pts[0].first ? pts[0].second : pts[N - 1].second;
}
}
