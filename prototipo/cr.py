#!/usr/bin/env python3
"""Call & Response desde la terminal. La sesión se guarda en sesion.json dentro
de la carpeta --out, así cada comando sigue donde quedó el anterior.

Flujo manual:
  python3 cr.py call --seed 427 --key D --bpm 145     # nuevo CALL (+ preview)
  python3 cr.py call                                  # otro CALL (si no está bloqueado)
  python3 cr.py lock call                             # te gustó: queda fijo
  python3 cr.py responses                             # 10 respuestas al mismo CALL
  python3 cr.py choose 3                              # elegís la R03 (queda bloqueada)
  python3 cr.py develop --bars 8                      # frase completa
  python3 cr.py regen development                     # otro desarrollo, CALL y RESPONSE intactos
  python3 cr.py lock development                      # ...
  python3 cr.py regen resolution                      # otro final
  python3 cr.py develop --bars 16

Automático:
  python3 cr.py auto --seed 12 --bars 8
"""
import argparse
import os
import subprocess
import sys

from zaytoven import ZaytovenParameters
from zaytoven.session import CallResponseComposer, SECTIONS
from zaytoven.export import write_lead_mid, write_json, render_preview
from zaytoven.theory import NOTE_NAMES


def mp3(comp, base, loops=2):
    render_preview(comp, base + ".wav", loops=loops)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", base + ".wav", "-b:a", "160k",
                    base + ".mp3"], check=True)
    os.remove(base + ".wav")


def save_comp(comp, base, preview=True):
    write_lead_mid(comp, base + "_LEAD.mid")
    write_json(comp, base + ".json")
    if preview:
        mp3(comp, base)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["call", "responses", "choose", "develop", "regen", "lock",
                                    "unlock", "auto", "status"])
    ap.add_argument("arg", nargs="?")
    ap.add_argument("--out", default="sesion")
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--bars", type=int, default=8)
    ap.add_argument("--n", type=int, default=10)
    ap.add_argument("--key", default="D")
    ap.add_argument("--bpm", type=int, default=145)
    for name, default in [("hook", 80), ("bounce", 65), ("density", 45), ("variation", 25),
                          ("register", 55), ("tension", 30), ("chord-movement", 35)]:
        ap.add_argument(f"--{name}", type=float, default=default)
    ap.add_argument("--no-preview", action="store_true")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    state = os.path.join(a.out, "sesion.json")
    preview = not a.no_preview

    if a.cmd in ("call", "auto") and (a.seed is not None or not os.path.exists(state)):
        p = ZaytovenParameters(hook=a.hook, bounce=a.bounce, density=a.density, variation=a.variation,
                               registerAmount=a.register, tension=a.tension,
                               chordMovement=a.chord_movement, rootNote=NOTE_NAMES.index(a.key),
                               bpm=a.bpm, seed=a.seed if a.seed is not None else 427)
        s = CallResponseComposer(p)
    else:
        if not os.path.exists(state):
            sys.exit("No hay sesión: empezá con  python3 cr.py call --seed 427")
        s = CallResponseComposer.load(state)

    if a.cmd == "call":
        if "call" in s.locked:
            print("El CALL está bloqueado. Para cambiarlo:  python3 cr.py unlock call")
        else:
            s.new_call()
        save_comp(s.call_only(), os.path.join(a.out, "00_CALL"), preview)
        print("CALL:", s.sections["call"].id, "| progresión:", s.progression[0])

    elif a.cmd == "responses":
        opts = s.propose_responses(a.n, a.seed)
        rdir = os.path.join(a.out, "respuestas")
        os.makedirs(rdir, exist_ok=True)
        for f in os.listdir(rdir):
            os.remove(os.path.join(rdir, f))
        for i, o in enumerate(opts, 1):
            base = os.path.join(rdir, f"R{i:02d}_{o.mode}")
            save_comp(s.pair(o.motif), base, preview)
            print(f"R{i:02d}  {o.mode:18s} {o.label:28s} puntaje {o.score['total']:.3f}  "
                  f"parecido al CALL {o.score['relation']:.2f}")

    elif a.cmd == "choose":
        k = int(a.arg) - 1
        o = s.choose_response(k)
        print(f"Respuesta elegida y bloqueada: R{k + 1:02d} {o.mode} ({o.label})")

    elif a.cmd in ("lock", "unlock"):
        if a.arg not in SECTIONS:
            sys.exit(f"Secciones: {', '.join(SECTIONS)}")
        (s.lock if a.cmd == "lock" else s.unlock)(a.arg)
        print("Bloqueadas:", ", ".join(sorted(s.locked)) or "ninguna")

    elif a.cmd == "regen":
        if a.arg not in SECTIONS:
            sys.exit(f"Secciones: {', '.join(SECTIONS)}")
        if a.arg in s.locked:
            print(f"{a.arg} está bloqueado; no se toca.")
        else:
            s.regenerate(a.arg, a.seed)
            print(f"{a.arg} regenerado. Corré  python3 cr.py develop  para escuchar la frase.")
            if a.arg == "response":
                save_comp(s.pair(s.sections["response"]), os.path.join(a.out, "01_RESPONSE"), preview)

    elif a.cmd in ("develop", "auto"):
        comp = s.auto(a.bars) if a.cmd == "auto" else s.develop(a.bars)
        name = f"FRASE_{a.bars}c_{NOTE_NAMES[s.p.rootNote]}m_{s.p.bpm}bpm"
        save_comp(comp, os.path.join(a.out, name), preview)
        print(name, "| respuesta:", s.info["response"].get("mode"), "| desarrollo:", comp._techs,
              "| puntaje", comp.score["total"], comp.score["problems"] or "")
        print("Forma:", " ".join(sl["role"] for sl in comp.plan))

    elif a.cmd == "status":
        print("Bloqueadas:", ", ".join(sorted(s.locked)) or "ninguna")
        for k in SECTIONS:
            m = s.sections[k]
            print(f"  {k:12s} {m.id if m else '-'}")

    s.save(state)


if __name__ == "__main__":
    main()
