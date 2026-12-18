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
                        {"idle_mask": 2097152}, {"idle_mask": True}, {"idle_pause": -1},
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

    def test_flappy_migration_and_disabled_rotation(self):
        for original, expected in ((0, 0), (65408, 65408), (65537, 196609), (131071, 262143)):
            self.bob.settings_path.write_text(f'{{"idle_mask":{original},"cat_interval":90}}')
            loaded = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(loaded.close)
            self.assertEqual(loaded.options.idle_settings(True, True), f"{expected} 300 240 180 30 90")
            self.assertEqual(loaded.options.idle_mask, expected | (262144 | 524288 | 1048576 if original & 127 else 0))
            self.assertEqual(loaded.options.idle_settings(True), f"{original} 300 240 180 30 90")
            loaded.set_options({"idle_mask": original})
            restored = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(restored.close)
            self.assertEqual(restored.options.idle_mask, original)

    def test_flappy_feature_and_reconnect(self):
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            dev.companion_supported = True
            dev.send = Mock()
            dev.received.extend(b"VOICE features clock-cat\nVOICE features flappy\nVOICE features idle-animations\n"
                                b"ARCADE shown flappy\nARCADE stopped\n")
            for _ in range(3):
                dev.line()
            self.bob.display(dev, True)
            dev.send.assert_called_once_with("companion idle 262143 300 240 180 30 60")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "flappy")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "")
            self.bob.disconnected()
            self.assertFalse(self.bob.status["flappy"])

    def test_quest_migration_preserves_existing_switches(self):
        for original, expected in ((0, 0), (130944, 130944), (1, 262145), (131072, 393216), (262143, 524287)):
            self.bob.settings_path.write_text(
                f'{{"idle_mask":{original},"cat_interval":60,"idle_mask_bits":18}}')
            loaded = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(loaded.close)
            self.assertEqual(loaded.options.idle_settings(True, True, True), f"{expected} 300 240 180 30 60")
            self.assertEqual(loaded.options.idle_mask, expected | (524288 | 1048576 if expected & 262144 else 0))
            self.assertEqual(loaded.options.idle_settings(True, True), f"{original} 300 240 180 30 60")
            loaded.set_options({"idle_mask": original})
            saved = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(saved.close)
            self.assertEqual(saved.options.idle_mask, original)

    def test_quest_feature_and_reconnect(self):
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            dev.companion_supported = True
            dev.send = Mock()
            dev.received.extend(b"VOICE features clock-cat\nVOICE features flappy\nVOICE features quest\n"
                                b"VOICE features idle-animations\nARCADE shown quest\nARCADE stopped\n")
            for _ in range(4):
                dev.line()
            self.bob.display(dev, True)
            dev.send.assert_called_once_with("companion idle 524287 300 240 180 30 60")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "quest")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "")
            self.bob.disconnected()
            self.assertFalse(self.bob.status["quest"])

    def test_astres_upgrade_and_reconnect(self):
        for mask in (0, 130944, 1, 131072, 262144, 524287):
            self.bob.settings_path.write_text(f'{{"idle_mask":{mask},"cat_interval":60,"idle_mask_bits":19}}')
            loaded = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(loaded.close)
            self.assertEqual(loaded.options.idle_settings(True, True, True), f"{mask} 300 240 180 30 60")
            added = 524288 | 1048576 if mask & (127 | 131072 | 262144) else 0
            self.assertEqual(loaded.options.idle_mask, mask | added)
            loaded.set_options({"idle_mask": mask})
            saved = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(saved.close)
            self.assertEqual(saved.options.idle_mask, mask)
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            dev.companion_supported = True
            dev.send = Mock()
            dev.received.extend(b"VOICE features clock-cat\nVOICE features flappy\nVOICE features quest\n"
                                b"VOICE features astres\nVOICE features idle-animations\n"
                                b"ARCADE shown astres\nARCADE stopped\n")
            for _ in range(5):
                dev.line()
            self.bob.display(dev, True)
            dev.send.assert_called_once_with("companion idle 1048575 300 240 180 30 60")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "astres")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "")
            self.bob.disconnected()
            self.assertFalse(self.bob.status["astres"])

    def test_fractal_upgrade_and_reconnect(self):
        for mask in (0, 130944, 1, 131072, 262144, 524288, 1048575):
            self.bob.settings_path.write_text(f'{{"idle_mask":{mask},"cat_interval":60,"idle_mask_bits":20}}')
            loaded = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(loaded.close)
            self.assertEqual(loaded.options.idle_settings(True, True, True, True), f"{mask} 300 240 180 30 60")
            self.assertEqual(loaded.options.idle_mask, mask | (1048576 if mask not in (0, 130944) else 0))
            loaded.set_options({"idle_mask": mask})
            saved = Companion(self.bob.directory, self.bob.language)
            self.addCleanup(saved.close)
            self.assertEqual(saved.options.idle_mask, mask)
        with patch("theeyes_voice.serial.Serial"):
            dev = Device("test")
            dev.companion = self.bob
            dev.companion_supported = True
            dev.send = Mock()
            dev.received.extend(b"VOICE features clock-cat\nVOICE features flappy\nVOICE features quest\n"
                                b"VOICE features astres\nVOICE features fractal\nVOICE features idle-animations\n"
                                b"ARCADE shown fractal\nARCADE stopped\n")
            for _ in range(6):
                dev.line()
            self.bob.display(dev, True)
            dev.send.assert_called_once_with("companion idle 2097151 300 240 180 30 60")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "fractal")
            dev.line()
            self.assertEqual(self.bob.status["preview"], "")
            self.bob.disconnected()
            self.assertFalse(self.bob.status["fractal"])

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
        with self.assertRaises(ValueError):
            self.bob.request_arcade("flappy")
        self.bob.status["flappy"] = True
        with self.assertRaises(ValueError):
            self.bob.request_arcade("quest")
        self.bob.status["quest"] = True
        with self.assertRaises(ValueError):
            self.bob.request_arcade("astres")
        self.bob.status["astres"] = True
        with self.assertRaises(ValueError):
            self.bob.request_arcade("fractal")
        self.bob.status["fractal"] = True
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
