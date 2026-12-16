"""Exportación: LEAD.mid + JSON de la generación + preview de audio.

El preview es solo para escuchar la melodía en contexto: piano para el lead,
acordes suaves y una raíz grave siguiendo la progresión guía. Sin batería:
el plugin no genera drums. En la Fase 1 el
único MIDI exportado es LEAD.mid.
"""
import json
from dataclasses import asdict
import mido
import numpy as np
from .theory import TICKS_PER_BAR, CHORD_SYMBOL, NOTE_NAMES, degree_to_semitones, note_name, deg_semi

PPQ = 96
TICK_SCALE = PPQ * 4 // TICKS_PER_BAR   # 8 ticks MIDI por tick de grilla


def write_lead_mid(comp, path):
    mf = mido.MidiFile(ticks_per_beat=PPQ)
    tr = mido.MidiTrack()
    mf.tracks.append(tr)
    tr.append(mido.MetaMessage("track_name", name="LEAD", time=0))
    tr.append(mido.MetaMessage("set_tempo", tempo=mido.bpm2tempo(comp.params.bpm), time=0))
    tr.append(mido.MetaMessage("time_signature", numerator=4, denominator=4, time=0))
    ev = []
    for n in comp.notes:
        on = n.tick * TICK_SCALE
        off = (n.tick + n.dur) * TICK_SCALE - 1   # legato sin pisarse
        ev.append((on, 1, mido.Message("note_on", note=n.midi, velocity=n.vel)))
        ev.append((off, 0, mido.Message("note_off", note=n.midi, velocity=0)))
    ev.sort(key=lambda e: (e[0], e[1]))
    t = 0
    for at, _, msg in ev:
        msg.time = at - t
        t = at
        tr.append(msg)
    tr.append(mido.MetaMessage("end_of_track", time=0))
    mf.save(path)


def describe(comp):
    p = comp.params
    key = NOTE_NAMES[p.rootNote] + "m"
    return {
        "key": key,
        "params": asdict(p),
        "progression": comp.progression_name,
        "chords_by_bar": [getattr(c, "symbol", CHORD_SYMBOL.get(int(c), "?")) for c in comp.chords],
        "form": comp.plan[0].get("form", "") if comp.plan else "",
        "motif_memory": [m.to_dict() for m in comp.ctx.memory] if comp.ctx else [],
        "hook": {
            "id": comp.hook.id, "family": comp.hook.family, "mode": comp.hook.mode,
            "bars": comp.hook.bars,
            "notes": [dict(start=n.start, dur=n.dur, deg=n.deg, tag=n.tag) for n in comp.hook.notes],
        },
        "plan": comp.plan,
        "score": comp.score,
        "candidate": comp.candidate,
        "lead": [dict(tick=n.tick, dur=n.dur, note=note_name(n.midi), vel=n.vel, tag=n.tag, func=n.func)
                 for n in comp.notes],
    }


def write_json(comp, path):
    with open(path, "w") as f:
        json.dump(describe(comp), f, indent=1, ensure_ascii=False)


# --------------------------- preview de audio -------------------------------
SR = 44100


def _mtof(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def _piano(freq, dur_s, vel):
    n = int(SR * (dur_s + 0.6))
    t = np.arange(n) / SR
    env = np.exp(-t * 3.2) * (1 - np.exp(-t * 400))
    rel = np.clip((dur_s + 0.15 - t) / 0.15, 0, 1)
    env = env * np.maximum(rel, np.exp(-t * 9))
    s = (np.sin(2 * np.pi * freq * t) + 0.45 * np.sin(4 * np.pi * freq * t) * np.exp(-t * 2)
         + 0.2 * np.sin(6 * np.pi * freq * t) * np.exp(-t * 4) + 0.08 * np.sin(8 * np.pi * freq * t) * np.exp(-t * 6))
    return s * env * (vel / 127.0)


def _pad(freq, dur_s, amp):
    n = int(SR * dur_s)
    t = np.arange(n) / SR
    env = np.minimum(1, t / 0.05) * np.minimum(1, (dur_s - t) / 0.1)
    return (np.sin(2 * np.pi * freq * t) + 0.3 * np.sin(4 * np.pi * freq * t)) * env * amp


def render_preview(comp, wav_path, loops=2):
    import wave
    p = comp.params
    sec_per_tick = 60.0 / p.bpm / 12
    bar_s = TICKS_PER_BAR * sec_per_tick
    total = bar_s * p.bars * loops + 1.5
    out = np.zeros(int(SR * total) + SR)
    root_pc = p.rootNote
    for L in range(loops):
        off = L * p.bars * bar_s
        # acordes guía (tríadas en registro medio-bajo) + raíz grave
        for b, r in enumerate(comp.chords):
            st = int(SR * (off + b * bar_s))
            degs = [r, r + 2, r + 4] + ([r + 6] if getattr(r, "has_seventh", False) else [])
            for d in degs:
                m = 48 + root_pc + deg_semi(d, r)
                while m > 60:
                    m -= 12
                seg = _pad(_mtof(m), bar_s, 0.07)
                out[st:st + len(seg)] += seg
            mb = 36 + root_pc + degree_to_semitones(r)
            while mb > 43:
                mb -= 12
            seg = _pad(_mtof(mb), bar_s * 0.95, 0.16)
            out[st:st + len(seg)] += seg
        # lead
        for n in comp.notes:
            st = int(SR * (off + n.tick * sec_per_tick))
            seg = _piano(_mtof(n.midi), n.dur * sec_per_tick, n.vel) * 0.32
            out[st:st + len(seg)] += seg
    out = out[: int(SR * total)]
    out = out / max(1e-6, np.max(np.abs(out))) * 0.89
    pcm = (out * 32767).astype(np.int16)
    with wave.open(wav_path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
