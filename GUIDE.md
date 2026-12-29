# Project Setup, Build, and Operations Guide (Windows & Linux)

This guide walks a new contributor from cloning **NIR-Glucose-System** to building, testing, flashing, and operating every component of the repository on **Windows** and **Linux**.

**Using an Ubuntu VM?** [Clone the repository](#4-cloning-the-repository) on the guest filesystem, then go directly to [the Docker commands](#63-containerized-build-with-docker). The simulator, firmware export and reference study only use files from this clone. Sections 5 and 6.1 are optional for Docker users. Only the separate [hardware design check](#8-running-static-hardware-design-checks) reads files from outside the repository.

---

## Table of Contents

1. [Project Overview and Architecture](#1-project-overview-and-architecture)
2. [Repository Structure](#2-repository-structure)
3. [Technology Stack, Languages, and Pinned Environments](#3-technology-stack-languages-and-pinned-environments)
4. [Cloning the Repository](#4-cloning-the-repository)
5. [IDE Setup (VS Code)](#5-ide-setup-vs-code)
6. [Building, Testing, and Flashing the Firmware](#6-building-testing-and-flashing-the-firmware)
   - [6.1 Prerequisites and Environment Setup](#61-prerequisites-and-environment-setup)
   - [6.2 Firmware Command Reference](#62-firmware-command-reference)
   - [6.3 Containerized Build with Docker](#63-containerized-build-with-docker)
   - [6.4 Running Host-Side Tests (No Hardware Required)](#64-running-host-side-tests-no-hardware-required)
   - [6.5 Flashing and Monitoring on Yolo UNO Hardware](#65-flashing-and-monitoring-on-yolo-uno-hardware)
   - [6.6 Recording Local Acquisition Data](#66-recording-local-acquisition-data)
7. [Setting Up and Running the Offline Reference ML Study](#7-setting-up-and-running-the-offline-reference-ml-study)
   - [7.1 Environment Setup (Python 3.11)](#71-environment-setup-python-311)
   - [7.2 Running, Verifying, and Linting the Study](#72-running-verifying-and-linting-the-study)
   - [7.3 Using the `glucose-ce` CLI and Optional Data Re-Extraction](#73-using-the-glucose-ce-cli-and-optional-data-re-extraction)
8. [Running Static Hardware Design Checks](#8-running-static-hardware-design-checks)
9. [Continuous Integration Workflows](#9-continuous-integration-workflows)
10. [Troubleshooting](#10-troubleshooting)
11. [Related Documentation](#11-related-documentation)

---

## 1. Project Overview and Architecture

**NIR-Glucose-System** (CO4041) consists of three coordinated components inside one Git repository:

1. **ESP32-S3 Acquisition Firmware (`firmware/`, `platformio.ini`, `scripts/`)**
   - Targets the **OhStem Yolo UNO** (`ESP32-S3`, 240 MHz, 8 MB Flash build profile) via PlatformIO (`yolo_uno` environment).
   - Drives two active-LOW NIR LED control channels (`GPIO18` and `GPIO21`, alternating continuously every 30 s), samples `OPT101` via `ADS1115` (`AIN0`, I²C address `0x49`, `SDA = GPIO11`, `SCL = GPIO12`), optionally monitors ambient light with `TSL2591` (`0x29`) and temperature with `TMP117` (`0x48`), and outputs newline-delimited JSON over USB CDC at `115200` baud.
   - Controlled interactively via case-insensitive ASCII commands (`Start`, `Stop`, `Start LED`, `Stop LED`, `Start OPT`, `Stop OPT`, `Start TSL`, `Stop TSL`).
2. **Offline Reference Machine Learning Study (`reference/`)**
   - Standalone Python 3.11 analysis comparing `OLS`, `Ridge`, `PLS`, and `SVR-RBF` (plus exploratory `ols_temperature` and 4,200-channel `pls_full_spectrum` diagnostics) on the public DataverseNO NIR aqueous glucose dataset (`doi:10.18710/NSHFAK`, v2.1, CC0-1.0).
   - **Important scientific boundary:** Reference models use benchtop spectrometer absorbance (AU) inputs. Do **not** apply those coefficients to ADC counts or voltages produced by the firmware. Firmware builds do not require the reference Python packages.
3. **Optional Static Hardware Design Verifier (`tools/hardware/check_design.py`)**
   - Read-only Python script that verifies SHA-256 digests, KiCad netlists, and board header declarations (`firmware/include/config/yolo_uno.h`) against the external CO4041 hardware evidence folder (`../CO4041_Report/Minh_chung_phan_cung`).

---

## 2. Repository Structure

```text
NIR-Glucose-System/
├── .github/workflows/
│   ├── firmware.yml                  # CI: Docker tests, native firmware build, host tests & artifacts
│   └── reference.yml                 # CI: lints, formats, and runs reference ML study
├── .vscode/
│   └── extensions.json               # Recommended & conflicting VS Code extensions
├── docs/
│   ├── ARCHITECTURE.md               # Firmware layering, state machines, I²C & USB CDC design
│   └── hardware/
│       └── HARDWARE.md               # Wiring table, schematic/netlist mapping & PCB bring-up checklist
├── firmware/
│   ├── README.md                     # Serial commands, Monitor output, JSON schema & error reference
│   ├── LICENSE                       # MIT License for reused base portions
│   ├── .clang-format                 # C++ formatting specification
│   ├── boards/yolo_uno.json          # Custom PlatformIO board manifest (ESP32-S3, 8 MB profile)
│   ├── include/                      # C++ headers (app, bsp, config, drivers, hal, protocol, services)
│   ├── src/                          # C++ implementation (main.cpp + layered modules)
│   ├── monitor/filter_led_status.py  # PlatformIO Serial Monitor TX/RX filter (auto-Stop & formatting)
│   └── scripts/link_map.py           # Post-build script for safe linker map paths on Windows
├── reference/
│   ├── README.md                     # Reference ML study methodology & usage summary
│   ├── pyproject.toml                # Pinned Python 3.11 package & Ruff configuration
│   ├── ml/
│   │   ├── config/study.json         # Experiment grids, tie-break rules & bootstrap settings
│   │   ├── data/                     # Bundled DataverseNO reference extracts & provenance metadata
│   │   └── glucose_ce/               # Python package: training, export, bootstrap, reporting & CLI
│   └── tools/study/
│       ├── fetch_reference.py        # Re-downloads & checksum-verifies raw DataverseNO source files
│       ├── run_once.py               # Stages, verifies, and atomically publishes ml/results/run/
│       └── verify_results.py         # Independent verification of hashes, metrics & models
├── scripts/
│   ├── build_firmware.py             # Cross-platform firmware build + syntax + artifact checker
│   ├── test_host.py                  # Native Python monitor tests and C++ simulation
│   └── yolo.ps1                      # Windows PowerShell wrapper for PlatformIO workflows
├── tests/
│   ├── serial.cpp                    # Host C++11 simulation test suite (mock clock, GPIO & I²C)
│   └── test_monitor.py               # Python unittest suite for Serial Monitor filter
├── tools/hardware/
│   └── check_design.py               # Read-only netlist, manifest, and header cross-checker
├── Dockerfile                        # Firmware export, host tests and offline study
├── compose.yaml                      # One-shot tests and optional study services
├── .dockerignore                     # Build inputs only, excludes local captures and outputs
├── GUIDE.md                          # This onboarding and operations guide (Windows & Linux)
├── LICENSE                           # Project MIT license
├── platformio.ini                    # PlatformIO project & dependency manifest (env: yolo_uno)
├── .python-version                   # Pinned Python minor version (3.11)
└── README.md                         # Project summary and documentation index
```

---

## 3. Technology Stack, Languages, and Pinned Environments

| Component | Language / Runtime | Framework / Toolchain | Pinned Versions & Key Dependencies |
| --- | --- | --- | --- |
| **Embedded Firmware** | C++ (Arduino / ESP32-S3) | PlatformIO Core `6.2.0` (or PlatformIO IDE for VS Code) | `espressif32@7.1.3` (Arduino-ESP32 `2.0.17`), `bblanchon/ArduinoJson@7.4.3`, `adafruit/Adafruit NeoPixel@1.15.5` |
| **Build & Monitor Tooling** | Python, PowerShell (Windows), Bash (Linux) | PlatformIO CLI / `scripts/yolo.ps1` / `scripts/build_firmware.py` | Python `>=3.9` per PlatformIO `6.2.0`, Python `3.11` in CI and Docker, Windows PowerShell 5.1+ / PowerShell 7+, Linux Bash |
| **Docker tests, firmware export and reference study** | Docker (Linux containers) | BuildKit, Buildx and Compose v2 or later | Base image `python:3.11-slim-bookworm`, `platformio==6.2.0` for the firmware and tests |
| **Host Firmware Tests** | C++11 & Python | `scripts/test_host.py`, `g++` (Windows MSYS2 UCRT64/MinGW or Linux GCC) & `unittest` | `g++ -std=c++11 -Wall -Wextra -Werror`, `ArduinoJson@7.4.3`, PlatformIO Python env |
| **Reference ML Study (`reference/`)** | Python `>=3.11,<3.12` (strictly 3.11) | `setuptools>=68`, `pip`, `venv` | `numpy==1.26.4`, `scipy==1.11.4`, `scikit-learn==1.2.2`, `matplotlib==3.8.0`, optional `[lint]`: `ruff==0.17.8` |
| **Static Hardware Checker** | Python `>=3.9` | Standard library only | No third-party packages required |
| **Version Control & Formatting** | Git, EditorConfig, clang-format | `.gitattributes` (LF line endings), `.editorconfig`, `firmware/.clang-format` | Git 2.30+ recommended |

> **Important:** Always keep the **PlatformIO environment** and the **`reference/` ML environment** in separate virtual environments. The firmware toolchain only needs PlatformIO, while `reference/` pins specific scientific Python packages for Python 3.11.

---

## 4. Cloning the Repository

### Windows (PowerShell)

1. Install **Git for Windows** from [git-scm.com](https://git-scm.com/download/win) or via `winget`:
   ```powershell
   winget install --id Git.Git -e --source winget
   ```
2. Open a new PowerShell window, verify Git, clone the repository, and check the default branch:
   ```powershell
   git --version
   git clone https://github.com/SangNguyen-232/NIR-Glucose-System.git
   Set-Location .\NIR-Glucose-System
   git status -sb
   ```

> **Windows path note:** `firmware/scripts/link_map.py` automatically rewrites the GNU linker map flag to a relative path when the repository directory contains non-ASCII characters on Windows. Even so, cloning into a short ASCII path (for example, `C:\dev\NIR-Glucose-System`) is recommended to avoid third-party toolchain quirks.

### Linux (Bash)

1. Install **Git** using your distribution's package manager:
   ```bash
   # Debian / Ubuntu
   sudo apt update && sudo apt install -y git

   # Fedora / RHEL
   sudo dnf install -y git

   # Arch Linux
   sudo pacman -S --needed git
   ```
2. Verify Git, clone the repository, and check the default branch:
   ```bash
   git --version
   git clone https://github.com/SangNguyen-232/NIR-Glucose-System.git
   cd NIR-Glucose-System
   git status -sb
   ```

A fresh clone should track the remote's default branch and show no uncommitted changes. To confirm the branch name, run `git ls-remote --symref origin HEAD`. The clone contains everything needed for the [Docker workflows](#63-containerized-build-with-docker) and the native tests. Skip section 8 unless you also have the external hardware evidence package.

> **Line endings:** `.gitattributes` enforces `LF` line endings for text source files and preserves `reference/ml/data/reference/source_readme.txt` unmodified so SHA-256 verification succeeds identically on Windows and Linux.

### Sharing the standalone source

Use the directory containing `platformio.ini`, `compose.yaml` and `Dockerfile` as the repository root and Docker build context. Keep the course report, original KiCad design and hardware evidence outside that directory. The bundled spectra under `reference/ml/data/` are inputs for the optional study. Local captures and generated outputs stay in the ignored directories listed in [.gitignore](.gitignore).

Before publishing from a Git checkout, confirm the root and review both the file list and the history of the branch you plan to share.

```sh
git rev-parse --show-toplevel
git status --short --untracked-files=all
git ls-files
git log --oneline HEAD -- '*.pdf' '*.kicad_pcb' '*.kicad_sch'
```

Deleting a report from the working tree leaves it in earlier commits. If only the current source may be shared, review the history separately before pushing a branch. The Docker workflows do not require a `.git` directory.

---

## 5. IDE Setup (VS Code)

Visual Studio Code works identically on both **Windows** and **Linux**. Open the cloned `NIR-Glucose-System` folder and accept the workspace recommendations in [.vscode/extensions.json](.vscode/extensions.json):

- **Recommended extensions:**
  - `platformio.platformio-ide` — Embedded ESP32-S3 build, upload, and Serial Monitor integration.
  - `ms-python.python` — Python virtual environment selection and testing.
  - `charliermarsh.ruff` — Linting and formatting for `reference/`.
  - `editorconfig.editorconfig` — Enforces UTF-8, LF, and indentation rules from [.editorconfig](.editorconfig).
- **Avoid installing alongside this workspace:**
  - `ms-vscode.cpptools-extension-pack` and `pioarduino.pioarduino-ide` (listed under `unwantedRecommendations` because they conflict with the pinned PlatformIO `espressif32@7.1.3` setup).

---

## 6. Building, Testing, and Flashing the Firmware

Run all commands in this section from the **repository root** (`NIR-Glucose-System/`, where [platformio.ini](platformio.ini) resides). **Internet access is required on the first build** so PlatformIO can download the `espressif32@7.1.3` platform, ESP32-S3 toolchains, and pinned libraries.

### 6.1 Prerequisites and Environment Setup

#### Windows

**Option A — Recommended: VS Code + PlatformIO IDE**

1. Install **Visual Studio Code** and the **PlatformIO IDE** extension (`platformio.platformio-ide`).
2. Allow PlatformIO IDE to finish initializing its bundled Python environment at `$HOME\.platformio\penv`.
3. [scripts/yolo.ps1](scripts/yolo.ps1) checks `$HOME\.platformio\penv\Scripts\pio.exe` and `$HOME\.platformio\penv\Scripts\python.exe` first, then falls back to `PATH`.
4. If PowerShell blocks local scripts, enable scripts for your user once:
   ```powershell
   Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
   ```
5. Verify your setup:
   ```powershell
   .\scripts\yolo.ps1 check
   ```

**Option B — Standalone PlatformIO Core in Python 3.11 (PowerShell)**

1. Install **Python 3.11** from [python.org](https://www.python.org/downloads/) (with the `py` launcher enabled) or via `winget install --id Python.Python.3.11 -e`.
2. Create an isolated `.venv-pio`, install PlatformIO `6.2.0`, and verify:
   ```powershell
   py -3.11 -m venv .venv-pio
   .\.venv-pio\Scripts\Activate.ps1
   python -m pip install --upgrade pip
   python -m pip install platformio==6.2.0
   .\scripts\yolo.ps1 check
   ```

#### Linux

**Ubuntu VM quick start**

Work in a writable directory on the Ubuntu filesystem, for example `~/NIR-Glucose-System`. A VM shared folder can prevent executable files or symbolic links. Use a fresh clone or copy only this repository's source files, including `scripts/`, `tests/`, `firmware/` and `platformio.ini`. Leave any Windows `.pio/`, `.venv-pio/` and `build/` directories behind. The course report and KiCad folders are unnecessary for both commands.

```bash
sudo apt-get update
sudo apt-get install -y python3 python3-venv g++ ca-certificates
python3 -m venv .venv-pio
source .venv-pio/bin/activate
python -m pip install platformio==6.2.0
python scripts/test_host.py
python scripts/build_firmware.py
```

Use the normal guest account for Python and PlatformIO. The first command after installation checks the Python Monitor filter and simulates the firmware with the guest's `g++`. It can run before the ESP32 toolchain is installed. The final command downloads the ESP32-S3 toolchain and builds for the board. It verifies the three artifacts described in section 6.2. Neither command accesses USB. The VM runs the simulator, while the generated ESP32 firmware runs on the Yolo UNO.

After reconnecting to the VM, return to the same clone. Use the virtual environment directly, even without activating it in the new shell.

```bash
.venv-pio/bin/python scripts/test_host.py
.venv-pio/bin/python scripts/build_firmware.py
```

**Other Linux setups**

Install Python with `venv` and GCC's C++ compiler. On Fedora the package names are `python3` and `gcc-c++`. On Arch use `python` and `gcc`. Then follow the Ubuntu instructions from `python3 -m venv` onward. If you use the PlatformIO IDE extension, its bundled interpreter is at `~/.platformio/penv/bin/python`. You can run both scripts with that interpreter instead.

To match CI, use `python3.11 -m venv .venv-pio` if available, or `uv venv --seed --python 3.11 .venv-pio` with [uv](https://docs.astral.sh/uv/). The independent [reference ML study](#7-setting-up-and-running-the-offline-reference-ml-study) specifically requires Python 3.11 in a separate environment.

**USB setup for physical flashing and monitoring only**

Skip this step for builds and simulations. For a real board, pass its USB device through to the guest and verify it appears in `pio device list`. Install `curl` if needed before fetching the rules.

```bash
# Add your user to the serial device group:
sudo usermod -aG dialout "$USER"      # Debian / Ubuntu / Fedora
# sudo usermod -aG uucp "$USER"       # Arch Linux

# Install PlatformIO udev rules:
curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules \
    | sudo tee /etc/udev/rules.d/99-platformio-udev.rules >/dev/null
sudo udevadm control --reload-rules
sudo udevadm trigger
```

Log out and log back in (or reboot) for the group change to take effect.

### 6.2 Firmware Command Reference

| Purpose | Windows (PowerShell) | Linux (Bash, inside `.venv-pio`) |
| --- | --- | --- |
| Build firmware (`yolo_uno`) | `.\scripts\yolo.ps1 build` | `pio run -e yolo_uno` |
| Build + syntax-check helpers + verify artifacts | `.\scripts\yolo.ps1 check` | `python scripts/build_firmware.py` |
| Run both host test suites with `g++` and PlatformIO | `python scripts/test_host.py` in `.venv-pio` | `python scripts/test_host.py` |
| Generate `compile_commands.json` for IDE | `.\scripts\yolo.ps1 compiledb` | `pio run -e yolo_uno -t compiledb` |
| List connected serial ports | `.\scripts\yolo.ps1 ports` | `pio device list` |
| Flash firmware to Yolo UNO | `.\scripts\yolo.ps1 upload -Port COMx` | `pio run -e yolo_uno -t upload --upload-port "$PORT"` |
| Open Serial Monitor (115200 baud, filtered) | `.\scripts\yolo.ps1 monitor -Port COMx` | `pio device monitor -e yolo_uno --port "$PORT"` |

#### Generated Build Artifacts

PlatformIO writes the following files into `.pio/build/yolo_uno/` (gitignored):

- `firmware.bin` — Flashable application binary.
- `firmware.elf` — ELF binary with debug symbols.
- `firmware.map` — Linker memory map.

Running `compiledb` creates `compile_commands.json` at the repository root (gitignored). Regenerate it whenever you change `platformio.ini` or move the repository directory.

### 6.3 Containerized Build with Docker

On Ubuntu, install [Docker Engine, Buildx and the Compose plugin](https://docs.docker.com/engine/install/ubuntu/) in the VM. On Windows use Docker Desktop with Linux containers. Run the following commands from the directory containing [compose.yaml](compose.yaml). Check that `docker version` reports a Linux server and both plugins are available.

```sh
docker version
docker buildx version
docker compose version
docker compose --profile reference config -q
```

Use BuildKit and Compose v2 or later. Keep the build context at `.` so the external report and KiCad projects stay outside Docker. [.dockerignore](.dockerignore) limits the context to build inputs, test sources, and bundled study data. The first build of each target needs internet access. Each command below runs to completion. No server, published port or USB device is needed.

#### Test without hardware

```sh
docker compose run --rm --build tests
```

The `host-build` stage of [Dockerfile](Dockerfile) installs the ArduinoJson version from `platformio.ini` and compiles [tests/serial.cpp](tests/serial.cpp) with the native Linux compiler. The `tests` service runs the resulting simulator and the Monitor suite in the smaller `host-tests` image. Look for `PASS: native C++ firmware simulation`, then 11 Python tests and `OK`. No ESP32 toolchain or previous firmware build is required. See section 6.4 for native alternatives.

#### Export the ESP32-S3 firmware

The `firmware` target runs `python scripts/build_firmware.py` during the image build and exports `firmware.bin`, `firmware.elf` and `firmware.map` into `./build/docker-firmware/`. It is a file export. For USB deployment and the Serial Monitor, use the host commands in section 6.5.

- **Windows (PowerShell — Docker Desktop set to Linux containers):**
  ```powershell
  $env:DOCKER_BUILDKIT = "1"
  docker build --target firmware --output type=local,dest=./build/docker-firmware .
  Get-ChildItem .\build\docker-firmware
  ```
- **Linux (Bash — Docker Engine with BuildKit / Buildx):**
  ```bash
  DOCKER_BUILDKIT=1 docker build --target firmware --output type=local,dest=./build/docker-firmware .
  ls -la ./build/docker-firmware
  ```

#### Run the optional reference study

The [study service](compose.yaml) uses Python 3.11 and the bundled spectra. Explicitly selecting `study` enables its Compose profile. Both Compose services run offline with read-only root filesystems. The study uses a temporary directory in memory and mounts only `build/docker-study` as `/app/reference/ml/results`. Rebuild with `--build` after editing sources, tests or inputs.

On **Ubuntu with Docker Engine**, create the output directory as the guest user and run the container with the same user and group IDs. This keeps the report writable by your account.

```bash
mkdir -p build/docker-study
docker compose run --rm --build --user "$(id -u):$(id -g)" study
docker compose run --rm --user "$(id -u):$(id -g)" study python tools/study/verify_results.py
```

On **Windows with Docker Desktop**, use PowerShell.

```powershell
docker compose run --rm --build study
docker compose run --rm study python tools/study/verify_results.py
```

Check for `"verification_passed": true` in the study output and open `build/docker-study/run/REPORT.md` on the host. The next successful run replaces that generated run directory. Keep any notes elsewhere. Native runs use a separate `reference/ml/results/run/` directory.

### 6.4 Running Host-Side Tests (No Hardware Required)

With `g++` on PATH and the PlatformIO environment activated, run `python scripts/test_host.py`. The [test runner](scripts/test_host.py) runs the 11 Monitor filter tests, then compiles and executes the C++ simulation with mocked clock, GPIO and I2C. A successful run prints `OK`, then `PASS: native C++ firmware simulation` and exits with code zero. The C++ executable is stored under `build/`.

The runner reads the ArduinoJson pin from `platformio.ini`. It reuses a matching library from `.pio/libdeps/yolo_uno/` or asks PlatformIO to install just that library in `build/host-libs/<version>/`. A full firmware build is optional for this workflow.

To run either suite separately, use the commands below. The **manual C++ commands** assume you already built the firmware so the headers exist in `.pio/libdeps/yolo_uno/ArduinoJson/src`. The Python tests only need the PlatformIO environment.

#### 1. C++11 Command, Acquisition, Driver, and Protocol Simulation Suite ([tests/serial.cpp](tests/serial.cpp))

- **Windows (PowerShell + MSYS2 UCRT64 `g++`):**

  `serial_protocol.cpp` uses POSIX `<strings.h>` (`strncasecmp`/`strcasecmp`), provided by MSYS2/MinGW `g++` (install via MSYS2 with `pacman -S mingw-w64-ucrt-x86_64-gcc` and add `C:\msys64\ucrt64\bin` to `PATH`). PowerShell does not expand wildcard globs for native executables, so list source files explicitly:

  ```powershell
  g++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include -I.pio/libdeps/yolo_uno/ArduinoJson/src `
      tests/serial.cpp firmware/src/app/acquisition.cpp firmware/src/app/commands.cpp `
      firmware/src/app/led_controller.cpp firmware/src/drivers/ads1115.cpp `
      firmware/src/drivers/tmp117.cpp firmware/src/drivers/tsl2591.cpp `
      firmware/src/protocol/serial_protocol.cpp -o .pio/build/test-serial.exe
  .\.pio\build\test-serial.exe
  ```

- **Linux (Bash + GCC `g++`):**

  ```bash
  g++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include -I.pio/libdeps/yolo_uno/ArduinoJson/src \
      tests/serial.cpp firmware/src/app/*.cpp firmware/src/drivers/*.cpp \
      firmware/src/protocol/serial_protocol.cpp -o .pio/build/test-serial && ./.pio/build/test-serial
  ```

#### 2. Python Serial Monitor Filter Unit Tests ([tests/test_monitor.py](tests/test_monitor.py))

Run using the Python interpreter that has **PlatformIO** installed:

- **Windows (PowerShell):**
  ```powershell
  # With VS Code PlatformIO IDE's bundled Python:
  & "$HOME\.platformio\penv\Scripts\python.exe" -m unittest discover -s tests -v

  # Or inside an activated .venv-pio:
  python -m unittest discover -s tests -v
  ```

- **Linux (Bash):**
  ```bash
  # Inside an activated .venv-pio:
  python -m unittest discover -s tests -v

  # Or with VS Code PlatformIO IDE's bundled Python:
  ~/.platformio/penv/bin/python -m unittest discover -s tests -v
  ```

All 11 test cases should pass (`OK`).

### 6.5 Flashing and Monitoring on Yolo UNO Hardware

#### Pre-Flash Safety Checklist

Before connecting or flashing a physical board:

1. **Verify board revision and Flash size:** [firmware/boards/yolo_uno.json](firmware/boards/yolo_uno.json) uses an **8 MB Flash** partition table (`default_8MB.csv`). The [OhStem Yolo UNO product page](https://ohstem.vn/san-pham/yolo-uno/) lists conflicting Flash capacities between its overview text and specifications table — physically verify your board's Flash size before flashing.
2. **Verify wiring, power rails, and I²C addresses:** Review the [wiring table](docs/hardware/HARDWARE.md#implemented-interfaces) and [PCB bring-up checklist](docs/hardware/HARDWARE.md#physical-pcb-bring-up-checklist). Confirm:
   - `J1`, `J2`, and `J5` harness pin ordering.
   - `J6` (`TMP117`) and `J7` (`TSL2591`) pin order differs from `J1`.
   - `TMP117` `ADD0` is tied to `GND` (`0x48`), **not** `+3V3` (which would collide with `ADS1115` at `0x49`).
   - Disconnect power before modifying any wiring.
3. **Close other serial clients:** Close any terminal, Arduino IDE, or VS Code monitor holding the COM/TTY port.

#### Flash and Open Monitor

> **Warning:** Uploading replaces the existing firmware on the Yolo UNO board.

- **Windows (PowerShell):**

  Connect the Yolo UNO over USB. You can verify the port name in **Device Manager -> Ports (COM & LPT)** (ESP32-S3 native USB CDC appears as a `USB Serial Device (COMx)`) or via `.\scripts\yolo.ps1 ports`:

  ```powershell
  .\scripts\yolo.ps1 ports
  $port = Read-Host 'Confirmed COM port (e.g. COM5)'
  .\scripts\yolo.ps1 upload -Port $port
  .\scripts\yolo.ps1 monitor -Port $port
  ```

- **Linux (Bash):**

  Ensure your user is in `dialout` (or `uucp` on Arch) and PlatformIO `udev` rules are installed (see [Section 6.1](#61-prerequisites-and-environment-setup)). ESP32-S3 native USB CDC typically enumerates as `/dev/ttyACM0` (verify with `pio device list`):

  ```bash
  pio device list
  export PORT="/dev/ttyACM0"   # Replace with the port reported by pio device list
  pio run -e yolo_uno -t upload --upload-port "$PORT"
  pio device monitor -e yolo_uno --port "$PORT"
  ```

> **Note:** On ESP32-S3 native USB CDC, the serial port name can change after flashing or resetting. If `monitor` cannot open the port, list ports again and update `$port` / `PORT`.

#### First Serial Session Walkthrough

1. Whenever the project's PlatformIO Serial Monitor opens or reconnects (at **115200 baud**, `LF`), [filter_led_status.py](firmware/monitor/filter_led_status.py) automatically sends `Stop` once to ensure all outputs start off.
2. Wait for the confirmed idle/stopped banner before issuing commands:
   ```text
   LED 1: OFF, LED 2: OFF | OPT: OFF | TLS: OFF
   ```
3. Test sensors safely with LEDs off first:
   - Type `Start OPT` + Enter to stream `OPT101`/`ADS1115` readings (`AIN0`, 1 s interval).
   - Type `Start TSL` + Enter to stream `TSL2591` `CH0`/`CH1` readings (1 s interval).
4. **Only after verifying LED branch hardware and current limits**, type `Start LED` (LEDs only) or `Start` (all groups: alternating LEDs every 30 s + `OPT` + `TSL` + one-shot `TMP117` if present).
5. Always send `Stop` and confirm all four indicators return to `OFF` before closing the Monitor.

See [firmware/README.md](firmware/README.md) for the complete command table, JSON schema, and fault/disconnect troubleshooting.

### 6.6 Recording Local Acquisition Data

Store raw measurement logs under `local/` at the repository root (excluded from Git by [.gitignore](.gitignore)), accompanied by board ID, build revision, wiring notes, commands sent, test conditions, and timestamps.

- The PlatformIO Monitor filter condenses normal JSON records into human-readable lines.
- To capture **unmodified raw JSON**, connect with a plain serial reader at `115200` baud (for example, `pio device monitor -e yolo_uno --port ... --raw` or an unfiltered terminal) and never save measurement logs inside `.pio/` or `build/`.

---

## 7. Setting Up and Running the Offline Reference ML Study

The `reference/` directory is an independent Python project with its own [pyproject.toml](reference/pyproject.toml). It strictly requires **Python 3.11** (`>=3.11,<3.12`). For a Docker environment with these dependencies already installed, use [section 6.3](#63-containerized-build-with-docker). The following instructions are for a local Python environment.

### 7.1 Environment Setup (Python 3.11)

#### Windows (PowerShell)

```powershell
Set-Location .\reference

# Create a Python 3.11 virtual environment using the Python Launcher:
py -3.11 -m venv .venv
# Or, if using uv:
# uv venv --seed --python 3.11 .venv

.\.venv\Scripts\Activate.ps1
$env:PYTHONUTF8 = "1"
python --version   # Must report Python 3.11.x
python -m pip install --upgrade pip
python -m pip install -e ".[lint]"
```

#### Linux (Bash)

```bash
cd reference

# Create a Python 3.11 virtual environment:
python3.11 -m venv .venv
# Or, if Python 3.11 is not in your distro's apt repos, use uv:
# uv venv --seed --python 3.11 .venv

source .venv/bin/activate
python --version   # Must report Python 3.11.x
python -m pip install --upgrade pip
python -m pip install -e ".[lint]"
```

> **Migrating an older editable install:** If you previously ran `pip install -e` before `reference/` was moved into its own subdirectory, recreate the virtual environment or re-run `python -m pip install -e ".[lint]"` from `NIR-Glucose-System/reference/`.

### 7.2 Running, Verifying, and Linting the Study

All bundled reference data (`samples.csv`, `full_spectra.npz`, `metadata.json`, `full_spectra_metadata.json`, `repository_metadata.json`, `source_readme.txt`) is already present in `reference/ml/data/reference/`, so the full study runs completely **offline**. Run from `NIR-Glucose-System/reference/` with `reference/.venv` activated:

- **Windows (PowerShell):**
  ```powershell
  $env:PYTHONUTF8 = "1"

  # 1. Stage, independently verify all hashes/metrics/models, and publish to ml/results/run/
  python tools/study/run_once.py

  # 2. Re-run standalone independent verification on the published results
  python tools/study/verify_results.py

  # 3. Check code lint and formatting (matches CI)
  python -m ruff check ml/glucose_ce tools/study
  python -m ruff format --check ml/glucose_ce tools/study
  ```

- **Linux (Bash):**
  ```bash
  export PYTHONUTF8=1

  # 1. Stage, independently verify all hashes/metrics/models, and publish to ml/results/run/
  python tools/study/run_once.py

  # 2. Re-run standalone independent verification on the published results
  python tools/study/verify_results.py

  # 3. Check code lint and formatting (matches CI)
  python -m ruff check ml/glucose_ce tools/study
  python -m ruff format --check ml/glucose_ce tools/study
  ```

> **Note:** Do **not** invoke Python with `-O` or `-OO` when running `run_once.py` or `verify_results.py`. Independent verification explicitly relies on Python `assert` statements and aborts if `__debug__` is disabled.

#### Generated Outputs (`reference/ml/results/run/`, gitignored)

After a successful run, inspect:

- `REPORT.md` — Retrospective test-set error table, paired bootstrap comparison against the fit-partition mean baseline, and embedded plots (`paired_baseline.png`, `all_test_predictions.png`).
- `manifest.json` — SHA-256 digests of every source file, pinned input, and generated artifact plus environment versions.
- `verification.json` — Independent verification receipt confirming every check passed.
- `models/*.json` — Frozen portable mathematical exports (`ols`, `ridge`, `pls`, `svr_rbf`, `ols_temperature`).
- `full_spectrum/` — Separate 4,200-wavelength PLS diagnostic model, estimates, and bootstrap metrics.

### 7.3 Using the `glucose-ce` CLI and Optional Data Re-Extraction

Installing the package exposes the `glucose-ce` command (also runnable as `python -m glucose_ce`). Run from `NIR-Glucose-System/reference/` with `reference/.venv` activated:

- **Windows (PowerShell):**
  ```powershell
  # Run study directly into a custom empty directory (without modifying ml/results/run/)
  glucose-ce run --root . --out local/custom_run

  # Apply a frozen exported model to matching source-spectrometer absorbance CSV rows
  glucose-ce predict `
      --model ml/results/run/models/ols.json `
      --input path/to/spectrometer_absorbances.csv `
      --out local/predictions.csv

  # Optional: re-download and verify raw DataverseNO files (requires internet)
  python tools/study/fetch_reference.py --output local/extraction

  # Optional: re-extract offline from already-cached raw files in ml/data/raw/
  python tools/study/fetch_reference.py --offline --output local/extraction
  ```

- **Linux (Bash):**
  ```bash
  # Run study directly into a custom empty directory (without modifying ml/results/run/)
  glucose-ce run --root . --out local/custom_run

  # Apply a frozen exported model to matching source-spectrometer absorbance CSV rows
  glucose-ce predict \
      --model ml/results/run/models/ols.json \
      --input path/to/spectrometer_absorbances.csv \
      --out local/predictions.csv

  # Optional: re-download and verify raw DataverseNO files (requires internet)
  python tools/study/fetch_reference.py --output local/extraction

  # Optional: re-extract offline from already-cached raw files in ml/data/raw/
  python tools/study/fetch_reference.py --offline --output local/extraction
  ```

`predict` refuses to overwrite existing output files or inputs and validates column uniqueness, required features, and finiteness before writing atomically.

---

## 8. Running Static Hardware Design Checks

This optional check is independent of the firmware build, simulated tests and reference study. [tools/hardware/check_design.py](tools/hardware/check_design.py) requires **Python 3.9 or newer** (standard library only) and reads the external CO4041 hardware evidence package. Its default path is `../CO4041_Report/Minh_chung_phan_cung`. The Git clone does not include those files.

Run from the repository root (`NIR-Glucose-System/`):

- **Windows (PowerShell):**
  ```powershell
  # Check against the default sibling evidence directory
  python tools/hardware/check_design.py

  # Specify custom evidence path and optionally compare byte-for-byte with original KiCad files
  python tools/hardware/check_design.py `
      --evidence ..\CO4041_Report\Minh_chung_phan_cung `
      --original ..\NIR_Glucose_System\NIR_Glucose_System
  ```

- **Linux (Bash):**
  ```bash
  # Check against the default sibling evidence directory
  python3 tools/hardware/check_design.py

  # Specify custom evidence path and optionally compare byte-for-byte with original KiCad files
  python3 tools/hardware/check_design.py \
      --evidence ../CO4041_Report/Minh_chung_phan_cung \
      --original ../NIR_Glucose_System/NIR_Glucose_System
  ```

What it checks (read-only, no device accessed):

1. Verifies every file listed in `SHA256SUMS.txt` (and optional byte-for-byte comparison of KiCad/Gerber files).
2. Parses `03_Linh_kien/Netlist.xml` to validate connector/socket pinouts (`J1`–`J11`, `U1`), pull-ups (`R10`/`R11` DNP, `R21`/`R22`), and ADC RC filters (`R28`/`R29` 470 Ω, `C13`/`C14` 100 nF).
3. Verifies matching C++ constants in [firmware/include/config/yolo_uno.h](firmware/include/config/yolo_uno.h) (`ledPins[] = {18, 21}`, `sda = 11`, `scl = 12`, `adsAddress = 0x49`).

If the external `CO4041_Report` sibling folder is not present on your machine, the script exits with a non-zero status and reports the missing path.

---

## 9. Continuous Integration Workflows

The [firmware workflow](.github/workflows/firmware.yml) starts two independent jobs on `ubuntu-latest` for each push and pull request.

- The `docker` job validates both Compose services with `docker compose --profile reference config -q`. It then runs `docker compose run --rm --build -T tests` from a fresh checkout. This builds only the simulator and Monitor test image, with no ESP32 build or study run. The `-T` flag disables the interactive terminal in CI.
- The `firmware` job installs `platformio==6.2.0` on Python 3.11, builds the ESP32-S3 firmware with `python scripts/build_firmware.py` and runs the native suites with `python scripts/test_host.py`. It uploads `firmware.bin`, `firmware.elf` and `firmware.map` as the `yolo_uno` artifact.

The [reference workflow](.github/workflows/reference.yml) runs when a push or pull request changes `reference/**`, `.python-version` or that workflow file. On Ubuntu and Windows it installs `.[lint]` on Python 3.11, runs Ruff lint and formatting checks, then executes `python tools/study/run_once.py`.

---

## 10. Troubleshooting

| OS | Symptom | Cause | Resolution |
| --- | --- | --- | --- |
| Windows | `.\scripts\yolo.ps1` blocked by execution policy | Default PowerShell policy blocks unsigned local scripts. | Run `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` once, or invoke via `powershell -ExecutionPolicy Bypass -File .\scripts\yolo.ps1 check`. |
| Windows | `PlatformIO not found in current Python environment or PATH` | Neither `$HOME\.platformio\penv` nor an active `.venv-pio` contains `pio`. | Install PlatformIO IDE in VS Code, or activate `.venv-pio` with `platformio==6.2.0`. |
| Windows | `tests/serial.cpp` fails to find `g++` or `<strings.h>` | MSVC does not ship POSIX `<strings.h>`, or MSYS2 `g++` is not on `PATH`. | Install MSYS2 UCRT64 GCC (`pacman -S mingw-w64-ucrt-x86_64-gcc`) and add `C:\msys64\ucrt64\bin` to `PATH`. |
| Linux | `Permission denied: '/dev/ttyACM0'` during upload or monitor | User is not in the serial device group or `udev` rules are missing. | Add user to `dialout` (or `uucp` on Arch), install `99-platformio-udev.rules` (see [Section 6.1](#61-prerequisites-and-environment-setup)), and log out/in. |
| Linux | Port busy or disconnects right after plugging in Yolo UNO | `ModemManager` probes `/dev/ttyACM*` CDC devices on some Linux desktops. | Ensure `99-platformio-udev.rules` is installed (sets `ENV{ID_MM_DEVICE_IGNORE}="1"`), or stop `ModemManager` while flashing. |
| Linux | `python3.11: command not found` | The guest ships another Python minor version. | Use `python3` for the firmware workflow in section 6.1. For the ML study use `uv venv --seed --python 3.11 .venv` inside `reference/`. |
| Both | First build fails with download error | PlatformIO needs internet access once to fetch `espressif32@7.1.3` and `lib_deps`. | Connect to the internet and re-run the build command. |
| Both | `tests/serial.cpp` fails to find `ArduinoJson.h` | PlatformIO library dependencies have not been downloaded yet. | Run `.\scripts\yolo.ps1 check` (Windows) or `python scripts/build_firmware.py` (Linux) once first. |
| Both | `tests/test_monitor.py` raises `ModuleNotFoundError: No module named 'platformio'` | `unittest` was invoked with a Python interpreter that lacks PlatformIO. | Use `$HOME\.platformio\penv\Scripts\python.exe` (Windows), `~/.platformio/penv/bin/python` (Linux), or your activated `.venv-pio`. |
| Both | `pip install -e ".[lint]"` in `reference/` rejects Python version | `reference/pyproject.toml` strictly requires `Python >=3.11,<3.12`. | Create `reference/.venv` specifically with Python 3.11. |
| Both | Upload fails with missing or changed port after reset | ESP32-S3 native USB CDC can re-enumerate under a new port name. | Close all serial clients, re-run `ports` / `pio device list`, and pass the updated port name. |
| Both | Monitor shows all four indicators switching to `OFF` mid-run | USB CDC disconnected for ≥1,000 ms, board reset/brownout, or Monitor reconnected. | Read the diagnostic line printed above `OFF` and follow [firmware/README.md](firmware/README.md#diagnosing-unexpected-all-off-transitions). |
| Both | `check_design.py` prints `Design check failed` with a missing file | The external hardware evidence package is absent or incomplete. | Skip this optional check or supply `--evidence <path>` pointing to the folder containing `SHA256SUMS.txt`. |

---

## 11. Related Documentation

- [README.md](README.md) — High-level project overview and scope.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Detailed firmware module layering, timing, USB CDC handling, and driver protocols.
- [docs/hardware/HARDWARE.md](docs/hardware/HARDWARE.md) — Schematic/netlist pin mapping, reserved connectors, and PCB bring-up checklist.
- [firmware/README.md](firmware/README.md) — Serial command reference, JSON output fields, and error recovery guide.
- [reference/README.md](reference/README.md) — Offline DataverseNO NIR reference study summary and interpretation rules.
