# VISZEVERSZA — prototipo Python del motor ZAYTOVEN (Fase 1 + Call & Response)

Esto valida la lógica musical antes de pasarla a C++/JUCE. Genera **solo LEAD.mid**,
como pide la Fase 1. Los acordes que se escuchan en los MP3 son una guía para oír
la melodía en contexto; todavía no se exportan.

## Qué había antes
En `Downloads/zayto` están los tapes y los demos v1–v4 (MIDI + MP3). **El prototipo
Python v1–v4 y su validador no están en la compu**: se generaron en sesiones en la
nube que ya no existen. Por eso este motor es nuevo. Lo que se reutiliza de antes son
las decisiones, no el código:
- armonía simple (tríadas, sin gospel) y progresiones i–iv, i–VII, i–VI, i–iv–VII–i, i–VI–iv–i;
- tempos de 140 a 155 BPM y tonalidades menores;
- los controles del validador viejo que describe el brief (choques de semitono, saltos > octava, costura del loop);
- de v4: frases de un compás repetidas sobre distintos acordes, anacrusas y forma A A'.

## Cómo se usa
```
pip install mido numpy
python3 generate.py --seed 427 --preview
python3 generate.py --seed 12 --hook 90 --bounce 75 --density 40 --variation 20 --key A --bpm 150 --preview
python3 make_demos.py          # rearma la carpeta "demos v5"
```
Cada generación deja `_LEAD.mid`, un `.json` (semilla, parámetros, hook, progresión,
plan compás por compás y puntaje) y, con `--preview`, un `.mp3`.

## Archivos
| Archivo | Qué hace | Equivalente en JUCE |
|---|---|---|
| `zaytoven/theory.py` | escala menor, acordes diatónicos, grilla de 48 ticks por compás | `Engine/MusicTheory.h` |
| `zaytoven/motif_library.py` | 53 motivos ZAYTOVEN curados | `MotifLibrary.h/.cpp` |
| `zaytoven/groove.py` | BOUNCE → familia rítmica y recursos | `GrooveEngine.h` |
| `zaytoven/transforms.py` | las 8 transformaciones de VARIATION | parte de `CompositionEngine` |
| `zaytoven/composition.py` | ZaytovenCompositionEngine | `CompositionEngine.h/.cpp` |
| `zaytoven/validator.py` | controles duros + 7 puntajes | `MusicalValidator.h` |
| `zaytoven/export.py` | LEAD.mid, JSON y preview | `MIDI/MidiExporter` |

## Decisiones musicales

**Grilla de 48 ticks por compás.** Una semicorchea son 3 ticks y un tresillo de corchea 4.
Así una misma figura puede mezclar rectas y tresillos sin redondear (el "roll" de Zaytoven).

**Los motivos se guardan en grados, no en notas.** Dos modos:
- `shift`: el grado es relativo a la raíz del acorde. D F A F sobre Dm pasa a C E G E sobre C.
  Se conservan ritmo y contorno: es el "motivo sobrevive al cambio de acorde" del brief.
- `hold`: el grado es relativo a la tónica. La melodía se queda quieta y cambia el acorde
  abajo (pedal melódico). Solo se corrigen las notas apoyadas que chocan a un semitono.

**Elección del motivo.** `Score = 0.35·R + 0.20·C + 0.25·H + 0.20·S`, y se elige al azar
entre los 10 mejores.
- R: familia rítmica según BOUNCE y cercanía a la densidad pedida.
- C: ámbito de una 3ra a una 10ma, con al menos un cambio de dirección y pocas notas iguales seguidas.
- H: las notas apoyadas no chocan con ningún acorde de la progresión.
- S: estilo, curado a mano.

**El hook se elige una vez; el validador elige el desarrollo.** Si el validador compitiera
entre hooks distintos, ganaría siempre la misma figura "segura" (pasó en las pruebas: 4 de 6
demos con el mismo motivo). Ahora la semilla elige hook y progresión, se prueban 8
desarrollos A A' con ese hook y se queda el que mejor puntúa.

**Plan A A' de 8 compases** (plantilla, no regla):

| Compás | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| función | hook | repite | variación chica | variación + final abierto (5ta/9na) | hook | registro/nota | desarrollo | final a la tónica |
| nivel de cambio | 0 | 0 | 1 | 1 | 0 | 2 | 3 | 1 |

Con hooks de 2 compases se usan 4 apariciones (1-2, 3-4, 5-6, 7-8) con la misma lógica.

