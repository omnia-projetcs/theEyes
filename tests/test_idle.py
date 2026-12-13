"""Idle animation settings and compatibility with earlier firmware."""

from pathlib import Path
import re
import tempfile
import unittest
from unittest.mock import Mock, patch

from companion import ANIMATIONS, Companion
from language import LANGUAGES
from theeyes_voice import Device


class IdleTests(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.bob = Companion(Path(root.name), LANGUAGES["french"])
        self.addCleanup(self.bob.close)
        self.bob.status.update(online=True, arcade=True)
        self.bob.previous_display = self.bob.options.display()

    def test_mask_order_matches_firmware(self):
        header = Path(__file__).resolve().parents[1] / "firmware/theEyes/IdleAnimations.h"
        names = header.read_text().split("names[] = {")[1].split("};")[0]
        self.assertEqual(re.findall(r'"([a-z]+)"', names), [key for key, _ in ANIMATIONS])

    def test_settings_storage_and_validation(self):
        self.assertEqual(self.bob.options.idle_settings(), "65535 300 240 180 30")
        for invalid in ({"idle_delay": 9}, {"idle_delay": 3601}, {"idle_mask": -1},
                        {"idle_mask": 131072}, {"idle_mask": True}, {"idle_pause": -1},
                        {"cat_interval": 29}, {"cat_interval": 3601}, {"cat_interval": False},
                        {"idle_pause": 3601}, {"visitor_interval": 0}, {"season_interval": "10"}):
            with self.assertRaises(ValueError):
                self.bob.set_options(invalid)
        self.bob.set_options({"idle_delay": 10, "idle_pause": 0, "idle_mask": 0})
        restored = Companion(self.bob.directory, self.bob.language)
        self.addCleanup(restored.close)
        self.assertEqual(restored.options.idle_settings(), "0 10 0 180 30")
        self.assertEqual(restored.options.idle_settings(True), "0 10 0 180 30 60")

    def test_cat_migration_and_legacy_board(self):
        self.bob.settings_path.write_text('{"idle_mask":5,"visitor_interval":45}')
        loaded = Companion(self.bob.directory, self.bob.language)
        self.addCleanup(loaded.close)
        self.assertEqual(loaded.options.idle_settings(), "5 300 240 180 45")
        self.assertEqual(loaded.options.idle_settings(True), "65541 300 240 180 45 60")
        loaded.set_options({"idle_mask": 5, "cat_interval": 120})
        restored = Companion(self.bob.directory, self.bob.language)
        self.addCleanup(restored.close)
        self.assertEqual(restored.options.idle_settings(True), "5 300 240 180 45 120")

    def test_clock_cat_feature(self):
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            dev.companion_supported = True
            dev.send = Mock()
            dev.received.extend(b"VOICE features clock-cat\nVOICE features idle-animations\n")
            dev.line()
            dev.line()
            self.bob.display(dev, True)
            dev.send.assert_called_once_with("companion idle 131071 300 240 180 30 60")
            self.bob.disconnected()
            self.assertFalse(self.bob.status["clock_cat"])

    def test_legacy_and_manual_previews(self):
        device = Mock(companion_supported=True)
        with self.assertRaises(ValueError):
            self.bob.request_arcade("space")
        self.bob.display(device, True)
        device.send.assert_not_called()
        self.bob.status["idle_animations"] = True
        with self.assertRaises(ValueError):
            self.bob.request_arcade("cat")
        self.bob.status["clock_cat"] = True
        self.bob.set_options({"idle_mask": 0})
        for key, _ in ANIMATIONS:
            self.bob.request_arcade(key)
            self.bob.display(device, True)
            device.send.assert_called_with("companion arcade " + key)
        for key in ("tower\nvoice off", "other", None):
            with self.assertRaises(ValueError):
                self.bob.request_arcade(key)

    def test_confirmation_and_reconnect(self):
        with patch("theeyes_voice.serial.Serial"), patch("companion.time.monotonic", return_value=100) as now:
            dev = Device("test")
            dev.companion = self.bob
            dev.companion_supported = True
            dev.send = Mock()
            dev.received.extend(b"VOICE features idle-animations\nIDLE settings 65535 300 240 180 30\n"
                                b"IDLE shown maze\nIDLE stopped\n")
            dev.line()
            self.bob.display(dev, True)
            self.bob.display(dev, True)
            dev.send.assert_called_once_with("companion idle 65535 300 240 180 30")
            now.return_value += 3
            self.bob.display(dev, True)
            self.assertEqual(dev.send.call_count, 2)
            dev.line()
            now.return_value += 3
            self.bob.display(dev, True)
            self.assertEqual(dev.send.call_count, 2)
            dev.line()
            self.assertEqual(self.bob.status["automatic"], "maze")
            dev.line()
            self.assertEqual(self.bob.status["automatic"], "")
            self.bob.disconnected()
            self.assertFalse(self.bob.status["idle_animations"])
            self.assertIsNone(self.bob.idle_sent)
