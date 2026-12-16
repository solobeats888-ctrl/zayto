"""GrooveEngine: traduce BOUNCE a una personalidad rítmica coherente.

No cambia la subdivisión nota por nota. Elige UNA familia dominante para el
hook y una secundaria para respuestas/adornos, y decide qué recursos
rítmicos están habilitados (desplazamientos, adornos en tresillo, anticipaciones).
"""
from dataclasses import dataclass
import random
from .theory import TICKS_PER_BAR, T16
from .motif_library import Motif, MotifNote


def _interp(x, pts):
    """Interpolación lineal sobre [(x, y), ...]."""
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        if x0 <= x <= x1:
            t = (x - x0) / (x1 - x0) if x1 > x0 else 0
            return y0 + t * (y1 - y0)
    return pts[0][1] if x < pts[0][0] else pts[-1][1]


@dataclass
class GrooveProfile:
    w_straight: float
    w_sync: float
    w_triplet: float
    min_dur_pref: int        # ticks: con BOUNCE bajo preferimos notas largas
    displace_prob: float     # prob. de desplazar una nota 1/16 (variación rítmica)
    ornament_prob: float     # prob. de adorno en tresillo sobre una nota larga
    anticipation_prob: float # prob. de anticipar el arranque del compás 1/16

    def family_weight(self, family: str) -> float:
        return {"straight": self.w_straight, "sync": self.w_sync,
                "triplet": self.w_triplet}[family]


class GrooveEngine:
    def profile(self, bounce: float) -> GrooveProfile:
        b = bounce
        return GrooveProfile(
            w_straight=_interp(b, [(0, 1.0), (40, 1.0), (55, 0.6), (65, 0.85), (80, 0.7), (100, 0.3)]),
            w_sync=_interp(b, [(0, 0.15), (30, 0.35), (50, 1.0), (65, 0.6), (100, 0.55)]),
            w_triplet=_interp(b, [(0, 0.0), (40, 0.1), (55, 0.3), (65, 0.7), (80, 0.9), (100, 1.0)]),
            min_dur_pref=int(_interp(b, [(0, 6), (25, 4), (40, 3), (100, 2)])),
            displace_prob=_interp(b, [(0, 0.0), (35, 0.05), (55, 0.35), (100, 0.4)]),
            ornament_prob=_interp(b, [(0, 0.0), (45, 0.0), (60, 0.3), (70, 0.45), (100, 0.6)]),
            anticipation_prob=_interp(b, [(0, 0.0), (78, 0.0), (90, 0.35), (100, 0.5)]),
        )

    def rhythm_score(self, m: Motif, prof: GrooveProfile) -> float:
        """R(m): compatibilidad rítmica del motivo con el BOUNCE actual."""
        fw = prof.family_weight(m.family)
        # con BOUNCE bajo castigamos semicorcheas; con alto no castigamos nada
        dur_ok = 1.0 if m.min_dur >= prof.min_dur_pref else 0.55
        return fw * dur_ok

    # ---- recursos rítmicos aplicados al MOTIVO (no a cada compás) ----------
    def add_ornament(self, m: Motif, rng: random.Random) -> Motif:
        """Adorno de piano: vecina superior en tresillo de semicorchea antes de
        una nota larga (gesto típico de mano derecha). Se aplica al motivo, así
        que se repite igual en cada aparición y forma parte de la identidad."""
        longs = [n for n in m.notes if n.dur >= 6 and n.start >= 2 * T16]
        if not longs:
            return m
        target = rng.choice(longs)
        out = m.copy()
        tgt = next(n for n in out.notes if n.start == target.start and n.deg == target.deg)
        # recortar la nota anterior si se pisa con el adorno
        orn_start = tgt.start - 2 * T16
        for n in out.notes:
            if n is not tgt and n.start < tgt.start and n.start + n.dur > orn_start:
                if n.start >= orn_start:
                    return m  # no hay lugar limpio, no adornar
                n.dur = orn_start - n.start
        out.notes.append(MotifNote(orn_start, T16, tgt.deg + 1, 0.6, "orn"))
        out.notes.append(MotifNote(orn_start + T16, T16, tgt.deg, 0.6, "orn"))
        out.notes.sort(key=lambda n: n.start)
        return out

    def displace_one(self, notes, rng: random.Random, step: int = 3):
        """Corre una nota no-core una semicorchea (adelante o atrás) si hay lugar."""
        cands = [i for i, n in enumerate(notes) if n.tag != "core" and n.dur >= 2 * step]
        rng.shuffle(cands)
        for i in cands:
            n = notes[i]
            for d in (step, -step):
                ns = n.start + d
                prev_end = notes[i - 1].start + notes[i - 1].dur if i > 0 else -10**9
                next_start = notes[i + 1].start if i + 1 < len(notes) else 10**9
                if ns >= prev_end and ns + n.dur - max(d, 0) <= next_start and ns >= 0:
                    n.start = ns
                    if d > 0:
                        n.dur -= d
                    return True
        return False
