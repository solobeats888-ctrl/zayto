"""CallResponseComposer: el generador como instrumento de composición.

Flujo manual (el que propusiste):
  1. new_call()             -> un CALL que te gusta
  2. lock("call")           -> queda fijo
  3. propose_responses(10)  -> 10 respuestas distintas al mismo CALL
  4. choose_response(k)     -> elegís una (y se bloquea)
  5. develop(bars=8)        -> el motor arma DEVELOPMENT + RESOLUTION y la frase completa

Flujo automático: auto(bars) hace los 5 pasos solo (la respuesta la elige el
validador entre las mejores).

Cada sección se puede regenerar sola; las bloqueadas nunca se tocan.
El estado completo (semilla, parámetros, motivos de cada sección) se guarda
en JSON, así una sesión se retoma igual.
"""
from dataclasses import asdict
import json
import random
from typing import Dict, List, Optional

from .theory import TICKS_PER_BAR
from .motif_library import Motif, MotifNote, by_function
from .composition import (ZaytovenCompositionEngine, ZaytovenParameters, Composition,
                          pick_progression, chord_shift)
from . import transforms as T
from . import call_response as CR

SECTIONS = ["call", "response", "development", "resolution"]


def motif_to_dict(m: Optional[Motif]):
    if m is None:
        return None
    return {"id": m.id, "function": m.function, "family": m.family, "mode": m.mode,
            "length": m.length, "style": m.style, "ending": m.ending,
            "notes": [asdict(n) for n in m.notes]}


def motif_from_dict(d):
    if d is None:
        return None
    return Motif(d["id"], d["function"], d["family"], d["mode"], d["length"],
                 [MotifNote(**n) for n in d["notes"]], d.get("style", 1.0), d.get("ending", ""))


