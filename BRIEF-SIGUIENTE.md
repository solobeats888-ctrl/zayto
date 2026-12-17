# ZAYTO: resumen y brief para seguir en otra charla

*Actualizado el 17/12/2026 · versión 0.3.0 · repo `solobeats888-ctrl/zayto` (rama `main`)*

> Cómo usarlo: en la charla nueva, conectá el repo `solobeats888-ctrl/zayto` y pegá:
> "Seguimos con ZAYTO. Leé `BRIEF-SIGUIENTE.md` del repo y arrancá por el diagnóstico de la sección 4."

---

## 1. Qué es

ZAYTO es un plugin personal de **Viszeversza** (@1chiruu): un generador de MIDI en VST3 y AU para **FL Studio en Mac**. Funciona en "modo ZAYTOVEN", con dirección **Gospel Piano / Atlanta Trap**.

- Solo genera MIDI. **Nunca drums** de ningún tipo.
- No usa servicios online ni IA generativa externa.
- Tiene que ser liviano (la compu tiene 8 GB de RAM).
- Uso personal, no se vende.

Las reglas de trabajo, que el usuario ya pidió en los briefs anteriores:

- Primero se hace un diagnóstico y después se toca el código.
- Se trabaja por fases, probando cada una.
- Se evoluciona el motor que ya existe; no se arma un motor paralelo.
- No se rompe nada que ya funcione: exportación MIDI, integración con FL, HOOK AAAB.
- No se copian riffs de canciones existentes.
- El usuario habla en español (Argentina). Cuando se le sugiere hacer algo, hay que explicarle **paso a paso**.
- El usuario **no puede compilar**: compila GitHub Actions.

## 2. Estado actual (0.3.0, compila y pasa todas las pruebas)

- **GENERATE** arma una composición completa: progresión con voicings + melodía **CALL → RESPONSE → DESARROLLO → FINAL**. Son 4 compases por defecto (también 8 o 16).
- **Armonía.** Parte del acorde estructural de cada compás, que es el que conoce la melodía. Encima de eso:
  - EXTENSIONES agrega 7mas, 9nas y sus.
  - COMPLEJIDAD agrega acordes de paso: V7/x, disminuido de paso, subV, el "slide" gospel y bVII7.
  - Cada acorde se prueba contra las notas de la melodía y se descarta si choca.
  - Los voicings tienen conducción de voces (movimiento medio de 1.2 semitonos por voz). La mano derecha va debajo de la melodía y la izquierda toca la fundamental (más la octava en gospel/soul).
- **Regeneración por partes:**
  - NUEVO CALL.
  - NUEVA RESPUESTA, con estilo elegible entre 9 modos.
  - NUEVOS ACORDES: la melodía queda igual y se adapta a los acordes nuevos.
  - NUEVA MELODÍA: los acordes quedan.
  - **FIJAR** por parte (acordes, call, response, desarrollo, final) y **▶ OÍR** por parte.
  - ANTERIOR guarda 40 pasos.
- **Perillas** en 4 grupos (auditadas: todas cambian algo audible):
  - MELODÍA: DENSIDAD, REPETICIÓN, REGISTRO.
  - GROOVE: SÍNCOPA, SWING, HUMANIZE.
  - ARMONÍA: EXTENSIONES, COMPLEJIDAD, MOVIMIENTO.
  - EXPRESIÓN: ADORNOS, TENSIÓN, VARIACIÓN.
  - SWING y HUMANIZE solo cambian la interpretación, no las notas.
- **Perfiles:** GOSPEL PIANO, ZAYTOVEN (el de inicio), DARK TRAP, SOUL / R&B y MELODIC TRAP. Cambian perillas, progresiones, voicings, tipos de respuesta y cantidad de runs.
- **Estructura** opcional HOOK AAAB: es el motor viejo, ahora con acordes.
- **Reproductor nuevo.** Corre con su propio reloj y toma de FL solo el tempo, así que el loop de 1 compás de FL ya no lo corta. Usa una lista de eventos ordenada: no se pierden note-off y no quedan notas colgadas. Tiene LOOP sí/no y STOP.
- **El preview y el MIDI exportado son idénticos:** salen de la misma lista de notas y hay un test que lo verifica.
- **Exportación** arrastrando: COMPLETA (pistas CHORDS + LEAD), solo ACORDES o solo MELODÍA. Va a 960 PPQ, con el tempo del host.
- Hasta acá no se probó en FL real. El usuario lo instaló y su devolución está en la sección 4.

