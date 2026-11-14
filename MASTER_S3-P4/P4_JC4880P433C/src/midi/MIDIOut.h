// midi/MIDIOut.h — ExPressif MIDI send layer  (AITEC 2026-06-29)
#pragma once
#include <Arduino.h>
#include "../config.h"   // JVSoundMode

// Crea el mutex del USB-MIDI (2026-11-14 11:45). Llamar UNA vez en setup(), tras MIDI.begin() y
// ANTES de crear tareas que envíen MIDI. Sin él los envíos funcionan igual, pero sin exclusión.
void midiOutInit();
// Pitch Bend 14 bit: value14 = 0..16383, centro 8192 (modo Hilo). ch = canal MIDI 1-16.
void sendPitchBend(uint8_t ch, uint16_t value14);

void sendCC(uint8_t ch, uint8_t cc, uint8_t val);
void sendNote(uint8_t ch, uint8_t note, uint8_t vel, bool on);
void sendAllNotesOff(uint8_t ch);
// Selección de banco + programa: CC0(MSB) → CC32(LSB) → PC  (JV-2080 p.184)
void sendBankPC(uint8_t ch, uint8_t msb, uint8_t lsb, uint8_t pc);
// Solo Program Change, sin Bank Select — para synths sin Bank Select
// verificado en el manual (TG55, docs/Yamaha_TG55_Brief_Implementacion.md §7).
void sendPC(uint8_t ch, uint8_t pc);
// Cambia el Sound Mode del JV-2080 (Patch/Performance) — SysEx DT1, único
// mecanismo que distingue ambos modos ya que comparten los mismos MSB/LSB
// de Bank Select (JV-2080_OM.pdf p.187-188, checksum verificado 2026-07-02).
void sendSoundMode(JVSoundMode mode);

// Cambia el modo Program/Combination del Triton — SysEx MODE CHANGE (Func 4E),
// único mecanismo ya que Program y Combination comparten Bank Select
// (TRITON_Rack_MIDIimp.TXT, verificado 2026-07-04). ch = canal MIDI (1-16).
void sendTritonMode(uint8_t ch, bool programMode);

// MOTIF-RACK: banco + voz por SysEx Parameter Change Multi Part (2026-11-14 10:08)
// — 3 mensajes F0 43 1n 6F 37 pp {00,01,02} dd F7 (MOTIFRACKE2.pdf p.59).
// Necesario porque Logic descarta CC0/CC32. Requiere Motif en modo MULTI.
// pc = 0-127 (0-based). Parte y Device N vienen de MOTIF_PART_IDX / MOTIF_SYSEX_DEV_N.
void sendMotifPartPatch(uint8_t msb, uint8_t lsb, uint8_t pc);
