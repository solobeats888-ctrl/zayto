"""ZaytovenCompositionEngine — Fase 1 (solo LEAD) + Fase 1 del brief "modo ZAYTOVEN":
escala por acorde, jerarquía de notas, motivo con memoria y forma AAAB.

Flujo (sección 4 del brief):
  progresión -> groove -> motivo principal -> desarrollo A A' en 8 compases
  -> respuestas y variaciones -> adaptación a los acordes -> validar -> MIDI

La unidad es el motivo. Ninguna nota se elige sola: cada nota pertenece a una
aparición del hook (o de una respuesta/final) y hereda su ritmo y contorno.
"""
from dataclasses import dataclass, field, asdict
import math
import random
from typing import List, Optional

from .theory import (TICKS_PER_BAR, is_exposed, TICKS_PER_BEAT, CHORD_SYMBOL, is_strong,
                     semitone_clash, degree_to_semitones, chord_tone_degrees, Chord, deg_semi,
                     is_anchor)
from .context import MusicalContext, MotifMemory
from .motif_library import LIBRARY, Motif, MotifNote, by_function
from .groove import GrooveEngine, GrooveProfile, _interp
from . import transforms as T
from .validator import MusicalValidator


@dataclass
class ZaytovenParameters:
    hook: float = 80.0
    bounce: float = 65.0
    density: float = 45.0
    variation: float = 25.0
    registerAmount: float = 55.0
    tension: float = 30.0        # fase 3
    chordMovement: float = 35.0  # fase 3 (acá solo elige la progresión guía)
    humanize: float = 20.0       # fase 4
    rootNote: int = 2            # 0=C ... 2=D
    bars: int = 8
    bpm: int = 145
    seed: int = 427
    harmonyLevel: str = "GOSPEL"   # FOUNDATION | GOSPEL | ADVANCED
    progression: str = ""          # nombre de PROGRESSIONS para forzarla ("" = la elige el motor)
    form: str = ""                 # AAAB | AABA | ABAB | clasico ("" = la elige el motor)


@dataclass
class LeadNote:
    tick: int          # absoluto, 48 por compás
    dur: int
    deg: int           # grado absoluto desde la tónica (ya adaptado)
    vel: int
    midi: int = 0
    tag: str = ""
    bar: int = 0       # compás armónico al que pertenece (las anacrusas miran al siguiente)
    inst: int = 0      # índice de aparición
    alt: int = 0       # alteración cromática (semitonos)
    func: str = ""     # anchor | passing | tension | chromatic | ornament


@dataclass
class Composition:
    params: ZaytovenParameters
    progression_name: str
    chords: List[int]              # raíz (grado) por compás
    hook: Motif                    # el hook ya moldeado (DENSITY/BOUNCE): objeto independiente
    secondary: Optional[Motif]
    plan: List[dict]
    notes: List[LeadNote]
    score: dict = field(default_factory=dict)
    candidate: int = 0
    ctx: Optional[MusicalContext] = None


# ----------------------------------------------------------------------------
def _p(*chs):
    return [Chord(r, q) for r, q in chs]


# FOUNDATION: loops de dos acordes (tríadas), los de la Fase 1 original
# GOSPEL: progresiones del brief (séptimas, V7 con sensible)
PROGRESSIONS = {
    "i-iv":       _p((0, "m"), (0, "m"), (3, "m"), (3, "m")),
    "i-iv alt":   _p((0, "m"), (3, "m"), (0, "m"), (3, "m")),
    "i-VII":      _p((0, "m"), (0, "m"), (6, ""), (6, "")),
    "i-VII alt":  _p((0, "m"), (6, ""), (0, "m"), (6, "")),
    "i-VI":       _p((0, "m"), (0, "m"), (5, ""), (5, "")),
    "i-VI alt":   _p((0, "m"), (5, ""), (0, "m"), (5, "")),
    "i-iv-VII-i": _p((0, "m"), (3, "m"), (6, ""), (0, "m")),
    "i-VI-iv-i":  _p((0, "m"), (5, ""), (3, "m"), (0, "m")),
    # brief modo ZAYTOVEN (ejemplos en La menor: Am7 Fmaj7 G Dm7 E7)
    "i7-VImaj7-VII-i7": _p((0, "m7"), (5, "maj7"), (6, ""), (0, "m7")),     # loop oscuro clásico
    "i7-iv7-V7-i7":     _p((0, "m7"), (3, "m7"), (4, "7"), (0, "m7")),      # cadencia de iglesia
    "i7-VImaj7-iv7-V7": _p((0, "m7"), (5, "maj7"), (3, "m7"), (4, "7")),    # hook con tensión al final
    "i-VII-VI-V7":      _p((0, "m"), (6, ""), (5, ""), (4, "7")),           # bajada dramática
    "VImaj7-VII-i7-i7": _p((5, "maj7"), (6, ""), (0, "m7"), (0, "m7")),     # VI-VII-i
}
FOUNDATION_POOLS = {
    20: ["i-iv", "i-VII", "i-VI"],
    40: ["i-iv", "i-VII", "i-VI", "i-iv alt", "i-VII alt", "i-VI alt"],
    60: ["i-iv alt", "i-VII alt", "i-VI alt", "i-iv-VII-i", "i-VI-iv-i"],
    100: ["i-iv-VII-i", "i-VI-iv-i"],
}
GOSPEL_POOLS = {
    20: ["i7-VImaj7-VII-i7", "VImaj7-VII-i7-i7", "i-VI", "i-VII"],
    40: ["i7-VImaj7-VII-i7", "VImaj7-VII-i7-i7", "i7-iv7-V7-i7", "i7-VImaj7-iv7-V7"],
    60: ["i7-iv7-V7-i7", "i7-VImaj7-iv7-V7", "i-VII-VI-V7", "i7-VImaj7-VII-i7"],
    100: ["i7-VImaj7-iv7-V7", "i-VII-VI-V7", "i7-iv7-V7-i7"],
}


