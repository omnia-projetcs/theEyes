#pragma once

#include <stdint.h>

namespace Avatar {
constexpr uint32_t sleepDurationMs = 1500;
constexpr uint32_t seasonDurationMs = 5000;
constexpr uint32_t visitorDurationMs = 3000;
constexpr uint32_t catDurationMs = 18000;
constexpr uint32_t arcadeDurationMs = 60 * 1000;
constexpr uint8_t visitorDirections = 8;
enum class State : uint8_t {
    Idle, Wake, Listen, Think, Speak, Work, Success, Alarm, Offline, Sleep, Music, Notification,
    Worried, Hot, Curious, Yawn, Count
};
enum class ClockBell : uint8_t { Hidden, Pending, Ringing };
enum class Season : uint8_t { None, Winter, Spring, Summer, Autumn };
enum class ClockVisitor : uint8_t { None, Santa, Elf, Swallows, Squirrel, Reaper };
enum class CatScene : uint8_t { Butterfly, Nap, Wash, Stretch, Count };
enum class ArcadeGame : uint8_t { Space, Maze, Snake, Duel, Flight, Tower, Summit, Flappy, Quest, Quest3D, Fractal, Count };

constexpr bool compactArcade(ArcadeGame game) {
    return game == ArcadeGame::Duel || game == ArcadeGame::Flappy || game == ArcadeGame::Fractal;
}

struct SeasonFrame {
    Season season = Season::None;
    uint32_t elapsedMs = 0;
};

struct VisitorFrame {
    ClockVisitor visitor = ClockVisitor::None;
    uint32_t elapsedMs = visitorDurationMs;
    uint8_t direction = visitorDirections;
    int8_t laneOffset = 0;
};

struct CatFrame {
    uint32_t elapsedMs = catDurationMs;
    bool mirrored = false;
    CatScene scene = CatScene::Butterfly;
};

const char *name(State state);
uint32_t frameTime(State state, uint32_t elapsedMs);
Season seasonForMonth(int zeroBasedMonth);
ClockVisitor visitorForMonth(int zeroBasedMonth);
void render(uint16_t *pixels, State state, uint32_t timeMs, float voiceLevel = -1, uint32_t eyeColor = 0);
// Fast scenes can defer 2x expansion to the LCD transfer.
void renderArcade(uint16_t *pixels, ArcadeGame game, uint32_t elapsedMs, bool deferExpansion = false,
                  bool alternateDuel = false, uint32_t seed = 0);
void renderClock(uint16_t *pixels, int hour, int minute, ClockBell bell = ClockBell::Hidden,
                 uint32_t bellTimeMs = 0, SeasonFrame weather = {}, VisitorFrame visitor = {}, CatFrame cat = {});
void renderAlarmSwitch(uint16_t *pixels, int minuteOfDay, bool enabled);
void renderPcMicrophoneIndicator(uint16_t *pixels);
}
