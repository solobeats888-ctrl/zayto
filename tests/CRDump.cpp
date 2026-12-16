#include "../Source/Engine/CallResponse.h"
#include <cstdio>
using namespace zy;
static void dump (const char* tag, const Composition& c)
{
    std::printf ("%s %s %.4f |", tag, c.form.c_str(), c.score.total);
    for (auto& n : c.notes) std::printf (" %d:%d:%d:%d", n.tick, n.dur, n.midi, n.vel);
    std::printf ("\n");
}
int main()
{
    char line[512];
    while (std::fgets (line, sizeof line, stdin))
    {
        Params p; long long seed; int k, bars; char level[32];
        if (std::sscanf (line, "%lld %lf %lf %lf %lf %lf %lf %d %31s %d %d", &seed, &p.hook, &p.bounce, &p.density, &p.variation,
                         &p.tension, &p.chordMovement, &p.rootNote, level, &k, &bars) < 11) continue;
        p.seed = seed; p.harmonyLevel = level;
        CallResponseComposer s (p);
        s.newCall(); s.locked.insert ("call");
        auto& opts = s.proposeResponses (10);
        std::printf ("OPTS");
        for (auto& o : opts) std::printf (" %s:%.4f", o.mode.c_str(), o.total);
        std::printf ("\n");
        for (auto& o : opts) dump ("PAIR", s.pair (o.motif));
        s.chooseResponse (k % (int) opts.size());
        dump ("DEV", s.develop (bars));
        s.regenerate ("development");
        dump ("DEV2", s.develop (bars));
        s.locked.erase ("response");
        s.regenerate ("response");
        dump ("DEV3", s.develop (bars));
        CallResponseComposer a (p);
        dump ("AUTO", a.autoCompose (bars));
    }
}