def pick_progression(chord_movement: float, rng: random.Random, level: str = "FOUNDATION",
                     forced: str = ""):
    """CHORD MOVEMENT bajo = pocos cambios; alto = cuatro acordes con V7.
    El nivel armónico decide de qué familia salen (FOUNDATION o GOSPEL)."""
    if forced:
        return forced, PROGRESSIONS[forced]
    pools = GOSPEL_POOLS if level in ("GOSPEL", "ADVANCED") else FOUNDATION_POOLS
    for lim in sorted(pools):
        if chord_movement <= lim:
            pool = pools[lim]
            break
    name = rng.choice(pool)
    return name, PROGRESSIONS[name]


def chord_shift(root: int) -> int:
    """Transporte de un motivo 'shift' sobre un acorde: elegimos la versión más
    cercana (iv sube una 4ta, VII baja un paso, VI baja dos pasos)."""
    root = int(root)
    up, down = root, root - 7
    return up if abs(up) <= abs(down) else down


# ----------------------------------------------------------------------------
class ZaytovenCompositionEngine:
    CANDIDATES = 8

    def __init__(self):
        self.groove = GrooveEngine()
        self.validator = MusicalValidator()

    # ======================= selección de motivos ===========================
    def target_attacks(self, density: float) -> float:
        return _interp(density, [(0, 2.5), (25, 3.5), (50, 5.0), (75, 7.0), (100, 10.0)])

    def motif_score(self, m: Motif, prof: GrooveProfile, target: float, chords) -> dict:
        # R: ritmo (familia + duración mínima) y cercanía a la densidad pedida
        dens_fit = math.exp(-abs(m.attacks_per_bar - target) / 3.0)
        R = self.groove.rhythm_score(m, prof) * (0.25 + 0.75 * dens_fit)
        # C: contorno. Un hook memorable tiene un ámbito acotado (3ra a 10ma),
        # al menos un cambio de dirección y no demasiadas notas iguales seguidas.
        c = m.contour
        turns = sum(1 for a, b in zip(c, c[1:]) if a and b and a != b)
        flats = c.count(0) / max(len(c), 1)
        C = (1.0 if 2 <= m.span <= 9 else 0.6) * (1.0 if turns >= 1 else 0.7) * (1.0 - 0.4 * max(flats - 0.4, 0))
        # H: notas fuertes sobre notas del acorde, en todos los acordes de la progresión
        H = self._harmonic_fit(m, chords)
        # S: estilo curado + los rasgos que gustaron en la prueba A/B (EJ17, EJ20, EJ02):
        # notas repetidas, bordaduras (x, x±1, x) y entradas con anacrusa
        d = [n.deg for n in sorted(m.notes, key=lambda n: n.start)]
        repeated = any(a == b for a, b in zip(d, d[1:]))
        neighbor = any(a == c and abs(b - a) == 1 for a, b, c in zip(d, d[1:], d[2:]))
        S = min(1.0, m.style * 0.8 + (0.15 if repeated else 0) + (0.1 if neighbor else 0)
                + (0.05 if m.notes[0].start < 0 else 0))
        total = 0.35 * R + 0.20 * C + 0.25 * H + 0.20 * S
        return {"R": R, "C": C, "H": H, "S": S, "total": total}

    def _harmonic_fit(self, m: Motif, chords) -> float:
        strong = [n for n in m.notes if is_exposed(n.start, n.dur)]
        if not strong:
            return 0.7
        ok = 0
        tot = 0
        for r in set(chords):
            base = chord_shift(r) if m.mode == "shift" else 0
            for n in strong:
                tot += 1
                ok += 0 if semitone_clash(base + n.deg, r) else 1
        return ok / tot

    @staticmethod
    def hook_shape_ok(m: Motif) -> bool:
        """Brief modo ZAYTOVEN: motivo de 3 a 5 notas distintas y ámbito de una
        sexta como máximo (9 semitonos). Lo que se tararea no salta por todos lados."""
        semis = [degree_to_semitones(n.deg) for n in m.notes]
        return max(semis) - min(semis) <= 9 and 3 <= len(set(semis)) <= 5

    def select(self, pool, prof, target, chords, rng, k=12, prefer_family=None, exclude=(),
               memory: Optional[MotifMemory] = None, hook_rules=False):
        scored = []
        for m in pool:
            if m.id in exclude:
                continue
            if hook_rules and not self.hook_shape_ok(m):
                continue
            s = self.motif_score(m, prof, target, chords)["total"]
            if prefer_family and m.family == prefer_family:
                s += 0.15  # identidad rítmica: respuestas de la misma familia
            if hook_rules and (m.notes[0].start != 0):
                s += 0.08  # no arrancar siempre en el 1
            if memory is not None:
                # un motivo B tiene que contrastar con A sin ser otra canción
                sim = memory.similarity(m.notes)
                s += 0.10 if 0.15 <= sim <= 0.6 else (-0.15 if sim > 0.75 else 0.0)
            scored.append((s, m))
        scored.sort(key=lambda x: -x[0])
        top = scored[:k]
        # azar SOLO entre los mejores: variedad sin salir del estilo
        weights = [max(s, 0.01) for s, _ in top]
        return rng.choices([m for _, m in top], weights)[0]

    # ======================= DENSITY + BOUNCE sobre el motivo ===============
    def shape_motif(self, m: Motif, target: float, prof: GrooveProfile, rng) -> Motif:
        """Moldea el motivo UNA vez. Todas sus apariciones heredan este molde,
        así la densidad cambia la versión del hook sin romper la repetición."""
        out = m.copy()
        grid = 4 if out.family == "triplet" else 3
        # --- adelgazar: sacar notas no protagonistas
        while out.attacks_per_bar > target + (1.25 if target >= 4 else 0.75):
            removable = [n for n in out.notes if n.tag != "core"]
            if not removable and target < 3.2:
                # DENSITY mínima: solo sobreviven la primera y la última nota
                removable = [n for n in out.notes[1:-1]]
            if not removable:
                break
            # se saca la nota cuya ausencia menos rompe el contorno: débil,
            # corta y que deje a sus vecinas a un salto chico
            def cost(n):
                i = out.notes.index(n)
                prev_d = out.notes[i - 1].deg if i > 0 else n.deg
                next_d = out.notes[i + 1].deg if i + 1 < len(out.notes) else n.deg
                repeated = n.deg in (prev_d, next_d) and not (prev_d == next_d == n.deg and i == 0)
                # las notas repetidas son la firma del piano trap: se sacan último
                return (5 if is_strong(n.start) else 0) + abs(next_d - prev_d) + n.dur / 6 + (4 if repeated else 0)
            worst = min(removable, key=cost)
            idx = out.notes.index(worst)
            if idx > 0:
                out.notes[idx - 1].dur += worst.dur  # la anterior se sostiene
            out.notes.remove(worst)
        # --- rellenar: conexiones de paso / bordaduras en los huecos más largos
        guard = 0
        while out.attacks_per_bar < target - 0.75 and guard < 24:
            guard += 1
            gaps = []
            for i, n in enumerate(out.notes):
                nxt_start = out.notes[i + 1].start if i + 1 < len(out.notes) else out.length
                ioi = nxt_start - n.start
                if ioi >= 2 * grid and n.dur >= grid:
                    gaps.append((ioi, i))
            if not gaps:
                break
            gaps.sort(key=lambda g: (-g[0], g[1]))
            ioi, i = gaps[0]
            cur = out.notes[i]
            nxt_deg = out.notes[i + 1].deg if i + 1 < len(out.notes) else out.notes[0].deg
            ins = cur.start + max(grid, (ioi // 2) // grid * grid)
            diff = nxt_deg - cur.deg
            if abs(diff) >= 2:
                deg = cur.deg + (1 if diff > 0 else -1)          # nota de paso
            elif diff == 0:
                # bordadura superior a la siguiente nota del acorde
                chord_up = [d for d in (0, 2, 4, 7, 9, 11, 14) if d > cur.deg % 7 + (cur.deg // 7) * 7]
                deg = chord_up[0] if chord_up else cur.deg + 2
            else:
                deg = cur.deg                                     # nota repetida
            new = MotifNote(ins, cur.start + cur.dur - ins if cur.start + cur.dur > ins else grid,
                            deg, cur.vel * 0.85, "conn")
            cur.dur = ins - cur.start
            out.notes.insert(i + 1, new)
        # --- BOUNCE alto: adorno en tresillo como parte del hook
        if rng.random() < prof.ornament_prob:
            out = self.groove.add_ornament(out, rng)
        out.notes.sort(key=lambda n: n.start)
        return out

    def offbeat_entry(self, m: Motif, rng, prob: float) -> Motif:
        """Si el motivo arranca en el 1, a veces entra en el "y" del 1 (o una
        semicorchea tarde): el tiempo 1 queda en silencio y el motivo empuja."""
        if not m.notes or m.notes[0].start != 0 or rng.random() >= prob:
            return m
        out = m.copy()
        first = out.notes[0]
        nxt = out.notes[1].start if len(out.notes) > 1 else out.length
        shift = 6 if nxt - first.start > 6 + 2 else 3
        if nxt - first.start <= shift:
            return m
        first.start += shift
        first.dur = max(2, first.dur - shift)
        out.id = m.id + "+entrada"
        return out

    # ======================= forma =========================================
    def choose_form(self, p, rng):
        if p.form:
            return p.form
        h = p.hook / 100
        if h >= 0.7:
            return "AAAB" if rng.random() < 0.7 else "AABA"
        if h >= 0.35:
            return rng.choice(["AAAB", "AABA", "ABAB"])
        return "ABAB" if rng.random() < 0.6 else "AABA"

    def build_form_plan(self, form: str, hook_bars: int, bars: int, h: float, v: float):
        """AAAB (default del brief): el motivo tres veces y el cuarto distinto.
        Con motivo de 1 compás: dos frases de 4 (la 1ra cierra abierta, la 2da
        cierra). Con motivo de 2 compases: una frase de 4 apariciones."""
        if form == "clasico":
            return self.build_plan(hook_bars, h, v)
        pattern = list(form)
        unit = hook_bars
        slots = max(1, bars // unit)
        plan = []
        for i in range(slots):
            phrase, pos = divmod(i, 4)
            src = pattern[pos % len(pattern)]
            if h < 0.25 and phrase == 1 and src == "B":
                src = "C"                   # HOOK muy bajo: la 2da frase trae otro contraste
            # variación: la 1ra aparición de cada motivo intacta; las otras según VARIATION
            first_time = all(sl["src"] != src for sl in plan)
            level = 0 if first_time else (1 if pos >= 2 else 0) + (1 if phrase >= 1 and v >= 0.4 else 0)
            if h >= 0.8:
                level = min(level, 1)
            last_of_phrase = pos == 3 or i == slots - 1
            tail = None
            if last_of_phrase:
                tail = "final" if i == slots - 1 else "partial"
            plan.append(dict(bar=i * unit, src=src, level=level, tail=tail, form=form))
        return plan

    # ======================= plan A A' (forma clásica) =====================
    def build_plan(self, hook_bars: int, h: float, v: float = 0.25):
        """Plantilla de 8 compases (sección 6). level = cuánto se permite variar
        (0 nada, 3 desarrollo). src = qué motivo suena. tail = final parcial/total."""
        if hook_bars == 1:
            plan = [dict(bar=b, src="A", level=l, tail=t) for b, l, t in zip(
                range(8), [0, 0, 1, 1, 0, 2, 3, 1],
                [None, None, None, "partial", None, None, None, "final"])]
            if h >= 0.8:      # insistente
                plan[2]["level"] = 1
                plan[5]["level"] = 1
            if h < 0.6:
                plan[2]["src"] = "B"; plan[2]["level"] = 0
                plan[6]["src"] = "B"; plan[6]["level"] = 2
            if h < 0.4:
                plan[1]["src"] = "B"; plan[1]["level"] = 0
                plan[5]["src"] = "B"; plan[5]["level"] = 1
            if h < 0.2:
                plan[2]["src"] = "C"; plan[6]["src"] = "C"
            if v >= 0.6 and h < 0.8:
                # VARIATION alta abre más lugares para cambiar (HOOK alto lo impide)
                plan[1]["level"] = max(plan[1]["level"], 1)
                plan[5]["level"] = min(3, plan[5]["level"] + 1)
                plan[2]["level"] = max(plan[2]["level"], 1)
        else:
            plan = [dict(bar=b, src="A", level=l, tail=t) for b, l, t in zip(
                [0, 2, 4, 6], [0, 1, 0, 3], [None, "partial", None, "final"])]
            if h >= 0.8:
                plan[3]["level"] = 2
            if h < 0.5:
                plan[1]["src"] = "B"; plan[1]["level"] = 1
            if h < 0.25:
                plan[3]["src"] = "B"; plan[3]["level"] = 2
            if v >= 0.6 and h < 0.8:
                plan[2]["level"] = 1
        return plan

    # ======================= composición ====================================
    def generate(self, p: ZaytovenParameters, keep_hook: Optional[Motif] = None,
                 avoid_hooks=()) -> Composition:
        """1) Con la semilla se eligen UNA vez la progresión y el hook (azar
        entre los mejores candidatos: variedad sin salir del estilo).
        2) Con ese hook fijo se prueban varios desarrollos A A' y el validador
        se queda con el que mejor puntúa.
        Determinista: misma semilla + mismos parámetros = mismo resultado.
        El hook no compite contra otros hooks en el validador; si compitiera,
        siempre ganaría la misma figura "segura" y se perdería variedad."""
        rng0 = random.Random(p.seed)
        prof = self.groove.profile(p.bounce)
        target = self.target_attacks(p.density)
        prog = pick_progression(p.chordMovement, rng0, p.harmonyLevel, p.progression)
        chords = (prog[1] * ((p.bars + 3) // 4))[:p.bars]
        if keep_hook is not None:
            hook = keep_hook.copy()
        else:
            # avoid_hooks: los hooks de las últimas generaciones de la sesión (el plugin
            # se los pasa al apretar GENERATE), para no repetir el mismo motivo seguido.
            # Misma semilla + misma lista = mismo resultado.
            raw = self.select(by_function("HOOK"), prof, target, chords, rng0, hook_rules=True,
                              exclude=set(avoid_hooks))
            hook = self.shape_motif(raw, target, prof, rng0)
            hook = self.offbeat_entry(hook, rng0, 0.25 + 0.35 * p.bounce / 100)
        best = None
        for k in range(self.CANDIDATES):
            rng = random.Random(p.seed * 1009 + k)
            comp = self._compose(p, rng, hook, prog)
            comp.candidate = k
            comp.score = self.validator.evaluate(comp)
            if comp.score["rejected"] and best is not None:
                continue
            if best is None or best.score["rejected"] or comp.score["total"] > best.score["total"]:
                best = comp
        return best

    def make_context(self, p, chords) -> MusicalContext:
        return MusicalContext(p.rootNote, chords, p.bpm, p.density, p.tension, p.harmonyLevel)

    def _compose(self, p: ZaytovenParameters, rng: random.Random, hook: Motif, prog) -> Composition:
        h = p.hook / 100.0
        prof = self.groove.profile(p.bounce)
        target = self.target_attacks(p.density)
        prog_name, loop = prog
        chords = (loop * ((p.bars + 3) // 4))[:p.bars]
        hook_bars = 2 if hook.bars >= 2 else 1
        fam = hook.family
        ctx = self.make_context(p, chords)
        mem = ctx.remember(hook, chords[0])

        # 2) motivos B y C: misma familia rítmica, contrastan con A (consultan la memoria)
        sec_pool = by_function("HOOK", 1)
        B = self.shape_motif(self.select(sec_pool, prof, target, chords, rng, prefer_family=fam,
                                         exclude={hook.id.split("+")[0]}, memory=mem, hook_rules=True),
                             target, prof, rng)
        ctx.remember(B, chords[0])
        Cm = self.shape_motif(self.select(sec_pool, prof, target, chords, rng, prefer_family=fam,
                                          exclude={hook.id.split("+")[0], B.id}, memory=mem,
                                          hook_rules=True), target, prof, rng)

        # 3) VARIATION limitada por HOOK
        eff_var = (p.variation / 100.0) * (1.0 - 0.85 * h)
        per_level = 0.4 + 3.0 * eff_var

        form = self.choose_form(p, random.Random(p.seed * 7 + 3))
        # Tratamiento del motivo sobre los acordes (se elige por generación):
        #   pedal      la melodía se queda quieta y cambian los acordes abajo; solo se
        #              ajustan las notas apoyadas (lo más Zaytoven, y lo que más varía)
        #   secuencia  el motivo se mueve entero con cada acorde (lo que hacía siempre:
        #              sonaba igual porque el oído escucha 4 veces la misma figura)
        treat_rng = random.Random(p.seed * 7919 + 101)
        treatment = "pedal" if treat_rng.random() < 0.65 else "secuencia"
        plan = self.build_form_plan(form, hook_bars, p.bars, h, p.variation / 100.0)
        placed = []
        for inst, slot in enumerate(plan):
            bar = slot["bar"]
            src = {"A": hook, "B": B, "C": Cm}[slot["src"]]
            span = hook_bars if slot["src"] == "A" else 1
            if slot["src"] != "A" and hook_bars == 2:
                # B ocupa dos compases: B y B con el último cambio (pregunta/respuesta)
                base = [n.clone() for n in src.notes]
                second = T.change_last_note(base, rng)
                for n in second:
                    n.start += TICKS_PER_BAR
                base += second
                span = 2
            else:
                base = src.notes
            budget = min(5.0, slot["level"] * per_level) if slot["level"] else 0.0
            names = T.choose_transforms(budget, rng, allow_pickup=bar > 0)
            mnotes = base
            applied = []
            for name in names:
                kw = dict(groove=self.groove, length=span * TICKS_PER_BAR)
                if name == "AddPickup":
                    kw["pickup"] = self.select(by_function("PICKUP"), prof, target, chords, rng,
                                               prefer_family=fam)
                if name == "AddResponse":
                    pool = by_function("RESPONSE") + (by_function("ARPEGGIO") if p.density >= 65 else [])
                    kw["response"] = self.select(pool, prof, target, chords, rng, prefer_family=fam)
                mnotes = T.FUNCS[name](mnotes, rng, **kw)
                applied.append(name)
            # final parcial / total en la última media del compás
            tail_id = None
            if slot["tail"]:
                pool = [m for m in by_function("ENDING") if m.ending == slot["tail"]]
                end = self.select(pool, prof, target, chords, rng, prefer_family=fam)
                tail_id = end.id
                cut = span * TICKS_PER_BAR - end.length
                kept = [n.clone() for n in mnotes if n.start < cut]
                for n in kept:
                    if n.start + n.dur > cut:
                        n.dur = max(2, cut - n.start)
                mnotes = kept + [MotifNote(cut + e.start, e.dur, e.deg, e.vel, "end:" + end.mode)
                                 for e in end.notes]
            # anticipación (BOUNCE muy alto): el arranque se adelanta 1/16
            if bar > 0 and mnotes and mnotes[0].start == 0 and rng.random() < prof.anticipation_prob:
                mnotes = [n.clone() for n in mnotes]
                mnotes[0].start -= 3
                mnotes[0].dur += 3
                applied.append("Anticipation")
            slot.update(motif=src.id, transforms=applied, tail_motif=tail_id, budget=round(budget, 2))

            placed.append((bar, inst, "hold" if treatment == "pedal" else src.mode, mnotes))
            slot["treatment"] = treatment

        notes = self.render(p, chords, placed, plan, ctx)
        ctx.roles = [sl["src"] for sl in plan]
        return Composition(p, prog_name, chords, hook, B if hook_bars else None, plan, notes, ctx=ctx)

    # ======================= render compartido ==============================
    def render(self, p, chords, placed, plan, ctx: Optional[MusicalContext] = None) -> List[LeadNote]:
        """Convierte motivos ubicados en compases en notas reales. Lo usan los
        dos modos (A A' clásico y Call & Response), así la adaptación a los
        acordes, los choques, el registro y las dinámicas son una sola lógica.
        placed = [(compás, índice de aparición, modo por defecto, notas), ...]"""
        notes: List[LeadNote] = []
        for bar, inst, default_mode, mnotes in placed:
            for n in mnotes:
                tick = bar * TICKS_PER_BAR + n.start
                hbar = min(max(0, (bar * TICKS_PER_BAR + max(n.start, 0)) // TICKS_PER_BAR), len(chords) - 1)
                root = chords[hbar]
                mode = default_mode
                if n.tag.startswith("end:"):
                    mode = n.tag[4:].split("|")[0]
                if "@hold" in n.tag:
                    mode = "hold"      # nota anclada a la tónica (cadencias)
                elif "@shift" in n.tag:
                    mode = "shift"     # nota relativa al acorde del compás
                deg = n.deg + (chord_shift(root) if mode == "shift" else 0)
                notes.append(LeadNote(tick, n.dur, deg, 0, tag=n.tag, bar=hbar, inst=inst, alt=n.alt))
        if ctx is None:
            ctx = self.make_context(p, chords)
        notes = self._clean_overlaps(notes, len(chords))
        self._note_hierarchy(notes, ctx, p)
        self._attach_ornaments(notes)
        self._place_register(notes, p, chords)
        self._bind_ornaments(notes)
        self._velocities(notes, plan)
        return notes

    def _note_hierarchy(self, notes, ctx: MusicalContext, p):
        """Jerarquía de notas del brief. Cada nota recibe una función:
          anchor     tiempo fuerte, nota larga o final de frase -> nota del acorde (1-3-5-7)
          tension    9na/4ta/sus apoyada, solo si resuelve por grado conjunto a un anchor
          passing    tiempo débil, conecta por grado conjunto (o es nota del acorde)
          chromatic  medio tono antes de un anchor
          ornament   grace / vecina / adorno, muy corta
        Lo que no cumple su función se corrige hacia el anchor más cercano, en
        la dirección hacia la que va la melodía (el contorno se mantiene)."""
        tension_ok = p.tension >= 26 and ctx.harmony_level != "FOUNDATION"
        per_window = 2 if p.tension > 60 else 1       # tensiones "ocasionales": por cada 2 compases
        used = {}
        last_of_inst = {}
        for i, n in enumerate(notes):
            last_of_inst[n.inst] = i
        for i, n in enumerate(notes):
            chord = ctx.chord(n.bar)
            prv = notes[i - 1] if i > 0 else None
            nxt = notes[i + 1] if i + 1 < len(notes) else None
            if n.alt or "chrom" in n.tag:
                n.func = "chromatic"
                continue
            if "orn" in n.tag or "grace" in n.tag:
                n.func = "ornament"
                continue
            anchor = is_anchor(n.deg, chord)
            exposed = is_exposed(n.tick, n.dur) or last_of_inst.get(n.inst) == i
            if exposed:
                if anchor:
                    n.func = "anchor"
                    continue
                resolves = (nxt is not None and abs(nxt.deg - n.deg) == 1 and nxt.tick - n.tick <= 24
                            and is_anchor(nxt.deg, ctx.chord(nxt.bar)))
                win = n.tick // (2 * TICKS_PER_BAR)
                intended = "tension" in n.tag
                allowed = intended or (tension_ok and used.get(win, 0) < per_window
                                       and not semitone_clash(n.deg, chord, allow_ninth=True))
                if resolves and allowed:
                    n.func = "tension"
                    used[win] = used.get(win, 0) + 1
                    continue
                self._snap_to_anchor(notes, i, chord)
                n.func = "anchor"
                continue
            # tiempo débil
            if anchor:
                n.func = "passing"
                continue
            step_in = prv is not None and abs(n.deg - prv.deg) <= 1
            step_out = nxt is not None and abs(nxt.deg - n.deg) <= 1
            if (step_in or step_out) and not (semitone_clash(n.deg, chord) and n.dur >= 6):
                n.func = "passing"
                continue
            self._snap_to_anchor(notes, i, chord)       # nota suelta fuera del acorde
            n.func = "passing"

    @staticmethod
    def _attach_ornaments(notes):
        """Un adorno va pegado a su nota: si la nota destino se corrigió o la
        reemplazó un final, el adorno se rearma a un grado de distancia (o en la
        misma nota, como una vuelta)."""
        for i in range(len(notes) - 2, -1, -1):
            n = notes[i]
            if n.func != "ornament":
                continue
            nxt = notes[i + 1]
            d = max(-1, min(1, n.deg - nxt.deg))
            n.deg = nxt.deg + d

    @staticmethod
    def _snap_to_anchor(notes, i, chord):
        n = notes[i]
        nxt = notes[i + 1] if i + 1 < len(notes) else None
        direction = 1 if (nxt is not None and nxt.deg > n.deg) else -1
        for d in (direction, -direction, 2 * direction, -2 * direction):
            if is_anchor(n.deg + d, chord):
                n.deg += d
                n.tag += "|fix"
                # una aproximación cromática sigue a su nota destino
                if i > 0 and notes[i - 1].alt and "chrom" in notes[i - 1].tag:
                    notes[i - 1].deg += d
                return

    def _bind_ornaments(self, notes):
        """Una aproximación cromática o una tensión no tiene sentido sola: va
        pegada a su nota de llegada. Si el registro las separó de octava, la
        nota de adorno vuelve a la octava de su destino."""
        # de atrás para adelante: cromatismo -> tensión -> resolución queda encadenado
        for i in range(len(notes) - 2, -1, -1):
            n = notes[i]
            if not (n.alt or "tension" in n.tag or n.func in ("tension", "ornament")):
                continue
            nxt = notes[i + 1]
            while n.midi - nxt.midi > 6:
                n.midi -= 12
            while nxt.midi - n.midi > 6:
                n.midi += 12
        # si la cadena adorno/cromatismo -> tensión -> resolución quedó lejos de
        # la nota anterior, se muda entera de octava (la cadena no se rompe)
        for i, n in enumerate(notes):
            if n.func != "tension" and "tension" not in n.tag:
                continue
            start = i
            while start > 0 and (notes[start - 1].alt or notes[start - 1].func in ("chromatic", "ornament")):
                start -= 1
            end = min(i + 1, len(notes) - 1)
            if start == 0:
                continue
            prev = notes[start - 1]
            gap = notes[start].midi - prev.midi
            k = -12 if gap > 12 else (12 if gap < -12 else 0)
            if k:
                for j in range(start, end + 1):
                    notes[j].midi += k

    # ======================= post-proceso ===================================
    def _clean_overlaps(self, notes, bars):
        """Las anacrusas y anticipaciones pisan el final del compás anterior:
        manda la nota que entra (es la que tiene intención)."""
        notes.sort(key=lambda n: (n.tick, -n.inst))
        out = []
        for n in notes:
            if n.tick < 0:
                continue
            while out and out[-1].tick >= n.tick:
                out.pop()
            if out and out[-1].tick + out[-1].dur > n.tick:
                out[-1].dur = n.tick - out[-1].tick
            out.append(n)
        end = bars * TICKS_PER_BAR
        out = [n for n in out if n.tick < end and n.dur > 0]
        for n in out:
            n.dur = min(n.dur, end - n.tick)
        return out

    def _fix_clashes(self, notes, chords):
        """Tensión mínima (TENSION llega en la Fase 3): en tiempo fuerte o nota
        larga no se permite un semitono contra el acorde. Se corre la nota al
        grado vecino que no choque, en la dirección hacia la que va la melodía."""
        for i, n in enumerate(notes):
            if n.alt or "tension" in n.tag:
                continue          # tensión intencional: se valida que resuelva, no se corrige
            if not (is_exposed(n.tick, n.dur)):
                continue
            root = chords[n.bar]
            if not semitone_clash(n.deg, root):
                continue
            nxt = notes[i + 1].deg if i + 1 < len(notes) else n.deg
            order = [1, -1] if nxt >= n.deg else [-1, 1]
            for d in order:
                if not semitone_clash(n.deg + d, root):
                    n.deg += d
                    n.tag += "|fix"
                    # la aproximación cromática sigue a su nota destino
                    if i > 0 and notes[i - 1].alt and "chrom" in notes[i - 1].tag:
                        notes[i - 1].deg += d
                    break

    def _place_register(self, notes, p, chords=None):
        center = _interp(p.registerAmount, [(0, 54), (20, 54), (30, 59), (50, 66), (70, 71), (100, 78)])
        center += random.Random(p.seed * 17 + 1).choice([-3, -2, 0, 2, 3])
        base = 60 + p.rootNote
        # escala POR ACORDE: el mismo grado es G sobre G y G# sobre E7
        # (el acorde que SUENA debajo de la nota: una anacrusa sobre E7 usa G#)
        def sounding(n):
            return chords[min(max(n.tick // TICKS_PER_BAR, 0), len(chords) - 1)]
        mids = [base + (deg_semi(n.deg, sounding(n)) if chords is not None else degree_to_semitones(n.deg))
                + n.alt for n in notes]
        mean = sum(mids) / len(mids)
        shift = 12 * round((center - mean) / 12)
        for n, m in zip(notes, mids):
            n.midi = m + shift
        # ninguna aparición del motivo se va del registro (una secuencia sobre iv no
        # puede terminar arriba de todo): se baja o sube de octava ENTERA
        by_inst = {}
        for n in notes:
            by_inst.setdefault(n.inst, []).append(n)
        for group in by_inst.values():
            hi = max(x.midi for x in group)
            lo = min(x.midi for x in group)
            if hi > center + 14:
                for x in group:
                    x.midi -= 12
            elif lo < center - 16:
                for x in group:
                    x.midi += 12
        # saltos de más de una octava: se pliegan hacia la nota anterior
        for a, b in zip(notes, notes[1:]):
            while b.midi - a.midi > 12:
                b.midi -= 12
            while a.midi - b.midi > 12:
                b.midi += 12
        # costura del loop: el cierre final se ubica en la octava que vuelve
        # cómoda al primer ataque (el loop tiene que poder repetirse)
        tail = [n for n in notes if n.inst == notes[-1].inst and n.tag.startswith("end:")]
        if tail and len(notes) > len(tail):
            before = notes[len(notes) - len(tail) - 1]
            best = 0
            for k in (0, -12, 12):
                seam = abs(tail[-1].midi + k - notes[0].midi)
                join = abs(tail[0].midi + k - before.midi)
                if seam <= 12 and join <= 12:
                    if best == 0 and abs(tail[-1].midi - notes[0].midi) <= 12:
                        break
                    best = k
                    break
            for n in tail:
                n.midi += best
        # si la última aparición no es un cierre (ej. CALL + RESPUESTA), también
        # se acomoda de octava para que el loop vuelva cómodo al primer ataque
        if notes and abs(notes[-1].midi - notes[0].midi) > 12:
            last = [n for n in notes if n.inst == notes[-1].inst]
            if len(notes) > len(last):
                before = notes[len(notes) - len(last) - 1]
                for k in (-12, 12, -24, 24):
                    if abs(last[-1].midi + k - notes[0].midi) <= 12 and abs(last[0].midi + k - before.midi) <= 12:
                        for n in last:
                            n.midi += k
                        break

    def _velocities(self, notes, plan):
        """Dinámica por FUNCIÓN (tabla del brief), con acento al arrancar cada aparición:
          anchor en tiempo fuerte 95-115 | passing 75-90 | grace/ornamento 55-75"""
        first_ticks = {s["bar"] * TICKS_PER_BAR for s in plan}
        for n in notes:
            f = n.func
            if f == "anchor":
                v = 100 if is_strong(n.tick) else 92
                if n.tick % TICKS_PER_BAR == 0:
                    v += 6
                if n.tick in first_ticks:
                    v += 5
            elif f == "tension":
                v = 102
            elif f == "chromatic":
                v = 70
            elif f == "ornament":
                v = 64
            else:                      # passing
                v = 86 if n.tick % 6 == 0 else 80
            if "pickup" in n.tag:
                v = min(v, 84)
            n.vel = max(55, min(115, v))
