# ZAYTO — generador MIDI, modo ZAYTOVEN

Plugin personal de **Viszeversza** (VST3 + AU, Mac) para FL Studio. Solo MIDI, sin drums.

GENERATE arma una composición completa: progresión con voicings (inversiones, conducción de voces,
7mas/9nas/sus, acordes de paso gospel) + melodía CALL → RESPONSE → DESARROLLO → FINAL (4, 8 o 16 compases).
Después cambiás cada parte por separado (NUEVO CALL, NUEVA RESPUESTA, NUEVOS ACORDES, NUEVA MELODÍA)
o la FIJÁS. 5 perfiles: GOSPEL PIANO, ZAYTOVEN, DARK TRAP, SOUL / R&B, MELODIC TRAP.

El preview y el MIDI que arrastrás son exactamente lo mismo. Se exporta COMPLETA (pistas CHORDS + LEAD),
solo ACORDES o solo MELODÍA.

## Cómo bajarlo
1. Pestaña **Actions** → el último "Compilar ZAYTO (Mac)" con tilde verde.
2. Abajo, en **Artifacts**, bajá `ZAYTO-Mac` (zip) y abrilo.
3. Abrí `ZAYTO-Instalador-Mac.pkg` (si macOS lo bloquea: clic derecho → Abrir).
4. En FL: Options → Manage plugins → Find plugins. Cargalo como generador.

## Estructura
- `Source/Engine` — motor de composición (C++, idéntico nota por nota al prototipo de Python).
- `prototipo/` — prototipo en Python.
- `Source/Scheduler.h` — reproductor del preview.
- `tests/` — pruebas: reproductor (`SchedulerTest`), composición (`SongTest`), plugin completo (`PluginTest`).
