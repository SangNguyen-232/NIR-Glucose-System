#!/usr/bin/env python3
"""Build and test the Yolo UNO firmware without uploading or opening a port."""

import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = Path("firmware")
SOURCE = FIRMWARE / "src"
HOST = FIRMWARE / "test/host"
USB = FIRMWARE / "test/integration"
ARDUINO_JSON = Path(".pio/libdeps/yolo_uno/ArduinoJson/src")


def run(*args):
    subprocess.run(args, check=True, cwd=ROOT)


def test_cpp(name, sources, extra_flags=()):
    binary = Path("build") / (name + (".exe" if os.name == "nt" else ""))
    (ROOT / binary.parent).mkdir(exist_ok=True)
    run(
        os.environ.get("CXX", "g++"),
        "-std=c++11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-pedantic",
        *extra_flags,
        f"-I{HOST}",
        "-Ifirmware/include",
        *sources,
        "-o",
        binary,
    )
    run(binary)
    print(f"{name} passed", flush=True)


def host_tests():
    # Build the acquisition path without Arduino libraries or a PlatformIO installation.
    sources = [HOST / "test_nir_board.cpp"]
    for component in ("app", "drivers", "hal"):
        sources.extend(sorted((ROOT / SOURCE / component).rglob("*.cpp")))
    test_cpp("test_nir_board", sources)


def usb_tests():
    # The host mocks implement Arduino and I2C. The JSON library is the actual firmware dependency.
    if not (ROOT / ARDUINO_JSON / "ArduinoJson.h").is_file():
        raise SystemExit("Run 'pio run -e yolo_uno' first to install ArduinoJson.")
    test_cpp(
        "test_serial_usb",
        [USB / "test_serial_usb.cpp", *sorted((ROOT / SOURCE).rglob("*.cpp"))],
        [f"-I{USB}", "-isystem", ARDUINO_JSON],
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "suite", choices=("host", "usb", "monitor", "all"), nargs="?", default="all"
    )
    suite = parser.parse_args().suite
    if suite in ("all", "host"):
        host_tests()
    if suite in ("all", "monitor"):
        run(sys.executable, "-X", "utf8", HOST / "test_monitor_input.py")
    if suite == "all":
        run(sys.executable, "-m", "platformio", "run", "-e", "yolo_uno")
    if suite in ("all", "usb"):
        usb_tests()


if __name__ == "__main__":
    main()
