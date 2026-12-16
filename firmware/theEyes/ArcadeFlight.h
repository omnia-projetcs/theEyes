#pragma once

namespace ArcadeFlight {
constexpr int tickMs = 20;
constexpr int armor = 5, boostMs = 4400;
constexpr int bossStartMs = 50000, bossHp = 96, bossPoints = 2000;
constexpr int podOffset = 28;
constexpr int bossCycle(int ms) {
    return (ms - bossStartMs - 1800) % 1200;
}

struct Point { int x, y; };
struct Shot {
    Point pos;
    int damage;
    bool hostile;
};
struct Plane {
    Point pos;
    int bank, hp, hitAt, destroyedAt;
    bool heavy, blast;
};
struct Round {
    int ms = -tickMs;
    int score, poweredUntil, pickupAt;
    Plane player, enemies[6], boss;
    Point bossImpact;
    Shot shots[32];
    Point bonus;
    bool falling;
};

const Round &advance(int elapsedMs);
}
