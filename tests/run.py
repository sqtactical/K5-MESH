#!/usr/bin/env python3
"""Compila la malla y el modo mensajeria para Cortex-M0 y los prueba en el emulador (necesita Node)."""
# SPDX-License-Identifier: AGPL-3.0-only
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ap = argparse.ArgumentParser()
ap.add_argument("--gcc", default=os.environ.get("ARM_GCC_BIN", ""))
a = ap.parse_args()
out = ROOT / "build" / "tests"
out.mkdir(parents=True, exist_ok=True)
gcc = str(Path(a.gcc) / "arm-none-eabi-gcc") if a.gcc else "arm-none-eabi-gcc"
INC = ["-I.", "-Iexternal/CMSIS_5/CMSIS/Core/Include", "-Iexternal/CMSIS_5/Device/ARM/ARMCM0/Include"]
LIBC = ["helper/printf.c", "helper/div.S"]
CORE = ["mesh/mesh.c", "mesh/aes256.c", "mesh/fec.c"]
APP = CORE + ["app/mesh_app.c", "ui/mesh.c", "ui/helper.c", "font.c", *LIBC]
# la version HAM no lleva el AES
HAM_CORE = [f for f in CORE if "aes" not in f]
HAM_APP = [f for f in APP if "aes" not in f] + ["app/ham.c"]
DEFS = ["-DENABLE_MESH", "-DENABLE_FMRADIO", "-DPRINTF_INCLUDE_CONFIG_H", '-DVERSION_STRING="v0.3"']

# solo se enlaza lo que usa la prueba; el resto queda a cero
POWER = ["tests/power_harness.c", "radio.c", "settings.c", "frequencies.c", "misc.c", "ui/main.c", "ui/helper.c", "bitmaps.c", "font.c", *LIBC]
POWER_FLAGS = ["-DENABLE_MESH", "-DENABLE_RSSI_BAR", "-DPRINTF_INCLUDE_CONFIG_H", '-DVERSION_STRING="v0.3"', "-Wno-unused-parameter", "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections",
               "-Wl,--unresolved-symbols=ignore-all"]

SETTINGS = ["tests/settings_harness.c", "board.c", "radio.c", "settings.c", "frequencies.c", "misc.c", "dcs.c", "app/dtmf.c", "ui/menu.c", *LIBC]
SETTINGS_FLAGS = POWER_FLAGS + ["-DENABLE_FMRADIO", "-DENABLE_WIDE_RX", "-DENABLE_KEEP_MEM_NAME"]


def build(name, sources, extra):
    elf = out / name
    r = subprocess.run([gcc, "-mcpu=cortex-m0", "-mthumb", "-Os", "-fno-move-loop-invariants", "-fno-tree-dominator-opts", "-Wall", "-Wextra", "-Werror", "-std=c11", *extra, *INC,
                        *sources, "-nostartfiles", "--specs=nano.specs", "-Wl,-e,Entry", "-Wl,-Ttext=0x100",
                        "-Wl,-Tdata=0x20000000", "-o", str(elf)], cwd=ROOT, capture_output=True, text=True)
    return elf, r.returncode, r.stderr


with ThreadPoolExecutor(6) as ex:
    jobs = [ex.submit(build, "mesh.elf", ["tests/harness.c", *CORE], []),
            ex.submit(build, "app.elf", ["tests/app_harness.c", *APP], DEFS),
            ex.submit(build, "app_en.elf", ["tests/app_harness.c", *APP], DEFS + ["-DENABLE_ENGLISH"]),
            ex.submit(build, "app_ham_en.elf", ["tests/app_harness.c", *HAM_APP], DEFS + ["-DENABLE_HAM", "-DENABLE_ENGLISH"]),
            ex.submit(build, "uart.elf", ["tests/uart_harness.c", "app/uart.c"], DEFS),
            ex.submit(build, "power.elf", POWER, POWER_FLAGS),
            ex.submit(build, "mesh_ham.elf", ["tests/harness.c", *HAM_CORE], ["-DENABLE_HAM"]),
            ex.submit(build, "app_ham.elf", ["tests/app_harness.c", *HAM_APP], DEFS + ["-DENABLE_HAM"]),
            ex.submit(build, "settings.elf", SETTINGS, SETTINGS_FLAGS),
            ex.submit(build, "settings_ham.elf", [*SETTINGS, "app/ham.c"], SETTINGS_FLAGS + ["-DENABLE_HAM"]),
            ex.submit(build, "power_ham.elf", [*POWER, "app/ham.c"], POWER_FLAGS + ["-DENABLE_HAM"])]
    # lo que sustituye LIBC, para comparar
    libc = [ex.submit(build, "libc.elf", ["tests/libc_harness.c", *LIBC], DEFS),
            ex.submit(build, "libc_old.elf", ["tests/libc_harness.c", "external/printf/printf.c"], DEFS)]
    libc = [j.result() for j in libc]
    (mesh, r1, e1), (app, r2, e2), (appen, ra, ea), (hamen, rb, eb), (uart, r3, e3), (power, r4, e4), (mham, r5, e5), (aham, r6, e6), (sets, r8, e8), (hsets, r9, e9), (pham, r7, e7) = [j.result() for j in jobs]
if any(r for _, r, _ in libc):
    sys.exit("".join(e for _, _, e in libc))
if r1 or r2 or r3 or r4 or r5 or r6 or r7 or r8 or r9 or ra or rb:
    sys.exit(e1 + e2 + e3 + e4 + e5 + e6 + e7 + e8 + e9 + ea + eb)
env = {**os.environ, "MESH_ELF": str(mesh), "APP_ELF": str(app), "UART_ELF": str(uart), "POWER_ELF": str(power), "MESH_HAM_ELF": str(mham), "APP_HAM_ELF": str(aham), "POWER_HAM_ELF": str(pham), "SETTINGS_ELF": str(sets), "SETTINGS_HAM_ELF": str(hsets),
       "LIBC_ELF": str(libc[0][0]), "LIBC_OLD_ELF": str(libc[1][0]),
       "SHOTS_HAM": str(out / "pantallas-ham.png"),
       "SHOTS": str(out / "pantallas.png")}
# las pantallas en ingles, con las mismas pruebas y a la vez
english = subprocess.Popen(["node", "--test", "--test-reporter=spec", "tests/app.test.mjs", "tests/ham.test.mjs"], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           env={**env, "APP_ELF": str(appen), "APP_HAM_ELF": str(hamen), "SHOTS": str(out / "pantallas-en.png"), "SHOTS_HAM": str(out / "pantallas-ham-en.png")})
code = subprocess.run(["node", "--test", "--test-reporter=spec", "tests/mesh.test.mjs", "tests/app.test.mjs", "tests/web.test.mjs", "tests/fec.test.mjs", "tests/power.test.mjs", "tests/ham.test.mjs", "tests/config.test.mjs", "tests/i18n.test.mjs", "tests/libc.test.mjs", "tests/carrier.test.mjs"],
                        cwd=ROOT, env=env).returncode
sys.stdout.flush()
sys.stdout.buffer.write(b"\n--- en ingles\n" + english.communicate()[0])
sys.exit(code or english.returncode)
