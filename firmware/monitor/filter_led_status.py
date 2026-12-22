"""Display LED phases and OPT101 samples without changing USB JSON."""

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


def _valid_opt_stats(sample):
    if not isinstance(sample, dict) or "error" in sample:
        return False
    low, high = sample.get("min_raw"), sample.get("max_raw")
    mean, sd = sample.get("mean_raw"), sample.get("stddev_raw")
    return (
        _valid_adc(low)
        and _valid_adc(high)
        and type(mean) in (int, float)
        and low <= mean <= high
        and type(sd) in (int, float)
        and 0 <= sd <= high - low
        and (sd == 0) == (low == high)
        and _valid_voltage(mean, sample.get("voltage_v"))
    )


def _voltage(sample):
    return f"{sample['voltage_v']:.6f} V"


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


def _format_opt101(event, fallback):
    if not _valid_led_phase(event) or not _valid_opt_sample(event):
        return fallback

    uptime, phase = event["uptime_ms"], event["phase"]
    led1, led2 = event["led1"], event["led2"]
    label = f"PHA {phase} | " if phase else ""
    prefix = f"[{uptime} ms] {label}LED1={led1}, LED2={led2} | "
    return f"{prefix}OPT101={_voltage(event)} | ADC={event['raw']}\n"


def _format_capture(event, fallback):
    uptime = event["uptime_ms"]
    if event.get("all_off") is not True:
        return fallback
    kind = event["type"]
    averaged = kind != "opt_measure"
    summary = ""
    if averaged:
        samples = event.get("samples")
        if type(samples) is not int or samples != (100 if kind == "ads1115" else 8):
            return fallback
        summary = f"Trung bình {samples} mẫu | "
    if kind == "ads1115":
        a0, a2, a3 = event.get("a0"), event.get("a2_raw"), event.get("a3_raw")
        if not _valid_opt_stats(a0) or not _valid_adc(a2) or not _valid_adc(a3):
            return fallback
        return (
            f"[{uptime} ms] ADS1115 | {summary}A0 (OPT101)={_voltage(a0)}"
            f" | SD={a0['stddev_raw']:.2f} mã ADC\n"
            f"Chẩn đoán (mã ADC) | A0={a0['min_raw']}…{a0['max_raw']} | A2={a2} | A3={a3}\n"
        )

    if not _valid_led_config(event):
        return fallback
    valid = _valid_opt_stats if averaged else _valid_opt_sample

    def detail(sample):
        return (
            f"SD={sample['stddev_raw']:.2f} mã ADC"
            if averaged
            else f"ADC={sample['raw']}"
        )

    dark = event.get("dark")
    if not valid(dark):
        return fallback
    background = dark["voltage_v"]
    lines = [f"[{uptime} ms] OPT101 | {summary}Nền={_voltage(dark)} | {detail(dark)}"]
    for key, label in (("led1", "LED1"), ("led2", "LED2")):
        sample = event.get(key)
        if not valid(sample):
            return fallback
        voltage, delta = sample["voltage_v"], sample.get("delta_v")
        # Allow rounding at the displayed precision when checking the supplied delta.
        expected = voltage - background
        if (
            type(delta) not in (int, float)
            or not expected - 1e-6 <= delta <= expected + 1e-6
        ):
            return fallback
        lines.append(
            f"{label}={_voltage(sample)} | Trừ nền={delta:+.6f} V | {detail(sample)}"
        )
    return "\n".join(lines) + "\n"


class LedStatus(DeviceMonitorFilterBase):
    NAME = "led_status"
    MAX_LINE = 2048  # Longer lines pass through untouched, including across reads.
    _pending = ""
    _passthrough = False

    def set_running_terminal(self, terminal):
        # PlatformIO attaches this same filter to both TX and RX.
        if self.get_running_terminal() is terminal:
            return
        super().set_running_terminal(terminal)
        self._pending = ""
        self._passthrough = False
        terminal.serial.write(b"ledstatus\n")

    def tx(self, text):
        # send_on_enter buffers the line. Apply edits to Unicode characters before
        # miniterm encodes them as UTF-8, so an erased accent never reaches the MCU.
        if not text.endswith("\n"):
            return text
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

    @staticmethod
    def _format(line):
        raw = line + "\n"
        try:
            event = json.loads(line, object_pairs_hook=_unique_fields)
        except (ValueError, RecursionError):
            return raw
        if not isinstance(event, dict) or "error" in event:
            return raw
        if "gpio_ok" in event and event["gpio_ok"] is not True:
            return raw
        uptime = event.get("uptime_ms")
        if type(uptime) is not int or not 0 <= uptime <= 0xFFFFFFFF:
            return raw
        if event.get("type") == "opt101":
            return _format_opt101(event, raw)
        if event.get("type") in ("opt_measure", "opt_avg", "ads1115"):
            return _format_capture(event, raw)
        if (
            event.get("type") != "led_test"
            or not _valid_led_phase(event)
            or not _valid_led_config(event)
            or "gpio_ok" not in event
        ):
            return raw
        led1, led2 = event["led1"], event["led2"]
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
            or cycles != 1
        ):
            return raw
        if state == "running":
            heading = f"PHA {phase}\n"
        elif state == "watching":
            heading = "OPT101 mỗi giây\n"
        elif state == "idle":
            heading = ""
        elif state == "stopped":
            heading = "ĐÃ DỪNG\n"
        else:
            return raw
        return f"{heading}LED1={led1}, LED2={led2}\n"
