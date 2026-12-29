# Firmware Architecture

## Layering and Command Flow

```mermaid
flowchart LR
    USB["USB CDC"] <--> Main["main.cpp"]
    Main <--> Protocol["protocol · ASCII and JSON"]
    Main <--> App["app · commands and state"]
    Main --> BSP["bsp · board startup"]
    App --> Services["services · voltage conversion"]
    App --> Drivers["drivers · ADS1115, TMP117, TSL2591"]
    App --> HAL["hal · GPIO, Wire, clock"]
    Drivers --> HAL
    BSP --> Config["config · pins, bus, timing"]
    HAL --> Config
    Drivers --> Config
    App --> Config
```

[main.cpp](../firmware/src/main.cpp) owns the USB Serial port. At startup, the firmware drives both LED control pins `HIGH` (off), initializes `I2C`, clears the on-board NeoPixel on `GPIO45`, and emits three status pulses on `GPIO48`. `boot_blinks` counts matched high/low readback pairs in [startup.cpp](../firmware/src/bsp/startup.cpp). The firmware waits for an explicit command before starting acquisition.

| Layer | Components | Responsibility |
| --- | --- | --- |
| `config` | [yolo_uno.h](../firmware/include/config/yolo_uno.h), [app_config.h](../firmware/include/config/app_config.h) | Pin mapping, bus speed and addresses, timing intervals, and compile-time constraints (`static_assert`). |
| `bsp` | [startup.h](../firmware/include/bsp/startup.h), [startup.cpp](../firmware/src/bsp/startup.cpp) | Board-specific startup initialization (disable NeoPixel, blink status LED, report ESP-IDF reset reason). |
| `hal` | [hal](../firmware/src/hal/) | Abstractions for `I2C` (`Wire`), LED GPIO control and readback, and system clock (`millis` / `delay`). |
| `drivers` | [drivers](../firmware/src/drivers/) | Configuration checks and single-shot reads for `ADS1115`, plus ID checks and reads for optional `TMP117` and `TSL2591` sensors. |
| `services` | [samples.h](../firmware/include/services/samples.h) | Converts raw `ADS1115` counts to voltage (`Opt101Reading`). |
| `protocol` | [serial_command_buffer.h](../firmware/include/protocol/serial_command_buffer.h), [serial_link.h](../firmware/include/protocol/serial_link.h), [serial_protocol.cpp](../firmware/src/protocol/serial_protocol.cpp) | Buffers ASCII command lines, filters transient USB CDC disconnect glitches, parses command names, and encodes `Reply` records into JSON. Performs no direct GPIO or `I2C` access. |
| `app` | [commands.cpp](../firmware/src/app/commands.cpp), [led_controller.cpp](../firmware/src/app/led_controller.cpp), [acquisition.cpp](../firmware/src/app/acquisition.cpp), [schedule.h](../firmware/include/app/schedule.h) | Dispatches commands, runs the LED schedule state machine, and manages independent polling schedules for both optical sensors. |

## Main Loop and Connection State

When USB CDC becomes ready, the firmware emits an initial status report once if no incoming bytes are queued. The [PlatformIO Monitor filter](../firmware/monitor/filter_led_status.py) sends `Stop` every time the port opens so every session starts from the stopped state, even when attaching after boot. If the boot status report and the automatic `Stop` reply carry identical status lines, the Monitor suppresses the duplicate line. Every command entered by the user always produces its own reply.

