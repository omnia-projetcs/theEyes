#pragma once

#include <stddef.h>
#include <stdint.h>

namespace Audio {
constexpr uint32_t rate = 16000;
constexpr size_t blockFrames = 320;
enum class Playback { Idle, Playing, Done, Failed };

bool begin();
const char *revision();
void discardInput();
size_t read(int16_t *mono, size_t frames);
bool startPlayback(const int16_t *mono, size_t frames);
bool startMusic(bool live = false);
bool appendMusic(const uint8_t *pcm, size_t bytes);
bool appendMusicAdpcm(const uint8_t *blocks, size_t bytes);
void finishMusic();
float musicLevel();
bool streamStarted();
unsigned musicUnderruns();
Playback playback();
void stopPlayback();
}
