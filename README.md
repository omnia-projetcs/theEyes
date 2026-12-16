# theEyes — Bob

Bob is a voice assistant with an animated face on a round display. He speaks English by default and can be configured to speak French. The Waveshare board handles the screen, microphones, and speaker. A Python service on a Linux PC receives audio over USB, transcribes it with Whisper, generates a response with Qwen, and reads it aloud with Piper.

![Bob's round display animating the listening, thinking, and speaking states](docs/images/voice-animations.gif)

- Tap the screen or press **BOOT** to talk to Bob. Press again to end the recording.
- Ask Bob to play MP3s or set an alarm. On Linux, select **Bob (USB)** as your speaker and microphone. [PC audio setup](firmware/README.md#use-bob-as-a-pc-microphone)
- After one minute of inactivity, Bob displays the time in Paris. Seasonal effects and arcade demos appear while Bob is idle.
- Enable voice alerts for new IMAP email and Discord messages. [Notification setup](firmware/README.md#email-and-discord-notifications)
- Run `./start-daemon.sh --panel` and open [Bob's local settings](http://127.0.0.1:8765/) to configure his voice, screen, reactions, wake phrase and memory. [Companion controls](firmware/README.md#companion-controls)

The animation above uses frames rendered directly from the firmware. [See the full gallery of screen views, clock effects, and arcade demos](firmware/README.md#display-and-animations).

## Hardware

Bob uses the **Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN** kit, SKU **30685**, with the **V2** board. The voice service identified the board as V2, which Waveshare marks `Rev2.0` on the PCB. [Amazon France listing, ASIN B0F8BQXF9D](https://www.amazon.fr/dp/B0F8BQXF9D) · [Waveshare specifications and kit variants](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C)

| Part | Reference | Purpose |
| --- | --- | --- |
| Microcontroller and memory | Espressif ESP32-S3R8 with 16 MB of flash and 8 MB of PSRAM | Runs the firmware and renders the avatar |
| Round display | 1.85-inch LCD, 360 × 360 pixels, ST77916 controller over QSPI | Displays the avatar and clock |
| Touch controller | CST816 capacitive controller over I²C | Detects taps on the screen |
| Audio input | Two onboard analog microphones and an ES7210 ADC | Records voice input |
| Audio output | ES8311 codec, NS4150B amplifier, and the kit's 4 Ω, 5 W speaker | Plays responses, music, and alarms |
| Real-time clock and GPIO expander | PCF85063 and TCA9554PWR | Keeps time and handles display and touch resets |
| USB connection | USB-C data cable | Powers and flashes the board and carries serial data |
| Host PC | AMD Ryzen 9 7900 and NVIDIA GeForce RTX 5070 Ti | Runs the voice service on Linux |

[Display and touch specifications](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.85C#Specifications) · [V2 schematic and component datasheets](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C/Resources-And-Documents)

## Getting started on Linux

1. Build and flash the firmware with Arduino CLI and Arduino-ESP32 3.2.0. [Build and flash instructions](firmware/README.md#build-and-flash)
2. For a first installation, create the Python environment from the project root.

   ```bash
   python3 -m venv .runtime/voice/venv
   .runtime/voice/venv/bin/python -m pip install -r voice/requirements.txt
   ```

3. Put the model files and the `llama-server` executable in `.runtime/voice/`, the local runtime directory ignored by Git.

   | Path inside `.runtime/voice/` | Purpose |
   | --- | --- |
   | `models/whisper-large-v3-turbo/` | Whisper model in CTranslate2 format |
   | `models/qwen3-4b-instruct-q4_k_m.gguf` | Qwen model for llama.cpp |
   | `models/piper/en_US-lessac-medium.onnx` and `models/piper/en_US-lessac-medium.onnx.json` | Default [English Piper voice](https://huggingface.co/rhasspy/piper-voices/tree/v1.0.0/en/en_US/lessac/medium) |
   | `models/piper/fr_FR-tom-medium.onnx` and `models/piper/fr_FR-tom-medium.onnx.json` | [French Piper voice](https://huggingface.co/rhasspy/piper-voices/tree/v1.0.0/fr/fr_FR/tom/medium) for `BOB_LANGUAGE=french` |
   | `llama/llama-server` | CPU build of the llama.cpp server |

4. To use French, set `BOB_LANGUAGE=french` in `.env` at the project root. For a new installation, copy `.env.example` to `.env` first. The environment variable takes precedence over the file. Install the two Piper files for the language you selected.

5. Connect Bob over USB. For automatic startup, run the installer once from your desktop user's terminal.

   ```bash
   ./install-service.sh
   ```

   The systemd user service starts now and at login with PipeWire, the [local settings panel](http://127.0.0.1:8765/) and CPU inference. It retries failed starts and waits for Bob if he is unplugged. Use `systemctl --user status theeyes-voice.service` to check it, `systemctl --user restart theeyes-voice.service` after code changes, or `systemctl --user disable --now theeyes-voice.service` to stop it and disable automatic startup.

   For a manual start, run `./start-daemon.sh` with the service stopped. If your session lacks permission to use Bob's serial port, run the launcher in a terminal once so it can use `sudo` to install a persistent udev rule for that board.

The service looks for the board in `/dev/serial/by-id/`. If several boards are connected, specify Bob's port with `./start-daemon.sh --port /dev/ttyACM0`, substituting the correct path. MP3 playback requires FFmpeg. Using Bob as a PC speaker or microphone requires PipeWire and `pw-cat`. [Voice service usage and diagnostics](firmware/README.md#talk-to-bob)

The same service provides both **Bob (USB)** audio devices. Use `--cpu` to keep Whisper and Qwen off the GPU, or `--audio-only` for the speaker and microphone without loading the models. Both flags work with `--panel`. Run only one instance per board. The service must stay running while you use the USB audio devices.

## Project layout

- [firmware/theEyes](firmware/theEyes/) contains the Arduino sketch, display animations, drivers, and USB protocol.
- [voice](voice/) contains the Python voice service, PipeWire input and output, microphone filtering and diagnostics, and notifications.
- [3D printing guides](impression-3d/README.md) cover the one-piece stands with a 45° display, compact clip-in stand and spherical enclosure.
- [.visualizations/theeyes-avatar.html](.visualizations/theeyes-avatar.html) contains an interactive browser preview of the avatar.
