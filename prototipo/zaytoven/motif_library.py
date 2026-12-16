"""Biblioteca de motivos ZAYTOVEN.

Todos los motivos son figuras abstractas escritas para este proyecto (arpegios,
notas repetidas, llamadas y respuestas sobre notas del acorde). No copian riffs
de canciones existentes.

Cada nota: (inicio, duración, grado). Las unidades dependen de `unit`:
  's' = semicorchea (16 por compás)
  't' = tresillo de corchea (12 por compás)
  'k' = tick crudo (48 por compás), para figuras mixtas recta + tresillo

Grado: pasos diatónicos en menor natural.
  mode 'shift': grado relativo a la raíz del acorde -> el motivo se transporta
                con el acorde (D F A F sobre Dm pasa a C E G E sobre C).
  mode 'hold':  grado relativo a la tónica -> la melodía se queda quieta y el
                acorde cambia abajo (pedal melódico, muy de Zaytoven).
  0 = raíz, 2 = 3ra, 4 = 5ta, 7 = octava, 1 = 9na, 6 = 7ma, -3 = 5ta abajo.
"""
from dataclasses import dataclass, field
from typing import List, Tuple
from .theory import TICKS_PER_BAR

UNIT_TICKS = {"s": 3, "t": 4, "k": 1}


@dataclass
class MotifNote:
    start: int      # ticks (48 por compás), relativo al inicio del motivo
    dur: int        # ticks
    deg: int        # grado (ver docstring)
    vel: float = 0.8
    tag: str = ""   # "core" = nota protagonista que no se borra
    alt: int = 0    # alteración cromática en semitonos (aproximaciones, sensible)

    def clone(self) -> "MotifNote":
        return MotifNote(self.start, self.dur, self.deg, self.vel, self.tag, self.alt)


@dataclass
class Motif:
    id: str
    function: str            # HOOK RESPONSE ENDING PICKUP FILL PEDAL ARPEGGIO
    family: str              # straight | sync | triplet
    mode: str                # shift | hold
    length: int              # ticks
    notes: List[MotifNote] = field(default_factory=list)
    style: float = 1.0       # compatibilidad estilística curada a mano (0..1)
    ending: str = ""         # para ENDING: "partial" o "final"

    # --- descriptores calculados -------------------------------------------
    @property
    def bars(self) -> float:
        return self.length / TICKS_PER_BAR

    @property
    def attacks_per_bar(self) -> float:
        # la anacrusa pertenece al compás anterior: no cuenta para la densidad de este
        return sum(1 for n in self.notes if n.start >= 0) / max(self.bars, 0.5)

    @property
    def min_dur(self) -> int:
        return min(n.dur for n in self.notes)

    @property
    def degrees(self):
        return [n.deg for n in self.notes]

    @property
    def contour(self):
        d = self.degrees
        return [(b > a) - (b < a) for a, b in zip(d, d[1:])]

    @property
    def span(self) -> int:
        return max(self.degrees) - min(self.degrees)

    @property
    def has_pickup(self) -> bool:
        return any(n.start < 0 for n in self.notes)

    def copy(self) -> "Motif":
        return Motif(self.id, self.function, self.family, self.mode, self.length,
                     [n.clone() for n in self.notes],
                     self.style, self.ending)


def _m(mid, function, family, mode, bars, unit, spec, style=1.0, ending=""):
    u = UNIT_TICKS[unit]
    notes = []
    for tok in spec.split():
        parts = tok.split("/")
        s, d, g = int(parts[0]), int(parts[1]), int(parts[2])
        tag = parts[3] if len(parts) > 3 else ""
        notes.append(MotifNote(s * u, d * u, g, 0.8, tag))
    # el primer ataque, la nota más aguda y la última son "core" por defecto
    if notes:
        notes[0].tag = notes[0].tag or "core"
        top = max(notes, key=lambda n: n.deg)
        top.tag = top.tag or "core"
        notes[-1].tag = notes[-1].tag or "core"
    return Motif(mid, function, family, mode, int(bars * TICKS_PER_BAR), notes, style, ending)


