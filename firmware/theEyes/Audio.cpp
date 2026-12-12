#include "Audio.h"

#include <Arduino.h>
#include <ESP_I2S.h>
#include <Wire.h>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include "esp_heap_caps.h"
#include "freertos/stream_buffer.h"
#include "ImaAdpcm.h"

#include "src/audio/es7210.h"
#include "src/audio/es8311.h"

namespace {
constexpr int amplifierPin = 15;
constexpr uint8_t dacAddress = 0x18;
constexpr uint8_t adcAddress = 0x40;

I2SClass speaker;
I2SClass directMicrophone;
i2s_chan_handle_t input = nullptr;
bool initialized = false;
bool hasCodecs = false;
std::atomic<Audio::Playback> playbackState{Audio::Playback::Idle};
std::atomic<bool> cancelPlayback{false};
const int16_t *playbackSamples = nullptr;
size_t playbackFrames = 0;
constexpr size_t musicCapacity = 4 * Audio::rate * sizeof(int16_t);
constexpr size_t trackPrefill = 2 * Audio::rate * sizeof(int16_t);
constexpr size_t livePrefill = 5 * ImaAdpcm::blockFrames * sizeof(int16_t);
StaticStreamBuffer_t musicBufferState;
StreamBufferHandle_t musicBuffer = nullptr;
size_t musicPrefill = trackPrefill;
std::atomic<bool> musicFinished{false};
std::atomic<int> musicPeak{0};
std::atomic<bool> sentFirstBlock{false};
std::atomic<unsigned> underruns{0};
bool streamingMusic = false;
uint32_t micStrength[2] = {};
size_t micChannel = 0;

union StereoInput {
    int16_t narrow[Audio::blockFrames * 2];
    int32_t wide[Audio::blockFrames * 2];
} samples;

bool responds(uint8_t address) {
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
}

bool configureCodecs() {
    es8311_handle_t dac = es8311_create(I2C_NUM_0, dacAddress);
    const es8311_clock_config_t clock = {false, false, true, Audio::rate * 256, Audio::rate};
    if (!dac || es8311_init(dac, &clock, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK
        || es8311_voice_volume_set(dac, 60, nullptr) != ESP_OK) {
        Serial.println("theEyes: ES8311 configuration failed");
        return false;
    }

    es7210_dev_handle_t adc = nullptr;
    es7210_i2c_config_t connection = {};
    connection.i2c_addr = adcAddress;
    es7210_codec_config_t config = {};
    config.i2s_format = ES7210_I2S_FMT_I2S;
    config.mclk_ratio = 256;
    config.sample_rate_hz = Audio::rate;
    config.bit_width = ES7210_I2S_BITS_16B;
    config.mic_bias = ES7210_MIC_BIAS_2V87;
    config.mic_gain = ES7210_MIC_GAIN_36DB;
    const bool configured = es7210_new_codec(&connection, &adc) == ESP_OK
        && es7210_config_codec(adc, &config) == ESP_OK
        && es7210_config_volume(adc, 0) == ESP_OK;
    if (!configured) {
        Serial.println("theEyes: ES7210 configuration failed");
    }
    return configured;
}

template <typename Sample>
void stereoToMono(const Sample *stereo, int16_t *mono, size_t frames, int shift) {
    // Use a smoothed level to keep a stable channel across syllables.
    uint32_t strength[2] = {};
    for (size_t frame = 0; frame < frames; ++frame) {
        strength[0] += std::abs(static_cast<int32_t>(stereo[frame * 2]) >> shift);
        strength[1] += std::abs(static_cast<int32_t>(stereo[frame * 2 + 1]) >> shift);
    }
    if (frames) {
        for (size_t channel = 0; channel < 2; ++channel) {
            micStrength[channel] = (micStrength[channel] * 7 + strength[channel] / frames) / 8;
        }
        const size_t other = 1 - micChannel;
        if (micStrength[other] > micStrength[micChannel] * 3 / 2 + 20) {
            micChannel = other;
        }
    }
    for (size_t frame = 0; frame < frames; ++frame) {
        const int32_t value = static_cast<int32_t>(stereo[frame * 2 + micChannel]) >> shift;
        mono[frame] = std::clamp<int32_t>(value, INT16_MIN, INT16_MAX);
    }
}

void amplify(bool enabled) {
    if (hasCodecs) {
        digitalWrite(amplifierPin, enabled ? HIGH : LOW);
    }
}

void playTask(void *) {
    int16_t stereo[Audio::blockFrames * 2];
    int16_t musicSamples[Audio::blockFrames];
    size_t cursor = 0;
    esp_err_t error = ESP_OK;
    if (streamingMusic) {
        while (xStreamBufferBytesAvailable(musicBuffer) < musicPrefill
               && !musicFinished.load() && !cancelPlayback.load()) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    amplify(true);
    while (!cancelPlayback.load()) {
        const int16_t *mono = nullptr;
        size_t frames = 0;
        if (streamingMusic) {
            frames = xStreamBufferReceive(musicBuffer, musicSamples, sizeof(musicSamples), pdMS_TO_TICKS(24))
                / sizeof(int16_t);
            if (!frames) {
                if (musicFinished.load()) {
                    break;
                }
                underruns.fetch_add(1);
                musicPeak.store(0);
                continue;
            }
            mono = musicSamples;
        } else {
            if (cursor >= playbackFrames) {
                break;
            }
            frames = std::min(Audio::blockFrames, playbackFrames - cursor);
            mono = playbackSamples + cursor;
        }
        int peak = 0;
        for (size_t frame = 0; frame < frames; ++frame) {
            stereo[frame * 2] = stereo[frame * 2 + 1] = mono[frame];
            if (streamingMusic) {
                peak = std::max(peak, std::abs(static_cast<int>(mono[frame])));
            }
        }
        if (streamingMusic) {
            musicPeak.store(peak);
        }
        size_t written = 0;
        error = i2s_channel_write(speaker.txChan(), stereo, frames * sizeof(int16_t) * 2, &written, 180);
        if (streamingMusic && !cursor && written) {
            sentFirstBlock.store(true);
        }
        cursor += written / (sizeof(int16_t) * 2);
        if (error != ESP_OK) {
            Serial.printf("theEyes: I2S playback %s at sample %u\n", esp_err_to_name(error), static_cast<unsigned>(cursor));
            break;
        }
    }
    if (error == ESP_OK && !cancelPlayback.load()) {
        // Keep the output enabled until the last six 240-frame DMA buffers drain.
        vTaskDelay(pdMS_TO_TICKS(115));
    }
    amplify(false);
    musicPeak.store(0);
    playbackState.store(error == ESP_OK ? Audio::Playback::Done : Audio::Playback::Failed);
    vTaskDelete(nullptr);
}

bool launchPlayback(bool music) {
    streamingMusic = music;
    cancelPlayback.store(false);
    playbackState.store(Audio::Playback::Playing);
    // Keep the speaker fed while the display is transferring its next frame.
    if (xTaskCreate(playTask, "theeyes-audio", 4096, nullptr, 3, nullptr) != pdPASS) {
        playbackState.store(Audio::Playback::Failed);
        return false;
    }
    return true;
}
}

bool Audio::begin() {
    if (initialized) {
        return true;
    }
    const bool foundDac = responds(dacAddress);
    const bool foundAdc = responds(adcAddress);
    if (foundDac != foundAdc) {
        Serial.printf("theEyes: incomplete audio codecs, ES8311=%d ES7210=%d\n", foundDac, foundAdc);
        return false;
    }

    hasCodecs = foundDac;
    if (hasCodecs) {
        pinMode(amplifierPin, OUTPUT);
        digitalWrite(amplifierPin, LOW);
    }
    speaker.setPins(48, 38, 47, hasCodecs ? 39 : -1, hasCodecs ? 2 : -1);
    if (!speaker.begin(I2S_MODE_STD, rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
        Serial.println("theEyes: speaker I2S initialization failed");
        return false;
    }

    if (hasCodecs) {
        if (!configureCodecs()) {
            speaker.end();
            return false;
        }
        input = speaker.rxChan();
    } else {
        directMicrophone.setPins(15, 2, -1, 39);
        if (!directMicrophone.begin(I2S_MODE_STD, rate, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO)) {
            Serial.println("theEyes: microphone I2S initialization failed");
            speaker.end();
            return false;
        }
        input = directMicrophone.rxChan();
    }
    initialized = true;
    return true;
}

const char *Audio::revision() {
    return hasCodecs ? "v2" : "v1";
}

void Audio::discardInput() {
    micStrength[0] = micStrength[1] = 0;
    micChannel = 0;
    size_t readBytes = 0;
    for (unsigned block = 0; block < 7; ++block) {
        i2s_channel_read(input, &samples, sizeof(samples), &readBytes, 0);
        if (readBytes == 0) {
            break;
        }
    }
}

size_t Audio::read(int16_t *mono, size_t frames) {
    frames = std::min(frames, blockFrames);
    const size_t bytesPerFrame = hasCodecs ? sizeof(int16_t) * 2 : sizeof(int32_t) * 2;
    size_t readBytes = 0;
    i2s_channel_read(input, &samples, frames * bytesPerFrame, &readBytes, 0);
    const size_t received = readBytes / bytesPerFrame;
    if (hasCodecs) {
        stereoToMono(samples.narrow, mono, received, 0);
    } else {
        stereoToMono(samples.wide, mono, received, 15);
    }
    return received;
}

bool Audio::startPlayback(const int16_t *mono, size_t frames) {
    if (!initialized || playbackState.load() == Playback::Playing) {
        return false;
    }
    playbackSamples = mono;
    playbackFrames = frames;
    return launchPlayback(false);
}

bool Audio::startMusic(bool live) {
    if (!initialized || playbackState.load() == Playback::Playing) {
        return false;
    }
    if (!musicBuffer) {
        auto *storage = static_cast<uint8_t *>(heap_caps_malloc(musicCapacity + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!storage) {
            return false;
        }
        musicBuffer = xStreamBufferCreateStatic(musicCapacity + 1, 1, storage, &musicBufferState);
        if (!musicBuffer) {
            heap_caps_free(storage);
            return false;
        }
    }
    xStreamBufferReset(musicBuffer);
    sentFirstBlock.store(false);
    musicPrefill = live ? livePrefill : trackPrefill;
    musicFinished.store(false);
    musicPeak.store(0);
    underruns.store(0);
    return launchPlayback(true);
}

bool Audio::appendMusic(const uint8_t *pcm, size_t bytes) {
    return !musicFinished.load() && xStreamBufferSpacesAvailable(musicBuffer) >= bytes
        && xStreamBufferSend(musicBuffer, pcm, bytes, 0) == bytes;
}

bool Audio::appendMusicAdpcm(const uint8_t *blocks, size_t bytes) {
    static int16_t pcm[ImaAdpcm::blockFrames * ImaAdpcm::blocksPerPacket];
    const size_t count = bytes / ImaAdpcm::blockBytes;
    const size_t decodedBytes = count * ImaAdpcm::blockFrames * sizeof(int16_t);
    if (xStreamBufferSpacesAvailable(musicBuffer) < decodedBytes) {
        return false;
    }
    for (size_t block = 0; block < count; ++block) {
        if (!ImaAdpcm::decode(blocks + block * ImaAdpcm::blockBytes, pcm + block * ImaAdpcm::blockFrames)) {
            return false;
        }
    }
    return appendMusic(reinterpret_cast<const uint8_t *>(pcm), decodedBytes);
}

void Audio::finishMusic() {
    musicFinished.store(true);
}

float Audio::musicLevel() {
    return std::min(1.0f, musicPeak.load() / 19000.0f);
}

bool Audio::streamStarted() {
    return sentFirstBlock.load();
}

unsigned Audio::musicUnderruns() {
    return underruns.load();
}

Audio::Playback Audio::playback() {
    return playbackState.load();
}

void Audio::stopPlayback() {
    cancelPlayback.store(true);
    while (playbackState.load() == Playback::Playing) {
        delay(5);
    }
}
