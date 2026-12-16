import sys
import os; sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "prototipo"))
from zaytoven import ZaytovenParameters
from zaytoven.session import CallResponseComposer
def dump(tag, c):
    form = " ".join(sl["role"] for sl in c.plan) if c.plan and "role" in c.plan[0] else "CALL + RESPUESTA"
    print(f"{tag} {form} {c.score['total']:.4f} |" + "".join(f" {n.tick}:{n.dur}:{n.midi}:{n.vel}" for n in c.notes))
for line in sys.stdin:
    f = line.split()
    if len(f) < 11: continue
    p = ZaytovenParameters(seed=int(f[0]), hook=float(f[1]), bounce=float(f[2]), density=float(f[3]), variation=float(f[4]),
        tension=float(f[5]), chordMovement=float(f[6]), rootNote=int(f[7]), harmonyLevel=f[8])
    k, bars = int(f[9]), int(f[10])
    s = CallResponseComposer(p); s.new_call(); s.lock("call")
    opts = s.propose_responses(10)
    print("OPTS" + "".join(f" {o.mode}:{o.score['total']:.4f}" for o in opts))
    for o in opts: dump("PAIR", s.pair(o.motif))
    s.choose_response(k % len(opts))
    dump("DEV", s.develop(bars))
    s.regenerate("development")
    dump("DEV2", s.develop(bars))
    s.unlock("response"); s.regenerate("response")
    dump("DEV3", s.develop(bars))
    a = CallResponseComposer(p)
    dump("AUTO", a.auto(bars))