**HOOK** decide qué suena en cada compás y cuánto se deja variar:
- 80 o más: A en los 8 compases, insistente;
- menos de 60: entra un motivo B en los compases 3 y 7 (AABA AABA);
- menos de 40: ABBA ABBA;
- menos de 20: aparece un tercer motivo (ABCA ABCA), poco repetitivo.

Los motivos B y C se eligen de la misma familia rítmica que A, para que la identidad
rítmica se mantenga aunque cambien las notas. Además HOOK limita a VARIATION:
`var_efectiva = VARIATION × (1 − 0.85·HOOK)`.

**VARIATION** es un presupuesto de cambio por compás. Cada transformación tiene un costo:
- Repeat: 0;
- ChangeLastNote y AddPickup: 1;
- ChangeOneInterval, RhythmicVariation y OctaveShift: 2;
- AddResponse: 3;
- ReverseContour: 4.

OctaveShift mueve solo la segunda mitad: la llamada queda igual y la respuesta cambia de
registro, que se reconoce más que mover todo. Con VARIATION de 60 o más, y si HOOK lo
permite, se abren más compases para variar.

**BOUNCE** no cambia la subdivisión nota por nota. Pesa familias enteras de motivos
(rectos / sincopados / tresillo) y habilita recursos según el rango:
- 41-60: desplazamientos de semicorchea;
- 61-80: adorno de vecina en tresillo de semicorchea, que se mete en el hook y se repite igual cada vez;
- 81-100: anticipaciones del arranque del compás.

**DENSITY** moldea el motivo **una sola vez**, antes de repetirlo, así cada repetición es
idéntica y la densidad no rompe el hook.
- Para sumar, mete notas de paso, bordaduras o notas repetidas en los huecos más largos.
- Para sacar, quita la nota débil cuya ausencia deja el salto más chico.
- Nunca saca la primera, la más aguda ni la última (las "core"). Con DENSITY casi en 0
  solo quedan la primera y la última.

**Tensión fija baja (TENSION llega en la Fase 3).** Una nota en tiempo fuerte o de
corchea con puntillo o más no puede quedar a un semitono de una nota del acorde. Las notas
de paso en tiempo débil sí pueden.

**Validador.**
- Descarta candidatas con choques de semitono, saltos de más de una octava, costura del
  loop de más de una octava o varios compases vacíos. En 400 combinaciones al azar de
  perillas no descartó ninguna.
- Después puntúa: consistencia del motivo (más exigente con HOOK alto), identidad
  rítmica, encaje armónico, dirección de frase (pico después del compás 1 y bajada al
  final), calidad de la repetición (la segunda mitad cambia algo, pero no todo), final y
  registro.

## Pendiente (fases siguientes)
- REGISTER completo y octavas de mano derecha (Fase 2). Hoy REGISTER solo centra la melodía.
- TENSION, CHORD MOVEMENT, HarmonyEngine y voicings m(add9)/add9 (Fase 3).
- BassEngine y HUMANIZE (Fase 4).
- GENERATE / KEEP HOOK / REGENERATE en el plugin (Fase 5). El motor ya acepta
  `keep_hook`: el hook es un objeto aparte y no se reconstruye desde el MIDI.

---

# Actualización: CALL & RESPONSE (brief "Gospel DNA / Atlanta Trap")

