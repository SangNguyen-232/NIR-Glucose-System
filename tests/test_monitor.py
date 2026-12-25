"""Check Serial Monitor output without a connected board."""

import json
import unittest
from unittest.mock import Mock

from firmware.monitor.filter_led_status import LedStatus


OFF = "LED 1: OFF, LED 2: OFF | OPT: OFF | TLS: OFF\n"


def status(phase=0, opt=False, tsl=False, **extra):
    state = dict(type="led_test", uptime_ms=4, phase=phase,
                 led1="ON" if phase == 1 else "OFF", led2="ON" if phase == 2 else "OFF",
                 all_off=not phase, state="running" if phase else "stopped",
                 active_gpio=(-1, 18, 21)[phase], led_gpio=[18, 21], led_count=2,
                 gpio_ok=True, on_ms=30000, cycles=0, opt_running=opt, tsl_running=tsl)
    state.update(extra)
    return json.dumps(state) + "\r\n"


class MonitorTests(unittest.TestCase):
    def test_open_waits_for_confirmed_stop_once_per_terminal(self):
        monitor = LedStatus()
        for terminal in (Mock(), Mock()):
            monitor.set_running_terminal(terminal)
            monitor.set_running_terminal(terminal)
            terminal.serial.write.assert_called_once_with(b"Stop\n")
            self.assertEqual(monitor.rx(""), "")
            self.assertEqual(monitor.rx(status()), OFF)

    def test_boot_and_auto_stop_show_once_but_user_can_repeat_stop(self):
        monitor = LedStatus()
        monitor.set_running_terminal(Mock())
        boot = status(state="idle", reset_reason="power_on")
        self.assertEqual(monitor.rx(boot[:15]), "")
        self.assertEqual(monitor.rx(boot[15:] + status()), OFF)
        for _ in range(2):
            self.assertEqual(monitor.tx("Stop\n"), "Stop\n")
            self.assertEqual(monitor.rx(status()), OFF)

    def test_usb_timeout_shows_stop_time_even_when_auto_stop_is_queued(self):
        monitor = LedStatus()
        monitor.set_running_terminal(Mock())
        monitor.tx("Start\n")
        monitor.rx(status(1, True, True))
        monitor.set_running_terminal(Mock())
        message = monitor.rx(status(uptime_ms=33200, usb_stop_ms=33000) + status())
        self.assertIn("USB CDC", message)
        self.assertIn("33000 ms", message)
        self.assertIn("Monitor", message)
        self.assertIn("Stop", message)
        self.assertEqual(message.count(OFF), 1)

    def test_board_reset_mid_run_is_distinct_from_usb_timeout(self):
        monitor = LedStatus()
        monitor.set_running_terminal(Mock())
        monitor.tx("Start\n")
        monitor.rx(status(1, True, True))
        message = monitor.rx(status(state="idle", uptime_ms=908, reset_reason="brownout"))
        self.assertIn("908 ms", message)
        self.assertIn("brownout", message)
        self.assertNotIn("USB CDC", message)
        self.assertTrue(message.endswith(OFF))

    def test_monitor_reopen_during_led_run_reports_its_automatic_stop_once(self):
        monitor = LedStatus()
        monitor.set_running_terminal(Mock())
        self.assertEqual(monitor.rx(status()), OFF)
        monitor.tx("Start LED\n")
        monitor.rx(status(1))
        monitor.set_running_terminal(Mock())
        message = monitor.rx(status())
        self.assertIn("Monitor", message)
        self.assertIn("Stop", message)
        self.assertTrue(message.endswith(OFF))
        self.assertEqual(monitor.rx(status()), "")

    def test_usb_stop_error_and_invalid_times_remain_visible(self):
        for stopped in (True, -1, 0x100000000):
            raw = status(usb_stop_ms=stopped)
            self.assertEqual(LedStatus().rx(raw), raw)
        raw = status(usb_stop_ms=0, usb_stop_error="tsl2591_disable")
        message = LedStatus().rx(raw)
        self.assertIn("0 ms", message)
        self.assertTrue(message.endswith(raw))

    def test_enter_finishes_echo_before_a_fast_reply(self):
        monitor = LedStatus()
        terminal = Mock(echo=True)
        monitor.set_running_terminal(terminal)
        self.assertEqual(monitor.tx("Stop OPT\n"), "Stop OPT\n")
        terminal.console.write.assert_called_once_with("\n")
        self.assertEqual(monitor.echo("\n"), "")
        self.assertEqual(monitor.echo("P"), "P")

    def test_eight_commands_and_automatic_phase_changes(self):
        monitor = LedStatus()
        transitions = [
            ("Start", status(1, True, True, ads_config="0x8583", temperature_c=25),
             "LED 1: ON, LED 2: OFF | OPT: ON | TLS: ON\n"),
            ("Stop OPT", status(1, False, True), "LED 1: ON, LED 2: OFF | OPT: OFF | TLS: ON\n"),
            ("Stop TSL", status(1), "LED 1: ON, LED 2: OFF | OPT: OFF | TLS: OFF\n"),
            ("Stop LED", status(), OFF),
            ("Start TSL", status(0, False, True), "LED 1: OFF, LED 2: OFF | OPT: OFF | TLS: ON\n"),
            ("Start OPT", status(0, True, True, ads_config="0xC383"),
             "LED 1: OFF, LED 2: OFF | OPT: ON | TLS: ON\n"),
            ("Start LED", status(1, True, True), "LED 1: ON, LED 2: OFF | OPT: ON | TLS: ON\n"),
            (None, status(2, True, True), "LED 1: OFF, LED 2: ON | OPT: ON | TLS: ON\n"),
            (None, status(1, True, True), "LED 1: ON, LED 2: OFF | OPT: ON | TLS: ON\n"),
            (None, status(2, True, True), "LED 1: OFF, LED 2: ON | OPT: ON | TLS: ON\n"),
            ("Stop LED", status(0, True, True), "LED 1: OFF, LED 2: OFF | OPT: ON | TLS: ON\n"),
            ("Stop", status(), OFF),
        ]
        for cmd, raw, expected in transitions:
            with self.subTest(cmd=cmd):
                if cmd:
                    self.assertEqual(monitor.tx(cmd + "\n"), cmd + "\n")
                self.assertEqual(monitor.rx(raw), expected)

    def test_partial_start_reports_actual_state_and_error(self):
        raw = status(1, True, False, error="tsl2591_missing")
        self.assertEqual(LedStatus().rx(raw), "LED 1: ON, LED 2: OFF | OPT: ON | TLS: OFF\n" + raw)

    def test_tsl_and_opt_with_led_active(self):
        phase = dict(uptime_ms=123, phase=1, led1="ON", led2="OFF", all_off=False)
        tsl = dict(type="tsl2591", **phase, ambient_ch0=36863, ambient_ch1=1234, saturated=True)
        opt = dict(type="opt101", **phase, raw=100, voltage_v=0.0125)
        raw = json.dumps(tsl) + "\n" + json.dumps(opt) + "\n"
        monitor = LedStatus()
        self.assertEqual(monitor.rx(raw[:30]), "")
        lines = monitor.rx(raw[30:]).splitlines()
        self.assertEqual(len(lines), 2)
        for field in ("TSL2591", "CH0=36863", "CH1=1234", "SATURATED"):
            self.assertIn(field, lines[0])
        for field in ("OPT101", "0.012500 V", "ADC=100"):
            self.assertIn(field, lines[1])

    def test_incomplete_or_failed_data_stays_visible(self):
        for fields in ({"ambient_ch0": 123}, {"error": "tsl2591_id"}, {"voltage_v": 0.2}):
            raw = json.dumps(dict(type="tsl2591", uptime_ms=0, phase=0,
                                  led1="OFF", led2="OFF", all_off=True, **fields)) + "\n"
            self.assertEqual(LedStatus().rx(raw), raw)
        for raw in (status(opt_running=None), status(gpio_ok=False, state="fault", error="led_gpio_readback")):
            self.assertEqual(LedStatus().rx(raw), raw)
