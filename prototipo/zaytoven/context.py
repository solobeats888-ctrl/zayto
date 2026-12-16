"""Contexto musical compartido + memoria del motivo.

Un solo objeto que leen todos los sistemas (selección de motivos, render,
jerarquía de notas, validador, Call & Response), para que nunca decidan cosas
contradictorias. Vive solo durante la composición actual: no hay memoria
permanente ni archivos externos.
"""
from dataclasses import dataclass, field
from typing import List, Optional

from .theory import (TICKS_PER_BAR, TICKS_PER_BEAT, Chord, chord_scale, deg_semi, anchor_degrees,
                     is_anchor, is_strong)


@dataclass
class MotifMemory:
    """Lo que el motor recuerda de un motivo mientras compone."""
    motif_id: str
    length: int
    mode: str
    rhythm: List[int]              # ataques (ticks)
    durations: List[int]
    degrees: List[int]
    intervals: List[int]
    contour: List[int]
    accents: List[int]             # ataques en tiempo fuerte
    anchors: List[int]             # índices de notas estructurales
    register: tuple                # (grado más grave, más agudo)
    birth_chord: Optional[Chord]   # acorde sobre el que nació
    starts_off_one: bool

    @classmethod
    def from_motif(cls, m, chord=None):
        ns = sorted(m.notes, key=lambda n: n.start)
        degs = [n.deg for n in ns]
        base = int(chord) if (chord is not None and m.mode == "shift") else 0
        anchors = [i for i, n in enumerate(ns)
                   if chord is not None and is_anchor(base + n.deg, chord)]
        return cls(m.id, m.length, m.mode, [n.start for n in ns], [n.dur for n in ns], degs,
                   [b - a for a, b in zip(degs, degs[1:])],
                   [(b > a) - (b < a) for a, b in zip(degs, degs[1:])],
                   [n.start for n in ns if is_strong(n.start)], anchors,
                   (min(degs), max(degs)), chord, ns[0].start != 0)

    def similarity(self, notes) -> float:
        """0..1: cuánto se parece una frase a este motivo (ritmo + intervalos)."""
        on = {n.start for n in notes}
        rh = len(on & set(self.rhythm)) / max(len(on | set(self.rhythm)), 1)
        degs = [n.deg for n in sorted(notes, key=lambda n: n.start)]
        iv = [b - a for a, b in zip(degs, degs[1:])]
        k = min(len(iv), len(self.intervals))
        same = sum(1 for a, b in zip(iv[:k], self.intervals[:k]) if a == b)
        near = sum(1 for a, b in zip(iv[:k], self.intervals[:k]) if a != b and abs(a - b) <= 1)
        ivs = (same + 0.5 * near) / max(len(iv), len(self.intervals), 1)
        return 0.5 * rh + 0.5 * ivs

    def to_dict(self):
        d = dict(self.__dict__)
        d["birth_chord"] = getattr(self.birth_chord, "symbol", None)
        return d


@dataclass
class MusicalContext:
    key_root: int
    chords: List[Chord]
    bpm: int
    density: float = 45.0
    tension: float = 30.0
    harmony_level: str = "GOSPEL"
    roles: List[str] = field(default_factory=list)          # rol de frase por compás
    silence_mask: List[tuple] = field(default_factory=list)  # (inicio, fin) donde el lead calla — Fase 2
    instrument_profile: str = "gospel_piano"                 # Fase 5
    section_profile: str = "hook"                            # Fase 5
    memory: List[MotifMemory] = field(default_factory=list)

    @property
    def bars(self):
        return len(self.chords)

    def chord(self, bar):
        return self.chords[max(0, min(bar, self.bars - 1))]

    def prev_chord(self, bar):
        return self.chords[(bar - 1) % self.bars]

    def next_chord(self, bar):
        return self.chords[(bar + 1) % self.bars]

    def chord_at_tick(self, tick):
        return self.chord(tick // TICKS_PER_BAR)

    def scale(self, bar):
        return chord_scale(self.chord(bar))

    def remember(self, motif, chord=None):
        mem = MotifMemory.from_motif(motif, chord if chord is not None else self.chords[0])
        self.memory.append(mem)
        return mem

    @property
    def main_motif(self) -> Optional[MotifMemory]:
        return self.memory[0] if self.memory else None
