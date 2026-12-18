# theEyes — Bob

Bob is a voice assistant with an animated face on a round display. He speaks English by default and can be configured to speak French. The Waveshare board handles the screen, microphones, and speaker. A Python service on a Linux PC receives audio over USB, transcribes it with Whisper, generates a response with Qwen, and reads it aloud with Piper.

![Bob's round display animating the listening, thinking, and speaking states](docs/images/voice-animations.gif)

- Tap the screen or press **BOOT** to talk to Bob. Pause when you finish speaking, or tap the screen or press **BOOT** again to stop recording.
- Ask Bob to play MP3s or set an alarm. On Linux, select **Bob (USB)** as your speaker and microphone. [PC audio setup](firmware/README.md#use-bob-as-a-pc-microphone)
- After one minute of inactivity, Bob displays the time in Paris. Seasonal effects and arcade demos appear while Bob is idle.
- Enable voice alerts for new IMAP email and Discord messages. [Notification setup](firmware/README.md#email-and-discord-notifications)
- Open [Bob's local settings](http://127.0.0.1:8765/) to configure his voice, screen, reactions, wake phrase and memory. The installed service enables the panel automatically. For a manual start, use `./start-daemon.sh --panel`. [Companion controls](firmware/README.md#companion-controls)

[Linux setup](#getting-started-on-linux) · [Display and animations](#display-and-animations) · [Clock and visitors](#clock-and-visitors) · [Arcade demos](#arcade-demos) · [3D printing](#3d-printing) · [Artwork and sources](#artwork-and-sources)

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

[V2 schematic and component datasheets](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C/Resources-And-Documents)

## Getting started on Linux

1. Build and flash the firmware with Arduino CLI and Arduino-ESP32 3.2.0. [Build and flash instructions](firmware/README.md#build-and-flash)
2. For a first installation, create the Python environment from the project root.

   ```bash
   python3 -m venv .runtime/voice/venv
   .runtime/voice/venv/bin/python -m pip install -r voice/requirements.txt
   ```

3. Install the models and the Linux CPU build of llama.cpp under `.runtime/voice/`, the local runtime directory ignored by Git.

   | Path inside `.runtime/voice/` | Purpose |
   | --- | --- |
   | `models/whisper-large-v3-turbo/` | [Whisper Large V3 Turbo in CTranslate2 format](https://huggingface.co/deepdml/faster-whisper-large-v3-turbo-ct2/tree/main). Put `model.bin` and its configuration, tokenizer and vocabulary files directly in this directory. |
   | `models/qwen3-4b-instruct-q4_k_m.gguf` | [Qwen3-4B-Instruct-2507 Q4_K_M](https://huggingface.co/unsloth/Qwen3-4B-Instruct-2507-GGUF/blob/main/Qwen3-4B-Instruct-2507-Q4_K_M.gguf). Save it under the filename shown in the first column. |
   | `models/piper/en_US-lessac-medium.onnx` and `models/piper/en_US-lessac-medium.onnx.json` | Default [English Piper voice](https://huggingface.co/rhasspy/piper-voices/tree/v1.0.0/en/en_US/lessac/medium) |
   | `models/piper/fr_FR-tom-medium.onnx` and `models/piper/fr_FR-tom-medium.onnx.json` | [French Piper voice](https://huggingface.co/rhasspy/piper-voices/tree/v1.0.0/fr/fr_FR/tom/medium) for `BOB_LANGUAGE=french` |
   | `llama/llama-server` | Extract the [llama.cpp Linux CPU archive](https://github.com/ggml-org/llama.cpp/releases/tag/b12995) for your architecture. Put the executable and the bundled shared libraries together in `llama/`. Check with `.runtime/voice/llama/llama-server --version`. |

4. To use French, set `BOB_LANGUAGE=french` in `.env` at the project root. For a new installation, copy `.env.example` to `.env` first. The environment variable takes precedence over the file. Install the two Piper files for the language you selected.

5. Connect Bob over USB and run the voice service once from your desktop user's terminal. If the account lacks serial access, the launcher can use `sudo` to install a persistent udev rule for the board.

   ```bash
   ./start-daemon.sh --panel --cpu
   ```

6. For automatic startup, wait for the manual launch to connect to Bob, stop it with **Ctrl+C**, then run the installer from the same terminal.

   ```bash
   ./install-service.sh
   ```

   The systemd user service starts now and at login with PipeWire, the [local settings panel](http://127.0.0.1:8765/) and CPU inference. It retries failed starts and waits for Bob if he is unplugged. Use `systemctl --user status theeyes-voice.service` to check it, `systemctl --user restart theeyes-voice.service` after code changes, or `systemctl --user disable --now theeyes-voice.service` to stop it and disable automatic startup.

The service looks for the board in `/dev/serial/by-id/`. If several matching ESP32 boards are connected, use the manual launch with `--port /dev/ttyACM0`, substituting Bob's device path. MP3 playback requires FFmpeg and reads the host's MP3 files from `/home/nico/Musique`. Using Bob as a PC speaker or microphone requires PipeWire and `pw-cat`. [Voice service usage and diagnostics](firmware/README.md#talk-to-bob)

The same service provides both **Bob (USB)** audio devices. Use `--cpu` to keep Whisper and Qwen off the GPU, or `--audio-only` for the speaker and microphone without loading the models. Both flags work with `--panel`. Run only one instance per board. The service must stay running while you use the USB audio devices.

## Display and animations

Open the [standalone HTML preview](.visualizations/theeyes-avatar.html) in a recent browser. On GitHub, click **Download raw file** on the linked file page and open the downloaded `theeyes-avatar.html`. It runs offline using Bob's display code and a fixed clock time of 07:30. Choose a face, clock scene or arcade demo, then pause, drag the timeline or press **Replay**. [Display controls](firmware/README.md#display-and-animations)

![Bob's 16 faces, including idle, worried, hot, curious and yawning](docs/images/avatar-states.png)

### Clock and visitors

The clock shows seasonal weather, passing characters and a little cat. The settings panel controls how often they appear. [Clock and visitor settings](firmware/README.md#clock-and-visitors)

![Clock showing snow, rain, sunshine, falling leaves, a scheduled alarm and a ringing alarm](docs/images/clock-animations.gif)

![Santa, an elf, swallows, a squirrel and the Grim Reaper crossing the clock](docs/images/clock-visitors.gif)

![The little cat chasing a butterfly, napping, washing a paw and stretching above the clock](docs/images/clock-cat.gif)

### Arcade demos

Bob can play eleven one-minute arcade demos while idle. Use the settings panel to pick which demos appear and how long Bob waits between them. [Arcade controls and demo details](firmware/README.md#arcade-demos)

![Animated excerpts from the space, maze and snake demos](docs/images/arcade-demos.gif)

![Duel, Escadrille, Tour des fûts and Îles célestes on round displays](docs/images/arcade-companion.gif)

![Flappy Plume flying through gates in daylight, at sunset and at night](docs/images/flappy-plume.gif)

![Les Trois Astres, from the first slime encounter to the three heroes defeating a horned demon](docs/images/les-trois-astres.gif)

![An arrow in flight, a diving camera and the final blast in Les Trois Astres 3D](docs/images/les-trois-astres-3d.gif)

Select **Arcade → Fractales** in the HTML preview and press **Replay** to generate a new sequence.

![Three possible starts for Fractales showing a Julia set, a crystal and a rosette](docs/images/fractales.gif)

<details>
<summary>Settings panel thumbnails</summary>

![The thumbnail strip used by the local settings panel](voice/arcade.png)

</details>

## 3D printing

The one-piece ogre stand holds the display at 45° and routes a straight USB-C cable under the right foot. On GitHub, use **Download raw file** on the STL page to save the model for your slicer. [Ogre STL](impression-3d/monobloc/bob-ogre.stl) · [Printing and assembly guide](impression-3d/README.md)

![Bob on two ogre feet, front and three-quarter views](impression-3d/monobloc/apercu-ogre.png)

![Right side and rear of the ogre with the cable passing beside the speaker](impression-3d/monobloc/arriere-ogre.png)

![Underside of the bare print and the assembled ogre with the lead routed under the right foot](impression-3d/monobloc/passage-usb-ogre.png)

## Project layout

- [firmware/theEyes](firmware/theEyes/) contains the Arduino sketch, display animations, drivers, and USB protocol.
- [voice](voice/) contains the Python voice service, PipeWire input and output, microphone filtering and diagnostics, and notifications.
- [impression-3d](impression-3d/) contains the one-piece 45° stand, its OpenSCAD source and printing guide.
- [docs/build-previews.cjs](docs/build-previews.cjs) generates the gallery images and updates the [standalone HTML preview](.visualizations/theeyes-avatar.html). [Rebuild the previews](firmware/README.md#rebuild-the-display-previews)

## Artwork and sources

**Petit chat.** The [cat poses and butterfly](firmware/theEyes/Avatar.cpp#L306-L439) are pixel patterns drawn directly in the firmware. The cat design was inspired by a reference image supplied for this project. Its original artist and source URL are unknown. [Watch the four scenes](#clock-and-visitors)

**Les Trois Astres.** The sprite sheets below were generated for this project with OpenAI ImageGen. [The scene code](firmware/theEyes/ArcadeQuest.cpp) draws the scenery, choreographs the combat and renders the effects. Run `node firmware/pack-quest.cjs` with `sharp` installed to rebuild the 40 poses in [QuestSprites.h](firmware/theEyes/QuestSprites.h).

<details>
<summary>Quest sprite sheets</summary>

![Knight, archer and sorcerer sprite sheet](firmware/art/quest/party.png)

![Additional hero poses sprite sheet](firmware/art/quest/motion.png)

![Monsters sprite sheet](firmware/art/quest/monsters.png)

![Horned demon sprite sheet](firmware/art/quest/demon.png)

</details>

**Les Trois Astres 3D.** The [models, choreography and camera moves](firmware/theEyes/ArcadeQuest3D.cpp) were created for Bob in C++. The [software renderer](firmware/theEyes/QuestRenderer.h) projects and lights each triangle on the ESP32. Both editions use the same [combat timeline](firmware/theEyes/QuestTimeline.h).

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
