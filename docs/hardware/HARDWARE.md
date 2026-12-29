# Firmware-to-Hardware Design Reference

This document maps the PCB schematic and netlist connections to the pins used by the firmware. KiCad net names define the copper routing inside the PCB; continuity testing on the physical harness is still required to confirm every wire between the Yolo UNO and the NIR board.

## Implemented Interfaces

The table below maps [yolo_uno.h](../../firmware/include/config/yolo_uno.h), [leds.cpp](../../firmware/src/hal/leds.cpp), and [ads1115.cpp](../../firmware/src/drivers/ads1115.cpp) to `03_Linh_kien/Netlist.xml` and the Chapter 6 pinout table of the CO4041 report. Numbers after the decimal point denote **connector or module-socket pins**.

To test the receiver paths independently, send `Stop`, then `Start OPT` for `J4`/`U1` and `Start TSL` for `J7`. Send `Stop` when finished.

| Interface | Design Package Connection | Meaning to Firmware |
| --- | --- | --- |
| `J1`, I²C | `J1.1` SCL to `U1.3`, `J1.2` SDA to `U1.4`, `J1.3` `+3V3`, `J1.4` `GND` | `SCL = GPIO12`, `SDA = GPIO11`. `R10` and `R11` are 4.7 kΩ pull-up footprints, marked DNP by default. |
| `J2.1` | `LED1_EN` to `Q4`, `J8` branch labeled `940 nm` | Channel 1 driven on `GPIO18`. |
| `J2.2` | `LED2_EN` to `Q5`, `J9` branch labeled `850 nm` | Channel 2 driven on `GPIO21`. |
| `J2.3`, `J2.4`, and `J5` | `J2.3` NC, `J2.4` `GND`. `J5.1` `+5V` supplies emitter branches and feeds `+5VA` via `R27`, `J5.2` `GND` | Both supply rails share a common `GND`. GPIO readback reflects only the control logic level. |
| `J4`, OPT101 | `J4.1` `+3V3`, `J4.2`/`5`/`6` `GND`. `J4.3` and `J4.4` tied together at `OPT_OUT`, routed through `R28` (470 Ω) to `U1.7`. `C14` (100 nF) from `U1.7` to `GND` | `Start OPT` samples `AIN0` with LEDs both on and off. Verify the receiver path by comparing voltages on both sides of `R28`. |
| `U1`, ADS1115 | `U1.1` and `U1.5` (`ADDR`) tied to `+3V3`, `U1.2` `GND`, `U1.6` (`ALERT/RDY`) NC, `U1.9` and `U1.10` tied to `GND` | 7-bit `I2C` address `0x49`. Conversion status is polled over `I2C`. `AIN2` and `AIN3` are tied to `GND` (~0 V test points by design). |
| `J6`, TMP117 (optional) | `J6.1` `+3V3`, `J6.2` `GND`, `J6.3` `SCL`, `J6.4` `SDA` | `Start` performs a single read at `0x48` when `ADD0` on the module is tied to `GND`. |
| `J7`, TSL2591 (optional) | `J7.1` `+3V3`, `J7.2` `GND`, `J7.3` `SCL` (`GPIO12`), `J7.4` `SDA` (`GPIO11`). Leave `INT` unconnected. | [Sampled at `0x29`](../../firmware/README.md) once per second with `Start TSL`. Send `Stop TSL` to stop `J7` alone. |

**Warning: Pin ordering on `J6` and `J7` differs from `J1`.** All three headers share the same `I2C` bus. Before applying power, inspect bus pull-up resistors and verify that `ADD0` on the `TMP117` module is tied to `GND`. Tying `ADD0` to `+3V3` places `TMP117` at `0x49`, colliding with `ADS1115`. An `I2C` ACK alone cannot distinguish two colliding devices at the same address.

Both LED control lines are **active-LOW**, with `R21` and `R22` pulling them up to `+3V3`. The silkscreen label `D10-D9` on `J2` is not sufficient by itself to guarantee harness wire order; assign channel labels in measurement logs only after verifying the physical cable and measuring drive current across `R1` and `R2`. Wavelengths listed above are design labels; the design package does not verify the exact installed LED part numbers or emission spectra.

