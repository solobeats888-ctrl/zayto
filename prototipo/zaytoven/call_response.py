"""CALL & RESPONSE ENGINE.

La melodía es una conversación entre cinco roles:
  CALL         presenta el motivo (sale de la biblioteca, como el hook de antes)
  RESPONSE     contesta al CALL, después de analizarlo
  PAUSE        silencios intencionales: viven adentro de las respuestas y los
               desarrollos, no como compases vacíos
  DEVELOPMENT  transforma el material del CALL (y a veces de la RESPONSE)
  RESOLUTION   cierra la frase

Todo trabaja en grados, igual que la biblioteca de motivos, y se renderiza con
el mismo pipeline del motor (adaptación a acordes, choques, registro,
validador). No es un motor paralelo: es otra forma de armar el plan.
"""
from dataclasses import dataclass, field
import random
from typing import List, Optional

from .theory import TICKS_PER_BAR, TICKS_PER_BEAT, is_strong, is_exposed
from .motif_library import Motif, MotifNote

CHORD_REL = {0, 2, 4}          # notas del acorde relativas a su raíz (mod 7)
STABLE_REL = {0, 1, 2, 4}      # + la 9na: color del m(add9), puede quedar apoyada
OPEN_REL = {1, 4, 6, 3}        # finales "abiertos": 9na, 5ta, 7ma, 4ta

MODES = ["ECHO", "ANSWER_UP", "ANSWER_DOWN", "RHYTHMIC_FLIP", "MELODIC_VARIATION",
         "GOSPEL_FILL", "SPARSE_ANSWER", "TENSION_RELEASE", "QUESTION_QUESTION"]

MODE_LABEL = {
    "ECHO": "eco", "ANSWER_UP": "responde arriba", "ANSWER_DOWN": "responde abajo",
    "RHYTHMIC_FLIP": "mismo dibujo, otro ritmo", "MELODIC_VARIATION": "mismo ritmo, otro dibujo",
    "GOSPEL_FILL": "relleno gospel", "SPARSE_ANSWER": "pocas notas y silencio",
    "TENSION_RELEASE": "tensión y resolución", "QUESTION_QUESTION": "pregunta abierta",
}

DEV_TECHNIQUES = ["Transposition", "Augmentation", "Diminution", "Inversion",
                  "Fragmentation", "OctaveDisplacement", "Extension", "RhythmicVariation"]


# ============================================================================
# Análisis del CALL
# ============================================================================
@dataclass
class CallAnalysis:
    length: int
    onsets: List[int]
    durs: List[int]
    degs: List[int]
    contour: List[int]
    intervals: List[int]
    density: float                 # ataques por compás
    lo: int
    hi: int
    peak_idx: int
    important: List[int]           # índices: primera, pico, más larga, última
    end_deg: int
    end_open: bool                 # termina en pregunta (no en nota de reposo)
    accents: List[int]             # ataques en tiempo fuerte
    starts_on_one: bool
    tension: float                 # proporción de notas expuestas fuera del acorde
    family: str


def rel(d: int) -> int:
    return d % 7


def is_chord_rel(d: int) -> bool:
    return rel(d) in CHORD_REL


def snap_chord(d: int, direction: int = 0) -> int:
    """Nota del acorde más cercana (en grados relativos a la raíz)."""
    if is_chord_rel(d):
        return d
    order = [direction, -direction] if direction else [-1, 1]
    for step in (1, 2):
        for s in order:
            if s and is_chord_rel(d + s * step):
                return d + s * step
    return d


