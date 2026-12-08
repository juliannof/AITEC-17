# DISPLAY P4 MASTER — JD9165 MIPI-DSI 1024×600 (P4_JC1060P470C)

> Creado el 2026-12-06 10:37 a partir del código real de `MASTER_S3-P4/P4_JC1060P470C/` (`src/display/`, `src/lcd/`, `src/config.h`).
> **No describe el ExPressif** (ST7701S 480×800): ese display está en [DISPLAY_P4.md](DISPLAY_P4.md).
> Los cambios de backlight del 2026-11-29 estaban **sin commitear ni validar** cuando se escribió este documento.

**Placa:** GUITION JC1060P470C-I-W-Y · **Proyecto:** master MCU (Mackie) · **Hardware sin NeoTrellis.**

---

## 1. Hardware

| Parámetro | Valor | Fuente |
|---|---|---|
| Panel | JD9165, 7", **1024×600 landscape nativo** | `config.h` (`P4_W`, `P4_H`) |
| Interfaz | MIPI-DSI, 2 lanes, `lane_bit_rate_mbps = 550` | `Display.cpp` |
| Reloj de píxel | `dpi_clock_freq_mhz = 56` | `Display.cpp` |
| Timing | hsync 40 / HBP 160 / HFP 160 · vsync 10 / VBP 23 / VFP 12 | `Display.cpp` |
| Formato | RGB565, `num_fbs = 1`, `use_dma2d = true` | `Display.cpp` |
| Reset LCD | GPIO 27 (`LCD_RST_PIN`) | `config.h` |
| Backlight | GPIO 23 (`LCD_BL_PIN`), PWM 5 kHz, 10 bits | `config.h`, `Display.cpp` |
| Alimentación PHY MIPI | LDO interno canal 3 @ 2500 mV | `Display.cpp` |
| Touch | GT911, I2C `0x5D`, SDA 7 / SCL 8, **I2C_NUM_1** (NUM_0 lo usa `Wire` del core), 400 kHz, RST/INT en NC (`-1`) | `config.h`, `Display.cpp` |

> **Driver del fabricante, no el de esp-iot-solution.** El `esp_lcd_jd9165` genérico «enciende pero no pinta» en esta placa (init y timing distintos). Se usa el del demo del fabricante, vendorizado en `src/lcd/esp_lcd_jd9165.c/.h`. Los valores 550 Mbps y 56 MHz son los del fabricante (2026-06-09); 750 Mbps no vale.

> **Comentarios desactualizados en `Display.cpp`:** en la config del touch aparecen los comentarios «GPIO22 / GPIO21», pero `config.h` define `TOUCH_RST_PIN` y `TOUCH_INT_PIN` a `-1`. Vale `config.h`.

## 2. Orientación: no hay rotación

La UI se dibuja directamente en **1024×600 landscape nativo**. `lv_display_create(P4_W, P4_H)`; no hay `swap_xy`, `mirror` ni `transform_rotation`.
El patrón de rotación por objeto de [DISPLAY_P4.md](DISPLAY_P4.md) §3 **no aplica a esta placa**: pertenece al ExPressif (panel físico 480×800).

## 3. Geometría (`config.h`)

| Constante | Valor | Significado |
|---|---|---|
| `P4_W` × `P4_H` | 1024 × 600 | Resolución |
| `NUM_CH` | 16 | Canales en pantalla |
| `CH_W` | 64 px | Ancho de cada columna de canal |
| `HEADER_H` | 88 px | Franja superior: timecode y modo BEAT/SMPT |
| `ASSIGN_STRIP_H` | 22 px | Franja de nombres de asignación V-Pot (pie del header) |
| `CONTENT_Y` | 110 px | Inicio del área de canales |
| `CONTENT_H` | 490 px | Alto del área de canales |
| `P4_CH_OFFSET` | 8 | Slots 0-7 = canales del S3 (izquierda), 8-15 = canales nativos del P4 (derecha) |
| `MENU_HAM_SIZE` | 44 px | Botón hamburguesa |

Cada canal es una **columna** (`CH_W × CONTENT_H`) con las zonas apiladas de arriba abajo (`UIPage3.cpp`): SELECT (52 px) → MUTE (52 px; el estado SOLO se pinta en el color de SELECT) → arco de pan (44 px) → nombre (28 px) → VU (resto, ≈296 px).

## 4. Inicialización (`Display.cpp::initDisplay()`)

