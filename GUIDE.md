# Project Setup, Build, and Operations Guide (Windows & Linux)

This guide walks a new contributor from cloning **NIR-Glucose-System** to building, testing, flashing, and operating every component of the repository on **Windows** and **Linux**.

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
3. **Static Hardware Design Verifier (`tools/hardware/check_design.py`)**
   - Read-only Python script that verifies SHA-256 digests, KiCad netlists, and board header declarations (`firmware/include/config/yolo_uno.h`) against the external CO4041 hardware evidence folder (`../CO4041_Report/Minh_chung_phan_cung`).

---

## 2. Repository Structure

```text
NIR-Glucose-System/
├── .github/workflows/
│   ├── firmware.yml                  # CI: builds ESP32-S3 firmware & uploads artifacts
│   └── reference.yml                 # CI: lints, formats, and runs reference ML study
├── .vscode/
│   └── extensions.json               # Recommended & conflicting VS Code extensions
├── docs/
│   ├── ARCHITECTURE.md               # Firmware layering, state machines, I²C & USB CDC design
│   └── hardware/
│       ├── HARDWARE.md               # Schematic/netlist-to-firmware mapping & PCB bring-up checklist
│       └── Yolo-UNO-NIR-Wiring-Diagram.pdf  # One-page Yolo UNO <-> NIR PCB wiring diagram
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
│   └── yolo.ps1                      # Windows PowerShell wrapper for PlatformIO workflows
├── tests/
│   ├── serial.cpp                    # Host C++11 simulation test suite (mock clock, GPIO & I²C)
│   └── test_monitor.py               # Python unittest suite for Serial Monitor filter
├── tools/hardware/
│   └── check_design.py               # Read-only netlist, manifest, and header cross-checker
├── Dockerfile                        # Multi-stage BuildKit image exporting firmware artifacts
├── GUIDE.md                          # This onboarding and operations guide (Windows & Linux)
├── platformio.ini                    # PlatformIO project & dependency manifest (env: yolo_uno)
├── .python-version                   # Pinned Python minor version (3.11)
└── README.md                         # Project summary and documentation index
```

---

## 3. Technology Stack, Languages, and Pinned Environments

| Component | Language / Runtime | Framework / Toolchain | Pinned Versions & Key Dependencies |
| --- | --- | --- | --- |
| **Embedded Firmware** | C++ (Arduino / ESP32-S3) | PlatformIO Core `6.2.0` (or PlatformIO IDE for VS Code) | `espressif32@7.1.3` (Arduino-ESP32 `2.0.17`), `bblanchon/ArduinoJson@7.4.3`, `adafruit/Adafruit NeoPixel@1.15.5` |
| **Build & Monitor Tooling** | Python `3.11`, PowerShell (Windows), Bash (Linux) | PlatformIO CLI / `scripts/yolo.ps1` / `scripts/build_firmware.py` | Python `3.11` (`.python-version`), PlatformIO `6.2.0`, Windows PowerShell 5.1+ / PowerShell 7+, Linux Bash |
| **Containerized Firmware Build** | Docker (Linux containers) | Docker BuildKit | Base image `python:3.11-slim-bookworm`, `platformio==6.2.0` |
| **Host Firmware Tests** | C++11 & Python `3.11` | `g++` (Windows MSYS2 UCRT64/MinGW or Linux GCC) & `unittest` | `g++ -std=c++11 -Wall -Wextra -Werror`, `ArduinoJson@7.4.3`, PlatformIO Python env |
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
2. Open a new PowerShell window, verify Git, clone the repository, and verify the branch (`update` is the default branch):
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
2. Verify Git, clone the repository, and verify the checked-out branch (`update` is the default branch):
   ```bash
   git --version
   git clone https://github.com/SangNguyen-232/NIR-Glucose-System.git
   cd NIR-Glucose-System
   git status -sb
   ```

Expected output from `git status -sb` on both operating systems starts with `## update...origin/update` and shows no uncommitted changes.

> **Line endings:** `.gitattributes` enforces `LF` line endings for text source files and preserves `reference/ml/data/reference/source_readme.txt` unmodified so SHA-256 verification succeeds identically on Windows and Linux.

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

**1. Install system packages (Python 3.11, venv, and C++ compiler for host tests)**

```bash
# Debian 12 / Ubuntu 22.04 (where python3.11 is in apt):
sudo apt update && sudo apt install -y python3.11 python3.11-venv python3-pip g++ curl

# Fedora:
sudo dnf install -y python3.11 gcc-c++ curl

# Arch Linux:
sudo pacman -S --needed python gcc curl
```