def analyze_call(call: Motif) -> CallAnalysis:
    ns = sorted(call.notes, key=lambda n: n.start)
    degs = [n.deg for n in ns]
    on = [n.start for n in ns]
    du = [n.dur for n in ns]
    contour = [(b > a) - (b < a) for a, b in zip(degs, degs[1:])]
    peak = max(range(len(degs)), key=lambda i: (degs[i], -i))
    longest = max(range(len(du)), key=lambda i: du[i])
    important = {0, peak, longest, len(ns) - 1}
    # la nota a la que se llega con el salto más grande también es "de identidad"
    if len(degs) > 2:
        leap = max(range(1, len(degs)), key=lambda i: abs(degs[i] - degs[i - 1]))
        important.add(leap)
    # que las notas importantes no sean solo raíz y octava: sumar la de color más clara
    while len({rel(degs[i]) for i in important}) < 3 and len(important) < len(degs):
        rest = [i for i in range(len(degs)) if i not in important]
        important.add(max(rest, key=lambda i: (rel(degs[i]) not in {rel(degs[j]) for j in important}, du[i])))
    important = sorted(important)
    exposed = [n for n in ns if is_exposed(n.start, n.dur)]
    tension = sum(1 for n in exposed if not is_chord_rel(n.deg)) / max(len(exposed), 1)
    return CallAnalysis(
        length=call.length, onsets=on, durs=du, degs=degs, contour=contour,
        intervals=[b - a for a, b in zip(degs, degs[1:])],
        density=len(ns) / max(call.length / TICKS_PER_BAR, 0.5),
        lo=min(degs), hi=max(degs), peak_idx=peak, important=important,
        end_deg=degs[-1], end_open=rel(degs[-1]) != 0,
        accents=[o for o in on if is_strong(o)], starts_on_one=on[0] == 0,
        tension=tension, family=call.family)


# ============================================================================
# Modos de respuesta
# ============================================================================
def _n(start, dur, deg, tag="resp", vel=0.78, alt=0):
    return MotifNote(start, dur, deg, vel, tag, alt)


def _fit(notes, length):
    """Ordena, recorta superposiciones y que nada pase del final."""
    notes = sorted(notes, key=lambda n: n.start)
    out = []
    for n in notes:
        if out and n.start <= out[-1].start:
            continue
        if out and out[-1].start + out[-1].dur > n.start:
            out[-1].dur = max(2, n.start - out[-1].start)
        if n.start >= length:
            break
        n.dur = max(2, min(n.dur, length - n.start))
        out.append(n)
    return out


def _snap_exposed(notes):
    for i, n in enumerate(notes):
        if "tension" in n.tag or n.alt:
            continue
        if is_exposed(n.start, n.dur) and rel(n.deg) not in STABLE_REL:
            nxt = notes[i + 1].deg if i + 1 < len(notes) else n.deg
            n.deg = snap_chord(n.deg, 1 if nxt > n.deg else -1)
    return notes


def _chrom_below(target: MotifNote, ticks=3):
    """Aproximación cromática desde medio tono abajo, en tiempo débil."""
    return _n(target.start - ticks, ticks, target.deg, "chrom", 0.6, alt=-1)


def _end_on(notes, choices, rng):
    last = notes[-1]
    opts = [c for c in choices if c != rel(last.deg)] or list(choices)
    c = rng.choice(opts)
    base = last.deg - rel(last.deg)
    cand = [base + c - 7, base + c, base + c + 7]
    last.deg = min(cand, key=lambda d: abs(d - last.deg))
    return notes


def mode_echo(c: CallAnalysis, rng, t):
    """Repite el motivo con cambios sutiles: otro final y, a veces, una nota menos."""
    ns = [_n(o, d, g) for o, d, g in zip(c.onsets, c.durs, c.degs)]
    inner = [i for i in range(1, len(ns) - 1) if i not in c.important]
    if inner and rng.random() < 0.6:
        drop = rng.choice(inner)
        ns[drop - 1].dur += ns[drop].dur
        del ns[drop]
    # si el call pregunta, el eco contesta (y al revés)
    _end_on(ns, [0, 2] if c.end_open else [4, 1], rng)
    if rng.random() < 0.4 and ns[-1].start % TICKS_PER_BEAT == 0 and ns[-1].start >= 6:
        ns[-1].start -= 3            # el final se anticipa una semicorchea
        ns[-1].dur += 3
    return ns


