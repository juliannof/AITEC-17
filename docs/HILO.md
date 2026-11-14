# HILO — Modo "hilo" del ExPressif (P4_JC4880P433C)

> **Estado (2026-11-14 12:55):** implementado completo (fases 1-4) y **SIN COMPILAR NI VALIDAR EN HARDWARE**.
> Proyecto: `MASTER_S3-P4/P4_JC4880P433C/`. No afecta a S2, S3 ni P4_JC1060P470C.
> Brief original: `aitec_hilo_brief_2026-11-12.md` (en Descargas del usuario). **Este documento recoge las decisiones posteriores.**

## 1. Concepto
El ExPressif añade un **hilo táctil estilo Trautonium**: las notas las toca un **teclado externo** y el hilo añade altura continua
y presión a lo que suena, usando **solo pitch bend + CC**. No envía **nunca** Note On/Off. Modo principal y por defecto al arrancar
(Hilo → Kaos → Lights → Hilo con MODO / L1).

## 2. Modelo (decisiones del usuario, 2026-11-14)
| Eje | Qué hace | Referencia |
|---|---|---|
| **X** | **Pitch bend RELATIVO** al punto de apoyo (0 cents donde tocas). El vibrato es el **movimiento real del dedo**, sin LFO por defecto | Trautonium (el original es absoluto; aquí relativo porque las notas las da el teclado) |
| **Y** | **Presión → hasta DOS CC**: volumen (CC7) y brillo (CC74). Posición vertical (arriba = 127), recorrido = `sens` % del alto | Trautonium: presión = volumen. CS-80: aftertouch = brillo + nivel |
| **LFO** | **Opcional por memoria** (apagado por defecto): vibrato en firmware que se suma al bend, con retardo y profundidad (fija o × Y) | CS-80. *Decisión de diseño nuestra: profundidad × Y* |
| **Soltar** | HOLD OFF: el bend vuelve al centro con slew de 80 ms. HOLD ON: se queda y el siguiente toque continúa desde ahí. El CC de presión NO se reinicia | brief §4.3 |

- **Escala por defecto: 5 semitonos en todo el ancho** (~19 mm por semitono del original; estimación sobre ~93 mm de pantalla, **sin verificar**: medir el ancho real). 0,625 cents/px; el bend se satura a ± `bend range` desde el punto de contacto.
- **Monofónico:** un solo punto de contacto (el driver lee 1 punto).
- **Dos referencias, una máquina:** **M01 = Trautonium** (Y → CC7, sin LFO) y **M02 = CS-80** (Y → CC74 + CC7, LFO ~5 Hz / 20 cents / 0,4 s, profundidad × Y). El resto de memorias nacen vacías (solo pitch bend).

## 3. Arquitectura
```
GT911 ──I2C──▶ tarea "TouchFast" (Core0, ~200 Hz de sondeo) ──▶ muestra (spinlock)
                                                              │
LVGL (Core1): área del hilo (PRESS_LOCK) ── gesto ON/OFF ───▶ HiloEngine (Core0, ~100 Hz)
                                                              │  ancla · cents · interpolación · HOLD · LFO · CC
HiloMemory (memoria activa + bend range del synth) ─params──▶ │
                                                              ▼
                                       sendPitchBend / sendCC  (MIDIOut, mutex USB-MIDI) ──▶ Logic ──▶ synth
```
| Archivo | Papel |
|---|---|
| `display/Display.{h,cpp}` | **Fase 3.** `displayStartTouchTask()` + `touchFastGet()`: tarea que sondea la GT911 cada `HILO_TOUCH_PERIOD_MS`; con ella en marcha es la única dueña del bus I2C y el `read_cb` de LVGL consume la muestra guardada. Sin ella (OTA-only) se lee directo como antes |
| `hilo/HiloEngine.{h,cpp}` | Motor: ancla (usa la coordenada del toque-abajo si es reciente), bend relativo, interpolación lineal entre muestras, HOLD, LFO, CC de presión, centrado de seguridad |
| `hilo/HiloMemory.{h,cpp}` | Memoria activa (0-19) y bend range del synth; recarga al cambiar memoria, synth o tras editar |
| `nvs/HiloStore.{h,cpp}` | NVS namespace `hilo`: slot `s<synth>_<NN>`, bend range `b<synth>`, siembra M01/M02 (flag `seeded`) |
| `display/UIHilo.cpp` | Pantalla: franja HOLD / PRESET / Info / MODO + hilo con marcador. Info = TAP de Kaos (corto = cicla synth, largo = Banco) |
| `display/UIHiloEdit.{h,cpp}` | Editor (botón PRESET): escala, bend range del SYNTH, Y→CC A/B, sens, LFO on/off/Hz/profundidad/retardo/× Y; GUARDAR / CANCELAR |
| `midi/MIDIOut.{h,cpp}` | `sendPitchBend()` y **mutex del USB-MIDI** (`midiOutInit()`) |

**Teclas NeoTrellis:** en Hilo las 20 teclas de preset (L3/L7/L11/L15 + R0-R15) seleccionan memorias **Hilo**; en Kaos, memorias Kaos. L0 = reposo, L1 = MODO, L5 = HOLD, selección de synth igual que siempre.

## 4. Parámetros por memoria (`HiloSlot`)
`scaleSt` (1-24) · `ccA`, `ccB` (0-127 o sin asignar) · `sens` (10-100 %) · `lfoOn` · `lfoRate10` (Hz×10, 5-100) · `lfoDepth` (0-100 cents) · `lfoDelay10` (décimas de s, 0-20) · `lfoDepthY`.
**Por synth:** `bend range` (1-24 st, **debe coincidir con el bend range del patch** — el firmware **no envía RPN**, brief §10). **Canal MIDI:** el de Kaos (`kaosLoadChannel`), único por synth.
Constantes por defecto en `config.h` (`HILO_*`).

## 5. Pendiente de verificar (NO dar por cierto)
- **Ancho real del área táctil** (la escala de 5 st es una estimación).
- **Ritmo real de la GT911:** el log `[TOUCH-FAST] sondeos/s … nuevas/s …` mide cuántas coordenadas nuevas entrega (si son ~60/s, subir el sondeo no mejora nada). `[TOUCH-DIAG]` mide el ciclo de LVGL y la **fuerza** (`strength`) de la GT911.
- **`strength` como presión:** en capacitivos suele ser el tamaño del contacto, no la fuerza. Hay que medir si varía al apretar sin mover el dedo. Hoy la presión sale de la **posición Y**.
- **CC7 / CC74 en cada synth:** confirmar contra manual qué synth recibe volumen (CC7 / CC11) y brillo (CC74).
- **Pitch bend por Logic:** con el dispositivo registrado como superficie **Mackie**, Logic consume el pitch bend (MCU: pitch bend por canal = fader). Verificar con MIDI Monitor que llega a `To …`. (Ver CHANGELOG 2026-11-14: la causa de que Logic descartara mensajes era esa asignación; el ExPressif ahora tiene identidad USB propia.)
- **Quitar el vibrato propio del patch** en el synth cuando se use el LFO del firmware (si no, se suman).
- Posiciones de los widgets de UIHilo / UIHiloEdit: geometría de primera pasada.
- Límite de recorrido: el bend se satura a ± bend range desde el punto de contacto (con 5 st de escala y ±2 st, a ~320 px).

## 6. Fuera de alcance (fase futura)
Dos hilos simultáneos (estilo Mixtur-Trautonium, requiere multitouch) · envío automático de RPN 0 · modo **absoluto** (Note On + pitch bend, como el Trautonium original): el usuario eligió el **relativo**.
