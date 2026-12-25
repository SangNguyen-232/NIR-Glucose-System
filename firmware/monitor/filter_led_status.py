"""Display LED phases and optical samples without changing USB JSON."""

import json

from platformio.device.monitor.filters.base import DeviceMonitorFilterBase


def _unique_fields(pairs):
    # A repeated key would silently replace the first value in json.loads().
    obj = dict(pairs)
    if len(obj) != len(pairs):
        raise ValueError("duplicate JSON field")
    return obj


def _valid_adc(value):
    return type(value) is int and -32768 <= value <= 32767


def _valid_voltage(counts, voltage):
    return (
        type(voltage) in (int, float)
        and -4.096 <= voltage < 4.096
        and abs(voltage - counts * 0.000125) <= 1e-6
    )


def _valid_opt_sample(sample):
    if not isinstance(sample, dict) or "error" in sample:
        return False
    counts = sample.get("raw")
    return _valid_adc(counts) and _valid_voltage(counts, sample.get("voltage_v"))


def _valid_led_config(event):
    count, pins = event.get("led_count"), event.get("led_gpio")
    return (
        type(count) is int
        and count == 2
        and isinstance(pins, list)
        and len(pins) == count
        and all(type(pin) is int and 0 <= pin <= 255 for pin in pins)
        and pins[0] != pins[1]
    )


def _valid_led_phase(event):
    phase = event.get("phase")
    if type(phase) is not int or phase not in (0, 1, 2):
        return False
    expected = (("OFF", "OFF"), ("ON", "OFF"), ("OFF", "ON"))[phase]
    return (event.get("led1"), event.get("led2")) == expected and event.get(
        "all_off"
    ) is (phase == 0)


def _status_line(event):
    opt, tsl = event.get("opt_running"), event.get("tsl_running")
    if type(opt) is not bool or type(tsl) is not bool or not _valid_led_phase(event):
        return None
    # TLS is the requested display label. The device and commands still use TSL.
    return (
        f"LED 1: {event['led1']}, LED 2: {event['led2']} | "
        f"OPT: {'ON' if opt else 'OFF'} | TLS: {'ON' if tsl else 'OFF'}\n"
    )


def _format_sample(event, fallback):
    if not _valid_led_phase(event):
        return fallback
    prefix = f"[{event['uptime_ms']} ms] "
    if event["type"] == "opt101":
        if not _valid_opt_sample(event):
            return fallback
        return f"{prefix}OPT101={event['voltage_v']:.6f} V | ADC={event['raw']}\n"

    ch0, ch1 = event.get("ambient_ch0"), event.get("ambient_ch1")
    if not all(type(x) is int and 0 <= x <= 65535 for x in (ch0, ch1)):
        return fallback
    if type(event.get("saturated")) is not bool:
        return fallback
    warning = " SATURATED" if event["saturated"] else ""
    return f"{prefix}TSL2591 CH0={ch0} CH1={ch1}{warning}\n"


class LedStatus(DeviceMonitorFilterBase):
    NAME = "led_status"
    MAX_LINE = 2048  # Longer lines pass through untouched, including across reads.
    _pending = ""
    _passthrough = False
    _opening = False
    _running = False
    _reopened = False
    _initial_status = None

    def set_running_terminal(self, terminal):
        # PlatformIO attaches this same filter to both TX and RX.
        previous = self.get_running_terminal()
        if previous is terminal:
            return
        super().set_running_terminal(terminal)
        self._pending = ""
        self._passthrough = False
        self._opening = True
        self._reopened = previous is not None and self._running
        self._initial_status = None
        # The terminal may attach after the boot message. Wait for the board's reply.
        terminal.serial.write(b"Stop\n")

    def echo(self, text):
        # Enter was echoed before the write so a fast reply starts on a fresh line.
        return "" if text == "\n" else text

    def tx(self, text):
        # send_on_enter buffers the line. Apply edits to Unicode characters before
        # miniterm encodes them as UTF-8, so an erased accent never reaches the MCU.
        if text:
            self._opening = False
        if not text.endswith("\n"):
            return text
        terminal = self.get_running_terminal()
        if terminal is not None and terminal.echo:
            terminal.console.write("\n")
        line = text[:-1].removesuffix("\r")
        if line.startswith("\x1b[200~") and line.endswith("\x1b[201~"):
            line = line[6:-6]  # Terminal bracketed paste, only for a complete pair.
        edited = []
        for char in line:
            if char in ("\b", "\x7f"):
                if edited:
                    edited.pop()
            elif char == "\t" or char.isprintable():
                edited.append(char)
            else:
                # Leave unsupported control sequences for the MCU to reject.
                return text
        return "".join(edited).strip(" \t") + "\n"

    def rx(self, text):
        # One USB read may contain a partial line or several reports.
        lines = (self._pending + text).split("\n")
        self._pending = lines.pop()
        output = []
        for line in lines:
            if self._passthrough or len(line) > self.MAX_LINE:
                output.append(line + "\n")
            else:
                output.append(self._format(line))
            self._passthrough = False
        if self._passthrough or len(self._pending) > self.MAX_LINE:
            output.append(self._pending)
            self._pending = ""
            self._passthrough = True
        return "".join(output)

    def _format(self, line):
        raw = line + "\n"
        try:
            event = json.loads(line, object_pairs_hook=_unique_fields)
        except (ValueError, RecursionError):
            return raw
        if not isinstance(event, dict):
            return raw
        if "gpio_ok" in event and event["gpio_ok"] is not True:
            return raw
        uptime = event.get("uptime_ms")
        if type(uptime) is not int or not 0 <= uptime <= 0xFFFFFFFF:
            return raw
        if event.get("type") in ("opt101", "tsl2591"):
            if "error" in event:
                return (_status_line(event) or "") + raw
            return _format_sample(event, raw)
        if (
            event.get("type") != "led_test"
            or not _valid_led_config(event)
            or "gpio_ok" not in event
        ):
            return raw
        status = _status_line(event)
        if status is None:
            return raw
        state = event.get("state")
        phase = event["phase"]
        active, duration, cycles = (
            event.get("active_gpio"),
            event.get("on_ms"),
            event.get("cycles"),
        )
        if (
            (state == "running") != (phase > 0)
            or type(active) is not int
            or active != (event["led_gpio"][phase - 1] if phase else -1)
            or type(duration) is not int
            or duration <= 0
            or type(cycles) is not int
            or cycles not in (0, 1)  # Continuous or the earlier single-pass firmware.
        ):
            return raw
        if state not in ("idle", "running", "stopped"):
            return raw
        notice = ""
        if "usb_stop_ms" in event:
            stopped = event["usb_stop_ms"]
            if type(stopped) is not int or not 0 <= stopped <= 0xFFFFFFFF:
                return raw
            notice += f"[{stopped} ms] Acquisition stopped because USB CDC disconnected.\n"
        if "reset_reason" in event:
            reason = event["reset_reason"]
            if not isinstance(reason, str) or not reason.isprintable():
                return raw
            if not self._opening or self._reopened or reason != "power_on":
                notice += f"[{uptime} ms] Board restarted (reset_reason={reason}).\n"
        if self._reopened:
            notice += "Monitor reconnected and automatically sent Stop.\n"
            self._reopened = False
        self._running = bool(phase or event["opt_running"] or event["tsl_running"])
        if any(key in event for key in ("error", "tsl_error", "temperature_error", "usb_stop_error")):
            return notice + status + raw
        # The boot report and automatic Stop can both arrive at connection time.
        if self._opening:
            if status == self._initial_status:
                return notice
            self._initial_status = status
        return notice + status
