"""MusicalValidator.

Dos partes:
 1) Controles duros (los del validador Python anterior que describe el brief):
    choques de semitono, notas fuera de escala, saltos > octava, costura del loop.
    Si fallan, la candidata se descarta.
 2) Puntuación musical (0..1 cada una) para preferir melodías memorables:
    motif consistency, rhythmic identity, harmonic fit, phrase direction,
    repetition quality, ending quality, register balance.

En la Fase 1 no hay acordes ni bajo exportados, así que "acordes tapando la
melodía" y "racimos en voicings" quedan para la Fase 3.
"""
from .theory import TICKS_PER_BAR, is_strong, is_exposed, semitone_clash, chord_tone_degrees, degree_to_semitones

WEIGHTS = {
    "motif_consistency": 0.20,
    "rhythmic_identity": 0.18,
    "harmonic_fit": 0.16,
    "phrase_direction": 0.12,
    "repetition_quality": 0.12,
    "ending_quality": 0.12,
    "register_balance": 0.10,
}


def _bar_onsets(notes, bar):
    lo, hi = bar * TICKS_PER_BAR, (bar + 1) * TICKS_PER_BAR
    return frozenset(n.tick - lo for n in notes if lo <= n.tick < hi)


def _bar_intervals(notes, bar):
    lo, hi = bar * TICKS_PER_BAR, (bar + 1) * TICKS_PER_BAR
    ms = [n.midi for n in notes if lo <= n.tick < hi]
    return tuple(b - a for a, b in zip(ms, ms[1:]))


def _jaccard(a, b):
    if not a and not b:
        return 1.0
    return len(a & b) / max(len(a | b), 1)


def _interval_sim(a, b):
    if not a or not b:
        return 0.0
    n = min(len(a), len(b))
    same = sum(1 for x, y in zip(a[:n], b[:n]) if x == y)
    close = sum(1 for x, y in zip(a[:n], b[:n]) if x != y and abs(x - y) <= 2)
    return (same + 0.5 * close) / max(len(a), len(b))


