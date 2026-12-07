#pragma once

#include <array>
#include <cstdint>

namespace ArcadeMaze {
constexpr int side = 13;
constexpr int cellCount = side * side;
constexpr uint32_t stepMs = 150;
constexpr uint32_t powerSteps = 24;
constexpr uint32_t hitSteps = 5;
constexpr unsigned droneCount = 3;
constexpr unsigned startingLives = 3;
using Cell = uint8_t;

enum class Direction : uint8_t { Right, Down, Left, Up };
enum class Pause : uint8_t { None, Hit, Cleared };

struct Motion {
    Cell from;
    Cell to;
    Direction facing;
};

struct Drone {
    Motion motion;
    uint32_t releaseAt;
    bool returning;
};

struct Round {
    std::array<char, cellCount> pickups;
    std::array<Cell, 6> recent;
    Motion runner;
    std::array<Drone, droneCount> drones;
    uint32_t step;
    uint32_t poweredUntil;
    uint32_t resumeAt;
    unsigned score;
    unsigned remaining;
    unsigned lives;
    Pause pause;
};

char tile(int column, int row);
const Round &advance(uint32_t elapsedMs);
}
