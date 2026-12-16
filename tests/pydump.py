import sys
import os; sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "prototipo"))
from zaytoven import ZaytovenParameters, ZaytovenCompositionEngine
eng = ZaytovenCompositionEngine()
for line in sys.stdin:
    f = line.split()
    if len(f) < 11: continue
    p = ZaytovenParameters(seed=int(f[0]), hook=float(f[1]), bounce=float(f[2]), density=float(f[3]), variation=float(f[4]),
        registerAmount=float(f[5]), tension=float(f[6]), chordMovement=float(f[7]), rootNote=int(f[8]), harmonyLevel=f[9],
        progression="" if f[10] == "-" else f[10])
    av = [] if len(f) < 12 or f[11] == "-" else f[11].split(",")
    c = eng.generate(p, avoid_hooks=av)
    print(f"{c.progression_name} {c.hook.id} {c.plan[0]['form']} {c.plan[0]['treatment']} {c.score['total']:.4f} {c.candidate} |" +
          "".join(f" {n.tick}:{n.dur}:{n.midi}:{n.vel}:{n.func}" for n in c.notes))
