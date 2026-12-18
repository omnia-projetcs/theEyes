# Bob firmware for the Waveshare ESP32-S3-Touch-LCD-1.85C

See the main README for the [hardware references](../README.md#hardware) and [Linux setup](../README.md#getting-started-on-linux).

## Display and animations

The images and GIFs below use Bob's display code. For full-length playback, download the [standalone HTML preview](../.visualizations/theeyes-avatar.html) and open it locally in a recent browser. Choose a scene, pause it, drag the timeline or replay it. The preview uses a fixed clock time of 07:30 and needs no board or network connection.

![Bob's 16 faces, from idle through worried, hot, curious and yawning](../docs/images/avatar-states.png)

In demo mode, tap the screen to cycle through the avatar states. While Bob records a voice request, a band of light sweeps down both eyes. The eyes move while Bob thinks, and the waveform in the middle of the face follows his voice as he speaks. During music playback, five amber bars rise and fall with the audio level.

### Clock and visitors

After one minute of inactivity, Bob closes his eyes and shows the time in Paris. The display updates every minute, and the USB service syncs the clock from the PC.

![Clock showing snow, rain, sunshine, falling leaves, a scheduled alarm and a ringing alarm](../docs/images/clock-animations.gif)

By default, after three minutes of inactivity, a five-second translucent animation appears behind the clock. It repeats every three minutes while Bob stays asleep. The clock month determines the effect. Bob shows snow from December through February, rain from March through May, sun from June through August, and falling leaves from September through November.

![Santa, an elf, swallows, a squirrel and the Grim Reaper crossing the clock](../docs/images/clock-visitors.gif)

While the clock is visible, a translucent seasonal visitor crosses behind it every thirty seconds by default. Each pass lasts three seconds and starts from a different edge than the previous one. A little elf runs past from March through May, a flock of swallows flies by from June through August, and a squirrel bounds across in September and November. In October, the Grim Reaper glides by with a sickle. Santa runs across with a bag of gifts in December.

Open **Écran → Animations de l’horloge** to preview or disable individual effects and visitors, and to choose how often each group appears. Automatic appearances still follow the calendar. Manual previews work year-round.

**Petit chat** walks above the time and pauses to chase a butterfly, wash a paw, stretch or lie down for a nap. The cat stretches after sleeping and walks away at an easy pace. Each visit picks one of four scenes at random, excluding the previous one, including during previews. This year-round visit lasts 18 seconds. It starts eight seconds after the clock appears, then repeats every minute by default, alternating directions. Use **Passage du chat** to set its own interval, or turn off its switch. Night mode and ringing alarms suspend automatic visits.

![The little cat chasing a butterfly, napping, washing a paw and stretching above the clock](../docs/images/clock-cat.gif)

### Arcade demos

![Animated excerpts from the space, maze, and snake demos](../docs/images/arcade-demos.gif)

In the maze chase, a rover collects pellets while three drones try to catch it. Power cells let the rover tag the drones and send them back to their starting points. The demo tracks score and lives, refills the maze when the rover clears it, and starts a fresh game after the last life is lost.

![Duel, Escadrille, Tour des fûts and Îles célestes rendered on round displays](../docs/images/arcade-companion.gif)

In **Écran → Animations d’arcade**, use the switches to include any of the eleven demos in the rotation. **Délai d’inactivité** sets how long Bob waits before the first game (10 seconds to one hour, default five minutes). Each game lasts one minute. **Entre deux jeux** sets the pause before the next enabled game (zero to one hour, default four minutes). Switching all games off leaves the clock and its effects available. The PC stores these settings and sends them back on USB reconnection.

**Duel** shows two 30-second team fights per minute. Each new playback alternates between two sets of matches, so all 22 fighters appear over two plays. In the HTML preview, select **Duel** and **Duel II** to see both lineups. The opening pair trades seven blows, including a special move each, before the first tag at six seconds. The teams then take turns switching every 3.6 seconds. Each team of four shares a life bar. The highlighted portrait follows the active fighter and the outgoing partner assists during each switch.

All eight fighters in a bout perform a special move. Each move has 870 ms to build up and 360 ms to recover before the next attack. Jumps, approaches and switches run without speed lines. Special moves keep their own effects, such as a web or a lightning bolt.

**Escadrille** follows a twin-engine plane through waves of aircraft over an archipelago. The boss arrives for the final ten seconds.

In **Tour des fûts**, a horned giant throws dynamite as a robot climbs ladders and jumps over rolling barrels to relight a beacon.

**Îles célestes** follows a fox through floating gardens, a canyon, a temple, an underwater cavern and a glacier before the final encounter with a dragon at the castle.

![Flappy Plume flying between gates over the sea at midday, sunset and night](../docs/images/flappy-plume.gif)

In **Flappy Plume**, a coral bird flies through 36 gates over the sea, collecting a star at each crossing.

![Les Trois Astres, from the first slime encounter to the three heroes defeating a horned demon](../docs/images/les-trois-astres.gif)

In **Les Trois Astres**, a knight, an archer and a sorcerer fight slimes, goblins, giant ants and ogres. At 0:36 a horned demon lands on the bridge. The three gems below the party light up as the heroes prepare a combined strike. At 0:55.6 the demon breaks apart in a shower of light.

![An arrow in flight, a diving camera and the final blast in Les Trois Astres 3D](../docs/images/les-trois-astres-3d.gif)

**Les Trois Astres 3D** follows the same minute of combat from moving cameras. Follow the arrow over the archer’s shoulder at 0:12, look down on the giant ants at 0:24 and watch the demon descend from below at 0:36. The knight switches between overhead cuts, sweeps, rising strikes and dives. The archer draws from a quiver and the sorcerer levitates to cast. The [motion code](theEyes/QuestMotion.h) keeps their poses tied to the same impacts as the 2D edition. The ESP32 draws articulated 3D models at 180 × 180, using part of the existing display buffer for depth, then doubles the pixels for the LCD. Send `astres status` over USB to read the number of frames drawn and the board time in milliseconds.

![Julia sets, folded crystals and rosettes from three different runs of Fractales](../docs/images/fractales.gif)

**Fractales** spends 20 seconds each on a Julia set, a crystal and a rosette. Each run starts with a different family from the previous run. A random seed controls the order, shapes, palette, speed and direction of rotation. The [offline preview](../.visualizations/theeyes-avatar.html) keeps the same seed while you pause or move the slider and picks another when you restart or the minute loops.

Send `fractal status` over USB to read the frame count, board time in milliseconds, number of runs and opening family (0 for Julia, 1 for crystals, 2 for rosettes).

Flappy Plume, Les Trois Astres, Les Trois Astres 3D and Fractales join the rotation on upgrade if at least one game was enabled. Each switch appears when the board reports support for that game.

Press a name or thumbnail to preview an animation even when its switch is off. Choose **Arrêter** or tap Bob to interrupt it. Night mode suspends automatic animations. Audio and alarms keep priority.

[Artwork and sources for Petit chat, Duel and Les Trois Astres](../README.md#artwork-and-sources)

### Rebuild the display previews

Run this command from the project root to update the images in `docs/images/` and the embedded WebAssembly module in `.visualizations/theeyes-avatar.html`. The [preview bridge](../docs/preview.cpp) uses the same drawing functions and packed sprites as the board, so you can rebuild without the original PNG sheets.

```bash
WASI_CXX=clang++-22 node docs/build-previews.cjs
```

The [builder](../docs/build-previews.cjs) uses Node.js, FFmpeg with `drawtext`, DejaVu Sans and a Clang toolchain targeting WASI. On Ubuntu the toolchain packages used here are `clang-22`, `lld-22`, `wasi-libc`, `libc++-22-dev-wasm32`, `libc++abi-22-dev-wasm32` and `libclang-rt-22-dev-wasm32`. If your WASI libraries are outside `/usr`, set `WASI_SYSROOT` to their installation prefix.

## Talk to Bob

Keep the device connected over USB. With the voice service running on the PC, tap the screen and ask your question in English, or in French if you set `BOB_LANGUAGE=french` in `.env`. Pause briefly when you finish, or tap again to stop recording. After an error, Bob reopens the microphone so you can repeat yourself.

With the PC service connected, a short press of **BOOT** (upper right, USB-C down) starts or stops recording or interrupts playback on release. During an alarm, a short press dismisses the current chime. [Waveshare board documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C#onboard-resources)

Without the service, press **BOOT** briefly to show the clock. If the clock is already visible, the first press goes straight to the first face. Further presses cycle through the 16 faces, eleven arcade demos and ten clock animations, then return to the clock. A minute of inactivity ends manual browsing. Tapping the screen still cycles through faces.

Hold **BOOT** for two seconds to pause or resume the programmed alarm, with or without the PC. Bob keeps its time and repeat days across restarts. A green bell means enabled, a crossed red bell means paused, and an amber bell with dashes means the change was unavailable. If a paused one-time alarm has passed, resuming it schedules the next occurrence of that local time.

Say “Play some music” in English or “Mets de la musique” in French to shuffle MP3s from `/home/nico/Musique` and its subdirectories. Tap the screen to stop the music and open the microphone. The PC uses FFmpeg to read the files and sends compressed audio over USB for Bob to decode and play.

Say “Set an alarm for seven thirty”, “Wake me up tomorrow at eight”, or “At midnight”. In French, say “Mets une alarme à sept heures trente”, “Réveille-moi demain à huit heures”, or “À minuit”. Bob confirms the alarm in Paris time. If you give only a time, Bob picks the next occurrence. Setting an alarm replaces the previous one. A small bell below the clock shows when an alarm is set. Say “Cancel the alarm” or “Annule l’alarme” to cancel the alarm and remove the bell. When the alarm rings, the bell swings. Tap anywhere on the screen to silence it. The alarm stops automatically after 45 seconds.

If Bob runs under systemd, check the service with `systemctl --user status theeyes-voice.service`. To start it in a terminal, run the following command from the project root.

```bash
./start-daemon.sh
```

The service loads model files from `.runtime/voice`. Whisper Large v3 Turbo transcribes speech, llama.cpp runs Qwen to generate the response, and Piper reads it in the configured language. On the project PC, `start-daemon.sh` loads CUDA libraries for Whisper from `.runtime/voice/cuda`. When the service detects the NVIDIA GPU through Vulkan, Qwen runs with `.runtime/voice/llama-vulkan/llama-server`. Both models can also run on the CPU. [Faster Whisper](https://github.com/SYSTRAN/faster-whisper#gpu) · [llama.cpp Vulkan](https://github.com/ggml-org/llama.cpp/releases/tag/b12995)

The llama.cpp server listens on `127.0.0.1`. Conversation history stays in memory for the session. You can also ask “What time is my alarm set for?”, “Wake me up in twenty minutes”, “Mon réveil est réglé à quelle heure ?” or “Réveille-moi demain à huit heures moins le quart”. Relative alarms use elapsed time across daylight saving changes. One-shot alarms can be set up to 48 hours ahead.

### Weekly alarm

Open **Général → Réveil**, set the time and select individual days or a preset under **Répéter**. Press **Régler** to apply. With no days selected the alarm rings once. The date shown is the next occurrence in Paris. You can also say “Réveille-moi du lundi au vendredi à sept heures trente”, “Réveille-moi les lundis et mercredis à 7 h 30” or “Wake me up every weekend at eight”.

Bob stores one schedule on the board. A new alarm replaces it. Tapping during the chime dismisses only that occurrence. **Annuler le réveil** clears the schedule. The board updates the next occurrence even without the PC as long as it has power and a valid clock. A skipped local time in March is omitted. A repeated hour in October rings only on its first occurrence.

Use `--self-test` to check all three models with a synthetic phrase and `--speaker-test` to play a test phrase on the device. After restarting the PC, make sure the account running the service can still access the serial port.

## Companion controls

Open [the local panel](http://127.0.0.1:8765/) with the [automatic service](../README.md#getting-started-on-linux) running. For manual use, launch `./start-daemon.sh --panel` from the project root. An optional port number follows `--panel`. The French controls bind only to the loopback interface. Anyone with access to the local account can change them. Without the flag the HTTP server stays off. Settings persist in `.runtime/voice/companion.json`. The service owns the serial port and queues changes until Bob is free.

- **Mode réunion** defaults to on. A PipeWire client using the microphone defers voice announcements. An interrupted announcement remains pending. The microphone and speaker still work together, and alarms still ring. The extra 1.5 seconds of quiet cover brief gaps between call streams.
- **Voix** selects a Piper voice for the configured language and a local Whisper model. Model changes take effect on the next spoken request. The compact profile drops the two EQ bands specific to the globe at the next mic connection. The voice volume control leaves PC audio and alarms unchanged.
- **Lecture progressive** sends the PCM response in blocks as Piper synthesizes sentences. Qwen still finishes its text before Bob checks it and speaks. The service groups short sentences until it has at least two seconds of audio or reaches the end of the reply. A brief opening like “Yes.” can start a little later to avoid a gap before the next sentence. The activity panel reports the delay from synthesis to the first I²S block and counts how often the board waits for data because its buffer is empty. Several waits can occur during one audible gap. The default buffered mode tolerates longer pauses on a busy PC.
- **Hey Bob** requires `.runtime/voice/models/whisper-base/` in CTranslate2 format. Enabling this feature keeps Bob's microphone open at rest. The amber indicator is visible while audio streams over USB. Say “Hey Bob” or “Hé Bob” alone, wait for the listening animation and then speak. A local CPU worker detects the phrase. Detection adapts to steady background noise and pauses for calls, playback and conversations. Leave this option off for tap-only activation. **Écoute après réponse** briefly reopens the mic after a conversation turn.
- **Mémoire locale** is off by default. When enabled, say “Retiens que j’aime le jazz” or “Remember that I like jazz”. Only explicit preferences are saved, up to six short entries in `.runtime/voice/preferences.json`. This file is plain text restricted to the desktop account. Avoid dictating confidential information. Disabling memory stops its use. To erase it, use the panel or say “Oublie mes préférences” or “Forget my preferences”.
- **Écran** controls brightness, eye colour and spontaneous glances. The optional night mode dims the display and pauses idle effects from 22:00 to 07:00 Paris time. The default screen and audio controls remain available with an older firmware. New display commands, progressive speech and wake activation need the companion firmware.
- **Réactions au PC** checks compiler processes, RAM and NVIDIA load every four seconds. When enabled, ask “Quelle est la température du GPU ?” or “How much RAM is used?”. For a precise completion signal, run a job through the helper below. It runs the command locally, returns its exit code and writes only the latest expression and timestamp to `.runtime/voice/task.json`. Bob reacts to success or failure once available. Events expire after eight seconds.

```bash
python3 voice/bob_task.py -- make
python3 voice/bob_task.py --ai -- python3 train.py
```

Replace the example commands with your own. The panel cannot launch commands. Use `./start-daemon.sh --audio-only --panel` for the USB devices and controls without AI. If a voice model fails to load at startup, the daemon reports the failure and keeps the audio bridge available. Fix the model files and restart to restore conversation.

Run the Python and firmware calendar tests without a board from the project root.

```bash
PYTHONPATH=voice .runtime/voice/venv/bin/python -m unittest discover -s tests
g++ -std=c++17 -Ifirmware/theEyes tests/test_weekly.cpp -o .runtime/test-weekly
.runtime/test-weekly
```

For a live duplex check, start Bob with `--panel` on its default port, close any active calls and run `python3 tests/check_usb.py`. It plays a quiet two-second tone, opens the microphone with audio discarded, and checks that both streams return to idle.

## Use Bob as a PC speaker

On Linux with PipeWire and `pw-cat`, connect Bob over USB and start the voice service. With the current firmware, **Bob (USB)** appears in the PC's sound settings. Select it to route audio from a browser, media player, or another application. The PC controls the volume and Bob plays the audio in mono.

During playback, tap the screen or press **BOOT** to talk to Bob. Alarms also take priority over PC audio. Playback resumes when Bob is available if the application is still playing.

## Use Bob as a PC microphone

Connect Bob over USB and run the voice service on Linux with PipeWire and `pw-cat`. If your board needs USB microphone support, follow the [firmware flashing instructions](#build-and-flash) first. Select **Bob (USB)** under **Input** in your sound settings or in the app that needs a microphone. The mono input lightly reduces background noise and raises quieter speech. A limiter protects against clipping. Select **Bob (USB)** under **Output** to use Bob's speaker at the same time.

Bob sends microphone audio while an app is using the input. An amber dot at the top of the display shows when the PC microphone is active, including during simultaneous PC audio playback. Bob still shows the clock and idle animations while the PC uses the microphone. Conversations, alarms, and local MP3 playback take priority. The PC input resumes automatically when Bob is available again.

For stronger speech isolation in calls, start the **Bob (USB, voix)** input from the project root and select it as the microphone in your call app. Keep Bob's voice service running. `LADSPA_PATH` should include the directories containing `librnnoise_ladspa.so` and `fast_lookahead_limiter_1913.so` from the SWH plugins.

```bash
LADSPA_PATH="$PWD/.runtime/voice/ladspa:/usr/lib/ladspa" pipewire -c "$PWD/voice/pc_voice_filter.conf"
```

## Email and Discord notifications

Bob checks configured sources every 60 seconds by default. When available, he displays an animated envelope and announces how many new emails or messages have arrived. Each source uses its first check as the baseline. Pending announcements are stored on the PC and resume after a restart.

Configure either source or both in the `.env` file at the project root. For a new installation, run `cp .env.example .env` and then `chmod 600 .env`. You can quote values that contain spaces or a `#`. Git ignores `.env`.

- **Email.** Set `BOB_IMAP_HOST`, `BOB_IMAP_USER`, and `BOB_IMAP_PASSWORD` using your provider's IMAP settings. Bob monitors `INBOX` in read-only mode over TLS on port `993` by default. If your provider requires an app password for IMAP, use it for `BOB_IMAP_PASSWORD`. [IMAP documentation](https://docs.python.org/3/library/imaplib.html)
- **Discord.** Add a bot to your server and grant it **View Channel** and **Read Message History** in the channels you want to monitor. Set `BOB_DISCORD_BOT_TOKEN` to the bot token and `BOB_DISCORD_CHANNEL_IDS` to a comma-separated list of channel IDs. Bob monitors the configured channels the bot can access. [Discord documentation](https://docs.discord.com/developers/resources/message#get-channel-messages)

After configuring `.env`, check the connections from the project root.

```bash
./start-daemon.sh --check-notifications
```

Flash the current firmware, then restart the service with `systemctl --user restart theeyes-voice.service` or relaunch `./start-daemon.sh` if you run it in a terminal.

## Build and flash

The sketch uses Arduino-ESP32 3.2.0 and the Waveshare ST77916 driver. Build it for ESP32-S3 with USB CDC enabled, 16 MB of flash, and octal PSRAM.

With Arduino CLI installed, run the following commands from the project root.

```bash
arduino-cli core install esp32:esp32@3.2.0 \
  --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json

fqbn='esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,UploadSpeed=921600'
arduino-cli compile --fqbn "$fqbn" --output-dir /tmp/theeyes-build firmware/theEyes
arduino-cli upload --fqbn "$fqbn" --input-dir /tmp/theeyes-build --port /dev/ttyACM0 firmware/theEyes
```

Stop the service before using the serial port directly. The USB serial port accepts `status` and `state <name>` at 115200 baud. End each command with a newline. Available states are `idle`, `wake`, `listen`, `think`, `speak`, `work`, `success`, `alarm`, `offline`, `sleep`, `music`, `notification`, `worried`, `hot`, `curious`, and `yawn`.

The read-only command `duel status` reports the number of completed Duel frames and the uptime in milliseconds since boot. Take two readings during a match to measure the LCD transfer rate.

The generated `theEyes/DuelSprites.h` contains the sprite data used by the board. The rectangles and portrait crops in `firmware/duel-poses.cjs` select the frames from the 22 PNG sheets in `capcom/v1/`. Run `node firmware/pack-duel.cjs` from the project root with the `sharp` package available to rebuild the header. Normal Arduino builds use the header directly.

The read-only command `alarm next 31 450` calculates the next weekday at 07:30. The day mask uses bit 0 for Monday through bit 6 for Sunday. The last argument counts minutes after midnight. Use `alarm status` to read the saved deadline. Weekly alarms append `repeat` and their day mask to the response.

The ST77916, ES7210, and ES8311 drivers come from the Waveshare examples and are distributed under the Apache 2.0 license. [Waveshare Arduino examples](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.85C/tree/eb7b13a699fe3a1b1a23b49efc459e8caca3bd81/Arduino)
