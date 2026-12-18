#pragma once

#include "ArcadeCanvas.h"
#include <iterator>

// Both versions play the same encounters, impacts and finishing attack.
namespace QuestTimeline {
using ArcadeArt::wave;
inline int ramp(int t, int duration, int distance) {
    return std::clamp(t, 0, duration) * distance / duration;
}
enum Stage { Meadow, Ruins, Crystal, Citadel, Abyss };
constexpr int crossing = 9000, finale = 19600;
enum Action { Arrow, Spell, Slash, Rush, Fire, Trinity };
struct Beat {
    int time;
    Action action;
    bool rear = false;

    int damage() const {
        return action == Trinity ? 100 : action == Arrow ? 7 : action == Spell ? 11 : 10;
    }
};

// A beat marks contact. Windup, travel, recoil, HUD and particles all use
// signed time from this same instant, including when seeking in the preview.
inline constexpr Beat waves[][7] = {
    {{1600,Arrow,true},{2470,Rush},{3380,Spell,true},{4410,Slash},{5410,Rush},{6370,Arrow},{7430,Slash}},
    {{1440,Rush},{2450,Spell,true},{3420,Arrow,true},{4210,Rush},{5240,Slash},{6320,Arrow},{7460,Spell}},
    {{1540,Spell,true},{2310,Rush},{3300,Arrow,true},{4250,Spell},{5280,Rush},{6440,Arrow},{7390,Slash}},
    {{1570,Arrow,true},{2380,Rush},{3470,Spell,true},{4520,Slash},{5700,Rush},{6650,Spell},{7570,Slash}}
};
inline constexpr Beat battle[] = {
    {2450,Fire},{3330,Arrow},{4250,Slash},{5450,Rush},{6580,Spell},{7450,Arrow},
    {8430,Fire},{9300,Slash},{10400,Rush},{11500,Spell},{12300,Arrow},
    {13300,Slash},{14550,Fire},{15550,Rush},{finale,Trinity}
};
struct Fight {
    Stage stage;
    int t;
    int dx = 0, dy = 0;
    int age[6] = {60000,60000,60000,60000,60000,60000};
    int front = 60000, rear = 60000, flash = 0, damage = 0;
    const Beat *beats;
    int count;

    explicit Fight(int ms) : stage(Stage(std::min(ms / crossing, int(Abyss)))), t(ms - stage * crossing) {
        beats = stage == Abyss ? battle : waves[stage];
        count = stage == Abyss ? int(std::size(battle)) : int(std::size(waves[0]));
        for (int i = 0; i < count; ++i) {
            const auto &b = beats[i];
            const int d = t - b.time;
            if (std::abs(d) < std::abs(age[b.action])) age[b.action] = d;
            if (d < 0) continue;
            const bool hit = b.action != Rush && b.action != Fire;
            if (hit) {
                (b.rear ? rear : front) = d;
                damage += b.damage();
            }
            const int kick = b.action == Trinity ? 8 : b.action == Arrow ? 1 : stage >= Citadel ? 4 : 2;
            const int length = b.action == Trinity ? 660 : 240;
            if (d < length) {
                const int strength = kick - d * kick / length;
                dx = strength * (d / 39 % 2 ? -1 : 1);
                dy = wave(strength, d / 16.0f);
                flash = ramp(length - d, length, b.action == Trinity ? 238 : hit ? 54 : 26);
            }
        }
    }
};
}
