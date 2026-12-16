#!/usr/bin/env python3
"""Genera un LEAD.mid de ZAYTOVEN desde la terminal.

Ejemplos:
  python3 generate.py --seed 427
  python3 generate.py --seed 12 --hook 90 --bounce 75 --density 40 --variation 20 --key D --bpm 145
  python3 generate.py --seed 12 --preview     # además arma un .wav para escuchar
"""
import argparse
import os
import subprocess
from zaytoven import ZaytovenCompositionEngine, ZaytovenParameters
from zaytoven.export import write_lead_mid, write_json, render_preview
from zaytoven.theory import NOTE_NAMES


def main():
    ap = argparse.ArgumentParser()
    for name, default in [("hook", 80), ("bounce", 65), ("density", 45), ("variation", 25),
                          ("register", 55), ("chord-movement", 35)]:
        ap.add_argument(f"--{name}", type=float, default=default)
    ap.add_argument("--key", default="D", help="tónica de la escala menor (C, C#, D, ...)")
    ap.add_argument("--bpm", type=int, default=145)
    ap.add_argument("--seed", type=int, default=427)
    ap.add_argument("--out", default="out")
    ap.add_argument("--name", default=None)
    ap.add_argument("--preview", action="store_true")
    a = ap.parse_args()

    p = ZaytovenParameters(hook=a.hook, bounce=a.bounce, density=a.density, variation=a.variation,
                           registerAmount=a.register, chordMovement=a.chord_movement,
                           rootNote=NOTE_NAMES.index(a.key), bpm=a.bpm, seed=a.seed)
    comp = ZaytovenCompositionEngine().generate(p)
    os.makedirs(a.out, exist_ok=True)
    name = a.name or f"ZAYTOVEN_{a.key}m_{a.bpm}bpm_s{a.seed}"
    write_lead_mid(comp, os.path.join(a.out, name + "_LEAD.mid"))
    write_json(comp, os.path.join(a.out, name + ".json"))
    if a.preview:
        wav = os.path.join(a.out, name + ".wav")
        render_preview(comp, wav)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-b:a", "160k",
                        wav[:-4] + ".mp3"], check=True)
        os.remove(wav)
    print(name, comp.progression_name, comp.hook.id, comp.score["total"], comp.score["problems"])


if __name__ == "__main__":
    main()
