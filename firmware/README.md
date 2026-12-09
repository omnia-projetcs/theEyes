# Bob firmware for the Waveshare ESP32-S3-Touch-LCD-1.85C

See the main README for the [hardware references](../README.md#hardware) and [Linux setup](../README.md#getting-started-on-linux).

## Display and animations

The images and GIFs below use frames rendered directly from the firmware.

![Twelve screen views showing idle, wake, listening, thinking, speaking, working, success, alarm, offline, sleep, music, and notification](../docs/images/avatar-states.png)

In demo mode, tap the screen to cycle through the avatar states. While Bob records a voice request, a band of light sweeps down both eyes. The eyes move while Bob thinks, and the waveform in the middle of the face follows his voice as he speaks. During music playback, five amber bars rise and fall with the audio level.

After one minute of inactivity, Bob closes his eyes and shows the time in Paris. The display updates every minute, and the USB service syncs the clock from the PC.

![Animated clock showing snow, rain, sun, falling leaves, Santa crossing the screen, and a swinging alarm bell](../docs/images/clock-animations.gif)

After three minutes of inactivity, a five-second translucent animation appears behind the clock. It repeats every three minutes while Bob stays asleep. The clock month determines the effect. Bob shows snow from December through February, rain from March through May, sun from June through August, and falling leaves from September through November.

While the clock is visible, a translucent seasonal visitor crosses behind it every thirty seconds. Each pass lasts three seconds and starts from a different edge than the previous one. A little elf runs past from March through May, a flock of swallows flies by from June through August, and a squirrel bounds across in September and November. In October, the Grim Reaper glides by with a sickle. Santa runs across with a bag of gifts in December.

![Animated excerpts from the space, maze, and snake demos](../docs/images/arcade-demos.gif)

After five minutes of inactivity, Bob shows the space demo for one minute and returns to the clock. Every five minutes, the next demo starts, cycling through space, maze chase, and snake. Each demo is followed by four minutes of clock display. Tap to wake Bob during a demo. A ringing alarm takes over the screen.

In the maze chase, a rover collects pellets while three drones try to catch it. Power cells let the rover tag the drones and send them back to their starting points. The demo tracks score and lives, refills the maze when the rover clears it, and starts a fresh game after the last life is lost.

## Talk to Bob

Keep the device connected over USB. With the voice service running on the PC, tap the screen and ask your question in English, or in French if you set `BOB_LANGUAGE=french` in `.env`. Pause briefly when you finish, or tap again to stop recording. After an error, Bob reopens the microphone so you can repeat yourself.

When Bob is on, the side **BOOT** button does the same thing as tapping the screen. Use it to start or stop recording, interrupt playback, dismiss an alarm, or cycle through the animations in demo mode. [Waveshare board documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C#onboard-resources)

Say “Play some music” in English or “Mets de la musique” in French to shuffle MP3s from `/home/nico/Musique` and its subdirectories. Tap the screen to stop the music and open the microphone. The PC uses FFmpeg to read the files and sends compressed audio over USB for Bob to decode and play.

Say “Set an alarm for seven thirty”, “Wake me up tomorrow at eight”, or “At midnight”. In French, say “Mets une alarme à sept heures trente”, “Réveille-moi demain à huit heures”, or “À minuit”. Bob confirms the alarm in Paris time. If you give only a time, Bob picks the next occurrence. Setting an alarm replaces the previous one. A small bell below the clock shows when an alarm is set. Say “Cancel the alarm” or “Annule l’alarme” to cancel the alarm and remove the bell. When the alarm rings, the bell swings. Tap anywhere on the screen to silence it. The alarm stops automatically after 45 seconds.

If Bob runs under systemd, check the service with `systemctl --user status theeyes-voice.service`. To start it in a terminal, run the following command from the project root.

```bash
./start-daemon.sh
```

The service loads model files from `.runtime/voice`. Whisper Large v3 Turbo transcribes speech, llama.cpp runs Qwen to generate the response, and Piper reads it in the configured language. On the project PC, `start-daemon.sh` loads CUDA libraries for Whisper from `.runtime/voice/cuda`. When the service detects the NVIDIA GPU through Vulkan, Qwen runs with `.runtime/voice/llama-vulkan/llama-server`. Both models can also run on the CPU. [Faster Whisper](https://github.com/SYSTRAN/faster-whisper#gpu) · [llama.cpp Vulkan](https://github.com/ggml-org/llama.cpp/releases/tag/b12995)

The llama.cpp server listens on `127.0.0.1`. Conversation history stays in memory for the session.

Use `--self-test` to check all three models with a synthetic phrase and `--speaker-test` to play a test phrase on the device. After restarting the PC, make sure the account running the service can still access the serial port.

## Use Bob as a PC speaker

On Linux with PipeWire and `pw-cat`, connect Bob over USB and start the voice service. With the current firmware, **Bob (USB)** appears in the PC's sound settings. Select it to route audio from a browser, media player, or another application. The PC controls the volume and Bob plays the audio in mono.

During playback, tap the screen or press **BOOT** to talk to Bob. Alarms also take priority over PC audio. Playback resumes when Bob is available if the application is still playing.

## Use Bob as a PC microphone

Connect Bob over USB and run the voice service on Linux with PipeWire and `pw-cat`. If your board needs USB microphone support, follow the [firmware flashing instructions](#build-and-flash) first. Select **Bob (USB)** under **Input** in your sound settings or in the app that needs a microphone. Select **Bob (USB)** under **Output** to use Bob's speaker at the same time. Both streams are mono.

Bob sends microphone audio while an app is using the input. An amber dot at the top of the display shows when the PC microphone is active, including during simultaneous PC audio playback. Bob still shows the clock and idle animations while the PC uses the microphone. Conversations, alarms, and local MP3 playback take priority. The PC input resumes automatically when Bob is available again.

### Echo cancellation and noise reduction

When PipeWire's WebRTC echo cancellation module is available, the voice service uses audio routed to the **Bob (USB)** output as the echo reference and reduces background noise on the microphone input. **Bob (USB, brut)** exposes the raw signal for comparison. If the filter cannot start, the **Bob (USB)** input provides the raw signal and the voice service logs the failure. [PipeWire echo cancellation](https://pipewire.pages.freedesktop.org/pipewire/page_module_echo_cancel.html)

PC playback through Bob fades down by 9 dB while an app uses his microphone and returns to the previous level when capture stops.

### Use headphones during a call

Select **Bob (USB, casque)** as the microphone and your headphones as the output. This input applies RNNoise directly to Bob's microphone to reduce keyboard noise and other background sounds. If you use Bob's speaker, choose **Bob (USB)** for the input and output so the microphone can use the speaker signal for echo cancellation.

On Linux, install the RNNoise LADSPA plugin and start the headset filter with `pipewire -c "$PWD/voice/pc_headset_filter.conf"` from the project root. Set `LADSPA_PATH` to the directory containing `librnnoise_ladspa.so` if you installed it outside the system LADSPA directories. Keep Bob's voice service running so the filter can use **Bob (USB, brut)** as its input. [RNNoise LADSPA releases](https://github.com/werman/noise-suppression-for-voice/releases)

### Test microphone filtering

Run the test from the project root with the voice service running and `pw-cat` and `pw-dump` available. Check that both microphone inputs appear in PipeWire and pause other audio on Bob. The test plays a seven-second signal with brief pauses through Bob's speaker and captures both inputs in memory.

```bash
.runtime/voice/venv/bin/python voice/test_pc_microphone.py
```

The test reports the reduction in speaker echo during playback and in room noise while the speaker is quiet. Both inputs hear the same playback at the reduced duplex volume, so the results measure the microphone filter's effect. The test requires at least **3 dB** of echo reduction. Measurements vary with volume, placement, and room acoustics.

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

The USB serial port accepts `status` and `state <name>` at 115200 baud. End each command with a newline. Available states are `idle`, `wake`, `listen`, `think`, `speak`, `work`, `success`, `alarm`, `offline`, `sleep`, `music`, and `notification`.

The ST77916, ES7210, and ES8311 drivers come from the Waveshare examples and are distributed under the Apache 2.0 license. [Waveshare Arduino examples](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.85C/tree/eb7b13a699fe3a1b1a23b49efc459e8caca3bd81/Arduino)
