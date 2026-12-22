"""Run from Project_CE with PlatformIO's Python. No serial port is opened."""

import json
import unittest

from platformio.device.monitor.command import get_project_options
from platformio.device.monitor.filters.base import register_filters
from serial.tools import miniterm


def opt_stats(mean):
    return {
        "mean_raw": mean,
        "voltage_v": mean * 0.000125,
        "min_raw": mean - 2,
        "max_raw": mean + 2,
        "stddev_raw": 1.25,
        "over_2v": mean + 2 > 16000,
    }


def averaged_reports():
    adc = {
        "type": "ads1115",
        "uptime_ms": 123,
        "all_off": True,
        "samples": 100,
        "a0": opt_stats(64),
        "a2_raw": -1,
        "a3_raw": 2,
    }
    avg = {
        "type": "opt_avg",
        "uptime_ms": 123,
        "all_off": True,
        "samples": 8,
        "dark": opt_stats(64),
        "led1": dict(opt_stats(10960), delta_v=1.362),
        "led2": dict(opt_stats(60), delta_v=-0.0005),
    }
    return adc, avg


class MonitorInputTest(unittest.TestCase):
    def setUp(self):
        config = get_project_options("yolo_uno")
        register_filters(options={"environment": "yolo_uno", "eol": config["monitor_eol"]})
        # PlatformIO's terminal applies TX filters in reverse configuration order.
        self.filters = [
            miniterm.TRANSFORMATIONS[name]() for name in reversed(config["monitor_filters"])
        ]

    def send(self, keys):
        for char in keys:
            self.assertEqual(self.transform(char), "")
        return self.transform("\n").encode("utf-8")

    def transform(self, text):
        for transform in self.filters:
            text = transform.tx(text)
        return text

    def receive(self, text):
        for transform in reversed(self.filters):
            text = transform.rx(text)
        return text

    def test_edited_commands_send_only_the_final_text(self):
        self.assertEqual(self.send("Sta\bả\bart"), b"Start\n")
        self.assertEqual(self.send("Stả\x7fart"), b"Start\n")
        self.assertEqual(self.send(" Stô\bop "), b"Stop\n")
        self.assertEqual(self.send("\x1b[200~Start\x1b[201~"), b"Start\n")

    def test_unedited_and_invalid_commands(self):
        for text in (
            "Start",
            "Stop",
            "ledstatus",
            "measure",
            "StartX",
            "Sta rt",
            "Stảt",
            "Start\x1b[A",
        ):
            self.assertEqual(self.send(text), (text + "\n").encode("utf-8"))

    def test_opt101_split_and_batched_reports_keep_their_own_led_state(self):
        first = json.dumps(
            {
                "type": "opt101",
                "uptime_ms": 1234,
                "phase": 1,
                "led1": "ON",
                "led2": "OFF",
                "raw": 10960,
                "voltage_v": 1.37,
            }
        )
        second = json.dumps(
            {
                "type": "opt101",
                "uptime_ms": 31234,
                "phase": 2,
                "led1": "OFF",
                "led2": "ON",
                "raw": 16001,
                "voltage_v": 2.000125,
            }
        )
        off = json.dumps(
            {
                "type": "opt101",
                "uptime_ms": 32000,
                "phase": 0,
                "led1": "OFF",
                "led2": "OFF",
                "raw": -2,
                "voltage_v": -0.00025,
            }
        )
        self.assertEqual(self.receive(first[:20]), "")
        self.assertEqual(
            self.receive(first[20:] + "\r\n" + second + "\n" + off + "\n"),
            "[1234 ms] CHU KỲ 1 | LED1=ON, LED2=OFF | OPT101=1.370000 V | ADC=10960\n"
            "[31234 ms] CHU KỲ 2 | LED1=OFF, LED2=ON | OPT101=2.000125 V [> 2 V] | ADC=16001\n"
            "[32000 ms] LED1=OFF, LED2=OFF | OPT101=-0.000250 V | ADC=-2\n",
        )

    def test_missing_adc_shows_wiring_hint_without_a_voltage(self):
        event = {
            "type": "opt101",
            "uptime_ms": 1234,
            "phase": 0,
            "led1": "OFF",
            "led2": "OFF",
            "error": "ads1115_missing",
        }
        self.assertEqual(
            self.receive(json.dumps(event) + "\n"),
            "[1234 ms] LED1=OFF, LED2=OFF | Không tìm thấy ADS1115 (0x49). Kiểm tra J1 và U1.\n",
        )

    def test_inconsistent_samples_and_other_errors_pass_through(self):
        event = {
            "type": "opt101",
            "uptime_ms": 1234,
            "phase": 1,
            "led1": "ON",
            "led2": "OFF",
            "raw": 10960,
            "voltage_v": 1.37,
        }
        for fields in (
            {"phase": 0},
            {"phase": 2},
            {"phase": True},
            {"led2": "ON"},
            {"uptime_ms": -1},
            {"raw": 32768},
            {"raw": False},
            {"voltage_v": "1.37"},
            {"voltage_v": float("nan")},
            {"voltage_v": 0.008},
            {"error": "ads1115_missing"},
            {"type": "nir_raw"},
        ):
            with self.subTest(fields=fields):
                line = json.dumps(event | fields) + "\n"
                self.assertEqual(self.receive(line), line)
        lines = 'incomplete {\n{"type":"opt101"}\n{"type":"opt101","error":"ads1115_read"}\n'
        self.assertEqual(self.receive(lines), lines)

    def test_adc_not_ready_does_not_print_a_measurement(self):
        for error in ("ads1115_busy", "ads1115_config"):
            event = {
                "type": "opt101",
                "uptime_ms": 1300,
                "phase": 0,
                "led1": "OFF",
                "led2": "OFF",
                "error": error,
            }
            line = self.receive(json.dumps(event) + "\n")
            self.assertNotIn("ADC=", line)
            self.assertIn("LED1=OFF, LED2=OFF", line)
            self.assertNotIn("CONFIG=", line)

    def test_adc_errors_include_the_observed_config_if_available(self):
        event = {
            "type": "opt101",
            "uptime_ms": 11188,
            "phase": 0,
            "led1": "OFF",
            "led2": "OFF",
            "error": "ads1115_config",
            "ads_config": "0xC283",
        }
        busy = dict(event, error="ads1115_busy", ads_config="0x4383")
        self.assertEqual(
            self.receive(json.dumps(event) + "\n" + json.dumps(busy) + "\n"),
            "[11188 ms] LED1=OFF, LED2=OFF | CONFIG=0xC283 | Cấu hình ADC không khớp. "
            "Kiểm tra U1 tại 0x49. Gõ adsregs để xem các thanh ghi.\n"
            "[11188 ms] LED1=OFF, LED2=OFF | CONFIG=0x4383 | ADS1115 đang chuyển đổi. Chờ rồi đo lại.\n",
        )

    def test_invalid_adc_config_and_register_dumps_preserve_json(self):
        event = {
            "type": "opt101",
            "uptime_ms": 11188,
            "phase": 0,
            "led1": "OFF",
            "led2": "OFF",
            "error": "ads1115_config",
        }
        values = (None, 1234, "0xc283", "0xC28", "0xC2830", "0xC28Z", "0XC283", "0xC283\n")
        for record in [dict(event, ads_config=value) for value in values] + [
            {"type": "ads_regs", "ads_config": "0x8583"},
            dict(event, ads_config="0xC283", raw=0),
        ]:
            line = json.dumps(record) + "\n"
            self.assertEqual(self.receive(line), line)

    def test_stuck_bus_names_the_signal_without_printing_a_sample(self):
        for error, signal in (("i2c_scl_low", "SCL"), ("i2c_sda_low", "SDA")):
            event = {
                "type": "opt101",
                "uptime_ms": 1200,
                "phase": 0,
                "led1": "OFF",
                "led2": "OFF",
                "error": error,
            }
            output = self.receive(json.dumps(event) + "\n")
            self.assertIn(signal, output)
            self.assertIn("LOW", output)
            self.assertNotIn("ADC=", output)

    def test_led_test_heading_is_preserved(self):
        line = '{"type":"led_test","state":"running","phase":2,"led1":"OFF","led2":"ON"}\n'
        self.assertEqual(self.receive(line), "CHU KỲ 2:\nLED1=OFF, LED2=ON\n")

    def test_inconsistent_led_reports_preserve_raw_json(self):
        event = {"type": "led_test", "state": "running", "phase": 1, "led1": "ON", "led2": "OFF"}
        for fields in (
            {"phase": True},
            {"phase": 2},
            {"led2": "ON"},
            {"state": "stopped"},
            {"gpio_ok": False},
            {"all_off": True},
            {"state": "idle", "phase": 0},
            {"state": "watching", "led1": "OFF"},
        ):
            with self.subTest(fields=fields):
                line = json.dumps(event | fields) + "\n"
                self.assertEqual(self.receive(line), line)

    def test_watch_shows_leds_off_and_sends_command(self):
        self.assertEqual(self.send("optwatch"), b"optwatch\n")
        line = '{"type":"led_test","state":"watching","phase":0,"led1":"OFF","led2":"OFF"}\n'
        self.assertEqual(self.receive(line), "OPT101 mỗi giây\nLED1=OFF, LED2=OFF\n")

    def test_optmeasure_shows_background_and_signed_deltas_for_each_connector(self):
        event = {
            "type": "opt_measure",
            "uptime_ms": 123,
            "all_off": True,
            "dark": {"raw": 64, "voltage_v": 0.008},
            "led1": {"raw": 10960, "voltage_v": 1.37, "delta_v": 1.362},
            "led2": {"raw": 60, "voltage_v": 0.0075, "delta_v": -0.0005},
        }
        self.assertEqual(
            self.receive(json.dumps(event) + "\n"),
            "[123 ms] OPT101 | Nền=0.008000 V | ADC=64\n"
            "LED1 (J8)=1.370000 V | Trừ nền=+1.362000 V | ADC=10960\n"
            "LED2 (J9)=0.007500 V | Trừ nền=-0.000500 V | ADC=60\n",
        )

    def test_optmeasure_errors_and_incomplete_frames_pass_through_intact(self):
        header = {"type": "opt_measure", "uptime_ms": 123, "all_off": True}
        event = dict(
            header,
            dark={"raw": 64, "voltage_v": 0.008},
            led1={"raw": 10960, "voltage_v": 1.37, "delta_v": 1.362},
            led2={"raw": 2650, "voltage_v": 0.33125, "delta_v": 0.32325},
        )
        for invalid in (
            dict(header, error="ads1115_missing"),
            dict(event, error="led_gpio_readback"),
            dict(event, all_off=False),
            dict(event, uptime_ms=True),
            dict(event, dark=None),
            dict(event, led1={"raw": 10960, "voltage_v": 1.37}),
            dict(event, led2=dict(event["led2"], raw=32768)),
            dict(event, led2=dict(event["led2"], delta_v=float("nan"))),
            dict(event, led2=dict(event["led2"], delta_v=-0.32325)),
        ):
            with self.subTest(invalid=invalid):
                line = json.dumps(invalid) + "\n"
                self.assertEqual(self.receive(line), line)

    def test_optmeasure_warns_only_above_two_volts(self):
        event = {
            "type": "opt_measure",
            "uptime_ms": 123,
            "all_off": True,
            "dark": {"raw": 16001, "voltage_v": 2.000125},
            "led1": {"raw": 16000, "voltage_v": 2.0, "delta_v": -0.000125},
            "led2": {"raw": 16002, "voltage_v": 2.00025, "delta_v": 0.000125},
        }
        report = self.receive(json.dumps(event) + "\n")
        self.assertIn("Nền=2.000125 V [> 2 V]", report)
        self.assertIn("LED1 (J8)=2.000000 V |", report)
        self.assertIn("LED2 (J9)=2.000250 V [> 2 V]", report)

    def test_ads1115_and_opt_avg_display_distinct_units_and_signed_deltas(self):
        adc, avg = averaged_reports()
        self.assertEqual(
            self.receive(json.dumps(adc) + "\n" + json.dumps(avg) + "\r\n"),
            "[123 ms] ADS1115 | Trung bình 100 mẫu | A0 (OPT101)=0.008000 V | SD=1.25 mã ADC\n"
            "Chẩn đoán (mã ADC) | A0=62…66 | A2=-1 | A3=2\n"
            "[123 ms] OPT101 | Trung bình 8 mẫu | Nền=0.008000 V | SD=1.25 mã ADC\n"
            "LED1 (J8)=1.370000 V | Trừ nền=+1.362000 V | SD=1.25 mã ADC\n"
            "LED2 (J9)=0.007500 V | Trừ nền=-0.000500 V | SD=1.25 mã ADC\n",
        )
        # Fractional mean below 2 V, maximum above.
        peak = dict(opt_stats(15999), mean_raw=15999.5, voltage_v=1.9999375)
        adc["a0"] = peak
        avg["led1"] = dict(peak, delta_v=1.9919375)
        for event in (adc, avg):
            self.assertIn(" V [> 2 V]", self.receive(json.dumps(event) + "\n"))

    def test_invalid_stats_or_incomplete_captures_preserve_raw_json(self):
        adc, avg = averaged_reports()
        invalid = [
            dict(adc, error="ads1115_read"),
            dict(adc, samples=8),
            dict(adc, a2_raw=False),
            dict(adc, a3_raw=32768),
            dict(avg, samples=100),
            dict(avg, all_off=False),
            dict(avg, error="led_test_busy"),
            dict(avg, dark=None),
            dict(avg, led2=dict(avg["led2"], delta_v=0.0005)),
        ]
        for fields in (
            {"min_raw": 65},
            {"max_raw": 32768},
            {"mean_raw": float("nan")},
            {"voltage_v": 1.37},
            {"stddev_raw": -1},
            {"over_2v": True},
        ):
            invalid.append(dict(adc, a0=adc["a0"] | fields))
        for event in invalid:
            with self.subTest(event=event):
                line = json.dumps(event) + "\n"
                self.assertEqual(self.receive(line), line)


if __name__ == "__main__":
    unittest.main()
