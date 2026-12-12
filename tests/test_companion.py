from dataclasses import replace
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from threading import Event
import time
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import numpy as np

from companion import Companion, Options
from language import LANGUAGES
from pc_microphone import PcMicrophone
from theeyes_voice import Device, AnnouncementDeferred, LocalModels, PacketRetry, RATE, pc_answer
from wake import is_wake_phrase


class CompanionTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.bob = Companion(self.root, LANGUAGES["french"])
        self.addCleanup(self.bob.close)

    def test_explicit_memory_only(self):
        self.assertIn("désactivée", self.bob.memory_command("Retiens que j'aime le jazz"))
        self.assertFalse(self.bob.memory_path.exists())
        self.bob.options = replace(self.bob.options, memory=True)
        self.assertIsNone(self.bob.memory_command("J'aime le jazz"))
        self.bob.memory_command("Bob, retiens que j'aime le jazz.")
        self.bob.memory_command("Retiens que mon mot de passe est confidentiel")
        self.assertEqual(self.bob.preferences(), ["j'aime le jazz"])
        self.assertEqual(self.bob.memory_path.stat().st_mode & 0o777, 0o600)
        self.bob.options = Options()
        self.assertEqual(self.bob.preferences(), [])
        self.bob.memory_command("Oublie mes préférences")
        self.assertFalse(self.bob.memory_path.exists())

    def test_persistent_settings_and_limits(self):
        for invalid in ({"meeting": 1}, {"volume": 101}, {"wake_word": "yes"},
                        {"recognition": "../.."}, {"brightness": -2}, {"extra": True}):
            with self.assertRaises(ValueError):
                self.bob.options.update(invalid, self.bob.voices)
        self.assertFalse(self.bob.wake.listening)
        self.assertFalse(self.bob.options.memory)
        self.assertFalse(self.bob.options.reactions)
        with self.assertRaises(ValueError):
            self.bob.set_options({"wake_word": True})
        parent = self.root / "models" / self.bob.options.recognition
        parent.mkdir(parents=True)
        (parent / "model.bin").touch()
        self.bob.set_options({"eyes": "sky", "brightness": 20})
        other = Companion(self.root, self.bob.language)
        self.addCleanup(other.close)
        self.assertEqual(other.options.display(), "companion settings 20 99DFFF 0 0")

    def test_pending_announcements_wait_for_a_break(self):
        with patch("companion.time.monotonic", side_effect=[20, 20.25, 22]):
            self.assertTrue(self.bob.in_meeting(True))
            self.assertTrue(self.bob.in_meeting(False))
            self.assertFalse(self.bob.in_meeting(False))
        self.bob.options = replace(self.bob.options, meeting=False)
        self.assertFalse(self.bob.in_meeting(True))

    def test_wake_requires_whole_phrase(self):
        for phrase in ("Hey, Bob!", "Hé Bob.", "Eh, Bob"):
            self.assertTrue(is_wake_phrase(phrase, "fr"))
        for phrase in ("Bob", "Hey Tom", "Hey Bob joue de la musique", "Hé", "", "8 Bob"):
            self.assertFalse(is_wake_phrase(phrase))

    def test_cannot_queue_alarm_offline_or_in_past(self):
        with self.assertRaises(ValueError):
            self.bob.request_alarm(0)
        self.bob.status["online"] = True
        with self.assertRaises(ValueError):
            self.bob.request_alarm(int(time.time()) - 1)

    def test_invalid_piper_file_reports_model_failure(self):
        path = self.root / "models" / "piper" / self.bob.language.model
        path.parent.mkdir(parents=True)
        path.write_bytes(b"invalid model")
        path.with_suffix(".onnx.json").write_text("{}")
        with self.assertRaisesRegex(RuntimeError, "Chargement de la voix"):
            LocalModels(self.root, self.bob.language, self.bob, cpu_only=True)

    def test_task_exit_code_and_privacy(self):
        script = Path(__file__).resolve().parents[1] / "voice" / "bob_task.py"
        for code, expected in ((0, "success"), (7, "worried")):
            result = subprocess.run([sys.executable, str(script), "--runtime", str(self.root), "--",
                                     sys.executable, "-c", f"raise SystemExit({code})"])
            self.assertEqual(result.returncode, code)
            job = json.loads((self.root / "task.json").read_text())
            self.assertEqual(set(job), {"time", "face"})
            self.assertEqual(job["face"], expected)
            self.bob.options = replace(self.bob.options, reactions=True)
            with patch("companion.gpu_load", return_value=(2, 41)):
                self.bob.check_desktop()
            self.assertEqual(self.bob.face[0], expected)
            self.assertIn("41", pc_answer("quelle est la temperature du gpu", None, self.bob))
            self.assertIsNone(pc_answer("explique moi la ram", None, self.bob))

    def test_stale_wake_is_ignored_when_a_call_starts(self):
        from concurrent.futures import Future
        wake = self.bob.wake
        wake.enabled = wake.listening = True
        wake.job = Future()
        wake.job.set_result((wake.session, True, time.monotonic()))
        self.assertFalse(wake.poll(True, False))
        self.assertFalse(wake.listening)

    def test_constant_noise_is_not_continuous_speech(self):
        wake = self.bob.wake
        wake.listening = True
        rng = np.random.default_rng(42)

        def feed(frames, level):
            for _ in range(frames):
                wake.feed(rng.normal(0, level, 320).astype("<i2").tobytes())

        with patch.object(wake.worker, "submit") as submit:
            feed(150, 100)
            submit.assert_not_called()
            feed(10, 620)
            feed(10, 1500)
            feed(15, 100)
            submit.assert_called_once()
            audio = submit.call_args.args[2]
            self.assertEqual(len(audio), (10 + 20 + 14) * 640)

    def test_steady_noise_during_a_call_cannot_affect_next_session(self):
        wake = self.bob.wake
        wake.listening = True
        wake.noise = 125
        wake.pause()
        self.assertEqual(wake.noise, 18)
        self.assertFalse(wake.blocks)

    def test_room_noise_crossing_the_initial_threshold(self):
        wake = self.bob.wake
        wake.listening = True
        rng = np.random.default_rng(42)
        with patch.object(wake.worker, "submit") as submit:
            for frames, low, high in ((50, 36, 60), (40, 200, 1500), (40, 36, 60)):
                for _ in range(frames):
                    block = rng.normal(0, rng.uniform(low, high), 320)
                    wake.feed(block.astype("<i2").tobytes())
            submit.assert_called_once()
            self.assertEqual(len(submit.call_args.args[2]), (10 + 40 + 14) * 640)

    def test_mic_has_priority_and_keeps_its_lease(self):
        mic = PcMicrophone(16000)
        with patch("theeyes_voice.serial.Serial") as port:
            device = Device("test", mic)
            device.companion = self.bob
            device.companion_supported = device.pc_microphone_supported = True
            self.bob.wake.listening = True
            device.update_pc_microphone()
            self.assertEqual(device.mic_mode, "on")
            self.assertFalse(device.pc_microphone_requested)
            mic.in_use.set()
            device.update_pc_microphone()
            self.assertFalse(self.bob.wake.listening)
            self.assertEqual(device.mic_mode, "call")
            self.assertTrue(device.pc_microphone_requested)
            device.received.extend(b"VOICE deferred\n")
            with self.assertRaises(AnnouncementDeferred):
                device.wait("VOICE done")
            mic.in_use.clear()
            device.update_pc_microphone()
            port.return_value.write.assert_called_with(b"\nvoice mic off\n")

    def test_legacy_firmware_never_receives_new_commands(self):
        mic = PcMicrophone(16000)
        with patch("theeyes_voice.serial.Serial") as port:
            device = Device("test", mic)
            device.companion = self.bob
            device.pc_microphone_supported = True
            mic.in_use.set()
            self.bob.display(device, True)
            device.update_pc_microphone()
            port.return_value.write.assert_called_once_with(b"\nvoice mic on\n")

    def test_lossless_stream_packet_boundaries(self):
        with patch("theeyes_voice.serial.Serial"):
            device = Device("test")
            pcm = bytes(range(256)) * 51
            with patch.object(device, "exchange", return_value="VOICE done"), patch.object(device, "send_audio_packet") as send:
                self.assertTrue(device.play_speech(iter([pcm[:1234], pcm[1234:10000], pcm[10000:]])))
                self.assertEqual([call.args[0] for call in send.call_args_list], [0, 4096, 8192, 12288])
                self.assertEqual(b"".join(call.args[1] for call in send.call_args_list), pcm)
            with self.assertRaises(ValueError):
                device.play_speech(iter([b"abc"]))

    def test_short_intro_and_next_sentence_are_ready_before_playback(self):
        models = LocalModels.__new__(LocalModels)
        models.companion = None
        sentences = [SimpleNamespace(audio_int16_array=np.full(n, value, dtype="<i2"), sample_rate=RATE)
                     for n, value in ((RATE // 2, 100), (RATE * 3, 200))]
        source = iter(sentences)
        models.piper = SimpleNamespace(synthesize=lambda _: source)
        expected = b"".join(models.resample(item.audio_int16_array, RATE) for item in sentences)
        batches = models.speech_chunks("Oui. Voici la suite.")
        self.addCleanup(batches.close)
        first = next(batches)
        self.assertIsNone(next(source, None))
        self.assertEqual(first + b"".join(batches), expected)

    def test_next_sentence_is_prepared_while_sending_the_previous_one(self):
        models = LocalModels.__new__(LocalModels)
        models.companion = None
        started = Event()

        def sentences(text):
            yield SimpleNamespace(audio_int16_array=np.zeros(RATE * 3), sample_rate=RATE)
            started.set()
            yield SimpleNamespace(audio_int16_array=np.zeros(RATE), sample_rate=RATE)

        models.piper = SimpleNamespace(synthesize=sentences)
        chunks = models.speech_chunks("Two sentences.")
        self.addCleanup(chunks.close)
        lead = next(chunks)
        self.assertGreaterEqual(len(lead), RATE)  # at least half a second
        self.assertFalse(started.is_set())
        rest = next(chunks)
        self.assertTrue(started.wait(timeout=2))
        self.assertEqual(len(lead + rest), RATE * 6)
        self.assertEqual(len(next(chunks)), RATE * 2)
        self.assertIsNone(next(chunks, None))

    def test_one_retry_only_slows_down_its_own_packet(self):
        with patch("theeyes_voice.serial.Serial") as port:
            device = Device("test")
            replies = ["VOICE music-ready", PacketRetry(), "VOICE ack 4096", "VOICE ack 8192", "VOICE done"]
            with patch.object(device, "wait", side_effect=replies), patch("theeyes_voice.time.sleep"):
                device.play_speech([bytes(8192)])
            packets = [len(c.args[0]) for c in port.return_value.write.call_args_list
                       if c.args[0].startswith(b"\nvoice data ")]
            self.assertEqual(packets, [256, 64, 256])

    def test_speech_retries_before_the_live_buffer_drains(self):
        with patch("theeyes_voice.serial.Serial"):
            device = Device("test")
            with patch.object(device, "exchange") as exchange:
                device.send_audio_packet(0, bytes(4096), speech=True)
                device.send_audio_packet(0, bytes(512), realtime=True)
                device.send_audio_packet(0, bytes(4096))
            speech, live, buffered = [c.kwargs["ack_timeout"] for c in exchange.call_args_list]
            self.assertLessEqual(speech, live)
            self.assertLess(speech, 0.32)
            self.assertEqual(buffered, 0.8)
