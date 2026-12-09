"""Compare Bob's raw and filtered microphones while the voice service is running."""

from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
import json
import subprocess
import time

import numpy as np


RATE = 16000
RECORD_SECONDS = 12
PLAY_SECONDS = 7
MIN_ECHO_REDUCTION_DB = 3.0
RAW_SOURCE = "theeyes-microphone-raw"
FILTERED_SOURCE = "theeyes-microphone"
SPEAKER = "theeyes-speaker"
FORMAT = ["--raw", "--rate", str(RATE), "--channels", "1", "--channel-map", "MONO", "--format", "s16"]


def rms(samples):
    return np.sqrt(np.mean(np.square(samples.astype(float))))


def test_signal():
    frames = np.arange(PLAY_SECONDS * RATE)
    seconds = frames / RATE
    noise = np.random.default_rng(167).normal(size=len(frames))
    frequencies = np.fft.rfftfreq(len(frames), 1 / RATE)
    band = ((250 < frequencies) & (frequencies < 3300)) / np.sqrt(np.maximum(frequencies, 250))
    noise = np.fft.irfft(np.fft.rfft(noise) * band)
    # Include pauses so the filter is tested on repeated speech-like starts.
    burst = seconds % 0.73
    envelope = np.clip(np.minimum(burst - 0.02, 0.38 - burst) / 0.025, 0, 1)
    envelope *= 0.3 + 0.7 * np.square(np.sin(2 * np.pi * 2.3 * seconds))
    fade = np.clip(np.minimum(seconds, PLAY_SECONDS - seconds) * 10, 0, 1)
    return (noise * envelope * fade * 380 / rms(noise)).astype("<i2").tobytes()


def capture_levels(process, playback_start):
    output, errors = process
    samples = np.frombuffer(output, dtype="<i2")
    if len(samples) != RECORD_SECONDS * RATE:
        raise RuntimeError(f"Enregistrement incomplet ({len(samples)} échantillons). {errors.decode().strip()}")
    echo = samples[int((playback_start + 3.2) * RATE):int((playback_start + 6.7) * RATE)]
    # Estimate steady room noise from 100 ms blocks between playback and capture transitions.
    quiet = np.concatenate((samples[8 * RATE // 10:13 * RATE // 10], samples[105 * RATE // 10:]))
    blocks = quiet.astype(float).reshape(-1, RATE // 10)
    noise = np.median(np.sqrt(np.mean(np.square(blocks), axis=1)))
    return rms(echo), noise


def stop_process(process):
    if process.poll() is None:
        process.kill()
        process.wait()


def wait_for_routes(expected):
    deadline = time.monotonic() + 1.5
    while time.monotonic() < deadline:
        graph = json.loads(subprocess.check_output(["pw-dump"], timeout=2))
        names = {node["id"]: node.get("info", {}).get("props", {}).get("node.name")
                 for node in graph if node["type"] == "PipeWire:Interface:Node"}
        routes = {(names.get(link["info"]["output-node-id"]), names.get(link["info"]["input-node-id"]))
                  for link in graph if link["type"] == "PipeWire:Interface:Link" and "info" in link}
        if expected <= routes:
            return
        time.sleep(0.05)
    raise RuntimeError("PipeWire n’a pas relié les flux de test aux périphériques audio attendus de Bob.")


def main():
    with ExitStack() as cleanup:
        pool = cleanup.enter_context(ThreadPoolExecutor(max_workers=2))
        recordings = []
        started = time.monotonic()
        targets = {RAW_SOURCE: "theeyes-test-raw", FILTERED_SOURCE: "theeyes-test-filtered"}
        for target, name in targets.items():
            recorder = cleanup.enter_context(subprocess.Popen([
                "pw-cat", "--record", "--target", target, "--properties", f"{{node.name={name}}}", *FORMAT,
                "--sample-count", str(RECORD_SECONDS * RATE), "-",
            ], stdout=subprocess.PIPE, stderr=subprocess.PIPE))
            cleanup.callback(stop_process, recorder)
            recordings.append(pool.submit(recorder.communicate, timeout=16))
        signal = test_signal()
        time.sleep(1.2)
        player = cleanup.enter_context(subprocess.Popen([
            "pw-cat", "--playback", "--target", SPEAKER, *FORMAT, "--latency", "30ms",
            "--properties", "{node.name=theeyes-test-playback}", "-",
        ], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL))
        cleanup.callback(stop_process, player)
        wait_for_routes(set(targets.items()) | {
            ("theeyes-test-playback", SPEAKER),
            (SPEAKER, "theeyes-echo-cancel-reference"),
            (RAW_SOURCE, "theeyes-echo-cancel-capture"),
        })
        playback_start = time.monotonic() - started
        player.communicate(input=signal, timeout=12)
        if player.returncode:
            raise RuntimeError("Le haut-parleur de Bob n’a pas terminé la lecture du signal de test.")
        raw, filtered = (capture_levels(recording.result(), playback_start) for recording in recordings)

    if raw[0] < max(10, raw[1] * 2):
        raise RuntimeError("Le micro brut n’a pas reçu assez de son du haut-parleur pour mesurer l’écho.")
    echo_db = 20 * np.log10(raw[0] / max(filtered[0], 0.001))
    raw_echo_dbfs, filtered_echo_dbfs = 20 * np.log10(np.maximum([raw[0], filtered[0]], 0.001) / 32768)
    print(f"Niveau moyen du retour  {raw_echo_dbfs:.1f} dBFS (brut), {filtered_echo_dbfs:.1f} dBFS (filtré)")
    print(f"Atténuation du son du haut-parleur pendant la lecture  {echo_db:.1f} dB")
    if raw[1] > 1:
        noise_db = 20 * np.log10(raw[1] / max(filtered[1], 0.001))
        print(f"Atténuation du bruit de fond hors lecture  {noise_db:.1f} dB")
    else:
        print("Bruit de fond trop faible pour mesurer son atténuation.")
    if echo_db < MIN_ECHO_REDUCTION_DB:
        raise RuntimeError(f"Atténuation du retour insuffisante ({echo_db:.1f} dB, minimum {MIN_ECHO_REDUCTION_DB:g} dB).")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
        raise SystemExit(str(exc)) from exc
