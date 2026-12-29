#!/usr/bin/env python3
"""Run the monitor tests and native firmware simulation without an ESP32 toolchain."""

import configparser
import json
import shutil
import sys

from build_firmware import ROOT, run


def arduino_json_headers():
    config = configparser.ConfigParser(interpolation=None)
    config.read(ROOT / "platformio.ini", encoding="utf-8")
    libraries = config["env:yolo_uno"]["lib_deps"].splitlines()
    spec = next(dep.strip() for dep in libraries if dep.strip().startswith("bblanchon/ArduinoJson@"))
    version = spec.split("@", 1)[1]

    # Reuse a matching firmware dependency, otherwise keep host-only packages separate.
    cache = ROOT / "build" / "host-libs" / version
    for directory in (ROOT / ".pio/libdeps/yolo_uno", cache):
        library = directory / "ArduinoJson"
        metadata = library / "library.json"
        if metadata.is_file() and (library / "src/ArduinoJson.h").is_file():
            if json.loads(metadata.read_text(encoding="utf-8"))["version"] == version:
                return library / "src"

    cache.mkdir(parents=True, exist_ok=True)
    run(sys.executable, "-m", "platformio", "pkg", "install", "--global",
        "--storage-dir", str(cache), "--library", spec)
    return cache / "ArduinoJson/src"


def main():
    run(sys.executable, "-m", "unittest", "discover", "-s", "tests", "-v")
    if not shutil.which("g++"):
        raise SystemExit("Install g++ and make sure it is on PATH")
    out = ROOT / "build" / ("test-serial.exe" if sys.platform == "win32" else "test-serial")
    out.parent.mkdir(exist_ok=True)
    # Keep compiler paths relative for Windows linkers with non-ASCII parent paths.
    sources = [
        source.relative_to(ROOT)
        for group in ("app", "drivers", "protocol")
        for source in sorted((ROOT / "firmware/src" / group).glob("*.cpp"))
    ]
    run(
        "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-Ifirmware/include",
        "-I", arduino_json_headers().relative_to(ROOT), "tests/serial.cpp",
        *sources, "-o", out.relative_to(ROOT),
    )
    run(out)
    print("PASS: native C++ firmware simulation")


if __name__ == "__main__":
    main()