## Unimplemented / Reserved Connections

- `J3.1` drives `LED3_EN` for branch `J10` (`LED3_NIR`, wavelength unspecified). The two-channel firmware does not control this pin.
- `J11.2` routes through `R29` (470 Ω) to `U1.8` (`AIN1`), with `C13` (100 nF) to `GND`. The design specifies populating `R26` for a discrete photodiode and omitting `R26` when using a second `OPT101`. The reference detector configuration has not yet been finalized.

## Static File Verification

This check is optional. The Git repository and Docker images omit the report, original KiCad project and evidence package. You can build the firmware, run host tests and reproduce the spectral study from the clone alone.

The external hardware evidence directory defaults to `../CO4041_Report/Minh_chung_phan_cung` relative to the repository root (`NIR-Glucose-System`). Run [check_design.py](../../tools/hardware/check_design.py) using Python 3.9 or newer. The second invocation also compares byte-for-byte against an original KiCad directory if available:

```sh
python tools/hardware/check_design.py
python tools/hardware/check_design.py --evidence ../CO4041_Report/Minh_chung_phan_cung --original ../NIR_Glucose_System/NIR_Glucose_System
```

The checker is strictly read-only. It verifies every SHA-256 digest in `SHA256SUMS.txt`, validates nets on `J1`–`J11`, `U1`, pull-up resistors, and both RC input filters, and checks that pin and `ADS1115` address constants in `firmware/include/config/yolo_uno.h` match the table above. Changing the C++ constant declaration syntax may require updating the parser in `check_design.py`. The script exits with a non-zero status if evidence files are missing or any mismatch is detected.

| Static Checks Run on the Current Design Package | Recorded Result |
| --- | --- |
| `SHA256SUMS.txt` and original files | 37/37 files match the manifest. All four KiCad files and `gerber.zip` match originals byte-for-byte. |
| `04_Kiem_tra/doi_chieu.py` | 71/71 component positions, 179/179 pins, and 301/301 drill holes match the script criteria. All three regenerated CSV tables match saved copies byte-for-byte. |
| `04_Kiem_tra/kiem_tra_gerber.py` | 22/22 Gerber files match between exports after normalization. |
| `04_Kiem_tra/kiem_tra_duong_mach.py` | 3,338 track segments and 241 vias, including 185 `GND` vias. |

The three package-internal verification scripts are executed independently according to `00_Huong_dan.md` inside the evidence package. When running `doi_chieu.py`, pass `--out` pointing to a new directory so archived baselines remain untouched. Re-export the netlist and all comparison tables together whenever the schematic or PCB is modified.

**ERC and DRC** results were read from the existing KiCad 10.0.8 reports in `04_Kiem_tra` and have not been re-executed here. Both DRC reports record 0 violations under enabled rules. ERC records 0 errors and **5 warnings** (`lib_symbol_mismatch`) for `LM324` at `U2`. The `Doi_chung_U2` record confirms that the 179-pin net connectivity remained unchanged across three cross-checks. Review the symbol and library references before the next design revision.

## Physical PCB Bring-Up Checklist

1. **Power off:** Verify the exact Yolo UNO board revision, header orientations, `J1`/`J2`/`J5` harness pin order, `J4`/`U1` module pinouts, and populated component values (`R10`/`R11`, `R26`, `R28`, `C14`, `TMP117` `ADD0`).
2. **Power & control lines:** Measure both supply rails (`+3.3 V`, `+5 V`), idle `I2C` levels, and `I2C` signal edges. Test each emitter branch across boot, active, channel-switch, and stop transitions. Measure voltage drops across `R1` and `R2` individually, and verify the unused `J10` branch stays off.
3. **Receiver & ADC:** Verify `U1` address ACK and register contents, then test `ADS1115` with a known DC voltage. Record `J4.3` voltage, `U1.7` voltage, raw ADC counts, `CONFIG` word, and timestamps simultaneously to characterize the receiver path and settling behavior after channel switches.

Static file checks do not validate LED drive current, optical response, noise floor, settling time, or measurement accuracy of the physical hardware. See [GUIDE.md](../../GUIDE.md) for firmware build, flash, and bring-up commands.
