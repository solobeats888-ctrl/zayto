# ZAYTO — generador MIDI, modo ZAYTOVEN

Plugin personal de **Viszeversza** (VST3 + AU, Mac) para FL Studio. Genera melodías (solo MIDI, sin drums):

- **HOOK · AAAB**: GENERATE / KEEP HOOK / REGENERATE.
- **CALL & RESPONSE**: generás un CALL, lo fijás, pedís 10 respuestas, elegís una y la desarrollás en una frase de 2/4/8/16 compases.

Arrastrás el MIDI directo a FL. Los acordes y el bajo de guía se escuchan adentro del plugin y no se exportan.

## Cómo bajarlo
1. Pestaña **Actions** → el último "Compilar ZAYTO (Mac)" con tilde verde.
2. Abajo, en **Artifacts**, bajá `ZAYTO-Mac` (zip) y abrilo.
3. Abrí `ZAYTO-Instalador-Mac.pkg` (si macOS lo bloquea: clic derecho → Abrir).
4. En FL: Options → Manage plugins → Find plugins. Cargalo como generador.

## Estructura
- `Source/Engine` — motor de composición (C++, idéntico nota por nota al prototipo de Python).
- `prototipo/` — prototipo en Python.
- `tests/` — pruebas del plugin y de paridad con Python.
