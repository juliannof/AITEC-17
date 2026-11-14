# pre_upload.py — sube FW_REVISION en cada flash a hardware (AITEC 2026-11-14 10:59)
# Copia de S2/S2_V1/pre_upload.py adaptada al ExPressif. Registra el flash en el
# CHANGELOG bajo "### Upload log P4 ExPressif" y deja config.h en stage.
# OJO: un OTA por ElegantOTA NO pasa por "pio run -t upload", así que no sube la
# revisión; en ese caso la sube el hook pre-commit.
Import("env")
import os
import re
import subprocess
from datetime import datetime

HW_COMPONENTS = ["Display", "Touch", "NeoTrellis", "UsbMidi", "Kaoss",
                 "Bank", "Lights", "WiFi", "Ota"]

def bump_and_log(source, target, env):
    project_dir = env.subst("$PROJECT_DIR")
    config_path = os.path.join(project_dir, "src", "config.h")
    changelog   = os.path.join(project_dir, "..", "..", "CHANGELOG.md")
    env_name    = env["PIOENV"]

    try:
        with open(config_path, "r") as f:
            content = f.read()

        rev_match = re.search(r"(#define\s+FW_REVISION\s+)(\d+)", content)
        if not rev_match:
            print("[FW_REVISION] ⚠️  no encontrado en config.h")
            return

        old_rev = int(rev_match.group(2))
        new_rev = old_rev + 1

        hw_vals = []
        for comp in HW_COMPONENTS:
            m = re.search(rf"//\s*HW_STATUS:\s*{comp}=(\d)", content)
            hw_vals.append(int(m.group(1)) if m else 0)
        fw_ver = f"0.{hw_vals.count(2)}.{new_rev}"

        content = re.sub(r"(#define\s+FW_REVISION\s+)\d+",
                         f"{rev_match.group(1)}{new_rev}", content)
        with open(config_path, "w") as f:
            f.write(content)

        ts       = datetime.now().strftime("%Y-%m-%d %H:%M")
        log_line = f"- `{ts}` · Flash P4 ExPressif · **FW {fw_ver}** · `{env_name}`\n"
        marker   = "### Upload log P4 ExPressif\n"

        with open(changelog, "r") as f:
            ch = f.read()

        if marker not in ch:
            ch = ch.replace("## [Unreleased]\n",
                            f"## [Unreleased]\n\n{marker}{log_line}\n", 1)
        else:
            ch = ch.replace(marker, marker + log_line, 1)

        with open(changelog, "w") as f:
            f.write(ch)

        subprocess.run(["git", "add", config_path], cwd=project_dir, check=False)

        print(f"[FW_REVISION] {old_rev} → {new_rev}  |  FW {fw_ver}  |  {ts}")

    except Exception as e:
        print(f"[FW_REVISION] ERROR: {e}")

env.AddPreAction("upload", bump_and_log)
