"""Transformaciones de VARIATION sobre un motivo (en grados, antes de adaptar
a los acordes). Cada una tiene un 'costo' = cuánto se aleja de la figura
original. HOOK limita el costo máximo permitido.
"""
import random
from .motif_library import MotifNote

COST = {
    "Repeat": 0,
    "ChangeLastNote": 1,
    "AddPickup": 1,
    "ChangeOneInterval": 2,
    "RhythmicVariation": 2,
    "OctaveShift": 2,
    "AddResponse": 3,
    "ReverseContour": 4,
}


def _clone(notes):
    return [n.clone() for n in notes]


def change_last_note(notes, rng, **_):
    out = _clone(notes)
    last = out[-1]
    # mover a otra nota del acorde vecina (±2 grados); nunca la misma
    last.deg += rng.choice([-2, 2])
    return out


def change_one_interval(notes, rng, **_):
    out = _clone(notes)
    inner = [n for n in out[1:-1] if n.tag != "core"] or out[1:-1]
    if not inner:
        return change_last_note(notes, rng)
    n = rng.choice(inner)
    n.deg += rng.choice([-1, 1, -2, 2])
    return out


def octave_shift(notes, rng, half_only=True, **_):
    """Sube/baja la octava. Por defecto solo la segunda mitad: la llamada queda
    igual y la respuesta cambia de registro (más reconocible que mover todo)."""
    out = _clone(notes)
    if not out:
        return out
    length = max(n.start + n.dur for n in out)
    sign = rng.choice([1, -1])
    for n in out:
        if not half_only or n.start >= length // 2:
            n.deg += 7 * sign
    return out


def rhythmic_variation(notes, rng, groove=None, **_):
    out = _clone(notes)
    if groove is not None and groove.displace_one(out, rng):
        return out
    # alternativa: partir una nota larga en dos (nota repetida, muy pianística)
    longs = [n for n in out if n.dur >= 6]
    if not longs:
        return out
    n = rng.choice(longs)
    half = n.dur // 2
    out.append(MotifNote(n.start + half, n.dur - half, n.deg, n.vel * 0.9, "var", n.alt))
    n.dur = half
    out.sort(key=lambda x: x.start)
    return out


def add_pickup(notes, rng, pickup=None, **_):
    out = _clone(notes)
    if pickup is None:
        return out
    first = out[0].deg if out else 0
    for p in pickup.notes:
        # la anacrusa se arma hacia la primera nota del motivo
        out.append(MotifNote(p.start, p.dur, first + p.deg, 0.65, "pickup"))
    out.sort(key=lambda x: x.start)
    return out


def add_response(notes, rng, response=None, length=48, **_):
    """Reemplaza la última mitad por una respuesta corta de la biblioteca."""
    if response is None:
        return _clone(notes)
    cut = length - response.length
    out = [n for n in _clone(notes) if n.start < cut]
    for n in out:
        if n.start + n.dur > cut:
            n.dur = max(2, cut - n.start)
    anchor = out[-1].deg if out else 0
    # la respuesta arranca cerca de donde terminó la llamada
    base = round((anchor - response.notes[0].deg) / 7) * 7
    for r in response.notes:
        out.append(MotifNote(cut + r.start, r.dur, base + r.deg, 0.75, "resp"))
    return out


def reverse_contour(notes, rng, **_):
    out = _clone(notes)
    d0 = out[0].deg
    for n in out:
        n.deg = 2 * d0 - n.deg
    # que no se hunda: recentrar una octava si queda muy abajo
    if min(n.deg for n in out) < -5:
        for n in out:
            n.deg += 7
    return out


FUNCS = {
    "Repeat": lambda notes, rng, **k: _clone(notes),
    "ChangeLastNote": change_last_note,
    "ChangeOneInterval": change_one_interval,
    "OctaveShift": octave_shift,
    "RhythmicVariation": rhythmic_variation,
    "AddPickup": add_pickup,
    "AddResponse": add_response,
    "ReverseContour": reverse_contour,
}


def choose_transforms(budget: float, rng: random.Random, allow_pickup=True):
    """Elige 0..2 transformaciones cuyo costo total no supere el presupuesto.
    Preferimos usar el presupuesto (si hay espacio para variar, se varía) pero
    sin pasarnos: HOOK manda sobre VARIATION."""
    if budget < 1:
        return ["Repeat"]
    names = [n for n in COST if n != "Repeat" and COST[n] <= budget]
    if not allow_pickup and "AddPickup" in names:
        names.remove("AddPickup")
    if not names:
        return ["Repeat"]
    # peso mayor a las que se acercan al presupuesto
    weights = [1 + COST[n] for n in names]
    first = rng.choices(names, weights)[0]
    chosen = [first]
    rest = budget - COST[first]
    second = [n for n in names if n != first and COST[n] <= rest and n not in ("AddResponse", "ReverseContour")]
    if second and rest >= 1.5 and rng.random() < 0.5:
        chosen.append(rng.choice(second))
    return chosen
