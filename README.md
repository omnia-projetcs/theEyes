# theEyes — Bob

Bob is a voice assistant with an animated face on a round display. He speaks English by default and can be configured to speak French. The Waveshare board handles the screen, microphones, and speaker. A Python service on a Linux PC receives audio over USB, transcribes it with Whisper, generates a response with Qwen, and reads it aloud with Piper.

![Bob's round display animating the listening, thinking, and speaking states](docs/images/voice-animations.gif)

- Tap the screen or press **BOOT** to talk to Bob. Press again to end the recording.
- Ask Bob to play MP3s or set an alarm. On Linux, select **Bob (USB)** as your speaker and microphone. [PC audio setup](firmware/README.md#use-bob-as-a-pc-microphone)
- After one minute of inactivity, Bob displays the time in Paris. Seasonal effects and arcade demos appear while Bob is idle.
- Enable voice alerts for new IMAP email and Discord messages. [Notification setup](firmware/README.md#email-and-discord-notifications)
- Run `./start-daemon.sh --panel` and open [Bob's local settings](http://127.0.0.1:8765/) to configure his voice, screen, reactions, wake phrase and memory. [Companion controls](firmware/README.md#companion-controls)

Download the [interactive preview](.visualizations/theeyes-avatar.html) and open it in a recent browser. It works offline and uses Bob's display code. Try all 16 faces, follow the little cat through four scenes or scrub through a full minute of any of the eleven arcade demos.

![Flappy Plume flying through gates in daylight, at sunset and at night](docs/images/flappy-plume.gif)

Select **Arcade → Fractales** and press **Replay** to generate a new sequence. Pause and drag the timeline to revisit a pattern.

![Three possible starts for Fractales showing a Julia set, a crystal and a rosette](docs/images/fractales.gif)

[Browse the GIF gallery](firmware/README.md#display-and-animations) · [Clock and cat](firmware/README.md#clock-and-visitors) · [Arcade demos](firmware/README.md#arcade-demos) · [Artwork and sources](#artwork-and-sources)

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
- [docs/build-previews.cjs](docs/build-previews.cjs) generates the gallery images and updates the [standalone HTML preview](.visualizations/theeyes-avatar.html). [Rebuild the previews](firmware/README.md#rebuild-the-display-previews)

## Artwork and sources

**Petit chat.** The [cat poses and butterfly](firmware/theEyes/Avatar.cpp#L306-L439) are pixel patterns drawn directly in the firmware. The cat design was inspired by a reference image supplied for this project. Its original artist and source URL are unknown. [Watch the four scenes](docs/images/clock-cat.gif)

**Les Trois Astres.** The [heroes](firmware/art/quest/party.png), [additional poses](firmware/art/quest/motion.png), [monsters](firmware/art/quest/monsters.png) and [demon](firmware/art/quest/demon.png) were generated for this project with OpenAI ImageGen. [The scene code](firmware/theEyes/ArcadeQuest.cpp) draws the scenery, choreographs the combat and renders the effects. Run `node firmware/pack-quest.cjs` with `sharp` installed to rebuild the 40 poses in [QuestSprites.h](firmware/theEyes/QuestSprites.h). [Watch the battle](docs/images/les-trois-astres.gif)

**Les Trois Astres 3D.** The [models, choreography and camera moves](firmware/theEyes/ArcadeQuest3D.cpp) were created for Bob in C++. The [software renderer](firmware/theEyes/QuestRenderer.h) projects and lights each triangle on the ESP32. Both editions use the same [combat timeline](firmware/theEyes/QuestTimeline.h). [Watch the 3D battle](docs/images/les-trois-astres-3d.gif)

**Fractales.** Bob [calculates the patterns](firmware/theEyes/ArcadeFractal.cpp) on the ESP32 using Julia sets, repeated mirror folds and circle inversions. All shapes and colours come from the code.

**Duel.** The 22 fighter sprite sheets come from [The Spriters Resource](https://www.spriters-resource.com/). [The pose list](firmware/duel-poses.cjs) specifies the frames and portrait crops. [The sprite packer](firmware/pack-duel.cjs) converts them into [the firmware's sprite data](firmware/theEyes/DuelSprites.h).

- [Marvel vs. Capcom 2: New Age of Heroes](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/page-1/) (Dreamcast, Capcom) supplies 19 sheets. [preppy](https://www.spriters-resource.com/profile/preppy/) uploaded them and credits Insanius, Anotak and MountainManJed.
- [Street Fighter Alpha 3](https://www.spriters-resource.com/arcade/streetfighteralpha3/) (Arcade, Capcom) supplies three sheets. [Blanka](https://www.spriters-resource.com/arcade/streetfighteralpha3/asset/561177/) was uploaded by kilburto, [E. Honda](https://www.spriters-resource.com/arcade/streetfighteralpha3/asset/87079/) by Firejoker54 and [Sagat](https://www.spriters-resource.com/arcade/streetfighteralpha3/asset/146068/) by the shirt ninja.

<details>
<summary>Individual Marvel vs. Capcom 2 sprite sheets</summary>

- [Anakaris](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554775/)
- [Cable](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555087/)
- [Captain America](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554794/)
- [Colossus](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555630/)
- [Cyclops](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554777/)
- [Dhalsim](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555622/)
- [Hulk](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554797/)
- [Iron Man](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555631/)
- [Juggernaut](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555626/)
- [M. Bison](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555716/)
- [Magneto](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555614/)
- [Ryu](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/553093/page-1/)
- [Sentinel](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555632/)
- [Spider-Man](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554796/)
- [Spiral](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555718/)
- [Storm](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555612/)
- [Venom](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554798/)
- [Wolverine (Bone)](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/555638/)
- [Zangief](https://www.spriters-resource.com/dreamcast/marvelvscapcom2newageofheroes/asset/554726/)

</details>