Each `loop()` iteration reads at most 64 bytes and processes at most one complete command before servicing acquisition tasks. During an active session, [SerialLink](../firmware/include/protocol/serial_link.h) checks `isPlugged()` before evaluating the CDC boolean flag. If USB start-of-frame (SOF) packets are briefly absent, the firmware starts counting the outage without evaluating `static_cast<bool>(Serial)` because [Arduino-ESP32 2.0.17 HWCDC](https://github.com/espressif/arduino-esp32/blob/2.0.17/cores/esp32/HWCDC.cpp#L168-L197) can clear its internal connection latch during that gap. Once USB frames resume, normal CDC checking resumes.

If USB CDC remains unavailable continuously for `usbDisconnectGraceMs` (1,000 ms), the firmware discards any partial input line, drains pending RX bytes, and stops all running groups. The next `led_test` report includes `usb_stop_ms` if any active group was stopped, and `usb_stop_error` if stopping encountered an error. The first status report after boot includes `reset_reason` mapped from [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/system.html#reset-reason). Closing the Monitor window may not immediately signal a USB disconnect to the MCU; always send `Stop` and confirm the reply before closing.

## Per-Group Control

`Start` and `Stop` operate on all three groups. Adding `LED`, `OPT`, or `TSL` restricts the command to that single group. An invalid group name or extra arguments return `unknown_command` without changing state. Every valid status reply reports both LED pin levels plus `opt_running` and `tsl_running`. See the [Serial command reference](../firmware/README.md).

| Group | Start | Stop |
| --- | --- | --- |
| LED | `Start LED` alternates `GPIO18` and `GPIO21` continuously for 30,000 ms per channel without requiring `I2C`. Both pins are driven `HIGH` and verified before enabling the next channel. | `Stop LED` drives both pins `HIGH`. Sensors stay enabled. A phase change [reschedules active measurements](#acquisition-timing). |
| OPT | `Start OPT` verifies `ADS1115` readiness at `0x49`, waits 20 ms (`optSettleMs`), then samples `AIN0` periodically. | `Stop OPT` cancels the `OPT` polling schedule. An unexpected ADC conversion error also turns off the LEDs. |
| TSL | `Start TSL` verifies device ID `0x50` at `0x29` and starts an integration cycle. | `Stop TSL` cancels the `TSL` schedule and requests power-down when an integration is active or a previous disable write failed. `Stop TSL` and global `Stop` can retry even after a failed start. |

Global `Start` rechecks the ADC before enabling illumination even if `OPT` is already running. If the ADC check fails, the firmware stops `OPT` and LEDs but still attempts to start `TSL`. If only `TSL` fails, LEDs and `OPT` continue running. When both sensors fail, the JSON reply carries both `error` and `tsl_error`. Global `Start` also reads `TMP117` once if it responds at `0x48`.

The LED schedule has four states: `Idle`, `Running`, `Stopped`, and `Fault`. While `Running`, both `Start` and `Start LED` share the same schedule. After phase 2 ends, the schedule wraps directly back to phase 1. The `cycles=0` field in `led_test` JSON indicates an unlimited number of cycles. Any GPIO readback mismatch stops all three groups and enters `Fault`; `Stop` or `Stop LED` clears `Fault` only after confirming both LED pins read `HIGH`. When an isolated `I2C` error occurs, inspect each group's status flag in the reply.

## Acquisition Timing

Both [sensor polling schedules](../firmware/src/app/acquisition.cpp) use `sampleIntervalMs` (1,000 ms). The 32-bit timer uses unsigned subtraction to remain safe across `millis()` wraparound, and delayed iterations skip missed slots rather than bursting. Re-sending a start command for a group that is already running preserves its schedule. `Stop` commands can be handled while `TSL2591` is integrating; however, an individual `I2C` transaction, an `ADS1115` conversion, or a USB write can briefly delay command handling.

Whenever the LED phase changes, the firmware reschedules the next `OPT` read 20 ms later and restarts any active `TSL` integration. In-flight readings are discarded to avoid mixing light from two LED phases. Each sensor emits its own JSON line stamped with the LED state at read time, so two lines in the same phase can have different `uptime_ms` values. Optical settling time, electrical latency, and detector response have not yet been characterized on physical hardware.

## Optional Sensors

- **[TMP117](https://www.ti.com/lit/ds/symlink/tmp117.pdf)**: The driver verifies device ID `(id & 0x0FFF) == 0x0117` at `0x48`, reads the temperature register (`0x00`), and returns `tmp117_not_ready` if the register still holds the power-on reset value `0x8000`. All other values are decoded as signed 16-bit two's-complement integers divided by `128.0` to obtain °C.
- The [TSL2591 driver](../firmware/src/drivers/tsl2591.cpp) checks device ID `0x50` at `0x29` and starts a single integration at low gain (`AGAIN=0`) and 100 ms nominal exposure (`ATIME=0`). After 120 ms, it polls `STATUS.AVALID`. If the sample is unavailable, it retries every 10 ms up to a 200 ms timeout while leaving the main USB loop responsive between checks. Once `AVALID` is set, the driver reads all four bytes of `CH0` and `CH1` in one sequential `I2C` transfer. The firmware requests power-down after each cycle, error or cancellation. A failed write returns `tsl2591_disable` and leaves the sensor state uncertain until a later `Stop` or `Stop TSL` succeeds. See the [TSL2591 datasheet](https://look.ams-osram.com/m/c901de8e97608f8/original/TSL2591-DS000338.pdf).

## ADC Interface

[ads1115_format.h](../firmware/include/drivers/ads1115_format.h) configures single-shot conversion, `±4.096 V` PGA full-scale range (`125 µV/LSB`), and `128 SPS`. Per [TI ADS1115 Datasheet, Section 8.1.3](https://www.ti.com/lit/ds/symlink/ads1115.pdf), the `OS` bit triggers conversions and indicates readiness. The driver accepts the power-on reset word `0x8583` or its own idle words `0xC383`, `0xE383`, and `0xF383` (`AIN0`, `AIN2`, `AIN3`). For the legacy ready-pin configuration `0xC380`, it additionally requires threshold registers `0x0000` (low) and `0x8000` (high). Note that `I2C` ACK and matching register values are driver compatibility checks, not cryptographic proof of device identity.

`Wire` is configured with a 20 ms timeout, and the conversion polling loop enforces a 25 ms limit after writing `CONFIG`. Because individual bus transfers can extend past the polling deadline, 25 ms is not a strict upper bound for the entire command. Conversion results are read only after verifying both `CONFIG` echo and `OS = 1`. See [firmware/README.md](../firmware/README.md) for the complete command and error reference, and [GUIDE.md](../GUIDE.md) for build, test, and operating instructions.