class MusicalValidator:
    def hard_checks(self, comp):
        notes, chords = comp.notes, comp.chords
        problems = []
        clashes = 0
        unresolved = 0
        for i, n in enumerate(notes):
            nxt = notes[i + 1] if i + 1 < len(notes) else None
            # resuelve en el tiempo siguiente (hasta dos tiempos si la tensión es larga)
            resolves = nxt is not None and 1 <= abs(nxt.midi - n.midi) <= 2 and nxt.tick - n.tick <= 24
            if getattr(n, "func", "") == "ornament" and n.dur <= 3:
                # grace note / vuelta: dura un suspiro y cae por grado (o en su misma nota)
                ok_orn = nxt is not None and abs(nxt.midi - n.midi) <= 2 and nxt.tick - n.tick <= 12
                if not ok_orn:
                    unresolved += 1
                continue
            if n.alt or "tension" in n.tag or getattr(n, "func", "") == "tension":
                # tensión / cromatismo intencional: tiene que resolver por grado conjunto
                if not resolves:
                    unresolved += 1
                continue
            if is_exposed(n.tick, n.dur) and semitone_clash(n.deg, chords[n.bar]):
                clashes += 1
        if unresolved:
            problems.append(f"{unresolved} tensiones o cromatismos sin resolver")
        # fuera de escala: la escala se mira POR ACORDE (G# solo sobre E7)
        from .theory import chord_scale
        outside = 0
        for n in notes:
            if n.alt:
                continue
            sounding = chords[min(n.tick // TICKS_PER_BAR, len(chords) - 1)]
            sc = {(x + comp.params.rootNote) % 12 for x in chord_scale(sounding)}
            if n.midi % 12 not in sc:
                outside += 1
        if outside:
            problems.append(f"{outside} notas fuera de la escala del acorde")
        if clashes:
            problems.append(f"{clashes} choques de semitono en tiempo fuerte")
        # fuera de escala: en Fase 1 todo es diatónico salvo la sensible del final
        # los saltos se miden entre notas estructurales: un grace o una aproximación
        # pegada a su destino no es un salto de la melodía
        struct = [n for n in notes if getattr(n, "func", "") not in ("ornament", "chromatic")] or notes
        leaps = sum(1 for a, b in zip(struct, struct[1:]) if abs(b.midi - a.midi) > 12)
        if leaps:
            problems.append(f"{leaps} saltos de más de una octava")
        seam = abs(notes[0].midi - notes[-1].midi) if notes else 0
        # la costura importa en loops de 4+ compases; un par CALL+RESPUESTA es una audición
        if seam > 12 and comp.params.bars >= 4:
            problems.append(f"costura del loop de {seam} semitonos")
        empty = [b for b in range(comp.params.bars) if not _bar_onsets(notes, b)]
        if len(empty) > 1:
            problems.append(f"{len(empty)} compases vacíos")
        return problems

    def evaluate(self, comp):
        notes, plan, bars = comp.notes, comp.plan, comp.params.bars
        problems = self.hard_checks(comp)
        s = {}

        # --- motif consistency: los compases que el plan dice "A" se parecen a A
        a_bars = [sl["bar"] for sl in plan if sl["src"] == "A"]
        ref = a_bars[0] if a_bars else 0
        sims = []
        for b in a_bars[1:]:
            sims.append(0.5 * _jaccard(_bar_onsets(notes, ref), _bar_onsets(notes, b)) +
                        0.5 * _interval_sim(_bar_intervals(notes, ref), _bar_intervals(notes, b)))
        target_sim = 0.55 + 0.4 * comp.params.hook / 100  # HOOK alto pide más parecido
        mean_sim = sum(sims) / len(sims) if sims else 1.0
        s["motif_consistency"] = max(0.0, 1 - abs(mean_sim - target_sim) * 1.6)

        # --- rhythmic identity: cuántos compases repiten un patrón rítmico ya oído
        seen, reused = [], 0
        for b in range(bars):
            on = _bar_onsets(notes, b)
            if any(_jaccard(on, o) >= 0.7 for o in seen):
                reused += 1
            seen.append(on)
        s["rhythmic_identity"] = min(1.0, reused / max(bars * 0.5, 1))

        # --- harmonic fit: notas fuertes que son notas del acorde
        strong = [n for n in notes if is_strong(n.tick)]
        ct = sum(1 for n in strong if n.deg % 7 in chord_tone_degrees(comp.chords[n.bar]))
        s["harmonic_fit"] = ct / max(len(strong), 1)

        # --- phrase direction: cada frase de 4 compases tiene un punto alto
        # que no está en el primer compás, y la frase termina más abajo que su pico
        ph = []
        for start in range(0, bars, 4):
            seg = [n for n in notes if start * TICKS_PER_BAR <= n.tick < (start + 4) * TICKS_PER_BAR]
            if not seg:
                continue
            peak = max(seg, key=lambda n: n.midi)
            peak_bar = peak.tick // TICKS_PER_BAR - start
            v = 0.5 + (0.25 if peak_bar >= 1 else 0) + (0.25 if seg[-1].midi < peak.midi else 0)
            ph.append(v)
        s["phrase_direction"] = sum(ph) / len(ph) if ph else 0

        # --- repetition quality: repetir sí, pero que la segunda mitad no sea
        # una copia exacta de la primera (A A' necesita un cambio que se note)
        first = [(n.tick, n.midi) for n in notes if n.tick < 4 * TICKS_PER_BAR]
        second = [(n.tick - 4 * TICKS_PER_BAR, n.midi) for n in notes if n.tick >= 4 * TICKS_PER_BAR]
        same = len(set(first) & set(second)) / max(len(set(first) | set(second)), 1)
        s["repetition_quality"] = 1.0 - abs(same - 0.65) * 1.5
        s["repetition_quality"] = max(0.0, min(1.0, s["repetition_quality"]))

        # --- ending: la última nota es tónica (o 5ta), en tiempo fuerte o larga
        last = notes[-1] if notes else None
        e = 0.0
        if last:
            # tónica, 3ra o 5ta cierran (no resolver siempre en la tónica)
            if last.deg % 7 == 0:
                e += 0.6
            elif last.deg % 7 in (2, 4):
                e += 0.5
            if is_strong(last.tick) or last.dur >= 6:
                e += 0.25
            if len(notes) > 1 and abs(last.midi - notes[-2].midi) <= 4:
                e += 0.15
        s["ending_quality"] = min(1.0, e)

        # --- register balance: ámbito total entre 7 y 19 semitonos
        mids = [n.midi for n in notes]
        rng_ = max(mids) - min(mids) if mids else 0
        s["register_balance"] = 1.0 if 7 <= rng_ <= 19 else max(0.0, 1 - abs(rng_ - 13) / 13)

        total = sum(WEIGHTS[k] * s[k] for k in WEIGHTS)
        return {"rejected": bool(problems), "problems": problems,
                "total": round(total, 4), **{k: round(v, 3) for k, v in s.items()}}