## 3. Código y herramientas

| Archivo | Qué hace |
|---|---|
| `Source/Engine/Composition.*` | Motor de melodía: motivos, forma, registro, validador, 21 progresiones. Grilla de 48 ticks por compás. |
| `Source/Engine/CallResponse.*` | Composer de Call & Response: 9 modos de respuesta, desarrollo y final. |
| `Source/Engine/Song.*` | Composición completa: semillas por parte, candados, `pinned`, perfiles, fraseo gospel (runs y grace notes). |
| `Source/Engine/Harmony.*` | Extensiones, acordes de paso, voicings y nombres de acordes. |
| `Source/Engine/PyRandom.h`, `MotifLibraryData.h` | RNG idéntico al de Python y biblioteca de 71 motivos. |
| `Source/Performance.h` | Humanize, swing, voicings a MIDI 960 PPQ, recorte de superposiciones, archivo MIDI. |
| `Source/Scheduler.h` | Reproductor del preview. |
| `Source/PreviewSynth.*` | Sintetizador simple del preview, copiado de "Box": presets Keys, Bell y Pluck. |
| `Source/PluginProcessor.*` | Parámetros, acciones, historial, estado guardado y processBlock. |
| `Source/PluginEditor.*` | Interfaz de 1080×870 fija. Estética negra/bordó. |
| `tests/SchedulerTest.cpp` | Prueba del reproductor (2/4/8/16 compases, 6 tamaños de bloque, loop sí/no). |
| `tests/SongTest.cpp` | Prueba de la composición: 180 composiciones, regeneración por partes y candados. |
| `tests/PluginTest.cpp` | Prueba del plugin completo: auditoría de perillas, perfiles, FL en loop de 1 compás, preview = MIDI, estado guardado y capturas de la ventana. |
| `prototipo/` | Prototipo en Python (ya no es la referencia exacta: el C++ evolucionó). |

- **Compilar:** con cada push a `main` que toque `Source/`, `CMakeLists.txt` o `installer/`, `.github/workflows/build.yml` compila en `macos-latest`. El resultado es universal (arm64 + x86_64), firmado ad-hoc. Arma un `.pkg`, lo prueba instalándolo, corre `auval -strict` y lo sube como artifact **ZAYTO-Mac** (dura 7 días).
- **Instalar (para el usuario):**
  1. Entrar a GitHub, pestaña Actions, abrir el último run con tilde verde.
  2. En Artifacts, bajar ZAYTO-Mac y descomprimirlo.
  3. Abrir `ZAYTO-Instalador-Mac.pkg` (clic derecho → Abrir si macOS lo bloquea).
  4. En FL: Options → Manage plugins → Find plugins.
- **Pruebas locales (Linux):**
  - Plugin completo: `cmake -B build -DZAYTO_TESTS=ON -DJUCE_DIR=<JUCE 8.0.4>` y después `xvfb-run build/ZaytoTest_artefacts/Release/ZaytoTest /tmp/out`.
  - Las otras dos pruebas no usan JUCE: `g++ -std=c++17 -I Source tests/SongTest.cpp Source/Engine/*.cpp`, y lo mismo con `tests/SchedulerTest.cpp`.
- Datos técnicos:
  - IDs: Bundle `com.viszeversa.zayto`, fabricante `Vszv`, plugin `Zyt1`.
  - Es un instrumento con MIDI de salida: melodía por el canal 1 y acordes por el canal 2.

## 4. NUEVO BRIEF: lo que pidió el usuario después de probar la 0.3

Lo que dijo el usuario: *"hay que hacer que el hud se pueda achicar o agrandar, que tenga la opción de detached. También siento que suena mal cuando apila muchas notas, no lo hace tan realista, como que suenan las notas una atrás de otra nada más y las melodías no tienen mucho sentido."*

Antes de tocar código hay que entregar un diagnóstico. Después se trabaja en este orden, probando cada fase:

### Fase A: ventana (interfaz)

