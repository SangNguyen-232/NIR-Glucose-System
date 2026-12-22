#!/usr/bin/env python3
"""Build the ESP32-S3 firmware and verify generated outputs and helper scripts."""

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PYTHON_HELPERS = (
    Path("firmware/monitor/filter_led_status.py"),
    Path("firmware/scripts/link_map.py"),
)
ARTIFACTS = (
    Path(".pio/build/yolo_uno/firmware.bin"),
    Path(".pio/build/yolo_uno/firmware.elf"),
    Path(".pio/build/yolo_uno/firmware.map"),
)


def run(*args):
    print("+", *args, flush=True)
    subprocess.run(args, cwd=ROOT, check=True)


def platformio_cmd():
    probe = subprocess.run(
        [sys.executable, "-m", "platformio", "--version"],
        check=False,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    if probe.returncode == 0:
        return [sys.executable, "-m", "platformio"]
    pio = shutil.which("pio")
    if pio:
        return [pio]
    raise SystemExit("PlatformIO not found in current Python environment or PATH")


def check_python_helpers():
    for rel_path in PYTHON_HELPERS:
        source = (ROOT / rel_path).read_text(encoding="utf-8")
        compile(source, str(rel_path), "exec")
    print(f"Syntax check passed: {', '.join(str(p) for p in PYTHON_HELPERS)}")


def main():
    check_python_helpers()
    run(*platformio_cmd(), "run", "-e", "yolo_uno", "-j", "4")
    for rel_path in ARTIFACTS:
        path = ROOT / rel_path
        if not path.is_file() or not path.stat().st_size:
            raise SystemExit(f"Missing build output: {rel_path}")
    print("Build outputs verified: firmware.bin, firmware.elf, firmware.map")


if __name__ == "__main__":
    main()