def _answer_shift(c: CallAnalysis, rng, shift_opts, end_choices):
    k = rng.choice(shift_opts)
    # se responde con la segunda mitad del call (o el call entero si es corto)
    half = c.length // 2
    idx = [i for i, o in enumerate(c.onsets) if o >= half] if len(c.onsets) >= 5 else list(range(len(c.onsets)))
    if len(idx) < 2:
        idx = list(range(len(c.onsets)))
    first = c.onsets[idx[0]]
    start = rng.choice([0, 3, 6]) if first >= half else c.onsets[idx[0]]
    ns = []
    for i in idx:
        o = c.onsets[i] - first + start
        ns.append(_n(o, c.durs[i], c.degs[i] + k))
    # si sobra lugar, la respuesta se estira a la mitad del compás: repite su arranque
    if ns[-1].start + ns[-1].dur < c.length - 12 and len(ns) >= 2:
        off = c.length // 2
        ns += [_n(n.start + off, n.dur, n.deg + (1 if rng.random() < 0.5 else -1)) for n in ns
               if n.start + off < c.length]
    ns = _fit(ns, c.length)
    _snap_exposed(ns)
    return _end_on(ns, end_choices, rng)


def mode_answer_up(c, rng, t):
    return _answer_shift(c, rng, [2, 4, 7], [2, 4])


def mode_answer_down(c, rng, t):
    return _answer_shift(c, rng, [-2, -3, -5], [0, 2, 4])