def build_library() -> List[Motif]:
    L = []
    a = L.append
    # ======================= HOOKS de 1 compás =============================
    # rectos (corcheas / semicorcheas)
    a(_m("zh01_arco_octava", "HOOK", "straight", "shift", 1, "s",
         "0/2/7 2/2/4 4/2/2 6/2/4 8/4/7 12/2/4 14/2/2", 1.0))
    a(_m("zh02_1b34b3", "HOOK", "straight", "hold", 1, "s",
         "0/3/0 3/3/2 6/2/3 8/6/2 14/2/0", 0.9))            # el ejemplo del brief
    a(_m("zh03_repetida_5", "HOOK", "straight", "shift", 1, "s",
         "0/2/4 2/2/4 4/2/4 6/2/5 8/6/4 14/2/2", 0.95))
    a(_m("zh04_llamada_octava", "HOOK", "straight", "shift", 1, "s",
         "0/4/0 4/2/7 6/2/4 8/4/2 12/4/1", 0.9))
    a(_m("zh05_sube_arpegio", "HOOK", "straight", "shift", 1, "s",
         "0/2/0 2/2/2 4/2/4 6/4/7 10/2/6 12/4/4", 0.9))
    a(_m("zh06_pedal_arriba", "HOOK", "straight", "hold", 1, "s",
         "0/2/7 2/2/4 4/2/7 6/2/4 8/2/7 10/2/5 12/4/4", 0.95))
    a(_m("zh07_negras_tranqui", "HOOK", "straight", "shift", 1, "s",
         "0/4/4 4/4/2 8/4/1 12/4/2", 0.85))
    a(_m("zh08_bajada_escalera", "HOOK", "straight", "hold", 1, "s",
         "0/2/4 2/2/3 4/4/2 8/2/2 10/2/1 12/4/0", 0.85))
    a(_m("zh09_salto_y_vuelta", "HOOK", "straight", "shift", 1, "s",
         "0/2/2 2/2/7 4/4/4 8/2/2 10/2/4 12/4/0", 0.9))
    a(_m("zh10_campana", "HOOK", "straight", "hold", 1, "s",
         "0/6/9 6/2/7 8/6/4 14/2/7", 0.8))
    # sincopados (desplazados, 3-3-2, contratiempos)
    a(_m("zh11_tresillo_332", "HOOK", "sync", "shift", 1, "s",
         "0/3/4 3/3/4 6/4/2 10/2/4 12/4/0", 1.0))
    a(_m("zh12_contratiempo", "HOOK", "sync", "shift", 1, "s",
         "2/2/4 4/2/7 6/4/4 10/2/2 12/2/4 14/2/2", 0.95))
    a(_m("zh13_empuje", "HOOK", "sync", "hold", 1, "s",
         "0/3/2 3/3/4 6/3/2 9/3/0 12/4/2", 0.9))
    a(_m("zh14_sinc_octava", "HOOK", "sync", "shift", 1, "s",
         "0/2/0 3/2/7 6/2/4 8/2/2 11/2/4 14/2/2", 0.9))
    a(_m("zh15_respiro", "HOOK", "sync", "shift", 1, "s",
         "1/2/2 3/2/4 5/5/7 10/2/4 12/4/2", 0.85))
    # tresillos
    a(_m("zh16_tres_arpegio", "HOOK", "triplet", "shift", 1, "t",
         "0/1/0 1/1/2 2/1/4 3/3/7 6/1/4 7/1/2 8/4/4", 0.9))
    a(_m("zh17_tres_repetida", "HOOK", "triplet", "hold", 1, "t",
         "0/2/4 2/1/4 3/3/2 6/2/4 8/1/4 9/3/5", 0.85))
    a(_m("zh18_tres_ola", "HOOK", "triplet", "shift", 1, "t",
         "0/2/7 2/1/4 3/2/2 5/1/4 6/3/7 9/3/4", 0.9))
    # mixto recto + tresillo (ticks crudos)
    a(_m("zh19_mixto_roll", "HOOK", "triplet", "shift", 1, "k",
         "0/6/4 6/6/2 12/4/4 16/4/5 20/4/4 24/12/7 36/6/4 42/6/2", 0.9))
    a(_m("zh20_mixto_llamada", "HOOK", "sync", "shift", 1, "k",
         "0/9/0 9/9/2 18/6/4 24/4/7 28/4/6 32/4/4 36/12/2", 0.9))

    # ---- brief modo ZAYTOVEN: entradas fuera del 1, notas repetidas, ámbito <= 6ta
    a(_m("zh25_y_del_1_repetidas", "HOOK", "sync", "shift", 1, "s",
         "2/2/4 4/2/4 6/4/2 10/2/4 12/4/0", 1.0))
    a(_m("zh26_y_del_2", "HOOK", "sync", "shift", 1, "s",
         "6/2/2 8/2/4 10/2/4 12/3/2 15/1/0", 0.95))
    a(_m("zh27_anacrusa_repetida", "HOOK", "straight", "shift", 1, "s",
         "-2/2/-1 0/2/0 2/2/0 4/4/2 8/2/0 10/6/-1", 0.95))
    a(_m("zh28_repetida_sincopada", "HOOK", "sync", "hold", 1, "s",
         "0/3/4 3/3/4 6/2/4 8/4/2 12/2/3 14/2/2", 1.0))
    a(_m("zh29_tres_entra_tarde", "HOOK", "triplet", "shift", 1, "t",
         "1/1/4 2/1/4 3/2/2 5/1/4 6/3/0 9/3/2", 0.95))
    a(_m("zh30_respira_y_contesta", "HOOK", "sync", "shift", 1, "s",
         "0/2/2 2/2/2 4/2/4 6/6/2 12/2/1 14/2/0", 0.9))

    # ---- ronda 2: lo que gustó en el A/B (EJ17, EJ20, EJ02): repetidas, vecinas, roll, espacio
    a(_m("zh31_repetidas_vecina", "HOOK", "straight", "hold", 1, "s",
         "0/2/4 2/2/4 4/2/5 6/2/4 8/6/2 14/2/4", 1.0))
    a(_m("zh32_corcheas_que_bajan", "HOOK", "straight", "hold", 1, "s",
         "0/3/2 3/3/2 6/2/2 8/2/1 10/2/0 12/4/-1", 0.95))
    a(_m("zh33_cuatro_y_silencio", "HOOK", "straight", "hold", 1, "s",
         "0/2/4 2/2/4 4/2/5 6/6/2", 1.0))
    a(_m("zh34_tres_repetida_vecina", "HOOK", "triplet", "hold", 1, "t",
         "0/1/4 1/1/4 2/1/5 3/3/4 6/1/2 7/1/2 8/4/0", 0.95))
    a(_m("zh35_anacrusa_y_vecina", "HOOK", "sync", "hold", 1, "s",
         "-3/3/-1 0/2/0 2/2/0 4/2/1 6/2/0 8/8/2", 1.0))
    a(_m("zh36_arriba_sincopada", "HOOK", "sync", "hold", 1, "s",
         "1/2/7 3/2/7 5/3/6 8/2/7 10/6/4", 0.95))
    a(_m("zh37_roll_y_repetidas", "HOOK", "triplet", "hold", 1, "k",
         "0/2/5 2/2/4 4/4/4 8/4/4 12/6/2 18/6/4 24/6/2 30/18/0", 0.95))
    a(_m("zh38_llamada_y_silencio", "HOOK", "straight", "hold", 2, "s",
         "0/2/4 2/2/4 4/2/4 6/2/5 8/8/4 16/2/2 18/2/1 20/4/0", 1.0))
    a(_m("zh39_pregunta_repetida", "HOOK", "sync", "hold", 2, "s",
         "2/2/2 4/2/2 6/2/2 8/4/4 12/4/2 18/2/1 20/2/1 22/6/0", 0.95))

    # ======================= HOOKS de 2 compases ===========================
    a(_m("zh21_pregunta_resp", "HOOK", "straight", "shift", 2, "s",
         "0/2/4 2/2/2 4/2/4 6/4/7 10/6/4 16/2/4 18/2/2 20/2/4 22/4/2 26/6/0", 1.0))
    a(_m("zh22_largo_sinc", "HOOK", "sync", "hold", 2, "s",
         "0/3/2 3/3/4 6/6/7 12/4/4 16/3/2 19/3/4 22/4/5 26/6/4", 0.9))
    a(_m("zh23_tres_largo", "HOOK", "triplet", "shift", 2, "t",
         "0/2/4 2/1/2 3/3/4 6/2/7 8/4/4 12/2/4 14/1/2 15/3/4 18/6/1", 0.85))
    a(_m("zh24_tranqui_largo", "HOOK", "straight", "hold", 2, "s",
         "0/4/7 4/4/4 8/8/2 16/4/7 20/4/5 24/8/4", 0.85))

    # ======================= RESPUESTAS (medio compás) =====================
    a(_m("zr01_baja_corta", "RESPONSE", "straight", "shift", 0.5, "s", "0/2/4 2/2/2 4/4/0"))
    a(_m("zr02_sube_corta", "RESPONSE", "straight", "shift", 0.5, "s", "0/2/0 2/2/2 4/4/4"))
    a(_m("zr03_vecina", "RESPONSE", "straight", "shift", 0.5, "s", "0/2/2 2/2/1 4/4/2"))
    a(_m("zr04_octava", "RESPONSE", "straight", "shift", 0.5, "s", "0/4/7 4/4/4"))
    a(_m("zr05_sinc", "RESPONSE", "sync", "shift", 0.5, "s", "1/2/4 3/2/2 5/3/4"))
    a(_m("zr06_contra", "RESPONSE", "sync", "shift", 0.5, "s", "2/2/7 4/4/4"))
    a(_m("zr07_tres_baja", "RESPONSE", "triplet", "shift", 0.5, "t", "0/1/4 1/1/2 2/1/0 3/3/2"))
    a(_m("zr08_tres_sube", "RESPONSE", "triplet", "shift", 0.5, "t", "0/1/2 1/1/4 2/4/7"))
    a(_m("zr09_repetida", "RESPONSE", "straight", "shift", 0.5, "s", "0/2/4 2/2/4 4/4/2"))
    a(_m("zr10_pausa", "RESPONSE", "sync", "shift", 0.5, "s", "3/2/2 5/3/0"))

    # ======================= FINALES =======================================
    # parciales (dejan abierto: 5ta o 9na) - compás 4
    a(_m("ze01_abre_5", "ENDING", "straight", "shift", 0.5, "s", "0/2/2 2/6/4", ending="partial"))
    a(_m("ze02_abre_9", "ENDING", "straight", "shift", 0.5, "s", "0/2/2 2/2/0 4/4/1", ending="partial"))
    a(_m("ze03_abre_sinc", "ENDING", "sync", "shift", 0.5, "s", "1/3/2 4/4/4", ending="partial"))
    a(_m("ze04_abre_tres", "ENDING", "triplet", "shift", 0.5, "t", "0/1/2 1/1/1 2/4/4", ending="partial"))
    # finales (resuelven a la tónica) - compás 8
    a(_m("ze05_cierra_baja", "ENDING", "straight", "hold", 0.5, "s", "0/2/2 2/2/1 4/4/0", ending="final"))
    a(_m("ze06_cierra_5_1", "ENDING", "straight", "hold", 0.5, "s", "0/4/4 4/4/0", ending="final"))
    a(_m("ze07_cierra_sinc", "ENDING", "sync", "hold", 0.5, "s", "0/3/2 3/5/0", ending="final"))
    a(_m("ze08_cierra_tres", "ENDING", "triplet", "hold", 0.5, "t", "0/1/4 1/1/2 2/1/1 3/3/0", ending="final"))
    a(_m("ze09_cierra_sensible", "ENDING", "straight", "hold", 0.5, "s", "0/2/1 2/2/-1 4/4/0", ending="final"))
    # cierres en 3ra o 5ta (no todo termina en la tónica)
    a(_m("ze10_cierra_3ra", "ENDING", "straight", "hold", 0.5, "s", "0/2/4 2/2/3 4/4/2", ending="final"))
    a(_m("ze11_cierra_5ta", "ENDING", "sync", "hold", 0.5, "s", "1/2/2 3/2/3 5/3/4", ending="final"))
    a(_m("ze12_cierra_3ra_tres", "ENDING", "triplet", "hold", 0.5, "t", "0/1/0 1/1/1 2/4/2", ending="final"))

    # ======================= PICKUPS (anacrusa, tiempos negativos) =========
    a(_m("zp01_dos_sube", "PICKUP", "straight", "shift", 0.25, "s", "-2/1/-3 -1/1/-1"))
    a(_m("zp02_una", "PICKUP", "straight", "shift", 0.25, "s", "-1/1/-1"))
    a(_m("zp03_tres", "PICKUP", "triplet", "shift", 0.25, "k", "-6/2/-3 -4/2/-2 -2/2/-1"))
    a(_m("zp04_octava_baja", "PICKUP", "sync", "shift", 0.25, "s", "-2/2/-7"))

    # ======================= ARPEGIOS / FILLS (conexiones) ================
    a(_m("za01_arp_sube", "ARPEGGIO", "straight", "shift", 0.5, "s", "0/2/0 2/2/2 4/2/4 6/2/7"))
    a(_m("za02_arp_baja", "ARPEGGIO", "straight", "shift", 0.5, "s", "0/2/7 2/2/4 4/2/2 6/2/0"))
    a(_m("za03_arp_tres", "ARPEGGIO", "triplet", "shift", 0.5, "t", "0/1/0 1/1/2 2/1/4 3/1/7 4/1/4 5/1/2"))
    a(_m("za04_arp_ida_vuelta", "ARPEGGIO", "straight", "shift", 0.5, "s", "0/1/2 1/1/4 2/1/7 3/1/4 4/4/2"))

    # ======================= PEDALES =======================================
    a(_m("zd01_pedal_5", "PEDAL", "straight", "hold", 1, "s", "0/2/4 4/2/4 8/2/4 12/2/4", 0.7))
    a(_m("zd02_pedal_oct", "PEDAL", "sync", "hold", 1, "s", "0/3/7 3/3/4 6/2/7 8/3/7 11/3/4 14/2/7", 0.75))
    return L


LIBRARY = build_library()


def by_function(fn: str, length_bars=None):
    out = [m for m in LIBRARY if m.function == fn]
    if length_bars is not None:
        out = [m for m in out if abs(m.bars - length_bars) < 1e-6]
    return out
