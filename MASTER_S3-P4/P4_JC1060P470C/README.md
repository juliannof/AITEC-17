# iMakie — ESP32-P4 Master MCU

Master Mackie Control Universal (MCU) para Logic Pro. Controla slaves S2 vía
RS485 bus A, display táctil MIPI-DSI 1024×600, y reenvía/recibe estado de
los 8 canales del S3 (Extender) por un enlace serie dedicado (S3LINK).

**Placa activa:** GUITION JC1060P470C-I-W-Y — display **JD9165 MIPI-DSI 1024×600
landscape nativo**, touch **GT911**, **sin NeoTrellis**.
**Chip:** ESP32-P4 (dual-core), Flash 16MB (QIO), PSRAM 32MB (OPI)
**Familia Mackie:** `0x14` (Main Unit)
**Slaves controlados (RS485 bus A):** `NUM_SLAVES=6` en `config.h` (bloque
`DEVICE_P4_MASTER`), TX/RX/EN = **3 / 4 / 5**. El rig de 9×S2 está cableado.
**Estado del bus A: sin validar.** `main.cpp` llama a `rs485.begin()` y
`rs485.startTask()`, pero hay un arranque colgado/WDT confirmado con
`NUM_SLAVES=6` y el pin ENABLE (GPIO5) no conmuta el transceptor. Detalle y
estado en `docs/RS485_P4.md`. Nunca asumir el valor — verificar `config.h`
(valores revisados el 2026-12-06 10:37).

> ℹ️ **`P4_JC4880P433C/` es otro producto, no una placa descartada:** el
> ExPressif (480×800, ST7701S, NeoTrellis), proyecto independiente y activo con
> el hardware terminado. No comparte código ni bus con este master MCU: no
> mezclar cambios entre ambos (2026-12-06 10:12).

---

## Pinout (verificado contra `src/config.h`)

| Función | GPIO | Notas |
|---------|------|-------|
| RS485 TX / RX / EN (bus A) | 3 / 4 / 5 | `config.h` (revisado 2026-12-06). **Sin validar en banco**; `docs/RS485_P4.md` recoge una localización distinta (A=GPIO26, B=GPIO27) y un transceptor sin pin DE/RE: ambas cosas siguen sin reconciliar con `config.h` |
| S3LINK TX / RX (↔ S3, Serial2) | 1 / 2 | 115200 baud, TX/RX intercambiados en firmware por el cable ya tendido; ver `docs/S3LINK.md` |
| LCD_RST / LCD_BL (JD9165) | 27 / 23 | Backlight por `ledcAttach` (2026-11-29) |
| Touch GT911 SDA / SCL | 7 / 8 | I2C_NUM_1 (I2C_NUM_0 lo usa Wire del core), addr `0x5D`, RST/INT en NC |
| Elevador (motor N20 + DRV8833) IN1 / IN2 / final de carrera | 46 / 47 / 45 | ⚠️ Sin confirmar contra el esquemático. `ELEVATOR_HW_PRESENT = 0`: hardware **sin montar**, módulo inactivo |

Todos los pines, baudrates y constantes de timing viven en `src/config.h` —
es la fuente única de verdad, no asumir valores de este README.

**⚠️ Dato pendiente de portar desde S3:** `LOGIC_PITCHBEND_MAX` sigue en `14845`
en este `config.h` — S3 lo corrigió a `16383` (confirmado por MIDI Monitor,
2026-07-20) y nunca se replicó aquí. Hay que portarlo antes de dar por válido el bus A.

**⚠️ Protocolo RS485 sin portar (2026-12-06):** el `protocol.h` de este proyecto sigue
con `SlavePacket.faderPos` como «FaderADC 0-8191». El S2 actual envía PitchBend 0-16383
en ambos sentidos (ver CLAUDE.md, «Calibración y mapeo PB↔ADC»). Este P4 es
incompatible con ese firmware de S2 hasta portar el cambio.

---

## Driver del display — lo crítico