> **Ubuntu 24.04+ / newer distros without `python3.11` in default repos:** Install [uv](https://docs.astral.sh/uv/) (`curl -LsSf https://astral.sh/uv/install.sh | sh`), then create a Python 3.11 environment directly with `uv venv --python 3.11 .venv-pio` (or install `python3.11` via the `deadsnakes` PPA / `pyenv`).

**2. Configure USB serial permissions and PlatformIO `udev` rules (required before flashing/monitoring)**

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

**3. Create `.venv-pio`, install PlatformIO `6.2.0`, and verify**

- **Option A — Standalone PlatformIO Core (Bash):**
  ```bash
  python3.11 -m venv .venv-pio
  # Or with uv: uv venv --python 3.11 .venv-pio
  source .venv-pio/bin/activate
  python -m pip install --upgrade pip
  python -m pip install platformio==6.2.0
  python scripts/build_firmware.py
  ```
- **Option B — VS Code + PlatformIO IDE on Linux:**
  Install `platformio.platformio-ide` in VS Code; its bundled tools are located at `~/.platformio/penv/bin/pio` and `~/.platformio/penv/bin/python`, so you can run `~/.platformio/penv/bin/python scripts/build_firmware.py`.

### 6.2 Firmware Command Reference

| Purpose | Windows (PowerShell) | Linux (Bash, inside `.venv-pio`) |
| --- | --- | --- |
| Build firmware (`yolo_uno`) | `.\scripts\yolo.ps1 build` | `pio run -e yolo_uno` |
| Build + syntax-check helpers + verify artifacts | `.\scripts\yolo.ps1 check` | `python scripts/build_firmware.py` |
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

To compile the firmware reproducibly without installing PlatformIO locally, use **Docker** with **Linux containers** and **BuildKit** enabled. [Dockerfile](Dockerfile) runs `python scripts/build_firmware.py` and exports `firmware.bin`, `firmware.elf`, and `firmware.map` into `./build/docker-firmware/`.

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

### 6.4 Running Host-Side Tests (No Hardware Required)

Both host test suites run against mocked hardware peripherals (simulated clock, GPIO, and I²C) and exit with code `0` on success. **Build the firmware at least once first** (`.\scripts\yolo.ps1 check` on Windows or `python scripts/build_firmware.py` on Linux) so PlatformIO downloads `ArduinoJson` into `.pio/libdeps/yolo_uno/ArduinoJson/src`.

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
2. **Verify wiring, power rails, and I²C addresses:** Review [docs/hardware/HARDWARE.md](docs/hardware/HARDWARE.md) and [docs/hardware/Yolo-UNO-NIR-Wiring-Diagram.pdf](docs/hardware/Yolo-UNO-NIR-Wiring-Diagram.pdf). Confirm:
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

The `reference/` directory is an independent Python project with its own [pyproject.toml](reference/pyproject.toml). It strictly requires **Python 3.11** (`>=3.11,<3.12`).

### 7.1 Environment Setup (Python 3.11)

#### Windows (PowerShell)

```powershell
Set-Location .\reference

# Create a Python 3.11 virtual environment using the Python Launcher:
py -3.11 -m venv .venv
# Or, if using uv:
# uv venv --python 3.11 .venv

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
# uv venv --python 3.11 .venv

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

[tools/hardware/check_design.py](tools/hardware/check_design.py) requires **Python 3.9 or newer** (standard library only) and reads the external CO4041 hardware evidence package located alongside this repository at `../CO4041_Report/Minh_chung_phan_cung`.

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

Two GitHub Actions workflows validate pushes and pull requests automatically:

- **[.github/workflows/firmware.yml](.github/workflows/firmware.yml):** Runs on `ubuntu-latest` with Python `3.11`, installs `platformio==6.2.0`, executes `python scripts/build_firmware.py`, and uploads `firmware.bin`, `firmware.elf`, and `firmware.map` as the `yolo_uno` artifact.
- **[.github/workflows/reference.yml](.github/workflows/reference.yml):** Triggers on changes under `reference/**` across both `ubuntu-latest` and `windows-latest` with Python `3.11` (`PYTHONUTF8=1`), installs `.[lint]`, runs `ruff check`, `ruff format --check`, and executes `python tools/study/run_once.py`.

---

## 10. Troubleshooting

| OS | Symptom | Cause | Resolution |
| --- | --- | --- | --- |
| Windows | `.\scripts\yolo.ps1` blocked by execution policy | Default PowerShell policy blocks unsigned local scripts. | Run `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` once, or invoke via `powershell -ExecutionPolicy Bypass -File .\scripts\yolo.ps1 check`. |
| Windows | `PlatformIO not found in current Python environment or PATH` | Neither `$HOME\.platformio\penv` nor an active `.venv-pio` contains `pio`. | Install PlatformIO IDE in VS Code, or activate `.venv-pio` with `platformio==6.2.0`. |
| Windows | `tests/serial.cpp` fails to find `g++` or `<strings.h>` | MSVC does not ship POSIX `<strings.h>`, or MSYS2 `g++` is not on `PATH`. | Install MSYS2 UCRT64 GCC (`pacman -S mingw-w64-ucrt-x86_64-gcc`) and add `C:\msys64\ucrt64\bin` to `PATH`. |
| Linux | `Permission denied: '/dev/ttyACM0'` during upload or monitor | User is not in the serial device group or `udev` rules are missing. | Add user to `dialout` (or `uucp` on Arch), install `99-platformio-udev.rules` (see [Section 6.1](#61-prerequisites-and-environment-setup)), and log out/in. |
| Linux | Port busy or disconnects right after plugging in Yolo UNO | `ModemManager` probes `/dev/ttyACM*` CDC devices on some Linux desktops. | Ensure `99-platformio-udev.rules` is installed (sets `ENV{ID_MM_DEVICE_IGNORE}="1"`), or stop `ModemManager` while flashing. |
| Linux | `python3.11: command not found` on Ubuntu 24.04+ | Newer Linux distributions ship Python 3.12+ by default. | Use `uv venv --python 3.11 .venv` (via `uv`), or install Python 3.11 from `deadsnakes` PPA / `pyenv`. |
| Both | First build fails with download error | PlatformIO needs internet access once to fetch `espressif32@7.1.3` and `lib_deps`. | Connect to the internet and re-run the build command. |
| Both | `tests/serial.cpp` fails to find `ArduinoJson.h` | PlatformIO library dependencies have not been downloaded yet. | Run `.\scripts\yolo.ps1 check` (Windows) or `python scripts/build_firmware.py` (Linux) once first. |
| Both | `tests/test_monitor.py` raises `ModuleNotFoundError: No module named 'platformio'` | `unittest` was invoked with a Python interpreter that lacks PlatformIO. | Use `$HOME\.platformio\penv\Scripts\python.exe` (Windows), `~/.platformio/penv/bin/python` (Linux), or your activated `.venv-pio`. |
| Both | `pip install -e ".[lint]"` in `reference/` rejects Python version | `reference/pyproject.toml` strictly requires `Python >=3.11,<3.12`. | Create `reference/.venv` specifically with Python 3.11. |
| Both | Upload fails with missing or changed port after reset | ESP32-S3 native USB CDC can re-enumerate under a new port name. | Close all serial clients, re-run `ports` / `pio device list`, and pass the updated port name. |
| Both | Monitor shows all four indicators switching to `OFF` mid-run | USB CDC disconnected for ≥1,000 ms, board reset/brownout, or Monitor reconnected. | Read the diagnostic line printed above `OFF` and follow [firmware/README.md](firmware/README.md#diagnosing-unexpected-all-off-transitions). |
| Both | `check_design.py` exits non-zero with `FileNotFoundError` | The external sibling `../CO4041_Report/Minh_chung_phan_cung` package is not checked out beside this repo. | Place the CO4041 evidence directory at the default path or supply `--evidence <path>`. |

---

## 11. Related Documentation

- [README.md](README.md) — High-level project overview and scope.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Detailed firmware module layering, timing, USB CDC handling, and driver protocols.
- [docs/hardware/HARDWARE.md](docs/hardware/HARDWARE.md) — Schematic/netlist pin mapping, reserved connectors, and PCB bring-up checklist.
- [docs/hardware/Yolo-UNO-NIR-Wiring-Diagram.pdf](docs/hardware/Yolo-UNO-NIR-Wiring-Diagram.pdf) — Printable one-page wiring diagram for Yolo UNO and the NIR circuit.
- [firmware/README.md](firmware/README.md) — Serial command reference, JSON output fields, and error recovery guide.
- [reference/README.md](reference/README.md) — Offline DataverseNO NIR reference study summary and interpretation rules.