## Diagnóstico del motor antes de tocarlo
| Componente | Estado | Qué hacía falta |
|---|---|---|
| `motif_library` | funciona | nada; el CALL sale de acá (hooks de 1 compás) |
| `groove` | funciona | nada; BOUNCE sigue igual |
| `transforms` | funciona | se reutilizan para variar CALL y RESPONSE dentro de la frase |
| `composition` (A A') | funciona | el render (acordes → choques → registro → dinámicas) estaba metido adentro del modo A A'. Se separó en `render()` para que lo usen los dos modos. Resultado verificado: los 15 demos v5 salen nota por nota iguales |
| notas | solo diatónicas | se agregó `alt` (alteración cromática) a las notas: aproximaciones cromáticas y sensible |
| corrección de choques | corregía todo | ahora respeta tensiones intencionales (validadas aparte) y no trata la 9na como choque (es el sonido m(add9) del brief original) |
| `validator` | funciona | nuevo control: toda tensión o cromatismo tiene que resolver por grado conjunto en menos de un tiempo |
| estado / bloqueos | no existía | `session.py`: secciones, LOCK, regeneración por sección, guardado en JSON |

No hay motor paralelo: Call & Response es otra forma de armar el plan y usa el mismo render y el mismo validador.

## Flujo (manual y automático)
1. **CALL**: un motivo de un compás de la biblioteca.
2. **LOCK CALL**.
3. **10 RESPUESTAS** al mismo CALL, una por modo antes de repetir modo.
4. **Elegís una** (queda bloqueada).
5. **DEVELOP**: el motor arma DEVELOPMENT y RESOLUTION y prueba varias realizaciones con lo bloqueado fijo.

`auto` hace todo solo (elige entre las 3 mejores respuestas). Cada sección se regenera sola y lo bloqueado nunca se toca.

```
python3 cr.py call --seed 427 --tension 55
python3 cr.py lock call
python3 cr.py responses              # sesion/respuestas/R01..R10 (.mid + .mp3)
python3 cr.py choose 4
python3 cr.py develop --bars 8
python3 cr.py regen development      # CALL y RESPONSE intactos
python3 cr.py develop --bars 16
python3 cr.py auto --seed 12 --bars 8
```

## Cómo se arma la respuesta
Primero se **analiza el CALL**: contorno, ritmo, densidad, ámbito, notas importantes
(primera, pico, más larga, la que llega con el salto más grande, última), si termina
abierto o cerrado, acentos y tensión. Cada modo usa ese análisis:

| Modo | Qué hace |
|---|---|
| ECHO | mismo motivo, otro final (si el CALL pregunta, el eco contesta), a veces una nota menos o el final anticipado |
| ANSWER UP / DOWN | la segunda mitad del CALL, una 3ra/5ta/8va arriba o abajo, cayendo en nota del acorde |
| RHYTHMIC FLIP | las notas importantes en orden, con otro ritmo: desplazado (silencio en el 1), 3-3-2 o largo-corto |
| MELODIC VARIATION | mismo ritmo, contorno espejado |
| GOSPEL FILL | silencio en el 1, vuelta (bordadura arriba, nota, cromática abajo, nota) y corrida corta |
| SPARSE ANSWER | 2-3 notas importantes, largas, con silencio alrededor (el PAUSE vive acá) |
| TENSION & RELEASE | fragmento del CALL, tensión en tiempo fuerte (4ta sus, 9na, 6ta) que resuelve por grado |
| QUESTION & QUESTION | no cierra: termina en 5ta, 9na o 7ma y en contratiempo |

A veces la respuesta entra antes, anticipada desde el compás del CALL; esto pasa más con BOUNCE alto.

**Puntaje de una respuesta:**
- cuánto se relaciona con el CALL: cada modo tiene su zona (un eco se parece más, un relleno menos) y nunca puede ser una copia;
- notas apoyadas sobre el acorde o la 9na;
- final coherente con el modo;
- registro;
- que no sea solo raíz y octava;
- que las tensiones resuelvan;
- peso del modo según las perillas: TENSION favorece tensión y relleno, BOUNCE el flip, DENSITY baja la respuesta escasa, HOOK alto el eco y VARIATION el espejo.

## Forma
| Compases | Forma |
|---|---|
| 2 | C R |
| 4 | C R C' Z |
| 8 | C R C R' D D2 C' Z, o C R C D C' R' D2 Z (no siempre simétrica) |
| 16 | 8 + C R'' C' R' D2' D3 C' Z |

Con HOOK alto, el desarrollo vuelve al CALL; con HOOK bajo hay más desarrollo.

## DEVELOPMENT y RESOLUTION
**DEVELOPMENT** transforma el CALL con una de estas técnicas: Transposition, Augmentation, Diminution, Inversion, Fragmentation (secuencia), OctaveDisplacement, Extension o RhythmicVariation.
- VARIATION baja prefiere las suaves; alta, las drásticas.
- Se elige la que el oído reconoce sin que sea el CALL otra vez.

**RESOLUTION** arranca con el ritmo de la respuesta y cae a la tónica en tiempo fuerte. Con TENSION ≥ 50 llega por la sensible (C# en Re menor), pero solo si el acorde del compás es i o VI: sobre VII la sensible choca.

## Lo que todavía NO está de este brief (a propósito)
- **Vocabulario armónico gospel** (maj7, 9, 11, 13, dominantes secundarias, tritono, turnarounds): las notas de los acordes son la Fase 3 (HarmonyEngine). Además, en v2 lo gospel te sonó "demasiado gospel", así que conviene decidir cuánto entra y en qué rango de CHORD MOVEMENT / TENSION.
- **16 escalas**: el modo ZAYTOVEN usa menor natural + cromatismos con función. Sumar escalas sin criterio va contra el "no quiero más escalas ni más aleatoriedad".
- **Swing y Humanize**: Fase 4.
