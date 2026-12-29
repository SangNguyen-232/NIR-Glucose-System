# NIR-Glucose-System · NIR Signal Acquisition Firmware on Yolo UNO

CO4041 project developing embedded firmware for the ESP32-S3 (OhStem Yolo UNO). The firmware drives two active-LOW LED control outputs, samples `AIN0` of an `ADS1115` on the `OPT101` optical receiver path, and streams individual JSON records over USB CDC. Ambient monitoring with a `TSL2591` on `J7` has been verified through host-side simulation and still requires validation on physical hardware. The project does not yet include hardware calibration data to convert sensor readings into glucose concentrations.

## Quick Start

### Ubuntu VM with Docker

Install [Docker Engine for Ubuntu](https://docs.docker.com/engine/install/ubuntu/) with Buildx and Compose in the guest. Open Bash in the standalone repository, alongside [compose.yaml](compose.yaml). The first build downloads dependencies. No board, USB passthrough, host Python installation or course files are needed.

```bash
docker compose run --rm --build tests
```

Look for `PASS: native C++ firmware simulation`, then `OK` from the 11 Python monitor tests. This command runs once and exits. The simulation uses mock GPIO, I²C and clock functions. Actual acquisition runs on the Yolo UNO.

[GitHub Actions](.github/workflows/firmware.yml) checks the same Compose configuration and runs the simulation on Ubuntu for pushes and pull requests. A separate job builds and publishes the three firmware files as a workflow artifact.

Two independent commands are available after [Docker setup](GUIDE.md#63-containerized-build-with-docker). You can run either without running the tests first.

```bash
# Export the ESP32-S3 application, ELF and linker map.
docker build --target firmware --output type=local,dest=./build/docker-firmware .

# Optional offline study on the bundled reference spectra.
mkdir -p build/docker-study
docker compose run --rm --build --user "$(id -u):$(id -g)" study
```

The study verifies its results before publishing `build/docker-study/run/REPORT.md`. Running as your guest user keeps those files writable on Linux. For flashing and Serial Monitor access, use [PlatformIO on the host](GUIDE.md#65-flashing-and-monitoring-on-yolo-uno-hardware).

### Native Linux with PlatformIO

Open a Bash terminal in the standalone repository directory containing [platformio.ini](platformio.ini). On Ubuntu, install the prerequisites once and use a project-local Python environment. Internet access is needed for the first downloads. No board, USB passthrough or Docker is required.

```bash
sudo apt-get update
sudo apt-get install -y python3 python3-venv g++ ca-certificates
python3 -m venv .venv-pio
source .venv-pio/bin/activate
python -m pip install platformio==6.2.0
python scripts/test_host.py
python scripts/build_firmware.py
```

[test_host.py](scripts/test_host.py) runs the 11 Python monitor tests and the C++ firmware simulation. Look for `OK` followed by `PASS: native C++ firmware simulation`. The separate firmware build verifies `firmware.bin`, `firmware.elf` and `firmware.map` in `.pio/build/yolo_uno/`. In a new terminal, reactivate the environment and repeat just the final two commands. See [Linux setup](GUIDE.md#linux) for VM-specific notes.

### Windows with PlatformIO

From the repository root containing [platformio.ini](platformio.ini), run in PowerShell on Windows with PlatformIO installed:

```powershell
.\scripts\yolo.ps1 check
```

This checks the same `yolo_uno` build and helper scripts without flashing a board or opening a serial port. See [GUIDE.md](GUIDE.md) for cloning, environment setup, host tests, flashing, monitoring, Docker and the offline reference ML study.

## Documentation Map

| Task | Where to Start |
| --- | --- |
| Full onboarding: cloning, prerequisites, environments, build, flash, tests, and ML study | [GUIDE.md](GUIDE.md) · [check_design.py](tools/hardware/check_design.py) |
| Execution flow, module layering, channel switching, and per-group stop behavior | [Architecture](docs/ARCHITECTURE.md) · [main.cpp](firmware/src/main.cpp) |
| Pin mapping, signal paths, wiring table, and open PCB verification items | [Hardware](docs/hardware/HARDWARE.md) · [yolo_uno.h](firmware/include/config/yolo_uno.h) |
| Serial commands, Monitor output, and JSON record definitions | [Serial Protocol](firmware/README.md) · [Monitor Filter](firmware/monitor/filter_led_status.py) |
| Standalone offline ML evaluation on public DataverseNO NIR spectra | [Reference ML Study](reference/README.md) · [study.json](reference/ml/config/study.json) |

## Scope

- Single PlatformIO firmware environment: `yolo_uno`. `GPIO18` and `GPIO21` define the two-channel ordering in code; physical `J2` cable ordering, LED drive current, and actual emitted wavelengths remain to be verified on the assembled PCB. Connector `J10` (`LED3_EN`) and reference input `J11` exist only in the hardware design package.
- [Serial control](firmware/README.md) supports `Start` and `Stop` globally, plus `LED`, `OPT`, and `TSL` suffixes to run or stop individual groups independently. Both LED channels alternate continuously every 30 seconds. Send `Stop LED` to turn both LEDs off while keeping running sensors active.
- The CO4041 report and KiCad files are external materials. Only the optional [static design check](GUIDE.md#8-running-static-hardware-design-checks) needs the separate hardware evidence package.
- The [offline study on public reference spectra](reference/README.md) is kept strictly independent. The three absorbance columns (AU) from the reference spectrometer cannot be replaced with voltages or ADC counts from this firmware. Building the firmware does not require the Python dependencies of the reference study.

## License

See the project's [MIT License](LICENSE). The [firmware notice](firmware/LICENSE) covers code reused from `IoT-Env-Monitor` at commit `8a9c553`. The [reference study](reference/README.md) identifies the source and license of the public spectra.
