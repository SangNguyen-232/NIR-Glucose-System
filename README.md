# NIR-Glucose-System · NIR Signal Acquisition Firmware on Yolo UNO

CO4041 project developing embedded firmware for the ESP32-S3 (OhStem Yolo UNO). The firmware drives two active-LOW LED control outputs, samples `AIN0` of an `ADS1115` on the `OPT101` optical receiver path, and streams individual JSON records over USB CDC. Ambient monitoring with a `TSL2591` on `J7` has been verified through host-side simulation and still requires validation on physical hardware. The project does not yet include hardware calibration data to convert sensor readings into glucose concentrations.

## Quick Start

From the repository root containing [platformio.ini](platformio.ini), run in PowerShell on Windows with PlatformIO installed:

```powershell
.\scripts\yolo.ps1 check
```

On Linux, run `python scripts/build_firmware.py` in a Python environment with PlatformIO installed. Both commands compile the `yolo_uno` target, syntax-check the supporting Python helper scripts, and verify that `firmware.bin`, `firmware.elf`, and `firmware.map` are generated without flashing a board or opening a serial port. See the complete onboarding and operations manual in [GUIDE.md](GUIDE.md) for cloning, environment setup, building, testing, flashing, monitoring, Docker, and the offline reference ML study.

## Documentation Map

| Task | Where to Start |
| --- | --- |
| Full onboarding: cloning, prerequisites, environments, build, flash, tests, and ML study | [GUIDE.md](GUIDE.md) · [check_design.py](tools/hardware/check_design.py) |
| Execution flow, module layering, channel switching, and per-group stop behavior | [Architecture](docs/ARCHITECTURE.md) · [main.cpp](firmware/src/main.cpp) |
| Pin mapping, signal paths, wiring diagram, and open PCB verification items | [Hardware](docs/hardware/HARDWARE.md) · [yolo_uno.h](firmware/include/config/yolo_uno.h) |
| Serial commands, Monitor output, and JSON record definitions | [Serial Protocol](firmware/README.md) · [Monitor Filter](firmware/monitor/filter_led_status.py) |
| Standalone offline ML evaluation on public DataverseNO NIR spectra | [Reference ML Study](reference/README.md) · [study.json](reference/ml/config/study.json) |

## Scope

- Single PlatformIO firmware environment: `yolo_uno`. `GPIO18` and `GPIO21` define the two-channel ordering in code; physical `J2` cable ordering, LED drive current, and actual emitted wavelengths remain to be verified on the assembled PCB. Connector `J10` (`LED3_EN`) and reference input `J11` exist only in the hardware design package.
- [Serial control](firmware/README.md) supports `Start` and `Stop` globally, plus `LED`, `OPT`, and `TSL` suffixes to run or stop individual groups independently. Both LED channels alternate continuously every 30 seconds. Send `Stop LED` to turn both LEDs off while keeping running sensors active.
- The accompanying CO4041 course report resides at `../CO4041_Report/Baocao.pdf`. Its LaTeX sources and KiCad reference evidence package live in that sibling report directory outside this Git repository.
- The [offline study on public reference spectra](reference/README.md) is kept strictly independent. The three absorbance columns (AU) from the reference spectrometer cannot be replaced with voltages or ADC counts from this firmware. Building the firmware does not require the Python dependencies of the reference study.

Initial configuration referenced `IoT-Env-Monitor` at commit `8a9c553`. Reused portions are licensed under the [MIT License](firmware/LICENSE).