1. **Ventana con tamaño ajustable:**
   - Esquina para arrastrar.
   - Escala de 70 % a 150 %, manteniendo la proporción.
   - Un selector rápido de tamaño (S / M / L / XL).
   - El tamaño se recuerda en el proyecto y como preferencia global.
   - Todo tiene que seguir legible al 70 %.
   - Cómo hacerlo: `setResizable` + `setResizeLimits` + un contenedor escalado con `AffineTransform`, o todo el layout relativo.
2. **Opción "detached":**
   - En FL la ventana del plugin se separa desde el menú del wrapper: flecha arriba a la izquierda → **Detached**. El plugin no puede forzarlo.
   - Opciones:
     - (a) Explicarle al usuario paso a paso cómo activarlo en FL y verificar que ZAYTO se comporte bien separado (teclado, foco, tamaño).
     - (b) Agregar un botón "Ventana flotante" que abra una copia de la interfaz en una ventana propia de JUCE, siempre arriba. Esto tiene riesgos de foco e hilos en Mac/FL: investigarlo antes.
   - Primero (a). (b) solo si (a) no le alcanza.

### Fase B: que suene realista cuando hay muchas notas

Hay que diagnosticar si el problema está en el **sonido del preview**, en **cómo se tocan** las notas o en **qué notas** se generan. Sospechas a verificar:

- El `PreviewSynth` es muy básico para piano: poca polifonía, robo de voces, sin resonancia, ataque y release iguales en todas las notas. Con acordes de 5–6 notas + melodía suena "a notas sueltas".
- Los acordes son bloques enteros de un compás, todos parejos: no hay comping, no hay pedal y la voz de arriba no está más fuerte que las de abajo.
- La melodía no tiene legato: cada nota corta antes de la siguiente, así que suena a notas una atrás de otra y no a una frase.

Propuestas:

- Un preview de piano mejor pero liviano: más voces, release y sustain naturales, pedal de sustain simulado y una velocity curve por voz, sin samples pesados (o un set chico).
- Interpretación de acordes:
  - La voz de arriba más presente que las demás.
  - Pedal por acorde.
  - Patrones de comping por perfil: sostenido, re-ataques, anticipaciones gospel.
  - Menos notas cuando la melodía está activa.
  - Que se exporten igual que como se escuchan, con CC64 de pedal en el MIDI.
- Melodía con legato o superposición mínima en notas por grado conjunto, y dinámica de frase (crescendo hacia el punto alto y diminuendo al cerrar).
- Mantener la regla: **preview = MIDI exportado**.

### Fase C: melodías con sentido

El usuario siente que no tienen sentido. Diagnóstico a hacer:

- Escuchar y analizar ejemplos con métricas.
- ¿Hay contorno con un punto alto claro?
- ¿La respuesta reutiliza el ritmo del call?
- ¿Hay notas meta en los tiempos fuertes?
- ¿Las cadencias son claras?
- ¿Hay demasiados saltos o notas sueltas?

Ideas:

- Componer **de arriba hacia abajo**:
  1. Primero un plan de frase: notas meta (guide tones) por compás, contorno, punto culminante y cadencia: pregunta en notas abiertas (3ra/5ta/2da), respuesta cerrando en tónica o 3ra.
  2. Después rellenar entre notas meta con motivos de la biblioteca.
- **Identidad rítmica:** la RESPONSE y el DESARROLLO reutilizan el ritmo del CALL (con variación controlada).
- Menos notas sueltas: limitar los saltos sin preparación y más repetición y secuencia (el usuario prefirió las versiones con nota repetida y pedal en el A/B de la ronda 2).
- Una prueba A/B a ciegas (como en las rondas anteriores) con 10–20 ejemplos: versión actual contra versión nueva, y que el usuario puntúe.

### Criterios de aceptación

- La ventana se agranda y se achica sin romper el layout, recuerda el tamaño y funciona en modo Detached de FL.
- Los acordes con melodía suenan a piano tocado, no a notas sueltas. El usuario lo aprueba escuchando.
- En el A/B a ciegas, el usuario elige la versión nueva en la mayoría de los ejemplos.
- No se rompe nada de lo de la sección 2. Todas las pruebas pasan y el CI está en verde.

## 5. Más adelante (pendiente de briefs anteriores)

- Bajo / 808 opcional, como pista aparte.
- Más perfiles y ajuste fino de los que hay.
- Tonalidades mayores (hoy son solo menores).