class CallResponseComposer:
    def __init__(self, params: ZaytovenParameters):
        self.p = params
        self.engine = ZaytovenCompositionEngine()
        self.sections: Dict[str, Optional[Motif]] = {s: None for s in SECTIONS}
        self.info: Dict[str, dict] = {s: {} for s in SECTIONS}
        self.locked = set()
        self.progression = pick_progression(params.chordMovement, random.Random(params.seed),
                                             params.harmonyLevel, params.progression)
        self.options: List[CR.ResponseOption] = []
        self.counter = 0      # cada regeneración usa una semilla nueva pero reproducible

    # ------------------------------------------------------------------ util
    def _seed(self, salt: int) -> int:
        self.counter += 1
        return self.p.seed * 100003 + salt * 7919 + self.counter

    def chords(self, bars):
        loop = self.progression[1]
        return (loop * ((bars + 3) // 4))[:bars]

    def lock(self, name):
        self.locked.add(name)

    def unlock(self, name):
        self.locked.discard(name)

    # ------------------------------------------------------------------ CALL
    def new_call(self, seed: Optional[int] = None):
        if "call" in self.locked:
            return self.sections["call"]
        rng = random.Random(seed if seed is not None else self._seed(1))
        prof = self.engine.groove.profile(self.p.bounce)
        target = self.engine.target_attacks(self.p.density)
        pool = by_function("HOOK", 1)          # el CALL es de un compás: la respuesta contesta en el siguiente
        raw = self.engine.select(pool, prof, target, self.chords(4), rng)
        self.sections["call"] = self.engine.shape_motif(raw, target, prof, rng)
        self.info["call"] = {"source": raw.id}
        return self.sections["call"]

    # -------------------------------------------------------------- RESPONSE
    def _resp_shift(self):
        # la respuesta suena en el compás 2: se escribe relativa a ese acorde
        return chord_shift(self.chords(2)[1])

    def propose_responses(self, n=10, seed: Optional[int] = None):
        if self.sections["call"] is None:
            self.new_call()
        sd = seed if seed is not None else self._seed(2)
        many = CR.propose_responses(self.sections["call"], self.p, 27, sd, self._resp_shift())
        # solo pasan las que, sonando después del CALL, superan el validador
        ok = [o for o in many if not self.pair(o.motif).score["rejected"]]
        ok += [o for o in many if o not in ok]
        # primero la mejor de cada modo (variedad real de respuestas), después el resto
        firsts, rest, seen = [], [], set()
        for o in sorted(ok, key=lambda o: -o.score["total"]):
            (rest if o.mode in seen else firsts).append(o)
            seen.add(o.mode)
        self.options = sorted((firsts + rest)[:n], key=lambda o: -o.score["total"])
        return self.options

    def choose_response(self, k: int, lock=True):
        opt = self.options[k]
        self.sections["response"] = opt.motif
        self.info["response"] = {"mode": opt.mode, "label": opt.label, "score": opt.score}
        if lock:
            self.lock("response")
        return opt

    # --------------------------------------------------------- regenerar uno
    def regenerate(self, name: str, seed: Optional[int] = None):
        if name in self.locked:
            return self.sections[name]
        if name == "call":
            return self.new_call(seed)
        if name == "response":
            fps = set()
            if self.sections["response"] is not None:
                fps.add(tuple((x.start, x.deg, x.alt) for x in self.sections["response"].notes))
            opts = CR.propose_responses(self.sections["call"], self.p, 3, seed if seed is not None else self._seed(3),
                                        self._resp_shift(), exclude_fingerprints=fps)
            rng = random.Random(seed if seed is not None else self._seed(4))
            opt = rng.choice(opts)
            self.sections["response"] = opt.motif
            self.info["response"] = {"mode": opt.mode, "label": opt.label, "score": opt.score}
            return opt.motif
        if name == "development":
            self.sections["development"] = None
            self.info["development"] = {"seed": seed if seed is not None else self._seed(5)}
            return None
        if name == "resolution":
            self.sections["resolution"] = None
            self.info["resolution"] = {"seed": seed if seed is not None else self._seed(6)}
            return None

    # ------------------------------------------------------------- estructura
    def structure(self, bars: int, rng) -> List[tuple]:
        """Plantillas de forma. No siempre simétricas: para 8 y 16 hay dos
        variantes y el motor elige. Cada entrada: (rol, nivel de variación)."""
        h = self.p.hook / 100
        if bars <= 2:
            return [("C", 0), ("R", 0)]
        if bars <= 4:
            return [("C", 0), ("R", 0), ("C", 1), ("Z", 0)]
        eight_a = [("C", 0), ("R", 0), ("C", 0), ("R", 1), ("D", 0), ("D2", 0), ("C", 1), ("Z", 0)]
        eight_b = [("C", 0), ("R", 0), ("C", 0), ("D", 0), ("C", 1), ("R", 1), ("D2", 0), ("Z", 0)]
        if h >= 0.8:     # HOOK insistente: el desarrollo vuelve al CALL
            eight_a[5] = ("C", 2)
            eight_b[6] = ("C", 2)
        if h < 0.4:      # HOOK bajo: más desarrollo, menos repetición
            eight_a[6] = ("D3", 0)
            eight_b[4] = ("D3", 0)
        first = rng.choice([eight_a, eight_b])
        if bars <= 8:
            return first
        # 16: la segunda vuelta repite la forma y cambia la respuesta y el desarrollo
        second = [("C", 0), ("R", 2), ("C", 1), ("R", 1), ("D2", 1), ("D3", 0), ("C", 1), ("Z", 1)]
        return first + second

    # --------------------------------------------------------------- DEVELOP
    def _build_dev(self, rng):
        call, resp = self.sections["call"], self.sections["response"]
        techs = list(CR.DEV_TECHNIQUES)
        v = self.p.variation / 100
        # VARIATION baja prefiere técnicas que conservan más el CALL
        mild = ["Transposition", "Fragmentation", "RhythmicVariation", "OctaveDisplacement", "Extension"]
        wild = ["Inversion", "Augmentation", "Diminution"]
        weights = [1.0 + (0.8 * (1 - v) if t in mild else 0.3 + 1.2 * v) for t in techs]
        c = CR.analyze_call(call)
        best = []
        for k in range(6):
            t = rng.choices(techs, weights)[0]
            d = CR.develop(call, resp, t, rng)
            r = CR.relation(c, d.notes)
            fit = 1.0 if 0.2 <= r <= 0.65 else 0.5   # se reconoce, pero no es el CALL otra vez
            best.append((fit + rng.random() * 0.2, t, d))
        best.sort(key=lambda x: -x[0])
        return best[0][2], best[1][2], best[2][2], [best[0][1], best[1][1], best[2][1]]

    def develop(self, bars: int = 8) -> Composition:
        """Arma la frase completa. Prueba varias realizaciones (forma, desarrollos,
        variaciones) con las secciones bloqueadas fijas y se queda con la mejor
        según el validador."""
        if self.sections["call"] is None:
            self.new_call()
        if self.sections["response"] is None:
            self.propose_responses()
            self.choose_response(0, lock=False)
        dev_seed = self.info["development"].get("seed", self.p.seed * 31 + 7)
        res_seed = self.info["resolution"].get("seed", self.p.seed * 37 + 11)
        best = None
        for k in range(12):
            if k >= 6 and best is not None and not best.score["rejected"]:
                break     # 6 intentos alcanzan; si todos fallaron, 6 más
            rng = random.Random(dev_seed * 1013 + k)
            comp = self._realize(bars, rng, random.Random(res_seed * 17 + k), k)
            if best is None or (best.score["rejected"] and not comp.score["rejected"]) or \
               (comp.score["rejected"] == best.score["rejected"] and comp.score["total"] > best.score["total"]):
                best = comp
        # lo que se usó queda guardado como objeto (KEEP / LOCK lo reutilizan)
        self.sections["development"] = best._dev
        self.sections["resolution"] = best._res
        return best

    def _realize(self, bars, rng, rrng, k) -> Composition:
        p = ZaytovenParameters(**{**asdict(self.p), "bars": bars})
        chords = self.chords(bars)
        call, resp = self.sections["call"], self.sections["response"]
        if self.sections["development"] is not None and "development" in self.locked:
            D = self.sections["development"]
            D2 = CR.develop(D, None, "Transposition", rng)
            D3 = CR.develop(call, None, "Fragmentation", rng)
            techs = ["(bloqueado)"]
        else:
            D, D2, D3, techs = self._build_dev(rng)
        if self.sections["resolution"] is not None and "resolution" in self.locked:
            Z = self.sections["resolution"]
        else:
            Z = CR.resolution(resp, call, p, rrng, chords[-1])
        roles = {"C": call, "R": resp, "D": D, "D2": D2, "D3": D3, "Z": Z}
        form = self.structure(bars, rng)
        h = p.hook / 100
        eff_var = (p.variation / 100) * (1 - 0.85 * h)
        per_level = 0.4 + 3.0 * eff_var
        plan, placed = [], []
        for bar, (role, level) in enumerate(form):
            m = roles[role]
            notes = [n.clone() for n in m.notes]
            applied = []
            if level:
                budget = min(5.0, level * per_level)
                for name in T.choose_transforms(budget, rng, allow_pickup=bar > 0):
                    if name in ("AddResponse", "AddPickup"):
                        continue     # en Call & Response la respuesta ya es su propia sección
                    notes = T.FUNCS[name](notes, rng, groove=self.engine.groove, length=m.length)
                    applied.append(name)
            src = {"C": "A", "R": "R", "Z": "Z"}.get(role, "D")
            plan.append(dict(bar=bar, src=src, role=role, motif=m.id, transforms=applied, level=level))
            placed.append((bar, bar, m.mode, notes))
        notes = self.engine.render(p, chords, placed, plan)
        comp = Composition(p, self.progression[0], chords, call, resp, plan, notes)
        comp.score = self.engine.validator.evaluate(comp)
        comp.candidate = k
        comp._dev, comp._res, comp._techs = D, Z, techs
        return comp

    # ---------------------------------------------------------- vista previa
    def pair(self, response: Motif) -> Composition:
        """CALL + una RESPUESTA, 2 compases, para escuchar opciones."""
        p = ZaytovenParameters(**{**asdict(self.p), "bars": 2})
        chords = self.chords(2)
        call = self.sections["call"]
        placed = [(0, 0, call.mode, [n.clone() for n in call.notes]),
                  (1, 1, response.mode, [n.clone() for n in response.notes])]
        plan = [dict(bar=0, src="A"), dict(bar=1, src="R")]
        notes = self.engine.render(p, chords, placed, plan)
        comp = Composition(p, self.progression[0], chords, call, response, plan, notes)
        comp.score = self.engine.validator.evaluate(comp)
        return comp

    def call_only(self) -> Composition:
        p = ZaytovenParameters(**{**asdict(self.p), "bars": 2})
        chords = self.chords(2)
        call = self.sections["call"]
        placed = [(0, 0, call.mode, [n.clone() for n in call.notes])]
        plan = [dict(bar=0, src="A")]
        notes = self.engine.render(p, chords, placed, plan)
        comp = Composition(p, self.progression[0], chords, call, None, plan, notes)
        comp.score = {"total": 0, "rejected": False, "problems": []}
        return comp

    # ------------------------------------------------------------ automático
    def auto(self, bars=8) -> Composition:
        if self.sections["call"] is None or "call" not in self.locked:
            self.new_call()
        if "response" not in self.locked:
            opts = self.propose_responses()
            rng = random.Random(self._seed(9))
            k = rng.choices(range(min(3, len(opts))), [3, 2, 1][:min(3, len(opts))])[0]
            self.choose_response(k, lock=False)
        return self.develop(bars)

    # ----------------------------------------------------------------- estado
    def to_dict(self):
        return {"params": asdict(self.p), "progression": self.progression[0],
                "locked": sorted(self.locked), "counter": self.counter,
                "sections": {k: motif_to_dict(v) for k, v in self.sections.items()},
                "info": self.info,
                "options": [{"mode": o.mode, "label": o.label, "score": o.score, "seed": o.seed,
                             "motif": motif_to_dict(o.motif)} for o in self.options]}

    def save(self, path):
        with open(path, "w") as f:
            json.dump(self.to_dict(), f, indent=1, ensure_ascii=False)

    @classmethod
    def load(cls, path):
        d = json.load(open(path))
        s = cls(ZaytovenParameters(**d["params"]))
        from .composition import PROGRESSIONS
        s.progression = (d["progression"], PROGRESSIONS[d["progression"]])
        s.locked = set(d["locked"])
        s.counter = d.get("counter", 0)
        s.sections = {k: motif_from_dict(v) for k, v in d["sections"].items()}
        s.info = d.get("info", {k: {} for k in SECTIONS})
        s.options = [CR.ResponseOption(o["mode"], motif_from_dict(o["motif"]), o["score"], o["seed"])
                     for o in d.get("options", [])]
        return s
