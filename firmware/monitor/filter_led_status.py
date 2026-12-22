"""Display LED phases and OPT101 samples without changing USB JSON."""

import json
import re

from platformio.device.monitor.filters.base import DeviceMonitorFilterBase

_OPT_ERRORS = {
    "ads1115_missing": "Không tìm thấy ADS1115 (0x49). Kiểm tra J1 và U1.",
    "i2c_scl_low": "SCL đang ở mức LOW. Kiểm tra J1 và U1.",
    "i2c_sda_low": "SDA đang ở mức LOW. Kiểm tra J1 và U1.",
    "i2c_timeout": "Hết thời gian chờ I²C. Kiểm tra J1 và U1.",
    "ads1115_busy": "ADS1115 đang chuyển đổi. Chờ rồi đo lại.",
    "ads1115_config": "Cấu hình ADC không khớp. Kiểm tra U1 tại 0x49.",
}


def _valid_adc(value):
    return type(value) is int and -32768 <= value <= 32767


def _valid_opt_sample(sample):
    if not isinstance(sample, dict):
        return False
    counts, voltage = sample.get("raw"), sample.get("voltage_v")
    return (
        _valid_adc(counts)
        and type(voltage) in (int, float)
        and -4.096 <= voltage < 4.096
        and abs(voltage - counts * 0.000125) <= 1e-6
    )


def _valid_opt_stats(sample):
    if not isinstance(sample, dict):
        return False
    low, high = sample.get("min_raw"), sample.get("max_raw")
    mean, sd = sample.get("mean_raw"), sample.get("stddev_raw")
    voltage = sample.get("voltage_v")
    return (
        _valid_adc(low)
        and _valid_adc(high)
        and type(mean) in (int, float)
        and low <= mean <= high
        and type(sd) in (int, float)
        and 0 <= sd <= high - low
        and type(voltage) in (int, float)
        and -4.096 <= voltage < 4.096
        and abs(voltage - mean * 0.000125) <= 1e-6
        and sample.get("over_2v") is (high > 16000)
    )


def _voltage(sample):
    voltage = sample["voltage_v"]
    # A brief peak can exceed the test threshold even when the mean is low.
    warning = " [> 2 V]" if voltage > 2 or sample.get("over_2v") is True else ""
    return f"{voltage:.6f} V{warning}"


def _valid_led_phase(event):
    phase = event.get("phase")
    if type(phase) is not int or phase < 0:
        return False
    expected = ("OFF", "OFF")
    if phase:
        expected = ("ON", "OFF") if phase % 2 else ("OFF", "ON")
    return (
        (event.get("led1"), event.get("led2")) == expected
        and event.get("gpio_ok", True) is True
        and event.get("all_off", phase == 0) is (phase == 0)
    )


def _format_opt101(event, fallback):
    uptime, phase = event.get("uptime_ms"), event.get("phase")
    if type(uptime) is not int or uptime < 0 or not _valid_led_phase(event):
        return fallback

    led1, led2 = event["led1"], event["led2"]
    cycle = f"CHU KỲ {phase} | " if phase else ""
    prefix = f"[{uptime} ms] {cycle}LED1={led1}, LED2={led2} | "
    if "error" in event:
        error = event["error"]
        if (
            not isinstance(error, str)
            or error not in _OPT_ERRORS
            or "raw" in event
            or "voltage_v" in event
        ):
            return fallback
        message = _OPT_ERRORS[error]
        if "ads_config" in event:
            config = event["ads_config"]
            if (
                error not in ("ads1115_config", "ads1115_busy")
                or not isinstance(config, str)
                or not re.fullmatch(r"0x[0-9A-F]{4}", config)
            ):
                return fallback
            message = f"CONFIG={config} | {message}"
            if error == "ads1115_config":
                message += " Gõ adsregs để xem các thanh ghi."
        return prefix + message + "\n"

    if not _valid_opt_sample(event):
        return fallback
    return f"{prefix}OPT101={_voltage(event)} | ADC={event['raw']}\n"


def _format_capture(event, fallback):
    uptime = event.get("uptime_ms")
    if (
        "error" in event
        or event.get("all_off") is not True
        or type(uptime) is not int
        or uptime < 0
    ):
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

    valid = _valid_opt_stats if averaged else _valid_opt_sample

    def detail(sample):
        return f"SD={sample['stddev_raw']:.2f} mã ADC" if averaged else f"ADC={sample['raw']}"

    dark = event.get("dark")
    if not valid(dark):
        return fallback
    background = dark["voltage_v"]
    lines = [f"[{uptime} ms] OPT101 | {summary}Nền={_voltage(dark)} | {detail(dark)}"]
    for key, label in (("led1", "LED1 (J8)"), ("led2", "LED2 (J9)")):
        sample = event.get(key)
        if not valid(sample):
            return fallback
        voltage, delta = sample["voltage_v"], sample.get("delta_v")
        # Allow rounding at the displayed precision when checking the supplied delta.
        expected = voltage - background
        if type(delta) not in (int, float) or not expected - 1e-6 <= delta <= expected + 1e-6:
            return fallback
        lines.append(f"{label}={_voltage(sample)} | Trừ nền={delta:+.6f} V | {detail(sample)}")
    return "\n".join(lines) + "\n"


class LedStatus(DeviceMonitorFilterBase):
    NAME = "led_status"
    _pending = ""

    def set_running_terminal(self, terminal):
        # PlatformIO attaches this same filter to both TX and RX.
        if self.get_running_terminal() is terminal:
            return
        super().set_running_terminal(terminal)
        self._pending = ""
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
                return text  # Leave unsupported control sequences for the MCU to reject.
        return "".join(edited).strip(" \t") + "\n"

    def rx(self, text):
        # One USB read may contain a partial line or several reports.
        lines = (self._pending + text).split("\n")
        self._pending = lines.pop()
        return "".join(self._format(line) for line in lines)

    @staticmethod
    def _format(line):
        raw = line + "\n"
        try:
            event = json.loads(line)
        except ValueError:
            return raw
        if not isinstance(event, dict):
            return raw
        if event.get("type") == "opt101":
            return _format_opt101(event, raw)
        if event.get("type") in ("opt_measure", "opt_avg", "ads1115"):
            return _format_capture(event, raw)
        if event.get("type") != "led_test" or "error" in event:
            return raw

        if not _valid_led_phase(event):
            return raw
        led1, led2 = event["led1"], event["led2"]
        state = event.get("state")
        phase = event["phase"]
        if (state == "running") != (phase > 0):
            return raw
        if state == "running":
            heading = f"CHU KỲ {phase}:\n"
        elif state == "watching":
            heading = "OPT101 mỗi giây\n"
        elif state == "idle":
            heading = ""
        elif state == "done":
            heading = "KẾT THÚC\n"
        elif state == "stopped":
            heading = "ĐÃ DỪNG\n"
        else:
            return raw
        return f"{heading}LED1={led1}, LED2={led2}\n"