def mode_rhythmic_flip(c: CallAnalysis, rng, t):
    """Conserva las notas importantes (en orden) y les cambia el ritmo."""
    degs = [c.degs[i] for i in c.important]
    if len(degs) < 3:
        degs = c.degs[:]
    style = rng.choice(["desplazado", "tresillo_332", "largo_corto"])
    L = c.length
    if style == "desplazado":
        # todo entra una semicorchea tarde: el tiempo 1 queda en silencio
        step = max(6, (L - 6) // len(degs))
        onsets = [3 + i * step for i in range(len(degs))]
    elif style == "tresillo_332":
        grid = [0, 9, 18, 24, 33, 42]
        onsets = grid[:len(degs)] if len(degs) <= 6 else grid
        degs = degs[:len(onsets)]
    else:
        onsets = []
        pos = 0
        for i in range(len(degs)):
            onsets.append(pos)
            pos += 9 if i % 2 == 0 else 3
    ns = []
    for i, (o, g) in enumerate(zip(onsets, degs)):
        nxt = onsets[i + 1] if i + 1 < len(onsets) else L
        if o >= L:
            break
        ns.append(_n(o, max(2, nxt - o), g))
    ns = _fit(ns, L)
    _snap_exposed(ns)
    return ns


def mode_melodic_variation(c: CallAnalysis, rng, t):
    """Mismo ritmo, contorno espejado: el oído reconoce el ritmo y escucha otra frase."""
    d0 = c.degs[0] + rng.choice([0, 2, -2])
    ns = [_n(o, d, 2 * d0 - g) for o, d, g in zip(c.onsets, c.durs, c.degs)]
    lo = min(n.deg for n in ns)
    if lo < c.lo - 4:
        for n in ns:
            n.deg += 7
    _snap_exposed(ns)
    return _end_on(ns, [0, 2, 4], rng)


def mode_gospel_fill(c: CallAnalysis, rng, t):
    """Silencio en el 1, una vuelta (bordadura superior, nota, bordadura inferior
    cromática si TENSION lo permite, nota) y una corrida corta hacia arriba."""
    L = c.length
    T = snap_chord(c.end_deg if rng.random() < 0.5 else c.degs[c.peak_idx] - 2)
    s = rng.choice([12, 18]) if L >= 48 else 3
    ns = [_n(s, 3, T + 1, "grace", 0.62), _n(s + 3, 3, T, "resp", 0.7)]
    if t >= 0.5:
        ns.append(_n(s + 6, 3, T, "chrom", 0.6, alt=-1))     # medio tono abajo, cromático
    else:
        ns.append(_n(s + 6, 3, T - 1, "grace", 0.6))         # bordadura diatónica
    ns.append(_n(s + 9, 6, T))
    pos = s + 15
    run = [T + 2, T + 4, T + 7] if rng.random() < 0.6 else [T - 1, T - 3, T - 5]
    step = 4 if c.family == "triplet" else 3
    for g in run:
        if pos + step > L:
            break
        ns.append(_n(pos, step, g, "run", 0.68))
        pos += step
    if pos < L:
        ns[-1].dur = L - ns[-1].start
    ns = _fit(ns, L)
    ns[-1].deg = snap_chord(ns[-1].deg)
    return ns


def mode_sparse(c: CallAnalysis, rng, t):
    """Dos o tres notas importantes del call, largas, con silencio alrededor (PAUSE)."""
    pick = [c.degs[i] for i in c.important][-3:]
    if rng.random() < 0.5 and len(pick) == 3:
        pick = pick[1:]
    starts = rng.choice([[6, 24, 36], [12, 30], [3, 18, 33], [9, 24]])
    ns = []
    for i, g in enumerate(pick[:len(starts)]):
        st = starts[i]
        nxt = starts[i + 1] if i + 1 < len(starts) else c.length
        ns.append(_n(st, max(3, min(12, nxt - st - 3)), g, "resp", 0.74))
    ns = _fit(ns, c.length)
    _snap_exposed(ns)
    return ns


def mode_tension_release(c: CallAnalysis, rng, t):
    """Arranca con un fragmento del call, se apoya en una tensión en tiempo fuerte
    (9na o 4ta suspendida) y resuelve por grado conjunto a una nota del acorde."""
    ns = [_n(o, d, g) for o, d, g in zip(c.onsets[:2], c.durs[:2], c.degs[:2]) if o < 12]
    beat = rng.choice([12, 24])
    base = 0 if c.end_deg < 4 else 7
    tension, resolve = rng.choice([(base + 3, base + 2), (base + 1, base + 0), (base + 5, base + 4)])
    for n in ns:
        n.dur = min(n.dur, beat - 3 - n.start) if n.start < beat - 3 else n.dur
    ns = [n for n in ns if n.start < beat - 3 and n.dur > 0]
    ten = _n(beat, 9, tension, "tension", 0.86)
    if t >= 0.55:
        ns.append(_chrom_below(ten))            # se llega a la tensión por cromatismo
    ns += [ten, _n(beat + 9, 9, resolve, "resolve", 0.72)]
    if beat + 18 < c.length - 3:
        ns.append(_n(beat + 21, c.length - beat - 21, resolve + rng.choice([2, -3]), "resp", 0.66))
    return _fit(ns, c.length)


def mode_question(c: CallAnalysis, rng, t):
    """Respuesta que no cierra: termina en 5ta, 9na o 7ma y en contratiempo, para
    que la conversación pida seguir."""
    half = c.length // 2
    ns = [_n(o, d, g) for o, d, g in zip(c.onsets, c.durs, c.degs) if o < half]
    if not ns:
        ns = [_n(c.onsets[0], c.durs[0], c.degs[0])]
    last = ns[-1]
    last.dur = min(last.dur, half - last.start) if last.start < half else last.dur
    up = rng.random() < 0.5
    cur = last.deg
    pos = half
    for _ in range(rng.choice([2, 3])):
        cur += 1 if up else -1
        ns.append(_n(pos, 3, cur, "resp", 0.7))
        pos += 3 if rng.random() < 0.6 else 6
    end = snap_chord(cur)
    end = end - rel(end) + rng.choice([4, 1, 6]) if rng.random() < 0.8 else end
    end_start = min(c.length - 6, pos + (3 if pos % 6 == 0 else 0))
    if end_start % 6 == 0:
        end_start += 3                          # final en contratiempo
    ns.append(_n(end_start, c.length - end_start, end, "open", 0.76))
    ns = _fit(ns, c.length)
    _snap_exposed(ns[:-1])
    return ns


MODE_FUNCS = {
    "ECHO": mode_echo, "ANSWER_UP": mode_answer_up, "ANSWER_DOWN": mode_answer_down,
    "RHYTHMIC_FLIP": mode_rhythmic_flip, "MELODIC_VARIATION": mode_melodic_variation,
    "GOSPEL_FILL": mode_gospel_fill, "SPARSE_ANSWER": mode_sparse,
    "TENSION_RELEASE": mode_tension_release, "QUESTION_QUESTION": mode_question,
}
QUESTION_MODES = {"QUESTION_QUESTION"}
REL_BAND = {"ECHO": (0.45, 0.8), "GOSPEL_FILL": (0.08, 0.45), "SPARSE_ANSWER": (0.1, 0.5),
            "TENSION_RELEASE": (0.1, 0.5), "RHYTHMIC_FLIP": (0.15, 0.55)}


# ============================================================================
# Puntuación de una respuesta contra su CALL
# ============================================================================
def _jacc(a, b):
    a, b = set(a), set(b)
    return len(a & b) / max(len(a | b), 1)


def _iv_sim(a, b):
    if not a or not b:
        return 0.0
    n = min(len(a), len(b))
    same = sum(1 for x, y in zip(a[:n], b[:n]) if x == y)
    near = sum(1 for x, y in zip(a[:n], b[:n]) if x != y and abs(x - y) <= 1)
    return (same + 0.5 * near) / max(len(a), len(b))


def relation(c: CallAnalysis, notes) -> float:
    on = [n.start for n in notes]
    iv = [b.deg - a.deg for a, b in zip(notes, notes[1:])]
    return 0.5 * _jacc(c.onsets, on) + 0.5 * _iv_sim(c.intervals, iv)


def mode_weights(p):
    """Qué modos pesan más según las perillas. El azar queda subordinado a esto."""
    h, b, d, v, t = (p.hook / 100, p.bounce / 100, p.density / 100, p.variation / 100, p.tension / 100)
    return {
        "ECHO": 0.45 + 0.35 * h - 0.3 * v,   # el eco existe, pero no debe ganar siempre
        "ANSWER_UP": 0.8,
        "ANSWER_DOWN": 0.8,
        "RHYTHMIC_FLIP": 0.5 + 0.7 * b,
        "MELODIC_VARIATION": 0.5 + 0.6 * v,
        "GOSPEL_FILL": 0.4 + 0.5 * t + 0.3 * d,
        "SPARSE_ANSWER": 0.4 + 0.8 * (1 - d),
        "TENSION_RELEASE": 0.2 + 1.0 * t,
        "QUESTION_QUESTION": 0.7,
    }


def score_response(c: CallAnalysis, notes, mode, weights) -> dict:
    r = relation(c, notes)
    # relacionada pero no copia. Cada modo tiene su zona: un eco se parece más,
    # un relleno o una respuesta escasa se parecen menos a propósito
    lo_b, hi_b = REL_BAND.get(mode, (0.25, 0.7))
    rel_s = 1.0 if lo_b <= r <= hi_b else max(0.0, 1 - (lo_b - r) * 3 if r < lo_b else 1 - (r - hi_b) * 3)
    exposed = [n for n in notes if is_exposed(n.start, n.dur) and "tension" not in n.tag and not n.alt]
    harm = sum(1 for n in exposed if rel(n.deg) in STABLE_REL) / max(len(exposed), 1)
    end_open = rel(notes[-1].deg) != 0
    if mode in QUESTION_MODES:
        end_s = 1.0 if end_open else 0.3
    else:
        end_s = 1.0 if rel(notes[-1].deg) in STABLE_REL else 0.5
        if not end_open and not c.end_open:
            end_s -= 0.3              # call y respuesta cerrando igual: poca conversación
    lo, hi = min(n.deg for n in notes), max(n.deg for n in notes)
    reg_s = 1.0 if lo >= c.lo - 6 and hi <= c.hi + 7 else 0.6
    # tensiones y cromatismos tienen que resolver por grado conjunto
    ok_res = 1.0
    for i, n in enumerate(notes):
        if ("tension" in n.tag or n.alt) and i + 1 < len(notes):
            if abs(notes[i + 1].deg - n.deg) > 1:
                ok_res = 0.0
    pcs = {rel(n.deg) for n in notes}
    color = 1.0 if len(pcs) >= 3 else (0.6 if len(pcs) == 2 else 0.2)
    total = (0.25 * rel_s + 0.05 * color + 0.20 * harm + 0.15 * end_s + 0.10 * reg_s + 0.10 * ok_res
             + 0.15 * min(1.0, weights[mode] / 1.2))
    return {"relation": round(r, 3), "total": round(total, 4)}


@dataclass
class ResponseOption:
    mode: str
    motif: Motif
    score: dict
    seed: int

    @property
    def label(self):
        return MODE_LABEL[self.mode]


def to_call_space(call: Motif, resp_root_shift: int) -> Motif:
    """Las respuestas se escriben relativas al acorde del compás donde suenan
    (modo shift). Si el CALL es 'hold' (anclado a la tónica), se traduce."""
    m = call.copy()
    if call.mode == "hold":
        for n in m.notes:
            n.deg -= resp_root_shift
        m.mode = "shift"
    return m


def make_response(call: Motif, mode: str, p, seed: int, resp_root_shift: int = 0) -> Motif:
    rng = random.Random(seed)
    cm = to_call_space(call, resp_root_shift)
    c = analyze_call(cm)
    notes = MODE_FUNCS[mode](c, rng, p.tension / 100)
    # asimetría: a veces la respuesta entra antes (anticipación desde el compás del CALL)
    if notes and notes[0].start == 0 and rng.random() < 0.15 + 0.3 * p.bounce / 100:
        notes[0].start = -3
        notes[0].dur += 3
    m = Motif(f"R_{mode}_{seed}", "RESPONSE", call.family, "shift", call.length, notes)
    return m


def propose_responses(call: Motif, p, n: int = 10, seed: int = 0, resp_root_shift: int = 0,
                      exclude_fingerprints=()) -> List[ResponseOption]:
    """Genera respuestas en los 9 modos (3 intentos por modo), las puntúa contra
    el CALL y devuelve las n mejores sin repetidas, priorizando variedad de modos."""
    weights = mode_weights(p)
    c = analyze_call(to_call_space(call, resp_root_shift))
    call_fp = tuple((o, g) for o, g in zip(c.onsets, c.degs))
    per_mode = {}
    seen = set(exclude_fingerprints) | {call_fp}
    for mi, mode in enumerate(MODES):
        opts = []
        for k in range(3):
            sd = seed * 7919 + mi * 101 + k
            m = make_response(call, mode, p, sd, resp_root_shift)
            fp = tuple((x.start, x.deg, x.alt) for x in m.notes)
            if fp in seen or len(m.notes) < 2:
                continue
            seen.add(fp)
            opts.append(ResponseOption(mode, m, score_response(c, m.notes, mode, weights), sd))
        opts.sort(key=lambda o: -o.score["total"])
        per_mode[mode] = opts
    firsts = sorted([o[0] for o in per_mode.values() if o], key=lambda o: -o.score["total"])
    seconds = sorted([x for o in per_mode.values() for x in o[1:2]], key=lambda o: -o.score["total"])
    chosen = (firsts + seconds)[:n]
    chosen.sort(key=lambda o: -o.score["total"])
    return chosen


# ============================================================================
# DEVELOPMENT y RESOLUTION
# ============================================================================
def develop(call: Motif, response: Optional[Motif], technique: str, rng) -> Motif:
    """Transforma el CALL sin perder su identidad (ritmo o intervalos sobreviven)."""
    ns = [n.clone() for n in sorted(call.notes, key=lambda n: n.start)]
    L = call.length
    for n in ns:
        n.tag = "dev"
    if technique == "Transposition":
        k = rng.choice([1, -1, 2, -2])
        for n in ns:
            n.deg += k
    elif technique == "Augmentation":
        # la primera mitad, al doble de duración: la frase "respira"
        ns = [MotifNote(n.start * 2, n.dur * 2, n.deg, n.vel, "dev", n.alt) for n in ns if n.start * 2 < L]
    elif technique == "Diminution":
        frag = [MotifNote(n.start // 2, max(2, n.dur // 2), n.deg, n.vel, "dev", n.alt) for n in ns]
        second = [MotifNote(n.start + L // 2, n.dur, n.deg + rng.choice([1, 2, -1]), n.vel, "dev", n.alt)
                  for n in frag]
        ns = frag + second
    elif technique == "Inversion":
        d0 = ns[0].deg
        for n in ns:
            n.deg = 2 * d0 - n.deg
        if min(n.deg for n in ns) < -5:
            for n in ns:
                n.deg += 7
    elif technique == "Fragmentation":
        # las primeras 2-3 notas, en secuencia que sube o baja (motor de desarrollo clásico)
        k = 3 if len(ns) >= 4 else 2
        frag = ns[:k]
        span = frag[-1].start + frag[-1].dur - frag[0].start
        span = max(span, 12) if span <= 24 else 24
        step = rng.choice([1, -1, 2])
        ns = []
        for r in range(L // span):
            for f in frag:
                st = f.start - frag[0].start + r * span
                if st < L:
                    ns.append(MotifNote(st, min(f.dur, span), f.deg + r * step, f.vel, "dev", f.alt))
    elif technique == "OctaveDisplacement":
        for i, n in enumerate(ns):
            if i % 2 == 1 and "core" not in n.tag:
                n.deg += 7
    elif technique == "Extension":
        # mitad del call + continúa su contorno por grados conjuntos
        half = [n for n in ns if n.start < L // 2]
        if len(half) >= 2:
            direction = 1 if half[-1].deg >= half[0].deg else -1
            pos = L // 2
            cur = half[-1].deg
            ext = []
            while pos < L - 6:
                cur += direction
                ext.append(MotifNote(pos, 6, cur, 0.74, "dev"))
                pos += 6
            ext.append(MotifNote(pos, L - pos, snap_chord(cur + direction), 0.8, "dev"))
            ns = half + ext
    elif technique == "RhythmicVariation":
        for n in ns[1:]:
            if rng.random() < 0.5 and n.start + 3 < L and not is_strong(n.start):
                n.start += 3
    ns = _fit(ns, L)
    _snap_exposed(ns)
    m = Motif(f"D_{technique}", "DEVELOPMENT", call.family, call.mode, L, ns)
    return m


def resolution(response: Motif, call: Motif, p, rng, chord_root: int = 0) -> Motif:
    """Cierre: arranca con el ritmo de la respuesta y cae a la tónica en tiempo
    fuerte. Con TENSION alta llega por la sensible (7° grado elevado)."""
    L = call.length
    land = rng.choice([24, 36]) if L >= 48 else L // 2
    head = [n.clone() for n in response.notes if 0 <= n.start < land - 6]
    # una aproximación cuyo destino quedó afuera del recorte se descarta
    while head and (head[-1].alt or "tension" in head[-1].tag):
        head.pop()
    for n in head:
        n.tag = n.tag + "|res"
        n.dur = min(n.dur, land - 6 - n.start) if n.start + n.dur > land - 6 else n.dur
    head = [n for n in head if n.dur > 0]
    t = p.tension / 100
    if t >= 0.5 and (int(chord_root) % 7 in (0, 5) or getattr(chord_root, 'quality', '') == '7'):
        # sensible (solo sobre i o VI: sobre VII o iv la sensible choca con el acorde): el VII grado sube medio tono y resuelve a la tónica
        pre = [MotifNote(land - 6, 3, 1, 0.72, "res@hold"),
               MotifNote(land - 3, 3, -1, 0.7, "res@hold|chrom", alt=1)]
    else:
        pre = [MotifNote(land - 6, 3, 2, 0.72, "res@hold"), MotifNote(land - 3, 3, 1, 0.7, "res@hold")]
    final = MotifNote(land, L - land, 0, 0.9, "res@hold|core")
    ns = _fit(head + pre + [final], L)
    return Motif("Z_resolution", "RESOLUTION", call.family, "shift", L, ns)
