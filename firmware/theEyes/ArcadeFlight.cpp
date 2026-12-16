#include "ArcadeFlight.h"

#include <algorithm>
#include <cmath>

namespace ArcadeFlight {
namespace {
constexpr int waveMs = 10000;
constexpr int entry[] = {0, 1120, 2120, 3240, 4280, 5800};
constexpr int never = -10000;

int swing(int size, float angle) {
    return static_cast<int>(std::lround(size * std::sin(angle)));
}

void move(Plane &plane, int x, int y) {
    if (x != plane.pos.x) plane.bank = x > plane.pos.x ? 1 : -1;
    plane.pos = {x, y};
}

void fire(Round &r, int x, int y, bool hostile, int damage = 1) {
    for (auto &s : r.shots) {
        if (s.damage) continue;
        s = {{x, y}, damage, hostile};
        return;
    }
}

bool touches(const Plane &plane, Point p) {
    const int dx = std::abs(p.x - plane.pos.x), dy = std::abs(p.y - plane.pos.y);
    return plane.hp && ((dx <= 5 && dy <= (plane.heavy ? 14 : 9))
        || (dx <= (plane.heavy ? 21 : 12) && dy <= 5));
}

void damage(Round &r, Plane &plane, const Shot &shot) {
    const bool boss = &plane == &r.boss;
    const int before = plane.hp;
    plane.hitAt = r.ms;
    plane.hp = std::max(0, plane.hp - shot.damage);
    if (boss) {
        r.bossImpact = {shot.pos.x - plane.pos.x, shot.pos.y - plane.pos.y};
        if (before > bossHp / 2 && plane.hp <= bossHp / 2) {
            r.bonus = {plane.pos.x, plane.pos.y + 21};
            r.falling = true;
        }
    }
    if (plane.hp) return;
    plane.destroyedAt = r.ms;
    plane.blast = shot.damage > 1 || plane.heavy;
    if (shot.hostile) return;
    if (boss) {
        r.score += bossPoints;
        return;
    }
    r.score += plane.heavy ? 500 : 100;
    if (!r.falling && r.ms >= r.poweredUntil) {
        r.bonus = plane.pos;
        r.falling = true;
    }
}

void updatePilot(Round &r) {
    const int ms = r.ms;
    auto &pilot = r.player;
    if (!pilot.hp && ms - pilot.destroyedAt >= 900) {
        pilot.hp = armor;
        pilot.hitAt = ms;
    }
    if (r.falling) r.bonus.y += r.bonus.y < 76 ? 2 : 1;
    if (pilot.hp) {
        move(pilot, 90 + swing(37, ms / 1020.f) + swing(10, ms / 380.f), 135 + swing(8, ms / 740.f));
        if (r.falling) {
            // The capsule drifts toward the pilot but must touch the plane to activate.
            r.bonus.x += std::clamp(pilot.pos.x - r.bonus.x, -2, 2);
            if (touches(pilot, r.bonus)) {
                r.falling = false;
                r.pickupAt = ms;
                r.poweredUntil = ms + boostMs;
                pilot.hp = std::min(armor, pilot.hp + 1);
            }
        }
        const bool boost = ms < r.poweredUntil;
        if ((ms <= bossStartMs || r.boss.hp) && ms % (boost ? 140 : 200) == 0) {
            for (int d : {-1, 1}) fire(r, pilot.pos.x + d * 10, pilot.pos.y - 10, false, boost ? 2 : 1);
            if (boost) fire(r, pilot.pos.x, pilot.pos.y - 15, false, 2);
        }
    }
    if (r.bonus.y > 185) r.falling = false;
}

void updateEnemies(Round &r) {
    const int ms = r.ms, wave = ms / waveMs;
    for (int i = 0; i < 6; ++i) {
        auto &e = r.enemies[i];
        const int t = ms % waveMs - entry[i];
        const bool heavy = i == 5;
        if (!t) e = {{}, 0, heavy ? 18 : 4, never, never, heavy, false};
        if (!e.hp) continue;
        const int dir = (wave + i) % 2 ? -1 : 1;
        int x = 90 + dir * swing(heavy ? 37 : 48, t / (heavy ? 920.f : 700.f) + wave * 1.4f + i);
        int y = heavy ? std::min(55, t / 12 - 16) + swing(6, t / 270.f)
                      : -10 + t / 22 + swing(5, t / 250.f);
        // Missed planes peel away at the edge instead of exploding on a timer.
        if (heavy) y -= std::max(0, t - 3520) / 7;
        else x += dir * std::max(0, t - 2250) / 6;
        move(e, x, y);
        if (y < -20 || x < -16 || x > 196) {
            e.hp = 0;
            continue;
        }
        if (t >= 840 && t < (heavy ? 3500 : 2250) && (t - 840) % (heavy ? 480 : 920) == 0) {
            if (heavy) {
                for (int d : {-1, 1}) fire(r, x + d * 10, y + 10, true);
            } else fire(r, x, y + 9, true);
        }
    }
}

// The final wave is a single flying wing. The two pods and the central
// fuselage extend below the leading edge and can be hit independently.
bool touchesBoss(const Plane &boss, Point p) {
    if (!boss.hp || boss.pos.y < 42) return false;
    const int dx = std::abs(p.x - boss.pos.x), dy = p.y - boss.pos.y;
    return (dx <= 11 && std::abs(dy) <= 21)
        || (std::abs(dx - podOffset) <= 7 && std::abs(dy) <= 15)
        || (dx <= 48 && std::abs(dy + dx / 3) <= 9);
}

void updateBoss(Round &r) {
    auto &boss = r.boss;
    const int t = r.ms - bossStartMs;
    if (!t) boss = {{90, -28}, 0, bossHp, never, never, true, false};
    if (!boss.hp) return;
    const int flight = std::max(0, t - 1400);
    const int x = 90 + swing(23, flight / 830.f);
    const int y = std::min(65, t / 15 - 28) + swing(4, flight / 340.f);
    move(boss, x, y);
    if (t < 1800) return;
    const int cycle = bossCycle(r.ms);
    if (cycle == 0 || cycle == 200)
        for (int d : {-1, 1}) fire(r, x + d * podOffset, y + 16, true);
    if (boss.hp <= bossHp / 2 && (cycle == 600 || cycle == 760))
        for (int d : {-1, 0, 1}) fire(r, x + d * 10, y + 21, true);
}

void tick(Round &r) {
    r.ms += tickMs;
    updatePilot(r);
    if (r.ms < bossStartMs) updateEnemies(r);
    else updateBoss(r);
    for (auto &s : r.shots) {
        if (!s.damage) continue;
        // The launch position fixes the column, even while either plane turns.
        s.pos.y += s.hostile ? 3 : -5;
        if (s.pos.y < -6 || s.pos.y > 186) {
            s.damage = 0;
            continue;
        }
        if (s.hostile) {
            if (touches(r.player, s.pos)) {
                if (r.ms - r.player.hitAt >= 720) damage(r, r.player, s);
                s.damage = 0;
            }
        } else if (r.ms >= bossStartMs) {
            if (touchesBoss(r.boss, s.pos)) {
                damage(r, r.boss, s);
                s.damage = 0;
            }
        } else {
            for (auto &e : r.enemies) {
                // Wait for the plane to clear the score panel on entry.
                if (e.pos.y < 30 || !touches(e, s.pos)) continue;
                damage(r, e, s);
                s.damage = 0;
                break;
            }
        }
    }
}
}

// The panel can restart the demo or skip frames. All collisions still use the
// same fixed steps, independently of LCD refresh and microphone redraws.
const Round &advance(int elapsedMs) {
    static Round r{};
    if (r.ms < 0 || elapsedMs < r.ms) {
        r = {};
        r.player = {{90, 135}, 0, armor, never, never, true, false};
        r.pickupAt = never;
        for (auto &e : r.enemies) e.destroyedAt = never;
    }
    while (r.ms + tickMs <= elapsedMs) tick(r);
    return r;
}
}
