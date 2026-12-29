# Serial Control Protocol for Yolo UNO

To exercise command handling and the Monitor filter without a board, run `docker compose run --rm --build tests` from the repository root. See the [Docker guide](../GUIDE.md#63-containerized-build-with-docker) for firmware export. The physical serial session below runs on the host after [flashing the board](../GUIDE.md#65-flashing-and-monitoring-on-yolo-uno-hardware).

Open the [PlatformIO Serial Monitor](../GUIDE.md#65-flashing-and-monitoring-on-yolo-uno-hardware) at **115200 baud** (`LF` line ending). On boot, the firmware keeps both LEDs off and leaves all sensors stopped. Every time the Monitor opens or reconnects, it automatically sends `Stop` once to halt any active acquisition. Once the board confirms the stopped state, the Monitor prints:

```text
LED 1: OFF, LED 2: OFF | OPT: OFF | TLS: OFF
```

Type a command and press Enter. Commands are case-insensitive. After each command and on every LED phase transition, the Monitor updates all four indicators. Note that the display label `TLS` shows the `TSL2591` state, whereas commands use `TSL`. Verify [wiring and power rails](../docs/hardware/HARDWARE.md) before enabling LEDs.

| Scope | Start | Stop | Behavior |
| --- | --- | --- | --- |
| All groups | `Start` | `Stop` | Alternates both LEDs continuously and polls both sensors. `Stop` halts all tasks and turns both LEDs off. |
| Dual LEDs | `Start LED` | `Stop LED` | Turns LED 1 on for 30 s, then LED 2 on for 30 s, repeating indefinitely until stopped. Works without `I2C` sensors attached. |
| OPT101 + ADS1115 | `Start OPT` | `Stop OPT` | Samples `AIN0` every 1 s, reporting raw ADC counts and voltage. |
| TSL2591 | `Start TSL` | `Stop TSL` | Reads `CH0` and `CH1` every 1 s and flags saturation if reached. |

**Group-specific commands affect only their target group.** Under both `Start` and `Start LED`, LED 1 activates at 0, 60, 120 s, and LED 2 activates at 30, 90, 150 s. Re-sending a start command for a group that is already running preserves its existing schedule. `Stop LED` turns both LEDs off while any running sensors continue sampling background levels.

## Step-by-Step Group Verification

1. Open the Serial Monitor and wait until all four indicators show `OFF`.
2. Send `Start OPT` and `Start TSL` to inspect baseline sensor output with both LEDs off.
3. Send `Start LED` to compare readings under illumination. After observing LED 1 turn back on at 60 s, send `Stop LED` to return to dark baseline.
4. Send `Stop OPT` to observe `TSL2591` alone. Finally, send `Stop` and confirm all four indicators return to `OFF` before closing the Monitor.

Example status line after stopping only the LEDs while both sensors continue running:

```text
LED 1: OFF, LED 2: OFF | OPT: ON | TLS: ON
```

## Diagnosing Unexpected All-OFF Transitions

Timestamps `[... ms]` measure board uptime since boot. Measure 30 seconds from when LED 1 turns on to expect the transition to LED 2. If all four indicators switch to `OFF` unexpectedly, inspect the notice printed immediately above the `OFF` line:

| Monitor Notice | What to Check |
| --- | --- |
| `Acquisition stopped because USB CDC disconnected.` | The board observed USB CDC unavailable continuously for at least 1,000 ms. `usb_stop_ms` records when the stop was triggered; `uptime_ms` records when the status was sent. Check the USB cable and any VM/USB passthrough. Preserve the raw JSON if `usb_stop_error` is present. |
| `Board restarted (reset_reason=...)` | Check `reset_reason` in the first status record after reboot. If `brownout`, inspect the power supply. If `panic` or any `watchdog` reason appears, capture the full boot log. |
| `Monitor reconnected and automatically sent Stop.` | PlatformIO reopened the serial port while at least one group was previously running (the Monitor terminal may stay open during a reconnect). |

To separate USB link instability from LED power draw, run `Start OPT` and `Start TSL` for 65 seconds and then send `Stop`. Once the LED branches are verified, run `Start` for the same duration. Normal operation transitions LED 1 -> LED 2 -> LED 1 while both sensor flags remain `ON`. Always send `Stop` when done; the firmware never restarts automatically after a disconnect stop.

## Interpreting Output and Errors

- The [Monitor filter](monitor/filter_led_status.py) formats sensor readings and notices on separate lines while leaving the raw wire format over USB as newline-delimited JSON. `OPT: OFF` or `TLS: OFF` means polling is stopped; the hardware modules remain powered.
- After any valid command or phase switch, the `led_test` JSON record includes `led1`, `led2`, `opt_running`, and `tsl_running`. The `state`, `phase`, and `all_off` fields reflect only the LED schedule and `GPIO18`/`GPIO21` readback. Sensor `ON` indicates the firmware is actively polling that sensor.
- A successful `opt101` record carries `raw` and `voltage_v`. A successful `tsl2591` record carries `ambient_ch0`, `ambient_ch1`, and `saturated`. On failure, the record includes `error` and omits the measurement fields. Both sensors transmit independent lines stamped with LED levels and `uptime_ms`. `CH0` measures visible + IR light and `CH1` measures IR. At the 100 ms integration setting, saturation is flagged at or above [36,863 counts](https://look.ams-osram.com/m/c901de8e97608f8/original/TSL2591-DS000338.pdf#page=17) (displayed as `SATURATED` in the Monitor).
- Global `Start` verifies `ADS1115` before turning on LEDs and performs a one-shot `TMP117` temperature read if present at `0x48`. If `ADS1115` is missing, LEDs stay off while `TSL2591` is still attempted. If `TSL2591` is missing, LEDs and `OPT` can still run. Check each group's status on error lines.
- An `ADS1115` conversion error while illuminating stops both `OPT` and LEDs. A `TSL2591` error stops only `TSL`. Error `tsl2591_disable` means the sensor power-down write failed; inspect `I2C` and re-send `Stop TSL` or `Stop`.
- Error `led_gpio_readback` halts all three groups and latches `Fault`. Inspect the LED control pins and send `Stop` to confirm both outputs return `HIGH`. `unknown_command` indicates invalid syntax. See [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md) for internal details.
