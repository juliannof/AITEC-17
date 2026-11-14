# pre_build.py — versionado de firmware del ExPressif (AITEC 2026-11-14 10:59)
# Copia del esquema del S2 (S2/S2_V1/pre_build.py): 0.{MINOR}.{FW_REVISION}
#   MAJOR = 0 fijo (fase debug) · MINOR = nº de componentes con HW_STATUS=2
#   PATCH = FW_REVISION (config.h, lo sube pre_upload.py / el hook pre-commit)
#
# DIFERENCIA con el S2: el S2 inyecta FW_VERSION/FW_BUILD_ID con -D en CCFLAGS. El
# build id lleva la hora, así que la línea de comandos cambiaría en CADA build y
# SCons recompilaría TODO (en el P4, con LVGL, son minutos). Aquí se escribe
# include/fw_version.h (ignorado por git) y solo recompilan los ficheros que lo
# incluyen vía src/fw_info.h (main.cpp, UIBoot.cpp, OtaManager.cpp).
Import("env")
import datetime
import os
import re

now = datetime.datetime.now()
project_dir = env.subst("$PROJECT_DIR")
config_path = os.path.join(project_dir, "src", "config.h")
out_path    = os.path.join(project_dir, "include", "fw_version.h")

HW_COMPONENTS = ["Display", "Touch", "NeoTrellis", "UsbMidi", "Kaoss",
                 "Bank", "Lights", "WiFi", "Ota"]

hw_status_str = ""
fw_revision = 0
try:
    with open(config_path, "r") as f:
        content = f.read()
    for comp in HW_COMPONENTS:
        m = re.search(rf"//\s*HW_STATUS:\s*{comp}=(\d)", content)
        hw_status_str += m.group(1) if m else "0"   # default: no implementado
    rev = re.search(r"#define\s+FW_REVISION\s+(\d+)", content)
    fw_revision = int(rev.group(1)) if rev else 0
except Exception as e:
    print(f"[version] ERROR leyendo config.h: {e}")
    hw_status_str = "0" * len(HW_COMPONENTS)

minor    = [int(c) for c in hw_status_str].count(2)
fw_ver   = f"0.{minor}.{fw_revision}"
build_id = now.strftime("%Y%m%d.%H%M") + f".{fw_ver.replace('.', '')}"

header = (
    "// fw_version.h — GENERADO por pre_build.py, NO editar ni commitear\n"
    "#pragma once\n"
    f'#define FW_VERSION    "{fw_ver}"\n'
    f'#define FW_BUILD_ID   "{build_id}"\n'
    f'#define FW_HW_STATUS  "{hw_status_str}"\n'
)

try:
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    old = open(out_path).read() if os.path.exists(out_path) else ""
    if old != header:           # no tocar el fichero si no cambia (evita recompilar sin motivo)
        with open(out_path, "w") as f:
            f.write(header)
except Exception as e:
    print(f"[version] ERROR escribiendo fw_version.h: {e}")

print(f"[version] {build_id}")
print(f"[hw_status] {hw_status_str}")
