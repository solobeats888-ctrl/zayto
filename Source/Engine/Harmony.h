#pragma once
// Capa armónica de la composición completa.
//   1) Toma el acorde estructural de cada compás (el mismo que conoce la melodía).
//   2) Le agrega color según EXTENSIONES (7ma, 9na, sus) solo si no choca con la melodía.
//   3) Según COMPLEJIDAD agrega acordes de paso al final del compás: dominantes secundarias,
//      disminuidos de paso, sustituto tritonal, "slide" gospel, bVII7 de vuelta.
//      Cada uno se prueba contra las notas de la melodía que suenan en ese momento.
//   4) Voicings con conducción de voces: inversiones, notas comunes, cerrado/abierto, la
//      mano derecha queda debajo de la melodía; la izquierda toca la fundamental.
#include "Composition.h"

namespace zy
{
struct HChord
{
    int start = 0, dur = 48;          // grilla de 48 ticks por compás
    int rootPc = 0;
    std::vector<int> iv;              // intervalos desde la raíz (0, 3, 7, 10, 14...)
    std::string kind = "diatonic";    // diatonic | V7/ | dim/ | subV/ | slide | bVII7
    bool passing = false;
    std::vector<int> rh, lh;          // voicing (MIDI)
    std::string name() const;
};

struct HarmonyStyle
{
    std::string voicing = "gospel";   // gospel | close | soul | dark | pop
    double passingMul = 1.0;          // cuánto usa acordes de paso el perfil
    double extMul = 1.0;
    std::vector<double> passingWeights { 3, 2, 1, 1.5, 1 };   // V7/, dim/, subV/, slide, bVII7
};

struct HarmonyParams
{
    double extensions = 50;     // 0..100
    double complexity = 35;     // 0..100
    int rootNote = 9;
    long long seed = 1;
    HarmonyStyle style;
};

std::vector<HChord> buildHarmony (const Composition& melody, const HarmonyParams& hp);
std::string chordName (int rootPc, const std::vector<int>& iv);
}
