#pragma once

#include <stdint.h>

namespace Avatar {
constexpr uint32_t sleepDurationMs = 1500;
constexpr uint32_t seasonDurationMs = 5000;
constexpr uint32_t santaDurationMs = 3000;
constexpr uint32_t arcadeDurationMs = 60 * 1000;
constexpr uint8_t santaDirections = 8;
enum class State : uint8_t {
    Idle, Wake, Listen, Think, Speak, Work, Success, Alarm, Offline, Sleep, Music, Notification, Count
};
enum class ClockBell : uint8_t { Hidden, Pending, Ringing };
enum class Season : uint8_t { None, Winter, Spring, Summer, Autumn };
enum class ArcadeGame : uint8_t { Space, Maze, Snake, Count };

struct SeasonFrame {
    Season season = Season::None;
    uint32_t elapsedMs = 0;
};

struct SantaFrame {
    uint32_t elapsedMs = santaDurationMs;
    uint8_t direction = 0;
    int8_t laneOffset = 0;
};

const char *name(State state);
uint32_t frameTime(State state, uint32_t elapsedMs);
Season seasonForMonth(int zeroBasedMonth);
void render(uint16_t *pixels, State state, uint32_t timeMs, float voiceLevel = -1);
void renderArcade(uint16_t *pixels, ArcadeGame game, uint32_t elapsedMs);
void renderClock(uint16_t *pixels, int hour, int minute, ClockBell bell = ClockBell::Hidden,
                 uint32_t bellTimeMs = 0, SeasonFrame weather = {}, SantaFrame santa = {});
void renderPcMicrophoneIndicator(uint16_t *pixels);
}
