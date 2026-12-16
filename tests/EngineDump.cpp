// Imprime la composición generada, para compararla con el prototipo Python.
#include "../Source/Engine/Composition.h"
#include <cstdio>
#include <cstdlib>
#include <string>
int main (int argc, char** argv)
{
    zy::CompositionEngine eng;
    // cada línea de stdin: seed hook bounce density variation register tension chordMovement root level progression avoid(coma)
    char line[1024];
    while (std::fgets (line, sizeof line, stdin))
    {
        zy::Params p;
        char level[32] = {}, prog[64] = {}, avoid[512] = {};
        long long seed;
        int n = std::sscanf (line, "%lld %lf %lf %lf %lf %lf %lf %lf %d %31s %63s %511s", &seed, &p.hook, &p.bounce, &p.density,
                             &p.variation, &p.registerAmount, &p.tension, &p.chordMovement, &p.rootNote, level, prog, avoid);
        if (n < 11) continue;
        p.seed = seed; p.harmonyLevel = level; p.progression = std::string (prog) == "-" ? "" : prog;
        std::vector<std::string> av;
        if (n >= 12 && std::string (avoid) != "-")
        {
            std::string a = avoid; size_t s = 0;
            while (s <= a.size()) { size_t e = a.find (',', s); if (e == std::string::npos) e = a.size(); av.push_back (a.substr (s, e - s)); s = e + 1; }
        }
        auto c = eng.generate (p, nullptr, av);
        std::printf ("%s %s %s %s %.4f %d |", c.progressionName.c_str(), c.hook.id.c_str(), c.form.c_str(), c.treatment.c_str(), c.score.total, c.candidate);
        for (auto& x : c.notes) std::printf (" %d:%d:%d:%d:%s", x.tick, x.dur, x.midi, x.vel, x.func.c_str());
        std::printf ("\n");
    }
}
