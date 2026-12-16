# Diagnóstico y plan — brief "Generador MIDI, modo ZAYTOVEN" (16/12/2026)

Antes de tocar código, como pide el brief. El "motor existente" es el prototipo Python
de `prototipo-zaytoven/`: todavía no hay plugin JUCE, así que "compilar y probar en
FL" hoy significa generar MIDI, arrastrarlo a FL y escuchar.

## 1. Cómo genera hoy el motor
Hay dos caminos que comparten el mismo render.

**Modo clásico** (`composition.py`):
1. progresión;
2. hook de la biblioteca;
3. molde por DENSITY/BOUNCE;
4. plan A A′ de 8 compases;
5. transformaciones según VARIATION/HOOK;
6. render: adaptación al acorde, corrección de choques, registro, velocity;
7. el validador elige entre 8 desarrollos.

**Call & Response** (`call_response.py` + `session.py`):
1. CALL;
2. análisis del CALL;
3. 10 respuestas en 9 modos;
4. DEVELOPMENT y RESOLUTION;
5. locks por sección.

Solo se exporta LEAD.mid. Los acordes y el bajo existen únicamente en el MP3 de preview.

## 2. Qué se reutiliza tal cual
- Grilla de 48 ticks (rectas y tresillos sin redondeo).
- Biblioteca de motivos en grados y los modos `shift` (sigue al acorde) y `hold` (queda quieto).
- GrooveEngine (BOUNCE), las transformaciones de VARIATION y la selección "azar entre los mejores".
- Call & Response completo (los 9 modos, análisis del CALL, locks y sesión en JSON). Ya cubre buena parte de la Fase 2 del brief.
- Validador (controles duros + puntaje) y exportación MIDI.

## 3. Qué algoritmos hay que mejorar
| Problema encontrado | Qué pide el brief | Fase |
|---|---|---|
| Solo tríadas de la menor natural: no existe E7 ni G# | escala por acorde, V7 con sensible | 1 ✔ |
| Una nota "fuera" en tiempo fuerte se corregía siempre, y la 9na se dejaba como si fuera estable | jerarquía anchor / passing / tension / chromatic / ornament | 1 ✔ |
| 8 de 24 hooks pasan la sexta (saltos de octava) | motivo de 3 a 5 notas, ámbito ≤ 6ta | 1 ✔ |
| 22 de 24 hooks arrancan en el tiempo 1 | pickups y entradas en el "y" del 1 o del 2 | 1 ✔ |
| Forma A A′ | AAAB por defecto (ABAB, AABA) | 1 ✔ |
| Todos los finales cierran en la tónica | 3ra y 5ta también cierran | 1 ✔ |
| DENSITY sacaba primero las notas repetidas | las repetidas son la firma del piano trap | 1 ✔ |
| Velocity por posición | velocity por función (anchor 95-115, passing 75-90, adorno 55-75) | 1 ✔ (adelantado de la Fase 4) |
| No hay máscara de silencios ni respuesta desde otra capa | conversación entre capas | 2 |
| No se exportan acordes ni bajo | tres capas con voice leading | 3 y 5 |

## 4. Funciones nuevas y dónde entran
- **Fase 1 (hecha):**
  - `theory.py`: `Chord` (raíz + calidad), `chord_scale`, `deg_semi`, `anchor_degrees`.
  - `context.py`: `MusicalContext` y `MotifMemory`.
  - `composition.py`: `_note_hierarchy`, `_attach_ornaments`, `build_form_plan`, `offbeat_entry`, `hook_shape_ok`.
- **Fase 2:** máscara de silencios en `MusicalContext.silence_mask`; "quién responde" (misma capa / piano / octava) en `call_response.py`; control de intensidad.
- **Fase 3:** `HarmonyEngine` nuevo, que lee el mismo contexto (voicings, voice leading, vocabulario gospel con condiciones, niveles), y exportación de CHORDS.mid.
- **Fase 4:** adornos, runs y swing/humanize, sobre las funciones de nota que ya existen.
- **Fase 5:** perfiles de instrumento y de sección, BassEngine/808, BASS.mid y el port a C++/JUCE.

## 5. Cómo comparten información los sistemas
Un solo `MusicalContext` por composición. Contiene:
- tonalidad;
- acordes, con anterior, actual y siguiente;
- escala del acorde;
- memoria de motivos (intervalos, contorno, ritmo, duraciones, acentos, anchors, registro, acorde donde nació);
- roles de frase;
- máscara de silencios;
- densidad, tensión y nivel armónico;
- perfil de instrumento y de sección.

Ya lo leen el render y la jerarquía de notas. La selección del motivo B consulta la memoria del A para contrastar sin dejar de ser reconocible. En las fases siguientes lo van a leer la armonía y el bajo, para que ninguna capa decida sola.

## 6. Riesgos técnicos
- **Rendimiento:** una generación tarda unos 0,02 s en Python. En C++ va a ser mucho menos, así que no hay riesgo de bloquear el DAW ni de pasarse de los 8 GB.
- **Exportación MIDI:** no cambió (mido, 96 PPQ, una pista por capa). Al sumar acordes y bajo van a ser tres archivos separados, como pide el brief.
- **FL Studio:** el drag & drop de archivos temporales desde JUCE hay que probarlo en FL para Mac antes de darlo por hecho (ya estaba en el brief original).
- **Musical:** la jerarquía corrige notas. Si es muy estricta, aplana el motivo; por eso solo corrige lo que cae en tiempo fuerte o es largo, y lo corre en la dirección de la melodía.
- **Call & Response:** con el nuevo modelo armónico, 5 de 150 frases automáticas tienen un salto o una costura de loop de más de una octava. Se corrige en la Fase 2, que trabaja justamente sobre ese módulo.

## 7. Plan
| Fase | Contenido | Estado |
|---|---|---|
| 1 Base | escala por acorde, jerarquía, motivo + memoria, AAAB | ✔ hecha, A/B en `demos v7 AB fase1` |
| 2 Conversación | máscara de silencios, quién responde, modo Contrast, intensidad, ajustar locks | siguiente |
| 3 Armonía | voice leading, vocabulario gospel dosificado, niveles FOUNDATION/GOSPEL/ADVANCED, CHORDS.mid | |
| 4 Interpretación | grace notes, gospel runs, turnarounds, swing, humanize | |
| 5 Adaptación | perfiles, bajo/808, secciones; port a JUCE | |

Recomendación: validar la música en Python hasta la Fase 3 (armonía) y recién ahí pasar
a JUCE. Rehacer en C++ algo que todavía cambia de reglas es lento y no te deja comparar
versiones tan rápido.

## Fuera de la Fase 1 (a propósito)
Progresiones en mayor del brief (C–Am7–Dm7–G7 y F–Fm–C): el modo ZAYTOVEN genera en
menor y esas entran con la armonía (Fase 3).
