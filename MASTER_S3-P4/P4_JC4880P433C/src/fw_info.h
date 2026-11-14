// fw_info.h — Versión del firmware (AITEC 2026-11-14 10:59)
// FW_VERSION / FW_BUILD_ID los genera pre_build.py en include/fw_version.h (ignorado por git).
// Incluir SOLO donde se muestre la versión (main.cpp, UIBoot.cpp, OtaManager.cpp):
// el header cambia en cada build y todo el que lo incluya recompila. NO incluirlo desde config.h.
// Los valores por defecto cubren el IntelliSense y compilaciones sin el script.
#pragma once
#if __has_include("fw_version.h")
#include "fw_version.h"
#endif
#ifndef FW_VERSION
#define FW_VERSION  "0.0.0"
#endif
#ifndef FW_BUILD_ID
#define FW_BUILD_ID "sin-script"
#endif