1. `backlight_init()` + `init_mipi_dsi_power()` (LDO a 2500 mV).
2. Bus DSI (2 lanes, 550 Mbps) e IO DBI.
3. Panel JD9165 con config DPI (`num_fbs = 1`), reset por GPIO 27 e init.
4. Bus I2C master en `I2C_NUM_1` y GT911 (`esp_lcd_touch_new_i2c_gt911`). Si falla, **el firmware arranca sin touch** (`s_tp = NULL`, log `GT911 init FALLO`); el dispositivo de entrada LVGL solo se crea si el GT911 inicializó.
5. `lv_init()` y dos buffers de **1024×100 líneas en PSRAM**, `LV_DISPLAY_RENDER_MODE_PARTIAL`. El flush llama a `esp_lcd_panel_draw_bitmap`.
6. Pantalla raíz (`COL_BG` `0x1A1A1A`) y `content_area` (padre de las páginas) en `y = CONTENT_Y`, sin scroll.

## 5. Backlight (cambio del 2026-11-29 12:41, **sin validar**)

- **Antes:** API de IDF (`ledc_timer_config` / `ledc_channel_config`) con `LEDC_CHANNEL_0` y `LEDC_TIMER_1` fijos.
- **Ahora:** API del core Arduino, `ledcAttach(LCD_BL_PIN, 5000, 10)` y `ledcWrite(LCD_BL_PIN, (1023 * percent) / 100)`. El core reparte el canal.
- **Motivo:** el `analogWrite()` del elevador cogía el mismo canal LEDC que el backlight, y al parar el motor se apagaba la pantalla.
- **Reposo:** la pantalla de reposo **ya no se apaga**; queda fija a `SPLASH_BRIGHTNESS_PERCENT` (20 %) (2026-11-29 12:14). Antes `SPLASH_SCREEN_OFF_MS` la apagaba a los 2 min.
- **Ojo:** `displaySetBrightness()` recibe un porcentaje 0-100.

## 6. Páginas y módulos UI (`src/display/`)

| Archivo | Función |
|---|---|
| `Display.cpp/.h` | Init del LCD, touch, LVGL; `displayGetRoot()` y `displayGetContentArea()`; `displaySetBrightness()` |
| `UIHeader.cpp/.h` | Franja superior: timecode BEAT/SMPT, indicadores y botones de navegación (`g_switchToPage1` / `g_switchToPage3A`) |
| `UIPage1.cpp/.h` | Página de botones: cuadrícula 10×5, `BTN_PG1_COUNT = 50` botones, envía Note On (`0x90`, vel. 127 al pulsar y 0 al soltar) con la tabla `MIDI_NOTES_PG1` por `sendMIDIBytes` |
| `UIPage3.cpp/.h` | Página de canales: 16 columnas con botones SELECT y MUTE, arco de pan, nombre y VU |
| `UIVPotPopup.cpp/.h` | Popup grande para mover el V-Pot al tocar el arco pequeño (solo canales P4, `vpotValues[8..15]`); control relativo (CC 16+strip) |
| `UIMenu.cpp/.h` | Botón hamburguesa y panel: slider de brillo (se guarda en NVS) y panel de calibración manual del elevador |
| `UIOffline.cpp/.h` | Pantalla de reposo/offline: logo desde LittleFS y texto parpadeante |

Los cambios de página los pide el UI vía flags `volatile` (`g_switchToPage1`, `g_switchToPage3A`, `g_switchToPage3`) y los ejecuta `taskCore1` (UI, Core1, pila 16 KB). `taskCore0` (MIDI, Core0, pila 8 KB) procesa MIDI, RS485 y S3LINK.

## 7. Elevador de pantalla (`src/Elevator/`)

Motor N20 con DRV8833 (EN/nSLEEP fijo a 5 V por hardware). Pines en `config.h`: `MOTOR_IN1 = 46`, `MOTOR_IN2 = 47`, `LIMIT_SWITCH_PIN = 45` (activo a LOW). **Los pines están sin confirmar contra el esquemático.**
`ELEVATOR_HW_PRESENT = 0` (2026-11-29 12:44): el hardware **aún no está montado**, así que `elevatorInit()`/`elevatorTick()` no hacen homing ni PWM y `IN1/IN2` quedan en LOW. Ponerlo a `1` cuando se monte.

## 8. Limitaciones y pendientes

- `docs/ARCHITECTURE_P4.md` (tasks, flags de página, VU decay) **no existe todavía**; ver `docs/BUG_VU_P4.md` para el bug del VU abierto.
- Backlight por `ledcAttach` y reposo sin apagado: pendientes de validar en hardware.
- Touch lento en la vista de faders (`STATUS.md`).

## Referencias

- [DISPLAY_P4.md](DISPLAY_P4.md) — display del ExPressif (ST7701S 480×800).
- [TOUCH.md](TOUCH.md) — GT911.
- [RS485_P4.md](RS485_P4.md) y [S3LINK.md](S3LINK.md).
- `MASTER_S3-P4/P4_JC1060P470C/README.md`.
