"""Calendar, panel and serial regressions. No physical device or active alarm required."""

from datetime import datetime
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

from companion import Companion
from language import LANGUAGES
from theeyes_voice import Device, LinkError, PARIS, alarm_request, alarm_time, alarm_words, describe_alarm, weekly_words


class WeeklyTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.bob = Companion(Path(temp.name), LANGUAGES["french"])
        self.addCleanup(self.bob.close)
        self.bob.status.update(online=True, weekly=True)
        self.now = datetime(2026, 12, 13, 10, 0, tzinfo=PARIS)
        self.monday = datetime(2026, 12, 14, 7, 30, tzinfo=PARIS)

    def test_calendar_parses_only_explicit_repetition(self):
        for lang, sentence, days, clock in (
            ("fr", "Réveille-moi tous les lundis et mercredis à 7 h 30", 5, (7, 30)),
            ("fr", "Réveille-moi à huit heures moins le quart du lundi au vendredi", 31, (7, 45)),
            ("fr", "Programme un réveil à 9h30 le week-end", 96, (9, 30)),
            ("fr", "Réveille-moi tous les jours à midi", 127, (12, 0)),
            ("fr", "Réveille-moi demain à huit heures", 0, (8, 0)),
            ("en", "Wake me up every Monday and Sunday at seven thirty", 65, (7, 30)),
            ("en", "Wake me up at noon on weekdays", 31, (12, 0)),
            ("en", "Wake me up every day at 10 pm", 127, (22, 0)),
        ):
            with self.subTest(sentence=sentence):
                action, words = alarm_request(alarm_words(sentence, lang), lang)
                self.assertEqual(action, "set")
                mask, time = weekly_words(words, lang)
                self.assertEqual(mask, days)
                when = alarm_time(time, self.now, lang)
                self.assertIsNotNone(when)
                self.assertEqual((when.hour, when.minute), clock)
        self.assertEqual(weekly_words("lundi a sept heures")[0], 0)
        self.assertIn("lundi", describe_alarm(self.monday, self.now, "fr", 5))
        self.assertIn("mercredi", describe_alarm(self.monday, self.now, "fr", 5))
        self.assertIn("every day", describe_alarm(self.monday, self.now, "en", 127))

    def test_invalid_calendar_and_legacy_board(self):
        for days, time in ((0, "07:00"), (128, "07:00"), (-1, "07:00"), (True, "07:00"),
                           (3, "24:00"), (7, "00:60"), (32, None), (64, "7:1"), (1, "00:00\n")):
            with self.assertRaises(ValueError):
                self.bob.request_alarm({"time": time, "days": days})
        self.bob.status["weekly"] = False
        with self.assertRaises(ValueError):
            self.bob.request_alarm({"days": 1, "time": "07:30"})
        self.bob.request_alarm(0)
        self.assertEqual(self.bob.alarm_request, 0)

    def test_pending_mask_readback_and_cancellation(self):
        device = Mock(alarm_days=31)
        device.alarm_status.return_value = self.monday
        device.set_weekly.return_value = self.monday
        self.bob.request_alarm({"days": 31, "time": "07:30"})
        with self.assertRaises(ValueError):
            self.bob.request_alarm(0)
        self.bob.sync_alarm(device, PARIS)
        device.set_weekly.assert_called_once_with(31, 450)
        self.assertEqual(self.bob.status["alarm_days"], 31)
        self.assertFalse(self.bob.status["alarm_pending"])
        self.bob.disconnected()
        self.assertFalse(self.bob.status["weekly"])
        self.bob.status.update(online=True, weekly=True)
        self.bob.sync_alarm(device, PARIS)
        self.assertEqual(self.bob.status["alarm"], int(self.monday.timestamp()))
        device.alarm_days = 0
        device.alarm_status.return_value = None
        self.bob.request_alarm(0)
        self.bob.sync_alarm(device, PARIS)
        device.cancel_alarm.assert_called_once()
        self.assertEqual(self.bob.status["alarm_days"], 0)
        self.assertEqual(self.bob.status["alarm"], 0)

    def test_serial_readback_rejects_mismatched_days(self):
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            dev.received.extend(b"VOICE features weekly\nVOICE features arcade\nARCADE shown duel\n")
            for _ in range(3):
                dev.line()
            self.assertTrue(dev.weekly_supported and self.bob.status["arcade"])
            self.assertEqual(self.bob.status["preview"], "duel")
            stamp = int(self.monday.timestamp())
            with patch.object(dev, "exchange", return_value=f"ALARM status {stamp} quiet repeat 5"):
                self.assertEqual(dev.set_weekly(5, 450), self.monday)
                with self.assertRaises(LinkError):
                    dev.set_weekly(31, 450)
                with self.assertRaises(LinkError):
                    dev.set_weekly(5, 390)
            with patch.object(dev, "exchange", return_value=f"ALARM status {stamp} quiet"):
                self.assertEqual(dev.alarm_status(), self.monday)
                self.assertEqual(dev.alarm_days, 0)

    def test_storage_failure_is_reported(self):
        self.bob.request_alarm({"days": 1, "time": "07:30"})
        device = Mock()
        device.set_weekly.side_effect = LinkError("alarm-storage")
        with self.assertRaises(LinkError):
            self.bob.sync_alarm(device, PARIS)
        self.assertTrue(self.bob.status["alarm_error"])
        self.assertFalse(self.bob.status["alarm_pending"])

    def test_button_updates_panel_even_during_another_exchange(self):
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            stamp = int(self.monday.timestamp())
            dev.received.extend(f"ALARM changed {stamp} 31\nVOICE pong\n".encode())
            dev.wait("VOICE pong")
            self.assertEqual(self.bob.status["alarm"], stamp)
            self.assertEqual(self.bob.status["alarm_days"], 31)
            dev.received.extend(b"ALARM changed 0 0\n")
            dev.line()
            self.assertEqual(self.bob.status["alarm"], 0)
            self.assertEqual(self.bob.status["alarm_days"], 0)
            self.assertEqual(dev.alarm_days, 0)

    def test_arcade_commands_stay_on_the_usb_loop(self):
        device = Mock(companion_supported=True)
        self.bob.status["arcade"] = True
        self.bob.previous_display = self.bob.options.display()
        with self.assertRaises(ValueError):
            self.bob.request_arcade("duel\nvoice off")
        self.bob.request_arcade("flight")
        self.bob.display(device, False)
        device.send.assert_not_called()
        self.bob.display(device, True)
        device.send.assert_called_once_with("companion arcade flight")
        self.bob.request_arcade("stop")
        self.bob.display(device, False)
        device.send.assert_called_with("companion arcade stop")