El `esp_lcd_jd9165` de esp-iot-solution **no sirve** para este panel (init
genérico, timing distinto — "enciende pero no pinta"). Se usa el driver del
demo del fabricante, vendorizado en `src/lcd/esp_lcd_jd9165.c/.h` (`lane_bit_rate=550`,
`dpi_clock=56MHz`, `num_fbs=1`). Detalle completo: `docs/DISPLAY_P4_MASTER.md`
(`docs/DISPLAY_P4.md` es el del ExPressif, no el de esta placa).

## Orientación de pantalla

**Landscape nativo 1024×600, sin rotación** (`P4_W`×`P4_H` en `config.h`). La UI
se dibuja directamente en coordenadas landscape. El patrón de rotación por objeto
(`transform_rotation`) pertenece al ExPressif (panel 480×800) y **no aplica aquí**
(texto corregido el 2026-12-06 10:37; estaba copiado del ExPressif).

**Pantalla de reposo:** no se apaga; queda fija a `SPLASH_BRIGHTNESS_PERCENT` (20 %)
(2026-11-29 12:14).

## Elevador de pantalla

Módulo `src/Elevator/` (motor N20 + DRV8833, calibración manual desde el menú
hamburguesa de `UIMenu.cpp`). **Inactivo mientras `ELEVATOR_HW_PRESENT = 0`** (hardware
sin montar, 2026-11-29 12:44): sin homing ni PWM y con IN1/IN2 en LOW. Ver
`docs/DISPLAY_P4_MASTER.md` §7.

---

## Compilación

```bash
cd MASTER_S3-P4/P4_JC1060P470C
pio run -e esp32-p4
```

**`platformio.ini` (resumen, ver el archivo para la versión completa):**
- `board = esp32-p4`, `board_build.partitions = default_16MB.csv`,
  `board_build.psram_type = opi`
- Flags: `-DDEVICE_P4_MASTER`, `-DBOARD_HAS_PSRAM`, `-DARDUINO_USB_MODE=1`,
  `-DARDUINO_USB_CDC_ON_BOOT=1`
- `lib_deps`: `lvgl/lvgl@^9.5.0`, `tamctec/TAMC_GT911@^1.0.2`

**Platform:** espressif32 (pioarduino 55.03.37 — IDF5 + Arduino core)

---

## Subsistemas — documentación centralizada

Toda la arquitectura, protocolos y troubleshooting viven en `docs/`, no en
este README — evita mantener el mismo dato en dos sitios que acaban
divergiendo.

| Tema | Documento |
|---|---|
| Display JD9165, LVGL v9, landscape nativo 1024×600 | [docs/DISPLAY_P4_MASTER.md](../../docs/DISPLAY_P4_MASTER.md) |
| Touch GT911, calibración, integración LVGL | [docs/TOUCH.md](../../docs/TOUCH.md) |
| RS485 bus A (pinout pendiente confirmar), timing vs bus B | [docs/RS485_P4.md](../../docs/RS485_P4.md) |
| Enlace serie P4↔S3 (Serial2): canal + heartbeat | [docs/S3LINK.md](../../docs/S3LINK.md) |
| Arquitectura de tasks (dual-core, flags de página, VU decay) | `docs/ARCHITECTURE_P4.md` — **pendiente de crear**, no existe todavía (enlace roto heredado del README anterior) |
| Protocolo Mackie MCU completo (SysEx, notas, faders, VU) | [docs/MIDI.md](../../docs/MIDI.md) |

---

## Referencias

- **Arquitectura general y directivas:** [CLAUDE.md](../../CLAUDE.md)
- **Extender S3:** [MASTER_S3-P4/S3/iMakie-ESP32_S3_EXTENDER/README.md](../S3/iMakie-ESP32_S3_EXTENDER/README.md)
- **Slave S2:** [S2/README.md](../../S2/README.md)
- **Historial de cambios:** [CHANGELOG.md](../../CHANGELOG.md)
