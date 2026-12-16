"""Teoría básica compartida: escala, acordes, grilla de tiempo.

Grilla: 48 ticks por compás (12 por negra).
  semicorchea = 3 ticks, corchea = 6, negra = 12
  tresillo de corchea = 4 ticks, tresillo de semicorchea = 2 ticks
Así conviven rectas y tresillos sin redondear nada.
"""

TICKS_PER_BAR = 48
TICKS_PER_BEAT = 12
S16 = 3   # semicorchea
T8 = 4    # tresillo de corchea
T16 = 2   # tresillo de semicorchea

# Menor natural (eólico). Grados 0..6 = 1 2 b3 4 5 b6 b7
MINOR = [0, 2, 3, 5, 7, 8, 10]
DEGREE_NAMES = ["1", "2", "b3", "4", "5", "b6", "b7"]
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

# Acordes diatónicos que usa ZAYTOVEN (raíz en grados de la escala menor)
CHORD_SYMBOL = {0: "i", 1: "ii°", 2: "III", 3: "iv", 4: "v", 5: "VI", 6: "VII"}


class Chord(int):
    """Un acorde ES su raíz (grado 0..6 en la escala menor), así todo el código
    que trabaja con raíces sigue igual, y además sabe su calidad:
      ''      tríada diatónica          'm7'   menor con 7ma
      'maj7'  mayor con 7ma mayor       '7'    dominante (V7: lleva la sensible)
    """
    def __new__(cls, root, quality=""):
        obj = int.__new__(cls, root)
        obj.quality = quality
        return obj

    def __repr__(self):
        return f"Chord({int(self)},{self.quality!r})"

    @property
    def symbol(self):
        base = {0: "i", 1: "ii", 2: "III", 3: "iv", 4: "V" if self.quality == "7" else "v",
                5: "VI", 6: "VII"}[int(self) % 7]
        return base + {"": "", "m7": "7", "maj7": "maj7", "7": "7"}.get(self.quality, self.quality)

    @property
    def has_seventh(self):
        return self.quality in ("m7", "maj7", "7")


def chord_scale(chord) -> list:
    """Escala POR ACORDE (semitonos de cada grado 0..6 desde la tónica).
    Base: menor natural. Sobre V7: menor armónica (el 7° grado sube: G#)."""
    sc = list(MINOR)
    if getattr(chord, "quality", "") == "7" and int(chord) % 7 == 4:
        sc[6] = 11
    return sc


def deg_semi(deg: int, chord=None) -> int:
    """Grado -> semitonos desde la tónica, usando la escala del acorde."""
    sc = chord_scale(chord) if chord is not None else MINOR
    octave, idx = divmod(deg, 7)
    return sc[idx] + 12 * octave


def anchor_degrees(chord):
    """Notas ancla (mod 7): raíz, 3ra, 5ta y, si el acorde la tiene, 7ma."""
    r = int(chord) % 7
    out = {r, (r + 2) % 7, (r + 4) % 7}
    if getattr(chord, "has_seventh", False):
        out.add((r + 6) % 7)
    return out


def anchor_pcs(chord):
    return {deg_semi(d, chord) % 12 for d in anchor_degrees(chord)}


def degree_to_semitones(deg: int) -> int:
    """Grado diatónico (cualquier entero) -> semitonos desde la tónica."""
    octave, idx = divmod(deg, 7)
    return MINOR[idx] + 12 * octave


def degree_to_midi(deg: int, root_pc: int, base_octave_midi: int = 60) -> int:
    return base_octave_midi + root_pc + degree_to_semitones(deg)


def chord_tone_degrees(chord_root):
    """Grados (mod 7) de las notas del acorde (tríada + 7ma si la tiene)."""
    return anchor_degrees(chord_root)


def chord_pcs(chord_root):
    return anchor_pcs(chord_root)


def is_strong(tick: int) -> bool:
    """Tiempo fuerte = arranque de negra."""
    return tick % TICKS_PER_BEAT == 0


def semitone_clash(deg: int, chord_root, allow_ninth: bool = False) -> bool:
    """True si la nota queda a un semitono de una nota del acorde (y no es del acorde).
    La 9na es tensión: solo se acepta apoyada si allow_ninth (y entonces tiene que resolver)."""
    pc = deg_semi(deg, chord_root) % 12
    cps = anchor_pcs(chord_root)
    if pc in cps:
        return False
    root_pc = deg_semi(int(chord_root), chord_root) % 12
    if allow_ninth and (pc - root_pc) % 12 == 2:
        return False
    return any((pc - c) % 12 in (1, 11) for c in cps)


def is_anchor(deg: int, chord) -> bool:
    return deg_semi(deg, chord) % 12 in anchor_pcs(chord)


def note_name(midi: int) -> str:
    return f"{NOTE_NAMES[midi % 12]}{midi // 12 - 1}"


LONG_NOTE = 9   # corchea con puntillo o más: se escucha como nota "apoyada"


def is_exposed(tick: int, dur: int) -> bool:
    """Nota expuesta = cae en tiempo fuerte o dura lo suficiente para sonar
    contra el acorde. Las corcheas de paso en tiempo débil no cuentan."""
    return is_strong(tick) or dur >= LONG_NOTE
