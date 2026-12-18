#include "ArcadeScenes.h"
#include "ArcadeFlight.h"
#include "ArcadeCanvas.h"
#include "ArcadeQuest.h"
#include "ArcadeQuest3D.h"
#include "DuelSprites.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
using namespace ArcadeArt;

// Four bouts on the waterfront. Positions, contacts and the two life bars all
// use the same timeline, so a late frame never slows down the choreography.
namespace Battle {
using namespace DuelSprites;

struct Accent { Color shadow, base, light; };
constexpr Accent accents[] = {
    {0x884530, 0xED7732, 0xFFF9A8}, // Sagat
    {0x9F582B, 0xFFC638, 0xFFFFDC}, // Anakaris
    {0xA53B25, 0xFF6431, 0xFFDB42}, // Dhalsim
    {0x4B156D, 0xAE32ED, 0xFF96EC}, // Bison
    {0x134890, 0x1B9BFF, 0x96FFFF}, // Ryu
    {0x9D2438, 0xE9373D, 0xFFE95C}, // Zangief
    {0x29419B, 0x50ACFD, 0xFFF784}, // Cable
    {0x143476, 0x167AFF, 0x91E5FF}, // Captain
    {0x812946, 0xE33740, 0x8DE4FF}, // Colossus
    {0x962939, 0xFF4345, 0xFFE785}, // Cyclops
    {0x21583F, 0x3CDD39, 0xD5FF65}, // Hulk
    {0x8E2732, 0xDA4838, 0xFFA84D}, // Juggernaut
    {0x582174, 0xC229C6, 0xFF8CFA}, // Magneto
    {0x372476, 0x946CF5, 0x5CFFFF}, // Sentinel
    {0x9E153B, 0xF33147, 0x89E2FF}, // SpiderMan
    {0x254E91, 0x4FAAFF, 0xE2FFFF}, // Storm
    {0xAC501C, 0xFFAA05, 0xFFF978}, // Wolverine
    {0x931A30, 0xFF442B, 0xFFE664}, // Iron Man
    {0x124581, 0x429BEE, 0xFDFFFF}, // E. Honda
    {0x377818, 0x80F321, 0xFFFF98}, // Blanka
    {0x4E207F, 0x9762F8, 0x9EFFEB}, // Spiral
    {0x143674, 0x3D87EB, 0xD5F9FF}  // Venom
};
static_assert(sizeof(accents) / sizeof(*accents) == HeroCount);

constexpr Hero member(int side, int round, int slot) {
    constexpr Hero rosters[4][2][4] = {
        {{SpiderMan, Storm, Wolverine, Hulk}, {Ryu, Sagat, Bison, Zangief}},
        {{Hulk, Captain, Cyclops, Storm}, {Juggernaut, IronMan, Cable, Magneto}},
        {{Ryu, Dhalsim, Honda, Blanka}, {Sentinel, Colossus, Wolverine, Captain}},
        {{Captain, Spiral, Venom, SpiderMan}, {Magneto, Anakaris, Hulk, Wolverine}}
    };
    return rosters[round][side][slot];
}

void heroSprite(const Canvas &c, Hero id, int x, int foot, int dir, const Frame &frame, int step = 1, Color tint = 0) {
    const auto &hero = characters[id];
    const int left = x - dir * (frame.pivot / step);
    const int top = foot - frame.height / step + 1;
    for (int row = 0; row < frame.height; row += step) {
        const char *line = frame.pixels + row * frame.width;
        for (int u = 0; u < frame.width;) {
            const char cell = line[u];
            const int start = u;
            do { u += step; } while (u < frame.width && line[u] == cell);
            if (cell == '.') continue;
            const int dx = dir > 0 ? start / step : 1 - u / step;
            c.box(left + dx, top + row / step, (u - start) / step, 1, tint ? tint : hero.palette[cell - 'A']);
        }
    }
}

void portrait(const Canvas &c, Hero id, int x, int foot, int dir, int step = 1) {
    heroSprite(c, id, x, foot, dir, {characters[id].face, 24, 24, 12, 0}, step);
}

void waterfront(const Canvas &c, int ms, int round) {
    struct Dusk { Color high, low, horizon, sun, far, near, edge; };
    constexpr Dusk skies[] = {
        {0x251643, 0xBB4377, 0xFFAF62, 0xFFF1AA, 0xAE4564, 0x522855, 0xFF946E},
        {0x060F35, 0x234A99, 0x62E4DA, 0xD5FFEF, 0x2879AD, 0x22397B, 0x42D7F0},
        {0x220E47, 0x713FB4, 0xFA92B5, 0xFFF3D2, 0x9C55A0, 0x492F7B, 0xFE80C1},
        {0x28225E, 0xCB596C, 0xFFDA7C, 0xFFFFCE, 0xBF654E, 0x73335B, 0xFFB259}
    };
    const auto &s = skies[round];
    for (int y = 0; y < 94; y += 2)
        c.box(0, y, width, 2, y < 50 ? mix(s.high, s.low, y * 5) : mix(s.low, s.horizon, (y - 50) * 6));
    const int sun = round == 1 ? 108 : round == 2 ? 72 : 90;
    for (int i = 0; i < 32; ++i) {
        const int x = i * 67 % 180, y = 8 + i * 17 % 42;
        c.box(x, y, 1, 1, (ms / 240 + i) % 6 ? s.edge : white);
    }
    c.oval(sun, 62, 22, 22, mix(s.low, s.sun, 92));
    c.oval(sun, 62, 19, 19, s.sun);
    if (round == 1 || round == 2) {
        c.oval(sun + 8, 57, 4, 3, mix(s.horizon, s.sun, 175));
        c.oval(sun + 5, 51, 2, 2, mix(s.horizon, s.sun, 185));
    } else {
        for (int i = 0; i < 5; ++i) c.box(sun - 22, 66 + i * 3, 45, 1 + i / 3, mix(s.edge, s.sun, i * 24));
    }
    // Distant ridges, then either a skyline or tiered temple roofs.
    for (int x = 0; x < width; x += 2) {
        const int h = 74 + (90 - std::abs(x - 90)) / 6 + std::abs(x % 34 - 17) / 3;
        c.box(x, h, 2, 95 - h, s.far);
    }
    for (int side : {-1, 1}) {
        for (int i = 0; i < 12; ++i) {
            const int x = 90 + side * (13 + i * 7);
            const int y = 91 - ((i * (side + 4) + round * 3) % 9) - i * 2;
            c.box(x - 4, y, 8, 96 - y, s.near);
            if (round < 2) {
                c.box(x - 2, y - 3, 4, 4, s.near);
                c.box(x - 1, y - 7, 1, 5, s.near);
                for (int j = 0; j < 5; ++j)
                    c.box(x - 3 + j % 2 * 4, y + 2 + j * 2, 2, 1, (i + j) % 3 ? s.edge : s.far);
            }
        }
        if (round >= 2) {
            const int x = 90 + side * 56, y = 54 + side * 5;
            c.box(x, y - 10, 1, 16, ink);
            for (int i = 0; i < 4; ++i) {
                const int v = y + i * 10, w = 9 + 2 * i;
                c.box(x - w + 4, v + 3, 2 * w - 7, 8, ink);
                for (int k = -w; k <= w; ++k)
                    c.box(x + k, v + std::abs(k) * 5 / w, 1, 3, ink);
                for (int k = -i - 1; k <= i + 1; ++k) c.box(x + k * 2, v + 6, 1, 2, s.edge);
                for (int d : {-1, 1}) c.box(x + d * w, v + 3, 1, 3, ink);
            }
        }
    }
    c.box(0, 95, width, 18, s.near);
    for (int i = 0; i < 60; ++i) {
        const int x = (i * 43 + ms / 70) % 186 - 5;
        c.box(x, 95 + (i * 13) % 17, 2 + i % 6, 1, s.far);
    }
    for (int i = 0; i < 12; ++i) {
        const int w = 3 + (12 - i) / 2;
        c.box(sun - w + wave(4, i * 7 + ms / 370.0f), 95 + i, w * 2, 1, i % 2 ? s.edge : s.horizon);
    }
    // A dark foreground keeps the fighters legible against the water.
    c.box(0, 110, width, 70, 0x100F29);
    for (int i = 0; i < 9; ++i) c.box(0, 112 + i * 3, width, 3, mix(0x15132E, s.near, 190 - i * 20));
    c.box(0, 110, width, 1, s.edge);
    c.box(0, 114, width, 1, ink);
    const Color seam = mix(ink, s.near, 150);
    for (int i = -4; i <= 4; ++i) c.line(90 + i * 19, 115, 90 + i * 58, 180, seam);
    for (int y : {119, 126, 137, 153}) c.box(0, y, width, 1, seam);
    c.box(0, 142, width, 1, s.near);
    for (int side : {-1, 1}) {
        for (int i = 0; i < 4; ++i) {
            const int x = 90 + side * (18 + i * 9);
            c.line(x, 148, x + side * 5, 142, i == 0 ? s.edge : s.near, 3);
        }
        // Lanterns hang at the outside of the circular crop.
        for (int i = 0; i < 2; ++i) {
            const int x = 90 + side * (65 + i * 10), y = 57 + 12 * i + wave(1, ms / 510.0f + i);
            c.box(x, 14, 1, y - 6, ink);
            c.box(x - 3, y - 7, 7, 15, ink);
            c.oval(x, y, 5, 6, ink);
            c.oval(x, y, 4, 5, 0xDF3354);
            c.oval(x, y, 2, 4, s.edge);
            c.box(x - 1, y - 2, 2, 4, s.sun);
            c.box(x, y + 8, 1, 4, s.edge);
        }
    }
    c.line(84, 146, 90, 142, s.edge, 2);
    c.line(90, 142, 96, 146, s.edge, 2);
    c.line(84, 146, 90, 150, s.edge, 2);
    c.line(90, 150, 96, 146, s.edge, 2);
}

enum Defense { Open, Block, Dodge };

struct Hit {
    int time, center, side;
    Motion move;
    Defense defense = Open;
    bool relay = false, super = false;
};

constexpr int roundMs = Avatar::arcadeDurationMs / 2;
// Contact times in ms. The opening pair trades seven blows before the
// first tag. From there the teams take turns tagging every 3.6 seconds.
constexpr Hit sequence[] = {
    {  650, 94, 0, Motion::Jab, Block}, { 1190, 86, 1, Motion::Sweep},
    { 1760, 92, 0, Motion::Cross},     { 2880, 93, 0, Motion::Special},
    { 3550, 90, 1, Motion::Jab, Block}, { 4720, 87, 1, Motion::Special},
    { 5400, 95, 0, Motion::High},

    { 6200, 80, 1, Motion::Flight, Block, true},
    { 6950, 90, 0, Motion::Cross, Block}, { 7580, 83, 1, Motion::Sweep, Dodge},
    { 8750, 93, 1, Motion::Special},

    { 9800, 90, 0, Motion::High, Open, true},
    {10460, 84, 1, Motion::Cross, Block}, {11120, 92, 0, Motion::Sweep, Dodge},
    {12300, 88, 0, Motion::Special},

    {13400, 82, 1, Motion::Jab, Open, true},
    {14000, 78, 1, Motion::Cross, Block}, {14580, 88, 0, Motion::Jab},
    {15740, 96, 1, Motion::Special},

    {17000, 99, 0, Motion::Sweep, Block, true},
    {17720, 88, 1, Motion::Jab}, {18280, 95, 0, Motion::Jab},
    {19460, 88, 0, Motion::Special},

    {20600, 82, 1, Motion::High, Open, true},
    {21300, 92, 0, Motion::Cross, Block}, {21950, 84, 1, Motion::Sweep},
    {22640, 96, 0, Motion::Flight, Block}, {23300, 87, 1, Motion::Jab},

    {24200, 92, 0, Motion::Flight, Open, true},
    {24900, 84, 1, Motion::Cross, Block}, {25440, 90, 0, Motion::Jab, Dodge},
    {26600, 96, 0, Motion::Special}, {27240, 87, 1, Motion::Jab},
    {27850, 92, 0, Motion::Cross, Block}, {29030, 86, 1, Motion::Special}
};

constexpr int windup = 870, recovery = 360;
bool ranged(Hero id, Motion move) {
    return move == Motion::Special && (id == Cyclops || id == Storm || id == SpiderMan || id == Captain
        || id == Cable || id == IronMan || id == Ryu || id == Magneto || id == Sentinel
        || id == Dhalsim || id == Sagat);
}

constexpr int floorY = 128;

const Frame &contactPose(Hero id, Motion move) {
    const auto &clip = characters[id].moves[static_cast<int>(move)];
    return clip.frames[clip.count - 1];
}

Hero striker(const Hit &hit, int round) {
    int slot = 0;
    for (const auto &event : sequence)
        if (event.relay && event.side == hit.side && event.time <= hit.time) ++slot;
    return member(hit.side ^ (round % 2), round, slot);
}

int reach(const Hit &hit, int round) {
    const Hero id = striker(hit, round);
    if (ranged(id, hit.move)) return 90;
    const auto &contact = contactPose(id, hit.move);
    // Leave room for the eight-pixel lunge and the defender's leading shoulder.
    return std::clamp(contact.width - contact.pivot + 19, 40, 82) + (hit.defense == Block ? 5 : 0);
}

int jumpHeight(Hero id) {
    return std::clamp(38 - contactPose(id, Motion::Flight).tip, 7, 21);
}

int rollHeight(Hero id, int t) {
    return id == Bison || id == Blanka ? roundToInt(15 * pulse(t + 90, 360)) : 0;
}

int impactHeight(Hero id, Motion move) {
    if (ranged(id, move)) return 101;
    int height = contactPose(id, move).tip;
    if (move == Motion::Flight) height += jumpHeight(id);
    if (move == Motion::Special) height += rollHeight(id, 0);
    return floorY - std::clamp(height, 7, 43);
}

// Effects belong to the special itself. The approach, tags and jumps show only
// the supplied poses. Projectiles leave the hand and reach the target at t = 0.
void power(const Canvas &c, Hero id, int x, int foot, int dir, int t, int tx, int ty) {
    if (t < -550 || t > 165 || (id == Sagat && t < -160)) return;
    const auto &p = accents[id];
    const int travel = std::clamp(230 + (id == Sagat ? t * 230 / 160 : t), 0, 230);
    const int r = 2 + roundToInt(5 * pulse(t, 230));
    auto projectile = [&](int start) { return start + (tx - start) * travel / 230; };
    if (id == Ryu || id == Sagat) {
        const int u = x + dir * (id == Ryu ? 23 : 38);
        const int y = foot - (id == Ryu ? 27 : 39);
        const int a = projectile(u), b = y + (ty - y) * travel / 230;
        const int radius = std::min({(t + 550) / 30 + 1, id == Sagat ? 6 : 10, (165 - t) / 12 + 1});
        c.oval(a, b, radius + 1, radius, p.base);
        c.oval(a, b, radius, std::max(1, radius - 2), p.light);
        c.oval(a + dir, b, radius / 2 + 1, radius / 2 + 1, white);
        return;
    }
    if (t < -230) return;
    auto beam = [&](int dx, int dy, Color outer, Color inner) {
        const int a = x + dir * dx, b = foot - dy;
        const int ex = projectile(a), ey = b + (ty - b) * travel / 230;
        c.line(a, b, ex, ey, outer, r);
        c.line(a, b, ex, ey, inner, std::max(1, r - 2));
        c.line(a, b, ex, ey, white);
    };
    switch (id) {
        case Cyclops: beam(6, 42, 0xCA1042, 0xFF5440); break;
        case IronMan: beam(27, 30, 0x177DCE, 0x61E8FF); break;
        case Cable: beam(31, 32, p.base, p.light); break;
        case Sentinel: beam(30, 34, p.base, 0xFF8CFA); break;
        case Storm: {
            int a = tx - dir * 6, b = 46;
            for (int i = 1; i <= 7; ++i) {
                const int v = 46 + (ty - 46) * i * travel / (7 * 230);
                const int k = i == 7 ? tx : tx + wave(7, t / 30.0f + i * 4);
                c.line(a, b, k, v, p.base, 4);
                c.line(a, b, k, v, white, 2);
                a = k;
                b = v;
            }
            break;
        }
        case SpiderMan: {
            const int u = x + dir * 23;
            const int y = foot - 18, end = projectile(u);
            for (int i : {-1, 0, 1}) c.line(u, y, end, y + (ty + i * 11 - y) * travel / 230, white);
            for (int i = 1; i <= 4; ++i) {
                const int v = y + (ty - y) * travel * i / 920;
                const int a = u + (end - u) * i / 4;
                c.line(a, v - 3 * i, a - dir * 3, v, white);
                c.line(a - dir * 3, v, a, v + 3 * i, white);
            }
            break;
        }
        case Magneto: case Dhalsim: {
            const int u = x + dir * 17;
            const int y = foot - (id == Magneto ? 19 : 32);
            for (int i = 0; i < 5; ++i) {
                const int k = std::max(0, travel - i * 36);
                const int a = u + (tx - u) * k / 230;
                const int b = y + (ty - y) * k / 230 + wave(4, t / 50.0f + i * 2);
                c.oval(a, b, r + 1, r + 2, p.base);
                c.oval(a, b, r - 1, r, p.light);
            }
            break;
        }
        case Captain: {
            const int a = projectile(x + dir * 28);
            c.oval(a, ty, 5, 10, 0xE42A45);
            c.oval(a, ty, 4, 8, white);
            c.oval(a, ty, 3, 6, 0xE42A45);
            c.oval(a, ty, 2, 4, p.base);
            c.box(a - 1, ty - 1, 2, 2, white);
            break;
        }
        case Blanka:
            for (int i = 0; i < 8; ++i) {
                const float angle = t / 85.0f + tau * i / 8;
                const int a = x + wave(20, angle), b = foot - 15 + wave(14, angle + tau / 4);
                c.box(a - 2, b, 5, 1, p.light);
                c.box(a, b - 2, 1, 5, white);
            }
            break;
        default: break; // Close-range specials are fully drawn on the sheets.
    }
}

// Sweep a tapered crescent behind the moving limb, leaving the pose legible.
void arc(const Canvas &c, int x, int y, int dir, int radius, int phase, Color color) {
    for (int j = -12; j <= 12; ++j) {
        const int u = x + dir * (radius - j * j * radius / 200);
        const int v = y + j * radius / 13 + phase;
        if (v >= floorY) continue;
        const int w = 5 - std::abs(j) / 3, h = 1 + radius / 13;
        c.box(u - w, v, 2 * w, h, color);
        c.box(u, v, 2, h, white);
    }
}

void charge(const Canvas &c, Hero id, int x, int foot, int t, bool super) {
    const auto &p = accents[id];
    const int size = super ? 39 : 25;
    for (int i = 0; i < (super ? 16 : 8); ++i) {
        const int r = 9 + (i * 13 - t / 9) % size;
        const float a = i * 2.4f + t / 320.f;
        const int u = x + wave(r, a), v = foot - 26 + wave(r, a + tau / 4);
        c.line(u, v, u + (u - x) / 5, v + (v - foot + 26) / 5, p.base, 2);
        c.box(u - 1, v - 1, 2, 2, p.light);
    }
    for (int d : {-1, 1}) {
        int u = x + d * 14, v = floorY;
        for (int i = 0; i < (super ? 9 : 5); ++i) {
            const int a = x + d * (18 + wave(9, i * 2.4f + t / 75.f) + (super ? 6 : 0));
            const int b = v - 7;
            c.line(u, v, a, b, p.base, 4);
            c.line(u, v, a, b, p.light, 2);
            u = a;
            v = b;
        }
    }
}

void superStage(const Canvas &c, Hero id, int x, int dir, int t) {
    const auto &p = accents[id];
    // Pull streaks into the attacker, then reverse direction on release.
    for (int i = 0; i < 27; ++i) {
        const int y = 52 + i * 41 % 79;
        const int offset = (i * 67 + (t < -220 ? -t : 2 * (t + 220))) % 205;
        const int u = x + (t < -220 && i % 2 ? -dir : dir) * offset;
        const Color color = i % 4 ? p.shadow : p.base;
        c.box(u - 13, y, 15 + i % 17, 1 + i % 2, color);
    }
    if (t < -240 || t >= 320) return;
    const int span = std::min(138, (t + 240) * 138 / 360);
    if (id == Storm || id == Magneto) {
        for (int d : {-1, 1}) {
            int u = x + dir * 79 + d * 12;
            for (int j = 0; j < 8; ++j) {
                const int v = 50 + j * 10, a = u + wave(9, t / 38.f + j * 3);
                c.line(u, v, a, v + 10, p.base, 5);
                c.line(u, v, a, v + 10, white, 2);
                u = a;
            }
        }
    } else if (ranged(id, Motion::Special)) {
        for (int j = -13; j <= 13; ++j) {
            const int v = 101 + j;
            const int w = std::abs(j) + wave(2, t / 40.f + j);
            c.box(dir > 0 ? x : x - span, v, span, 1, w < 4 ? white : w < 9 ? p.light : p.base);
        }
    } else if (id == Hulk || id == Zangief) {
        // A ground wave lifts individual slabs as it crosses the stage.
        for (int j = 0; j < span; j += 11) {
            const int u = x + dir * j;
            const int age = t + 240 - j * 360 / 138;
            const int h = roundToInt((22 + j % 19) * pulse(age - 95, 165));
            if (!h) continue;
            c.line(u, floorY, u + dir * 6, floorY - h, p.base, 7);
            c.line(u, floorY, u + dir * 5, floorY - h * 2 / 3, p.light, 4);
            c.box(u + dir * 6 - 4, floorY - h - 4, 9, 6, p.shadow);
            c.box(u + dir * 6 - 4, floorY - h - 4, 9, 2, p.light);
            c.box(u + dir * 8, floorY - h - 10, 3, 3, p.base);
        }
    } else {
        for (int i = 0; i < 3; ++i) {
            const int age = t + 240 - i * 85;
            if (age < 0 || age > 380) continue;
            const int u = x + dir * (age / 3 - 25);
            arc(c, u, 95, dir, 32, 7 - i * 7, i == 1 ? p.light : p.base);
        }
    }
}

// Each action is sampled relative to the impact. A delayed frame can skip a
// pose without delaying the hit, life bar, tag or the next attack.
const Frame &pose(Hero id, int time, const Hit &hit, bool attacks, bool ko) {
    const int t = time - hit.time;
    const auto &hero = characters[id];
    auto sample = [&](Motion motion, int elapsed, int duration) -> const Frame & {
        const auto &clip = hero.moves[static_cast<int>(motion)];
        return clip.frames[std::clamp(elapsed * clip.count / duration, 0, clip.count - 1)];
    };
    if (attacks && ko && t >= recovery) return sample(Motion::Win, t - recovery, 400);
    if (attacks && hit.move == Motion::Special && t >= -windup && t < recovery) {
        // Play the full preparation, hold the release, then ease back into stance.
        if (t <= 180) return sample(Motion::Special, t + windup, windup - 90);
        return sample(Motion::Idle, t - 180, recovery - 180);
    }
    if (attacks && t >= -205 && t < 205)
        return sample(hit.move, t < 0 ? 205 + t : 205 - t, 205);
    if (!attacks && hit.defense == Dodge && std::abs(t) < 215)
        return sample(Motion::Flight, 215 - std::abs(t), 440);
    if (!attacks && hit.defense == Block && std::abs(t) < 160)
        return sample(Motion::Guard, 160 - std::abs(t), 120);
    if (!attacks && hit.super && t >= 0 && t < recovery)
        return sample(Motion::Hurt, t, 80);
    if (!attacks && hit.defense == Open && t >= 0 && (ko || t < 200))
        return sample(Motion::Hurt, ko ? t : std::min(t, 200 - t), 110);
    const auto &idle = hero.moves[static_cast<int>(Motion::Idle)];
    const int cycle = (idle.count - 1) * 2;
    const int phase = time / 95 % cycle;
    return idle.frames[std::min(phase, cycle - phase)];
}

void fighter(const Canvas &c, Hero id, int x, int dir, int time, const Hit &hit, bool attacks, bool ko, int rise = 0) {
    const int t = time - hit.time;
    const bool special = attacks && hit.move == Motion::Special;
    const bool flying = attacks && hit.move == Motion::Flight;
    const float phase = std::clamp((t + 345) / 610.0f, 0.0f, 1.0f);
    const int lift = flying ? roundToInt(4 * jumpHeight(id) * phase * (1 - phase)) : 0;
    const float evade = !attacks && hit.defense == Dodge ? pulse(t, 230) : 0;
    x -= dir * roundToInt(19 * evade);
    const bool hover = id == Storm || id == Magneto;
    int foot = floorY - rise - lift - roundToInt(22 * evade) - (hover ? 2 + wave(2, time / 245.0f) : 0);
    if (!attacks && hit.super && !ko && t >= 0)
        foot -= roundToInt(19 * pulse(t - 195, 160));
    if (ko && !attacks) {
        if (t > 330) return;
        x -= dir * t * t / 1000;
        foot -= roundToInt(17 * pulse(t - 160, 160));
    }
    const auto &frame = pose(id, time, hit, attacks, ko);
    if (special) {
        x += dir * roundToInt(8 * pulse(t, recovery) - 4 * pulse(t + 510, 325));
        // At floor level the circular display cuts nine pixels off each side.
        // Keep the rear foot inside that arc as the stance widens.
        const int margin = frame.pivot + 9;
        x = dir > 0 ? std::max(x, margin) : std::min(x, width - 1 - margin);
        foot -= rollHeight(id, t);
    } else if (attacks) {
        x += dir * roundToInt(8 * pulse(t, 145) - 4 * pulse(t + 130, 95));
    }
    if (attacks && ko && t > 320) foot -= roundToInt(9 * pulse(t - 515, 195));
    c.oval(x, floorY + 1, 18 - lift / 4, 3, 0x08091A);
    const auto &p = accents[id];
    if (evade > 0.1f || (special && hit.super && t > -180 && t < 115)) {
        const int offset = evade > 0 ? roundToInt(15 * evade) : -roundToInt(15 * pulse(t + 35, 155));
        heroSprite(c, id, x + dir * offset, foot + roundToInt(9 * evade), dir, frame, 1, p.shadow);
        heroSprite(c, id, x + dir * offset / 2, foot + roundToInt(5 * evade), dir, frame, 1, p.base);
    }
    if (special && t >= -windup && t < -110) charge(c, id, x, foot, t, hit.super);
    if (attacks && !special && std::abs(t) < 125 && hit.move != Motion::Jab) {
        const int r = hit.move == Motion::Sweep ? 13 : 20;
        arc(c, x + dir * 8, impactHeight(id, hit.move), dir, r, -t / 12, p.base);
    }
    if (attacks && t > -85 && t < 195 && !hover) {
        for (int j = 0; j < 5; ++j) {
            const int age = (t + 85 + j * 43) % 280;
            c.oval(x - dir * (13 + age / 12), floorY - age / 31, 4 - age / 75, 2, j % 2 ? p.light : p.shadow);
        }
    }
    heroSprite(c, id, x, foot, dir, frame);
    if (special) {
        const int center = hit.side == (dir < 0) ? hit.center : width - hit.center;
        const int y = impactHeight(id, hit.move);
        power(c, id, x, foot, dir, t, center + dir * 31, y);
        if (!ranged(id, hit.move) && t >= -125 && t < 170) {
            const int end = x + dir * (std::min(48, frame.width - frame.pivot) + t / 17);
            arc(c, end - dir * 14, y, dir, 15, t / 17, p.base);
        }
    } else if (!attacks && hit.defense == Block && std::abs(t) < 160) {
        for (int j = -15; j <= 15; ++j)
            c.box(x + dir * (20 - j * j / 32), foot - 30 + j, 2, 1, j % 2 ? mint : white);
    }
}

struct Squads {
    int active[2] = {};
    const Hit *relay = nullptr;

    Squads(int time, int flip) {
        for (const auto &hit : sequence) {
            if (!hit.relay) continue;
            const int age = time - hit.time;
            if (age >= -200) ++active[hit.side ^ flip];
            if (age >= -480 && age < 360) relay = &hit;
        }
    }
};

// The incoming fighter jumps over the outgoing one. The latter stays behind
// long enough for an assist before leaving the stage.
void handover(const Canvas &c, int side, int round, int slot, int x, int time,
              const Hit &hit, bool attacks, const Hit &relay) {
    const int t = time - relay.time, dir = side ? -1 : 1;
    const bool swapped = t >= -200;
    const auto from = member(side, round, slot - swapped), to = member(side, round, slot - swapped + 1);
    auto slide = [=](int start, int end, int length) {
        const float u = std::clamp((t - start) / static_cast<float>(end - start), 0.0f, 1.0f);
        return roundToInt(length * u * u * (3 - 2 * u));
    };
    const int out = x - dir * (slide(-255, -30, 32) + slide(110, 360, 118));
    const int in = x - dir * (150 - slide(-480, -230, 120) - slide(-230, -80, 30));
    const int rise = relay.move == Motion::Flight ? 0 : roundToInt(24 * pulse(t + 162, 162));
    if (!swapped) {
        fighter(c, to, in, dir, time, relay, true, false, rise);
        fighter(c, from, out, dir, time, hit, attacks && !hit.relay, false);
        return;
    }
    const Hit assist{relay.time - 36, relay.center, relay.side, Motion::Cross};
    fighter(c, from, out, dir, time, assist, true, false);
    fighter(c, to, in, dir, time, hit, attacks, false, rise);
}

// Each glyph is seven rows of five bits. The renderer adds the slant.
constexpr unsigned char tag[][7] = {
    {31,31,4,4,4,4,4}, {14,17,17,31,17,17,17}, {15,16,16,23,17,17,15}, {4,4,4,4,4,0,4}
};

constexpr unsigned char superText[][7] = {
    {15,16,16,14,1,1,30}, {17,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {31,16,16,30,16,16,31}, {30,17,17,30,20,18,17}
};
constexpr unsigned char hits[][7] = {
    {17,17,17,31,17,17,17}, {31,4,4,4,4,4,31}, {31,4,4,4,4,4,4}
};

template <int N>
void lettering(const Canvas &c, const unsigned char (&text)[N][7], int x, int y, Color color) {
    for (int i = 0; i < N; ++i) {
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (!(text[i][row] & (16 >> col))) continue;
                const int u = x + i * 12 + col * 2 + (6 - row) / 2;
                c.box(u + 1, y + 2 + row * 2, 2, 2, ink);
                c.box(u, y + row * 2, 2, 2, row < 4 ? white : color);
            }
        }
    }
}

constexpr int beat = 95;
int combo(int t) {
    return std::min(3, 1 + t / beat);
}

void superPanel(const Canvas &c, Hero id, int dir, int t) {
    const auto &p = accents[id];
    const int x = 90 - dir * roundToInt(150 * (pulse(t + windup, 180) - pulse(t - recovery, 110)));
    for (int j = -11; j <= 11; ++j) {
        const int u = x - j / 2;
        c.box(u - 47, 148 + j, 95, 1, ink);
        if (std::abs(j) <= 10) c.box(u - 45, 148 + j, 91, 1, std::abs(j) == 10 ? p.light : p.shadow);
        if (j % 4 == 0) c.box(u - 41, 148 + j, 83, 1, p.base);
    }
    if (t < 0) {
        portrait(c, id, x - dir * 32, 159, dir);
        lettering(c, superText, x - 30 + dir * 13, 141, gold);
    } else {
        c.number(x - 25, 141, combo(t), 1, gold, 3);
        lettering(c, hits, x - 10, 141, p.light);
    }
}

// A small comic panel lives below the action, away from the faces and impacts.
void teamPanel(const Canvas &c, int side, int round, int slot, int t, bool finish) {
    const int dir = side ? -1 : 1;
    const auto &p = accents[member(side, round, slot)];
    const int slide = roundToInt(145 * (pulse(t + 480, 155) - (finish ? 0 : pulse(t - 360, 155))));
    const int center = 90 - dir * slide;
    const int w = finish ? 56 : 42;
    for (int j = -13; j <= 13; ++j) {
        const int y = 148 + j, left = center - w - j / 3;
        c.box(left - 2, y, 2 * w + 4, 1, ink);
        if (std::abs(j) > 11) continue;
        c.box(left, y, 2 * w, 1, std::abs(j) == 11 ? p.light : p.shadow);
        if (std::abs(j) < 11 && j % 3 == 0)
            for (int i = 3; i < 2 * w - 3; i += 4) c.box(left + i, y, 1, 1, p.base);
    }
    if (finish) {
        for (int i = 0; i < 4; ++i) {
            const auto id = member(side, round, i);
            const auto &colors = accents[id];
            const int x = center + dir * (i * 26 - 39);
            c.line(x - 9, 158, x, 138, colors.base, 6);
            portrait(c, id, x, 159, dir);
        }
    } else {
        const int x = center - dir * 26;
        portrait(c, member(side, round, slot), x, 159, dir);
        lettering(c, tag, center + dir * 14 - 22, 141, gold);
    }
}

void duel(const Canvas &c, int ms) {
    const int round = (ms / roundMs) % 4, time = ms % roundMs;

    // Rebuild both meters from completed contacts. A full meter upgrades
    // the next special, including its preparation before the first hit.
    constexpr int last = sizeof(sequence) / sizeof(*sequence) - 1;
    const int flip = round % 2;
    const Squads squads(time, flip);
    constexpr int full = 11;
    int hp[] = {42, 42}, meter[] = {0, 0};
    int next = 0;
    bool lastSuper = false;
    while (next <= last && time >= sequence[next].time) {
        const auto &hit = sequence[next];
        const int side = hit.side ^ flip;
        const bool special = hit.move == Motion::Special;
        lastSuper = special && meter[side] == full;
        meter[side] = lastSuper ? 0 : std::min(full, meter[side] + (hit.defense != Open ? 1 : special ? 4 : 2));
        if (hit.defense == Open) {
            // Resolve successive strikes even if a redraw skips an entire combo.
            constexpr int comboDamage[] = {2, 4, 8};
            const int damage = lastSuper ? comboDamage[next == last ? 2 : combo(time - hit.time) - 1]
                             : special ? 6 : 2;
            hp[1 - side] = std::max(0, hp[1 - side] - damage);
        }
        ++next;
    }
    const bool ko = !hp[0] || !hp[1];
    auto strike = [=](int index) {
        auto hit = sequence[index];
        hit.super = index < next ? lastSuper : hit.move == Motion::Special && meter[hit.side ^ flip] == full;
        // Frame the two widest releases before mirroring the stage.
        if (hit.move == Motion::Special) {
            const Hero id = striker(hit, round);
            if (id == Venom) hit.center = 78;
            if (id == IronMan) hit.center = 96;
        }
        // Vary the combinations in the second pair of matches.
        if (round >= 2 && hit.defense == Open) {
            if (hit.move == Motion::Jab) hit.move = Motion::Sweep;
            else if (hit.move == Motion::Sweep) hit.move = Motion::Cross;
            else if (hit.move == Motion::Cross) hit.move = Motion::High;
        }
        return hit;
    };
    const auto prev = strike(std::max(0, next - 1));
    const auto upcoming = strike(std::min(next, last));
    // Leave room to retreat between contacts except during close combos.
    const int start = next == 0 ? 0 : prev.time;
    const int duration = ko ? 400 : upcoming.time - start;
    const float p = std::min((time - start) / static_cast<float>(duration), 1.0f);
    const float ease = p * p * (3 - 2 * p);
    auto between = [=](int a, int b) { return a + roundToInt((b - a) * ease); };
    int center = between(next ? prev.center : 90, ko ? 90 : upcoming.center);
    if (flip) center = width - center;
    const int gap = between(next ? reach(prev, round) : 88, ko ? 74 : reach(upcoming, round))
                  + roundToInt(4 * ease * (1 - ease) * std::clamp((duration - 350) / 32, 0, 14));
    // A special needs its own lead-in, even after a short tag attack.
    const int switchAt = upcoming.move == Motion::Special ? upcoming.time - windup
                       : prev.move == Motion::Special ? prev.time + recovery : start + duration / 2;
    const auto &hit = time < switchAt ? prev : upcoming;
    const int t = time - hit.time;
    const int attacker = hit.side ^ flip;
    const int dir = attacker ? -1 : 1;
    const int finisher = time - sequence[last].time;
    const auto id = member(attacker, round, squads.active[attacker]);
    const bool unleash = hit.super && t >= -windup && t < recovery;
    if (unleash) {
        const unsigned dim = roundToInt(155 * std::min(pulse(t + 220, 680) * 2, 1.f));
        waterfront({c.pixels, c.light * (256 - dim) / 256}, time, round);
        superStage(c, id, center - dir * (gap / 2), dir, t);
    } else waterfront(c, time, round);
    int recoil = 0;
    if (t > 0 && hit.defense != Dodge) {
        recoil = unleash ? roundToInt(14 * pulse(t - 195, 165))
                         : roundToInt((hit.defense == Block ? 3 : 7) * pulse(t - 96, 100));
    }
    for (int i : {1 - attacker, attacker}) {
        const int facing = i ? -1 : 1;
        const int x = center - facing * (gap / 2 + (i == attacker ? 0 : recoil));
        if (squads.relay && (squads.relay->side ^ flip) == i) {
            handover(c, i, round, squads.active[i], x, time, hit, i == attacker, *squads.relay);
        } else {
            fighter(c, member(i, round, squads.active[i]), x, facing, time, hit, i == attacker, ko);
        }
    }
    const int impactX = (flip ? width - hit.center : hit.center) + dir * (reach(hit, round) / 2 - 14);
    const int impactY = impactHeight(id, hit.move);
    if (unleash && !ko) {
        superPanel(c, id, dir, t);
    } else if (finisher >= -480) {
        teamPanel(c, attacker, round, 3, finisher, true);
    } else if (squads.relay) {
        const int side = squads.relay->side ^ flip;
        const int age = time - squads.relay->time;
        teamPanel(c, side, round, squads.active[side] + (age < -200), age, false);
    }
    if (unleash && t >= 0) {
        for (int i = 0; i < 3; ++i) {
            const int age = t - i * beat;
            if (age < 0 || age > 165 || (ko && i)) continue;
            const int x = impactX + dir * 7 * i, y = impactY - i * 8;
            sparks(c, x, y, age, accents[id].light);
            for (int d : {-1, 1}) {
                const int r = 5 + age / 11;
                c.line(x - d * r, y - r, x + d * r, y + r, accents[id].base, 3);
                c.line(x - d * r, y - r, x + d * r, y + r, white);
            }
        }
    } else if (t >= 0 && t < 190 && hit.defense == Open) {
        sparks(c, impactX, impactY, t, accents[id].light);
    }
    if (t >= 0 && t < 115 && hit.defense != Dodge) {
        const int r = 6 - t / 21;
        const Color color = hit.defense == Block ? mint : gold;
        for (int j = -r; j <= r; ++j) {
            const int w = r - std::abs(j);
            c.box(impactX - w, impactY + j, 2 * w + 1, 1, color);
        }
        c.box(impactX - 1, impactY - r, 3, 2 * r + 1, white);
        c.box(impactX - r, impactY - 1, 2 * r + 1, 3, white);
    }

    c.box(79, 16, 22, 18, ink);
    c.box(82, 33, 16, 1, gold);
    c.number(83, 20, ko ? 0 : (roundMs - time - 1) / 1000, 2, white, 2);
    for (int i = 0; i < 2; ++i) {
        const auto &colors = accents[member(i, round, squads.active[i])];
        const int x = i ? 101 : 37;
        c.box(x - 2, 21, 46, 10, ink);
        c.box(x, 23, 42, 6, 0x68304C);
        const int left = x + (i ? 0 : 42 - hp[i]);
        c.box(left, 23, hp[i], 6, colors.shadow);
        c.box(left, 23, hp[i], 4, colors.base);
        c.box(left, 23, hp[i], 1, colors.light);
        for (int j = 1; j < 6; ++j) c.box(x + j * 7, 27, 1, 2, ink);
        const int facing = i ? -1 : 1;
        const int start = i ? 101 : 24;
        c.box(start - 2, 46, 59, 5, ink);
        const Color glow = meter[i] == full ? (time / 150 % 2 ? white : gold) : mint;
        for (int j = 0; j < full; ++j) {
            const int u = start + (i ? j : full - j - 1) * 5;
            c.box(u, 47, 4, 3, j < meter[i] ? glow : 0x403853);
        }
        for (int j = 0; j < 4; ++j) {
            const auto id = member(i, round, j);
            const auto &p = accents[id];
            const int u = 90 - facing * (17 + j * 15);
            const bool active = j == squads.active[i];
            c.box(u - 7, 30, 15, 16, ink);
            c.box(u - 6, 31, 13, 14, active ? p.base : 0x232141);
            portrait(c, id, u, 43, facing, 2);
            if (active) c.box(u - 6, 44, 13, 2, p.light);
        }
    }
    if (ko && t > 320) {
        // Slanted block letters with a dark outline and a warm drop shadow.
        constexpr unsigned letters[] = {
            0b1100011000111110, 0b1100110001100011, 0b1101100001100011, 0b1111000001100011,
            0b1101100001100011, 0b1100110001100011, 0b1100011000111110
        };
        for (int layer = 0; layer < 3; ++layer) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 16; ++col) {
                    if (!(letters[row] & (0x8000 >> col))) continue;
                    const int x = 64 + col * 3 + (6 - row) * 2 / 3, y = 50 + row * 3;
                    if (layer == 0) c.box(x - 2, y - 2, 7, 9, ink);
                    if (layer == 1) c.box(x, y + 2, 3, 3, 0xD42C4E);
                    if (layer == 2) c.box(x, y, 3, 3, row < 3 ? white : gold);
                }
            }
        }
    }
}

} // namespace Battle

// Skim the archipelago. Reefs, foam, clouds and aircraft scroll at separate speeds.
void ocean(const Canvas &c, int ms) {
    c.box(0, 0, width, width, 0x116794);
    for (int i = 0; i < 80; ++i) {
        const int x = (i * 61 + wave(3, ms / 540.0f + i)) % width;
        const int y = (i * 43 + ms / 31) % width;
        c.box(x, y, 4 + i % 9, 1, i % 3 ? 0x1982A9 : 0x0F5F8A);
        if (i % 5 == 0) c.box(x + 2, y + 1, 3, 1, 0x66BFCC);
    }
    for (int i = 0; i < 5; ++i) {
        const int x = (i * 107 + 9) % 178, y = (i * 137 + ms / 31) % 427 - 94;
        if (y < -52 || y > 222) continue;
        constexpr Color shore[] = {0x239FBB, 0x49D4CC, 0xCCF7DE, 0xFFE599, 0x328966, 0x78BA51};
        constexpr int contour[] = {10, 6, 2, 0, -4, -7};
        for (int layer = 0; layer < 6; ++layer) {
            for (int k = 0; k < 4; ++k) {
                const int u = x + wave(12, k * 1.8f + i), v = y + k * 12 - 18;
                const int r = 14 + i % 3 * 3 - std::abs(2 - k) * 3 + contour[layer];
                c.oval(u, v - layer / 2, r, r, shore[layer]);
            }
        }
        for (int k = 0; k < 3; ++k) {
            const int u = x + wave(12, k * 1.8f + i), v = y + k * 12 - 17;
            c.line(u, v, u - 2, v - 7, 0x316B4D, 2);
            for (int side : {-1, 1}) {
                c.line(u - 2, v - 7, u - 2 + side * 4, v - 4, 0x216554, 2);
                c.line(u - 2, v - 7, u - 2 + side * 4, v - 9, 0xCEEB6D, 2);
            }
        }
    }
    for (int i = 0; i < 7; ++i) {
        int x = (i * 103 + 55) % 211 - 14, y = (i * 73 + ms / 17) % 312 - 65;
        for (int k = 0; k < 5; ++k) {
            const int r = 5 + (i + k * 7) % 6;
            const int u = x + k * 7, v = y + wave(4, k * 1.3f);
            c.oval(u + 6, v + 7, r, r / 2, 0x165B7D);
            c.oval(u, v, r, r / 2 + 1, 0xA1D8E4);
            c.oval(u - 1, v - 2, r - 1, r / 2, 0xEBFCF1);
        }
    }
}

void plane(const Canvas &c, int x, int y, bool hero, int bank, int ms, bool leader, bool flash) {
    const int dir = hero ? -1 : 1;
    const int span = hero ? 21 : leader ? 22 : 12;
    const Color hull = flash ? white : hero ? 0xE2F0FA : leader ? 0x975DE0 : 0xF45841;
    const Color edge = flash ? gold : hero ? 0x6683AC : leader ? 0x593B98 : 0xAA3041;
    const Color trim = hero ? 0xF54A40 : gold;
    const int length = hero || leader ? 13 : 8;
    for (int side : {-1, 1}) {
        const int wing = span - std::max(0, bank * side) * 4;
        const int tip = x + side * wing;
        const int ty = y + dir * (bank * side * 3 - 1);
        c.line(x, y + dir, tip, ty, ink, 6);
        c.line(x, y + 2 * dir, x + side * (wing - 1), ty, hull, 4);
        c.line(x, y - 2 * dir, tip, ty - 2 * dir, edge, 2);
        c.line(tip - side * 3, ty - 2, tip - side * 3, ty + 2, trim, 2);
        c.box(tip - 1, ty, 2, 1, white);
        c.line(x, y - dir * (length - 4), x + side * span / 3, y - dir * (length - 2), ink, 5);
        c.line(x, y - dir * (length - 4), x + side * span / 3, y - dir * (length - 2), hull, 3);
        if (hero || leader) {
            int u = x + side * (wing / 2);
            c.oval(u, y + dir * 2, 3, 6, ink);
            c.oval(u, y + dir * 2, 2, 5, edge);
            c.box(u - 2, y + dir * 6 - 1, 5, 2, trim);
            int blade = 3 + (ms / 64) % 4;
            c.box(u - blade, y + dir * 8, 2 * blade + 1, 1, white);
        }
    }
    c.oval(x, y, 4, length + 1, ink);
    c.oval(x, y, 3, length, hull);
    c.oval(x, y + dir * (length - 3), 3, 3, trim);
    c.oval(x, y + dir * 2, 2, 4, ink);
    c.box(x - 1, y + dir * 3 - 1, 2, 2, mint);
    c.box(x - 1, y - dir * (length - 2) - 2, 3, 5, trim);
}

void explosion(const Canvas &c, int x, int y, int age, bool big) {
    if (age >= 580) return;
    const int radius = big ? 15 : 9;
    for (int i = 0; i < (big ? 7 : 4); ++i) {
        const int t = age - i * 36;
        if (t < 0 || t >= 360) continue;
        const int u = x + wave(i * 2, i * 2.4f);
        const int v = y + wave(i * 2, i * 2.4f + 1.57f) - t / 28;
        const int r = 2 + radius * (360 - t) / 360;
        c.oval(u, v, r, r, t < 180 ? 0xD8362F : 0x3B405B);
        c.oval(u, v - 1, r - 1, r - 1, t < 180 ? 0xFF982A : 0x7B7B92);
        if (t < 150) c.oval(u, v, r / 2, r / 2, t < 80 ? white : gold);
    }
    sparks(c, x, y, age, big ? gold : 0xFF743A);
    if (big && age < 370) {
        const int r = 9 + age / 12;
        for (int i = 0; i < 32; ++i) {
            const float a = i * tau / 32;
            const int u = x + wave(r, a), v = y + wave(r, a + tau / 4);
            c.box(u - 1, v - 1, 3, 3, i % 2 ? gold : white);
        }
    }
}

// Mirror the swept wings around the central reactor. The engine lights
// telegraph each volley from the same columns used by the simulation.
void flagship(const Canvas &c, const ArcadeFlight::Round &r, int ms) {
    using namespace ArcadeFlight;
    const auto &b = r.boss;
    const int age = ms - b.destroyedAt, hit = ms - b.hitAt;
    const bool critical = b.hp <= bossHp / 2;
    const int cycle = bossCycle(ms);
    const bool pods = cycle >= 960 || (cycle >= -220 && cycle <= 240);
    const bool core = critical && cycle >= 360 && cycle <= 800;
    const int x = b.pos.x, y = b.pos.y + (b.hp ? 0 : age / 45);
    constexpr Color steel = 0x4C527E, rim = 0x9CABD9, scarlet = 0xE42D42;
    const Color plate = critical ? 0xAB233C : 0x47377F;
    const Color trim = critical ? 0xFF743A : 0xC895FF;
    if (b.hp || age < 640) {
        for (int d : {-1, 1}) {
            const int u = x + d * podOffset;
            const int drop = b.hp ? 0 : age * age / 13500;
            for (int i = 8; i <= 49; ++i) {
                const int a = x + d * i, v = y - i / 3 + drop;
                const int h = 12 - i / 7;
                c.box(a, v - h, 1, 2 * h + 2, ink);
                c.box(a, v - h + 2, 1, 2 * h - 2, steel);
                c.box(a, v - h + 2, 1, 2, rim);
                c.box(a, v - h + 5, 1, h - 3, plate);
                c.box(a, v + h - 3, 1, 3, i > 40 ? scarlet : trim);
                if (i == 39 || i == 42) c.box(a, v - h + 2, 1, 2 * h - 2, gold);
            }
            const int v = y + drop;
            c.line(x + d * 14, v - 4, x + d * 19, v - 22, ink, 7);
            c.line(x + d * 14, v - 4, x + d * 19, v - 22, scarlet, 4);
            c.box(u - 6, v - 18, 13, 33, ink);
            c.box(u - 4, v - 16, 9, 28, steel);
            c.box(u - 4, v - 15, 2, 25, rim);
            c.box(u - 4, v - 14, 9, 4, scarlet);
            for (int j = 0; j < 3; ++j) c.box(u - 3, v - 8 + j * 3, 7, 2, ink);
            c.oval(u, v + 6, 8, 8, ink);
            c.oval(u, v + 6, 6, 6, pods ? gold : trim);
            c.oval(u, v + 6, 4, 4, pods ? scarlet : ink);
            c.box(u - 2, v + 4, 5, 5, pods ? white : 0xFF5433);
            c.box(u - 3, v + 13, 7, 3, pods ? gold : steel);
            if (critical) {
                for (int j = 0; j < 5; ++j) {
                    const int t = (ms / 18 + j * 5) % 25, rad = 2 + t / 7;
                    c.oval(u + d * (t / 4), v - 17 - t, rad, rad, t < 8 ? gold : t < 13 ? scarlet : 0x34304B);
                }
            }
        }
        c.oval(x, y, 15, 22, ink);
        c.oval(x, y, 13, 20, steel);
        c.oval(x, y - 2, 10, 17, plate);
        for (int d : {-1, 1}) {
            c.line(x + d * 13, y - 13, x + d * 8, y - 18, rim, 3);
            c.line(x + d * 13, y + 6, x + d * 9, y + 17, trim, 3);
            c.line(x + d * 11, y - 8, x, y - 3, ink, 6);
            c.line(x + d * 9, y - 8, x + d * 2, y - 5, gold, 2);
        }
        c.oval(x, y + 9, 9, 10, ink);
        c.oval(x, y + 9, 7, 8, core ? white : scarlet);
        c.oval(x, y + 9, 5, 6, core ? gold : 0x751C4B);
        c.oval(x, y + 9, 3, 3 + wave(1, ms / 85.f), core ? white : gold);
        if (b.hp && hit < 140) {
            const int a = x + r.bossImpact.x, v = y + r.bossImpact.y;
            c.oval(a, v, 5, 5, gold);
            c.box(a - 7, v - 1, 15, 2, white);
            c.box(a - 1, v - 6, 2, 13, white);
        }
    }
    if (!b.hp) {
        for (int d : {-1, 1}) {
            const int t = age - (d < 0 ? 0 : 210);
            if (t >= 0) explosion(c, x + d * podOffset, y, t, false);
        }
        if (age >= 490) explosion(c, x, y, age - 490, true);
        if (age >= 890) {
            c.box(67, 75, 46, 16, ink);
            c.box(71, 82, 7, 2, gold);
            c.box(74, 79, 2, 8, gold);
            c.number(80, 78, bossPoints, 4, white, 2);
        }
    }
}

void bossGauge(const Canvas &c, int ms, int hp) {
    using namespace ArcadeFlight;
    if (!hp) return;
    const bool alert = ms - bossStartMs < 1020;
    const int x = alert ? 67 : 39, y = alert ? 80 : 29;
    const Color color = hp > bossHp / 2 ? gold : 0xFF4739;
    if (alert) {
        c.box(25, y - 6, 130, 26, ink);
        for (int d : {-1, 1}) {
            for (int i = 0; i < 3; ++i) {
                const int u = 90 + d * (34 + i * 10 + 7 - ms / 50 % 8);
                c.line(u, y, u - d * 5, y + 7, color, 3);
                c.line(u, y + 14, u - d * 5, y + 7, color, 3);
            }
        }
    } else {
        c.box(36, y - 2, 108, 11, ink);
        c.box(65, y, 76, 7, 0x662B4B);
        const int length = (76 * hp + bossHp - 1) / bossHp;
        c.box(65, y, length, 7, color);
        c.box(65, y, length, 2, white);
        for (int i = 1; i < 10; ++i) c.box(65 + i * 76 / 10, y + 4, 1, 3, ink);
    }
    constexpr unsigned char letters[][7] = {
        {30,17,17,30,17,17,30}, {14,17,17,17,17,17,14}, {15,16,16,14,1,1,30}
    };
    const int s = alert ? 2 : 1;
    for (int i = 0; i < 4; ++i)
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (letters[std::min(i, 2)][row] & (16 >> col))
                    c.box(x + s * (6 * i + col), y + s * row, s, s, row < 3 ? white : color);
}

void aircraft(const Canvas &c, const ArcadeFlight::Plane &p, int ms, bool hero) {
    const auto [x, y] = p.pos;
    const int age = ms - p.destroyedAt, hit = ms - p.hitAt;
    if (!p.hp) {
        explosion(c, x, y, age, p.blast || hero);
        return;
    }
    const int aft = hero ? 1 : -1;
    const bool damaged = hero ? p.hp <= 3 : p.hp <= (p.heavy ? 11 : 2);
    if (hero || damaged) {
        for (int d : {-1, 1}) {
            for (int i = 6; i >= 0; --i) {
                const int t = (ms / 16 + 4 * i) % 28;
                const int u = x + d * (p.heavy ? 10 : 6) - p.bank * t / 4;
                const int v = y + aft * (6 + t);
                if (damaged && (d == -1 || p.hp == 1)) {
                    const int r = 1 + t / 6;
                    c.oval(u + wave(2, t / 4.f), v, r, r, t < 6 ? gold : t < 11 ? 0xFF6531 :
                           t < 20 ? 0x3A344E : 0x79778C);
                } else if (hero) c.box(u, v, 1, 3, t < 12 ? white : 0x6CBACE);
            }
        }
    }
    plane(c, x, y, hero, p.bank, ms, p.heavy, hit < 100);
    if (hit < 270) sparks(c, x - 5, y - 4 * aft, hit, 0xFF642D);
    if (!hero && hit < 760) {
        const int w = p.heavy ? 18 : 12;
        c.box(x - w / 2 - 1, y - 16, w + 2, 4, ink);
        c.box(x - w / 2, y - 15, p.heavy ? p.hp : p.hp * 3, 2, damaged ? 0xFF6036 : gold);
    }
}

void flight(const Canvas &c, int ms) {
    using namespace ArcadeFlight;
    const auto &r = advance(ms);
    if (ms >= bossStartMs) {
        const int dim = r.boss.hp ? std::min(72, (ms - bossStartMs) / 10)
                                  : std::clamp(100 - (ms - r.boss.destroyedAt) / 12, 0, 72);
        ocean({c.pixels, c.light * (256 - dim) / 256}, ms);
        flagship(c, r, ms);
    } else {
        ocean(c, ms);
        for (const auto &e : r.enemies) aircraft(c, e, ms, false);
    }
    for (const auto &s : r.shots) {
        if (!s.damage) continue;
        const auto [x, y] = s.pos;
        if (s.hostile) {
            c.oval(x, y, 3, 4, 0x94113F);
            c.oval(x, y, 2, 3, 0xFF431E);
            c.box(x - 1, y, 2, 2, gold);
        } else {
            const bool hot = s.damage > 1;
            c.box(x - 2, y - 3, 5, hot ? 12 : 8, hot ? 0xCF4727 : 0x155ED5);
            c.box(x - 1, y - 4, 3, hot ? 11 : 8, hot ? gold : mint);
            c.box(x, y - 4, 1, 6, white);
        }
    }
    if (r.falling) {
        const auto [x, y] = r.bonus;
        for (int d : {-1, 1}) {
            c.line(x + 6 * d, y, x + 12 * d, y - 3 + wave(2, ms / 77.f), white, 3);
            c.box(x + 8 * d - 2, y + 2, 4, 2, gold);
        }
        c.oval(x, y, 9, 9, ink);
        c.oval(x, y, 8, 8, ms / 125 % 2 ? white : gold);
        c.oval(x, y, 6, 6, 0xDC4127);
        c.box(x - 3, y - 4, 2, 9, white);
        for (int h : {-4, 0}) c.box(x - 1, y + h, 4, 2, white);
        c.box(x + 2, y - 3, 2, 4, white);
    }
    const auto [x, y] = r.player.pos;
    if (r.poweredUntil > ms && r.player.hp) {
        for (int d : {-1, 1}) {
            c.line(x + 10 * d, y + 6, x + 11 * d, y + 14 + (ms / 45) % 6, gold, 3);
            c.line(x + 10 * d, y + 6, x + 11 * d, y + 12, white);
        }
    }
    aircraft(c, r.player, ms, true);
    sparks(c, x, y, ms - r.pickupAt, mint);
    c.box(56, 12, 68, 15, ink);
    const Color health = ms - r.player.hitAt < 260 ? white : r.player.hp <= 2 ? 0xFF5238 : mint;
    for (int i = 0; i < armor; ++i) {
        c.box(61 + 6 * i, 16, 5, 6, i >= r.player.hp ? 0x633352 : health);
    }
    c.number(97, 16, r.score, 5, white);
    if (r.poweredUntil > ms) c.box(59, 24, 62 * (r.poweredUntil - ms) / boostMs, 2, gold);
    if (ms >= bossStartMs) bossGauge(c, ms, r.boss.hp);
}

namespace Summit {
enum World { Gardens, Canyon, Temple, Cavern, Glacier, Castle };
constexpr int crossing = 2000, stage = crossing * 5, runner = 68;
static_assert(stage * 6 == Avatar::arcadeDurationMs);

int islandY(int index) {
    constexpr int levels[] = {124, 112, 98, 119, 133, 111, 92, 109, 124, 102, 117, 91, 112, 130, 101};
    return levels[(index + 15) % 15];
}

enum Foe { Bat, Crab, Spikes };
Foe enemy(int i) {
    constexpr Foe order[] = {Bat, Crab, Spikes, Bat, Crab, Bat, Spikes};
    return order[(i + 7) % 7];
}

int contactTime(int i) {
    return enemy(i) == Crab ? 1530 : 1000;
}

int jump(int a, int b, int height, int dt, int duration) {
    const float p = std::clamp(dt / static_cast<float>(duration), 0.f, 1.f);
    return roundToInt(a * (1 - p) + b * p - 4 * height * p * (1 - p));
}

int foxY(int island, int t) {
    const int from = islandY(island), to = islandY(island + 1);
    if (enemy(island) == Bat) {
        const int contact = (from + to) / 2 - 22;
        return t < 1000 ? jump(from, contact, 24, t - 400, 600) : jump(contact, to, 31, t - 1000, 670);
    }
    return jump(from, to, enemy(island) == Spikes ? 48 : 34, t - 400, 1200);
}

void crystal(const Canvas &c, int x, int y, int h, Color base, Color light) {
    for (int j = -4; j <= 4; ++j)
        c.box(x + j, y - h + std::abs(j) * 2, 1, h - std::abs(j) * 2, j < 0 ? base : light);
    c.box(x + 1, y - h + 4, 1, h / 3, white);
}

void landscape(const Canvas &c, int world, int ms) {
    constexpr Color skies[][6] = {
        {0x214C9D, 0x56C8EE, 0xC4F9EE, 0x579DC8, 0x336796, 0x153869},
        {0xA32A62, 0xFF804D, 0xFFDF71, 0xDF6036, 0x9E3142, 0x521F44},
        {0x433082, 0xEC6287, 0xFFD19A, 0xA14979, 0x552D67, 0x281D4A},
        {0x070B26, 0x233272, 0x457CDF, 0x1B2161, 0x18153A, 0x0B0B28},
        {0x0F2051, 0x126B92, 0x85F8E3, 0x4C8DC1, 0x284078, 0x102349},
        {0x32265C, 0x996CD5, 0xFFD695, 0x965799, 0x512E66, 0x231D45}
    };
    const auto &sky = skies[world];
    for (int i = 0; i < 32; ++i)
        c.box(0, i * 4, width, 4, mix(sky[i / 16], sky[i / 16 + 1], i % 16 * 16));
    c.box(0, 128, width, 52, sky[2]);
    const int sun = 138 - ms % stage / 370;
    if (world == Glacier) {
        for (int x = 0; x < width; x += 2) {
            const int y = 37 + wave(10, (x + ms / 70) / 22.f) + wave(4, x / 11.f);
            for (int j = 0; j < 5; ++j)
                c.box(x, y - 10 + j * 5, 2, 5, mix(sky[1], mint, 40 + j * 37));
        }
    }
    if (world != Cavern) {
        const int r = world == Canyon ? 23 : 15;
        c.oval(sun, 55, r + 3, r + 3, mix(sky[1], sky[2], 145));
        c.oval(sun, 55, r, r, world == Gardens ? 0xFFE585 : white);
        if (world == Temple) c.oval(sun - 5, 51, 14, 14, sky[1]);
    }
    for (int i = 0; i < 24; ++i) {
        const int x = (510 + i * 53 - ms / 240) % 208 - 14;
        const int y = 17 + (i * 37) % 60;
        if (world >= Temple) {
            c.box(x, y, 1, 1, white);
            if ((ms / 260 + i) % 8 == 0) c.box(x - 1, y, 3, 1, mint);
        } else if (i % 4 == 0) {
            c.oval(x, y, 16, 3, sky[2]);
            c.oval(x + 2, y - 3, 8, 5, sky[2]);
        }
    }
    for (int layer = 0; layer < 3; ++layer) {
        const int scroll = world == Temple || world == Castle ? 0 : ms / (170 - layer * 55);
        const int base = 93 + 26 * layer;
        const Color shade = sky[3 + layer];
        // Fill the solid part of each hill in one pass. Only the ridge
        // needs narrow vertical strips. These are the maximum offsets below.
        constexpr int depth[] = {27, 46, 27, 14, 18, 27};
        const int bottom = std::min(width, base + depth[world]);
        c.box(0, bottom, width, width - bottom, shade);
        for (int x = 0; x < width; x += 2) {
            const int pos = x + scroll + layer * 22;
            const int slope = std::abs(pos % 74 - 37);
            int y = base + slope / 2;
            if (world == Canyon) {
                y = base - 16 + (pos / 74 % 3) * 11 + std::clamp(slope - 12, 0, 10) * 4;
            } else if (world == Cavern) {
                y = base + 14 - std::abs(pos % 26 - 13) * 2;
                c.box(x, 0, 2, 18 + layer * 5 + std::abs(pos % 38 - 19), shade);
            } else if (world == Glacier) y = base - 19 + slope;
            else y += wave(9, pos / 24.f + layer);
            c.box(x, y, 2, bottom - y, shade);
            if (world == Canyon) {
                c.box(x, y, 2, 3, layer ? sky[3] : sky[2]);
                c.box(x, base + 21, 2, 2, mix(shade, sky[2], 65));
            }
            if ((world == Gardens || world == Glacier) && !layer && slope < 16)
                c.box(x, y, 2, 16 - slope + pos % 4, sky[2]);
        }
        for (int i = 0; i < 5; ++i) {
            const int x = (1480 + i * 58 + layer * 33 - scroll) % 290 - 55;
            const int y = base + i % 3 * 9 + (world == Temple ? ms % stage / 240 : 0);
            if (world == Gardens) {
                c.box(x - 2, y, 4, 35, shade);
                for (int j : {-1, 0, 1}) c.oval(x + j * 7, y + std::abs(j) * 6, 9, 11, shade);
            } else if (world == Cavern) {
                crystal(c, x, y + 13, 19 + 6 * (i % 3), 0x583AC4, 0x9D6BFC);
                crystal(c, x - 7, y + 14, 14, 0x17659B, 0x21CFCF);
                c.box(x, 26, 2, 11 + i * 3, 0x22589C);
            } else if (world == Glacier && layer) {
                for (int j = 0; j < 6; ++j)
                    c.line(x - 2 * j, y + 7 * j - 19, x + 2 * j, y + 7 * j - 19, shade, 8);
            } else if (world == Temple || world == Castle) {
                const int top = y - 28 + (i % 2) * 14;
                c.box(x - 9, top + 7, 19, 52, shade);
                if (world == Temple) {
                    for (int j = 0; j < 3; ++j) {
                        const int v = top + j * 11, w = 12 + j * 2;
                        for (int u = -w; u <= w; ++u)
                            c.box(x + u, v + std::abs(u) / 2, 1, 4, shade);
                    }
                } else {
                    for (int j = 0; j <= 13; ++j) c.box(x - j, top - 4 + j, j * 2 + 1, 1, shade);
                    c.box(x, top - 14, 1, 12, shade);
                    c.box(x + 1, top - 13, 8, 4, 0xFA6475);
                    c.box(x + 8, top + 31, 24, 20, shade);
                    for (int k = 0; k < 4; ++k) c.box(x + 8 + k * 6, top + 27, 4, 5, shade);
                }
                for (int j : {-4, 0, 4}) c.box(x + j, top + 11, 2, 4, gold);
            }
        }
    }
    if (world == Glacier) {
        for (int i = 0; i < 50; ++i)
            c.box((i * 67 + ms / 64) % width, (i * 29 + ms / 26) % width, 2, 2, white);
    }
}

void fox(const Canvas &c, int x, int y, int ms, bool airborne, int dir = 1) {
    constexpr Color fur[] = {ink, 0xA72D39, 0xF35D29, 0xFF9B38, 0xFFD26C,
                             white, 0x875073, 0x037483, 0x12D2C1, mint};
    const int stride = airborne ? 3 : wave(3, ms / 55.0f);
    y += airborne ? 0 : std::abs(stride) / 2;
    sprite(c, x - dir * 20, y - 14 + wave(2, ms / 138.0f), dir,
           "..00000\n.05555500\n05555544400\n055543333330\n.0543332233300\n"
           ".02332222222220\n..0222221112220\n...01211111110\n....000000000", fur);
    for (int d : {-1, 1}) {
        const int foot = x + d * (2 + stride / 2);
        c.line(x, y - 6, foot, y - 2, ink, 4);
        c.box(foot - 1, y - 3 - (d * stride < 0 ? 1 : 0), 4, 2, fur[1]);
    }
    sprite(c, x - dir * 5, y - 11, dir, ".00000000\n0222244440\n0122255550\n0122255550\n.01225550\n.00111100", fur);
    for (int k = 0; k < 15; ++k)
        c.box(x - dir * (k + 2), y - 13 + wave(2, ms / 86.0f - k * 0.38f), 2, 3, k <= 10 ? fur[8] : fur[9]);
    sprite(c, x - dir * 8, y - 26, dir,
           "..00..........00\n..0300......0030\n..03430000003330\n..03123333332130\n"
           "..02223444433220\n..02333333333330\n.023333333330030\n.022333333330500\n"
           "02223333443300050\n.01222555555555000\n05555555555555550\n.065555555555550\n"
           "..0066555555500\n....077888880\n....00899980", fur);
    c.line(x - dir * 2, y - 9, x - dir * (4 + stride), y - (airborne ? 12 : 6), ink, 4);
    c.box(x - 1 - dir * (4 + stride), y - (airborne ? 13 : 7), 3, 3, white);
}

void grassIsland(const Canvas &c, int i, int x, int y, int ms) {
    if (i % 2 == 1) {
        c.box(x - 9, y + 14, 10, 70, 0x397AC4);
        c.box(x - 6, y + 14, 5, 70, 0x52C6EE);
        for (int k = 0; k < 5; ++k)
            c.box(x - 8 + k * 2, y + 16 + (ms / 13 + k * 11) % 54, 1, 8, mint);
    }
    for (int j = 0; j < 9; ++j) {
        const int u = x - 22 + j * 5, length = (i + 8 + j * 7) % 11;
        const int h = 16 + length - 3 * std::abs(4 - j);
        c.box(u, y + 3, 5, h + 2, ink);
        c.box(u + 1, y + 3, 4, h, 0x67417A);
        c.box(u + 1, y + 4, 2, h / 2, 0xBE6791);
    }
    c.box(x - 24, y, 49, 5, ink);
    c.box(x - 23, y, 47, 3, 0x40CB75);
    c.box(x - 21, y, 43, 1, 0xDAFD76);
    for (int d : {-1, 1}) {
        const int u = x + d * 19;
        c.line(u, y, u + d, y - 6, 0x208666, 2);
        c.oval(u + d, y - 7, 3, 3, i % 2 ? 0xFF6593 : white);
        c.box(u + d - 1, y - 8, 3, 3, gold);
    }
}

void creature(const Canvas &c, Foe kind, int u, int v, int ms) {
    const Color body = kind == Bat ? 0x933ACF : kind == Crab ? 0xF03B4B : 0x394467;
    const int flap = wave(5, ms / 74.f);
    for (int d : {-1, 1}) {
        if (kind == Bat) {
            for (int j = 0; j < 9; ++j) {
                const int b = v - 4 + flap * j / 6;
                c.box(u + d * (6 + j), b, 1, 9 - j / 2, ink);
                c.box(u + d * (6 + j), b + 1, 1, 6 - j / 2, 0xE668C9);
            }
        } else if (kind == Crab) {
            c.line(u + d * 5, v, u + d * 11, v - 4 + flap / 2, ink, 3);
            c.oval(u + d * 11, v - 5 + flap / 2, 4, 4, ink);
            c.oval(u + d * 11, v - 6 + flap / 2, 3, 3, body);
            c.box(u + d * 11, v - 9 + flap / 2, 1, 3, ink);
            c.line(u + d * 5, v + 3, u + d * 9, v + 6 + d * flap / 3, ink, 3);
        } else {
            for (int j = 0; j < 4; ++j) {
                const float angle = (j + 2 * d) * tau / 8 + ms / 300.f;
                const int a = u + wave(15, angle), b = v + wave(15, angle + tau / 4);
                c.line(u, v, a, b, ink, 4);
                c.line(u, v, a, b, white, 2);
            }
        }
    }
    c.oval(u, v, 9, 8, ink);
    c.oval(u, v - 1, 8, 6, body);
    for (int d : {-1, 1}) {
        c.box(u + d * 3 - 2, v - 3, 4, 4, gold);
        c.box(u + d * 3 - 2, v - 2, 2, 3, ink);
        c.line(u + d * 6, v - 5, u, v - 2, ink, 2);
        c.box(u + d * 3, v + 3, 2, 2, white);
    }
}

void monster(const Canvas &c, int i, int x, int ms) {
    const Foe kind = enemy(i);
    const int dt = ms - i * crossing - contactTime(i);
    if (kind != Spikes && dt >= 460) return;
    const int y = kind == Crab ? islandY(i + 1) - 8 : (islandY(i) + islandY(i + 1)) / 2 - 14;
    int u = x + (kind == Crab ? 79 : 36);
    int v = y;
    if (kind != Spikes && dt >= 0) {
        if (kind == Bat) v += dt * dt / 2400;
        else {
            u += dt / 7;
            v += dt * (dt - 410) / 1600;
        }
        sparks(c, runner + (kind == Crab ? 22 : 0), y - 6, dt, gold);
        if (dt > 120) {
            c.number(runner + 8, y - 18 - dt / 20, 100, 3, ink);
            c.number(runner + 7, y - 19 - dt / 20, 100, 3, gold);
        }
    } else if (kind == Crab) u -= wave(4, dt / 150.f);
    else if (kind == Spikes) v += 38 - roundToInt(38 * pulse(dt, 800));
    else v += wave(6, dt / 175.f);
    creature(c, kind, u, v, ms);
}

void coin(const Canvas &c, int u, int v, int age, int phase) {
    if (age < 0) {
        const int r = 1 + std::abs(wave(3, phase / 150.f));
        c.oval(u, v, r + 1, 6, 0x8B4625);
        c.oval(u, v - 1, r, 5, gold);
        c.box(u - r / 2, v - 4, 2, 5, white);
    } else if (age < 350) {
        for (int d : {-1, 1}) {
            c.box(u + d * (4 + age / 45), v - age / 20, 2, 3, white);
            c.box(u + d * (7 + age / 48), v + 3 - age / 24, 2, 2, gold);
        }
    }
}

void gardens(const Canvas &c, int ms) {
    const int island = ms / crossing, t = ms % crossing;
    for (int i = island - 1; i <= island + 2; ++i) {
        const int x = runner + 72 * (i - island) - t * 72 / crossing;
        if (x > -26 && x < 206) grassIsland(c, i, x, islandY(i), ms);
        if (i >= stage / crossing) continue;
        if (i >= 0 && x > -53 && x < 160) monster(c, i, x, ms);
        if (i < island || i > island + 1) continue;
        for (int k = 0; k < 3; ++k) {
            const int pickup = 600 + 400 * k, u = x + 72 * pickup / crossing, v = foxY(i, pickup) - 13;
            const int age = ms - (i * crossing + pickup);
            coin(c, u, v, age, ms + k * 150);
        }
    }
    const int land = enemy(island) == Bat ? 1670 : 1600;
    const int y = foxY(island, t);
    const int dash = enemy(island) == Crab ? roundToInt(9 * pulse(t - contactTime(island), 185)) : 0;
    if (dash) {
        for (int j = 0; j < 5; ++j) {
            const int u = runner + dash - 15 - (j * 7 + ms / 15) % 17;
            c.box(u, y - 21 + j * 4, dash + j, 2, j % 2 ? white : mint);
        }
    }
    const int dust = t - land;
    if (dust >= 0 && dust < 300) {
        for (int j : {-1, 1}) c.oval(runner + j * (6 + dust / 22), y - dust / 45, 5 - dust / 75, 2, white);
    }
    fox(c, runner + dash, y, ms, t >= 400 && t < land);
}

// Track positions use the time (ms) at which the fox reaches them. The same
// path drives the terrain, the ride and the coins, including after a skipped frame.
struct Leap { int off, land, height; };
constexpr Leap rails[] = {{1070, 2260, 35}, {3330, 4280, 32}, {4980, 6500, 48}, {7680, 8870, 38}};
constexpr Leap slopes[] = {{720, 2040, 46}, {2610, 3470, 33}, {4630, 6310, 57},
                           {6930, 7760, 32}, {8140, 9440, 46}};

int ground(bool snow, int t) {
    if (snow) return 143 - std::abs((t + 2350) % 2300 - 1150) / 34;
    return 106 + std::abs((t + 3200) % 3200 - 1600) / 53
         + std::abs((t + 1360) % 1360 - 680) / 74;
}

struct Ride { int y, tilt; bool flying; };
Ride ride(bool snow, int t) {
    const auto *jumps = snow ? slopes : rails;
    const int count = snow ? std::size(slopes) : std::size(rails);
    for (int i = 0; i < count; ++i) {
        const auto j = jumps[i];
        if (t < j.off || t >= j.land) continue;
        const int duration = j.land - j.off, dt = t - j.off;
        return {jump(ground(snow, j.off), ground(snow, j.land), j.height, dt, duration),
                (2 * dt - duration) * 7 / duration, true};
    }
    return {ground(snow, t), (ground(snow, t + 120) - ground(snow, t - 120)) / 2, false};
}

void track(const Canvas &c, int t, bool snow) {
    const int speed = snow ? 7 : 10; // milliseconds per pixel
    if (!snow) {
        for (int i = 0; i < 13; ++i) {
            const int x = runner + i * 87 - t / speed;
            if (x < -14 || x > 194) continue;
            const int y = 138 + i % 3 * 8;
            c.box(x - 15, y, 31, 45, 0x762447);
            c.box(x - 15, y, 31, 4, 0xFA9736);
            c.box(x - 2, y - 22, 6, 22, 0x22624D);
            c.box(x, y - 21, 2, 20, 0x96DF62);
            for (int d : {-1, 1}) {
                c.box(x + d * 6 - 1, y - 16 + d * 3, 4, 8, 0x22624D);
                c.line(x, y - 9 + d * 3, x + d * 6, y - 9 + d * 3, 0x22624D, 3);
            }
            c.box(x, y - 24, 3, 3, 0xF82563);
        }
    }
    for (int x = -(t / speed % 2); x < width; x += 2) {
        const int at = t / speed + x - runner, y = ground(snow, at * speed);
        if (snow) {
            c.box(x, y, 2, 80, 0x254284);
            c.box(x, y, 2, 17 + std::abs(at % 26 - 13), 0x356FB1);
            c.box(x, y, 2, 9 + std::abs(at % 18 - 9), 0x49ABE9);
            c.box(x, y, 2, 8, 0xB9FDFF);
            c.box(x, y, 2, 4, white);
        } else {
            bool gap = false;
            for (auto j : rails)
                if (at * speed > j.off + 160 && at * speed < j.land - 160) gap = true;
            if (gap) continue;
            if (at % 26 == 0) {
                c.box(x - 3, y, 7, 75, ink);
                c.box(x - 2, y, 4, 75, 0xBA522E);
                for (int d : {-1, 1}) {
                    c.line(x, y + 24, x + 12 * d, y + 8, ink, 5);
                    c.line(x, y + 24, x + 12 * d, y + 8, 0xE38C46, 2);
                }
            }
            c.box(x, y, 2, 8, ink);
            c.box(x, y, 2, 2, 0xFFE59B);
            c.box(x, y + 3, 2, 3, at % 8 ? 0xBE5B36 : gold);
        }
    }
    if (snow) {
        for (auto j : slopes) {
            const int at = (j.off + j.land) / 2, x = runner + (at - t) / speed;
            if (x < -20 || x > 200) continue;
            const int y = ground(true, at);
            if (j.height < 40) {
                creature(c, Crab, x, y - 8, t);
                continue;
            }
            crystal(c, x - 7, y, 13, 0x2E59D4, mint);
            crystal(c, x, y, 22, 0x5246BC, 0x7CEBFF);
            crystal(c, x + 7, y, 11, 0x2E59D4, mint);
        }
    } else {
        for (auto j : rails) {
            const int at = (j.off + j.land) / 2, x = runner + (at - t) / speed;
            if (x > -18 && x < 198) creature(c, Spikes, x, 139 + wave(8, t / 147.f), t);
        }
    }
}

void vehicle(const Canvas &c, int t, bool snow) {
    const auto r = ride(snow, t);
    const int x = runner, y = r.y;
    if (!r.flying) {
        for (int k = 0; k < 8; ++k) {
            const int d = (t / 8 + k * 7) % 35;
            c.box(x - 13 - d, y - 2 - d * (k % 4) / 6, 3 + d / 6, 2, snow ? white : gold);
        }
    }
    fox(c, x, y - (snow ? 4 : 12), t, r.flying || snow);
    if (snow) {
        for (int i = -20; i <= 20; ++i) {
            const int a = y + i * r.tilt / 18 - std::max(0, std::abs(i) - 15);
            c.box(x + i, a - 5, 1, 6, ink);
            c.box(x + i, a - 4, 1, 3, i < -8 || i >= 10 ? gold : 0xF52D65);
        }
    } else {
        for (int d : {-1, 1}) {
            const int u = x + d * 10, v = y - 5 + d * r.tilt / 2;
            c.oval(u, v, 5, 5, ink);
            c.oval(u, v, 3, 3, 0x91B6CB);
            c.box(u + wave(2, t / 56.f) - 1, v + wave(2, t / 56.f + tau / 4) - 1, 2, 2, ink);
        }
        for (int i = -17; i <= 17; ++i) {
            const int a = y - 20 + i * r.tilt / 18, h = 12 - std::max(0, std::abs(i) - 12) * 2;
            c.box(x + i, a, 1, h, ink);
            c.box(x + i, a + 1, 1, 2, white);
            if (h > 6) c.box(x + i, a + 4, 1, h - 6, i % 9 ? 0x5280A0 : 0x284C6A);
        }
        crystal(c, x, y - 10, 9, 0xFF804D, gold);
    }
}

constexpr int climb = 1250, rise = 44, takeoff = 175, airtime = 940;
constexpr int ledges[] = {42, 127, 60, 140, 50, 119, 43, 134, 60};
static_assert((std::size(ledges) - 1) * climb == stage);

struct Location { int x, y; };
Location ascent(int at, int camera) {
    const int i = at / climb, dt = at % climb - takeoff;
    return {jump(ledges[i], ledges[i + 1], 0, dt, airtime),
            112 + camera * rise / climb - i * rise + jump(0, -rise, 47, dt, airtime)};
}

void templeRoofs(const Canvas &c, int t) {
    const int scroll = t * rise / climb;
    for (int i = 0; i <= stage / climb; ++i) {
        const int x = ledges[i], y = 112 + scroll - i * rise, w = i % 3 ? 26 : 34;
        if (y < -34 || y > 180) continue;
        const int edge = x < 90 ? 0 : width;
        c.line(edge, y + 32, x, y + 6, ink, 5);
        c.line(edge, y + 32, x, y + 6, 0xB02847, 2);
        c.box(std::min(edge, x) - 3, y + 3, std::abs(edge - x) + 6, 6, ink);
        c.box(std::min(edge, x) - 1, y + 5, std::abs(edge - x) + 3, 3, 0xB02847);
        c.box(x - 14, y + 4, 29, 19, ink);
        for (int j = -10; j <= 10; j += 5) c.box(x + j - 1, y + 9, 3, 11, 0xE34337);
        for (int j = -w; j <= w; ++j) {
            const int v = y - std::max(0, std::abs(j) - w + 9) / 2;
            c.box(x + j, v, 1, 9, ink);
            c.box(x + j, v + 1, 1, 2, gold);
            c.box(x + j, v + 3, 1, 4, j % 4 ? 0xB02847 : 0xFF604A);
        }
        for (int d : {-1, 1}) {
            const int u = x + d * (w - 5), a = u + wave(2, t / 300.f + i);
            c.line(u, y + 5, a, y + 17, ink);
            c.oval(a, y + 18, 5, 7, 0xAC1740);
            c.oval(a, y + 18, 3, 6, 0xFF6D24);
            c.box(a - 1, y + 14, 2, 8, gold);
            c.box(a, y + 25, 1, 4, gold);
        }
    }
    if (t / climb % 2 == 1)
        creature(c, Bat, 90 + (t % climb - 625) / 5, 116 + wave(6, t / 131.f), t);
}

int swimY(int t) {
    return 102 + wave(31, t / 490.f) + wave(7, t / 175.f);
}

void cavern(const Canvas &c, int t) {
    // The reef scrolls more slowly than the hazards in the foreground.
    for (int i = 0; i < 7; ++i) {
        const int x = (510 + i * 33 - t / 28) % 231 - 24;
        const int y = 164 + wave(4, i * 2.f);
        c.oval(x, y + 9, 23, 12, 0x251A57);
        crystal(c, x, y, 15, 0xD12AC4, 0xFE96F4);
        crystal(c, x + 7, y, 10, 0x4045A1, 0x77FAFF);
    }
    for (int i = 0; i < 6; ++i) {
        const int at = 770 + i * 1540, x = runner + (at - t) / 13;
        if (x < -22 || x > 202) continue;
        const bool floor = swimY(at) < 100;
        const int y = floor ? 141 : 38;
        for (int j = -2; j <= 2; ++j) {
            const int h = 45 - std::abs(j) * 9;
            c.box(x + j * 7 - 4, floor ? y : y - h, 8, h, 0x161850);
            crystal(c, x + j * 7, floor ? y + 6 : y + 14, h / 2, 0xD12AC4, 0xFE96F4);
        }
        creature(c, Spikes, x, y + (floor ? -12 : 20) + wave(4, t / 250.f), t);
    }
    for (int i = 0; i < 28; ++i) {
        const int x = (1000 + i * 37 - t / 21) % width, y = 180 - (i * 67 + t / 29) % width;
        c.box(x, y, 2, 2, 0x68D8FF);
        if (i % 6 == 0) c.box(x + 2, y + 2, 2, 2, white);
    }
    const int y = swimY(t);
    for (int i = 0; i < 5; ++i) {
        const int age = (t + i * 260) % 1300, u = runner + 12 - age / 20 + wave(3, age / 103.f);
        const int v = swimY(t - age) - 20 - age / 15, r = 2 + i % 3;
        c.oval(u, v, r, r, 0x69F8FD);
        c.oval(u, v, r - 1, r - 1, 0x1862AD);
        c.box(u - 1, v - 1, 1, 1, white);
    }
    for (int d : {-1, 1}) {
        const int v = y - 7 + d * wave(6, t / 95.f);
        c.line(runner - 3, y - 6, runner - 15, v, ink, 5);
        c.line(runner - 9, y - 5, runner - 16, v, gold, 3);
    }
    c.oval(runner + 1, y - 18, 15, 15, mint);
    c.oval(runner + 1, y - 18, 14, 14, 0x2362AB);
    fox(c, runner, y, t, true);
    c.box(runner + 6, y - 29, 4, 2, white);
    c.box(runner + 10, y - 27, 2, 3, white);
}

constexpr int floorY = 136, weakX = 108, weakY = 81;
constexpr int entrance = 900, cycle = 2600, stomp = 1550, victory = entrance + 2 * cycle + stomp;

void battlements(const Canvas &c, int t) {
    for (int x = 0; x < width; x += 15) {
        c.box(x, floorY - 9, 10, 9, 0x392952);
        c.box(x, floorY - 9, 10, 2, 0xC59BC5);
    }
    c.box(0, floorY, width, 45, ink);
    for (int i = 0; i < 4; ++i) {
        for (int x = i % 2 * 10 - 20; x < width; x += 20) {
            const int y = floorY + 4 + i * 8;
            c.box(x, y, 19, 7, (i + x / 20) % 2 ? 0x574272 : 0x473777);
            c.box(x, y, 18, 1, 0x96629B);
        }
    }
    c.box(0, floorY, width, 2, gold);
    for (int x : {48, 90, 132}) {
        for (int i = -9; i <= 9; ++i) {
            const int h = 21 - std::abs(i);
            c.box(x + i, floorY + 2, 1, h, gold);
            c.box(x + i, floorY + 2, 1, h - 3, 0xE42C60);
        }
        crystal(c, x, floorY + 15, 10, 0xAC1740, gold);
    }
    for (int x = 0; x < width; x += 3) {
        const int y = 164 + wave(3, x / 10.f + t / 150.f);
        c.box(x, y, 3, 22, 0xC52751);
        c.box(x, y, 3, 7, 0xFF6426);
        c.box(x, y, 3, 2, gold);
    }
}

void dragon(const Canvas &c, int x, int y, int t, bool hurt, bool angry, int charge) {
    const Color scales = hurt ? white : angry ? 0xFF4A24 : 0xDC2351;
    const Color shade = hurt ? gold : 0x92154B;
    const Color hide[] = {ink, shade, scales, 0xFF8140, gold, white, 0x551442, 0xFFEA82, mint, 0x13AAAD};
    const int flap = wave(11, t / (angry ? 78.f : 135.f));
    // Swept wing, spiked tail and overlapping belly scales.
    for (int i = 0; i <= 36; ++i) {
        const int top = y + 22 - i - i * flap / 36;
        const int h = 9 + (36 - i) * (i + 1) / 14 - std::abs(i % 12 - 6);
        c.box(x + 17 + i, top, 1, h, ink);
        c.box(x + 17 + i, top + 3, 1, h - 5, shade);
        c.box(x + 17 + i, top + 3, 1, h / 2, scales);
    }
    c.line(x + 19, y + 21, x + 53, y - 14 - flap, ink, 5);
    c.line(x + 19, y + 21, x + 53, y - 14 - flap, 0xFF9850, 2);
    for (int i = 0; i <= 24; ++i) {
        const int a = x + 30 + i, b = y + 41 - i * (i - 8) / 29 + i * flap / 72;
        c.box(a, b - 5, 1, 13 - i / 3, ink);
        c.box(a, b - 3, 1, 9 - i / 3, scales);
    }
    crystal(c, x + 54, y + 31 + flap / 3, 11, 0xFF5C26, gold);
    c.oval(x + 16, y + 33, 22, 19, ink);
    c.oval(x + 16, y + 32, 20, 17, scales);
    c.oval(x + 8, y + 35, 12, 14, shade);
    for (int i = 0; i < 4; ++i) c.box(x - 2 + i, y + 26 + 6 * i, 19 - i * 2, 5, gold);
    for (int a : {x - 3, x + 24}) {
        c.oval(a, y + 48, 11, 7, ink);
        c.oval(a, y + 47, 9, 5, scales);
        for (int j = 0; j < 3; ++j) c.box(a - 10 + j * 5, y + 50, 3, 3, white);
    }
    c.oval(x + 22, y + 31, 9, 8, ink);
    c.oval(x + 22, y + 30, 7, 6, shade);
    for (int i = 0; i < 3; ++i) c.line(x + 16 + i * 4, y + 30, x + 14 + i * 4, y + 34, white, 2);

    // Hinged jaw and the exposed jewel, exactly at the fox's landing point.
    const int jaw = charge / 2;
    c.box(x - 19, y + 20, 25, 7 + jaw, ink);
    c.box(x - 17, y + 21, 21, 4 + jaw, 0xC01B40);
    c.box(x - 18, y + 24 + jaw, 20, 3, 0xFF9850);
    if (charge > 0) {
        c.oval(x - 20, y + 23, charge, charge, 0xFF6426);
        c.oval(x - 20, y + 23, 1 + charge / 2, 1 + charge / 2, gold);
    }
    sprite(c, x - 23, y + 1, 1,
        "................00......................000\n"
        "................070.................0000750\n"
        "................07700000000000000000777740\n"
        "................0443322222222330077774440\n"
        "................033332222222223344444400\n"
        "...............03332222222222222233300\n"
        "..............03322222222223332222222000000\n"
        ".............033222222233330002222222333440\n"
        ".............02222233330000550222222111440\n"
        "............02222220000557775022222111000\n"
        "............022211105500577750222211100\n"
        ".....0000000332211105700577402221111100000\n"
        "...00333333332222111077444002221111114440\n"
        "..03332222222222211110000022211111111440\n"
        ".03220022222222222111111111111111111000\n"
        ".02220022222222222222222221111111100\n"
        ".012222222222222222222211111111100\n"
        ".0111111111111111111111111111100\n"
        "..0000000000000000000000000000\n"
        "....05550.....0550...05550\n"
        ".....0550.....050.....0550\n"
        "......050..............050\n", hide);
    crystal(c, x, y + 9, 9, 0x13AAAD, mint);
}

void fire(const Canvas &c, int age, int size) {
    if (age < 0 || age > 1000) return;
    const int x = weakX - 20 - age / 10, y = 104 + std::min(age / 17, 22);
    for (int i = 0; i < 4; ++i)
        c.box(x + 3 + i * 4, y - size + i * 4, 9 + wave(6, age / 47.f + i), 4, 0xFF4C1A);
    c.oval(x, y, size + 2, size + 2, 0xBD1641);
    c.oval(x, y, size, size, 0xFF6426);
    c.oval(x - 2, y, size - 2, size - 2, gold);
    c.oval(x - 3, y, 3, 3, white);
}

int castle(const Canvas &c, int t) {
    battlements(c, t);
    const int round = std::clamp((t - entrance) / cycle, 0, 2);
    const int dt = t - entrance - round * cycle;
    const int impact = dt - stomp, end = t - victory;
    const int hp = 3 - round - (impact >= 0);
    const int hit = impact >= 0 || !round ? impact : impact + cycle;
    const int recoil = hit > 0 && hit < 390 ? wave(11, hit * tau / 780) : 0;
    const int entry = jump(74, 0, 0, t - 170, 660);
    constexpr int shots[] = {440, 730, 950};
    int charge = 0;
    for (int i = 0; i <= round; ++i)
        charge = std::max(charge, roundToInt(9 * pulse(dt - shots[i], 320)));
    if (end < 510) {
        const int x = weakX + entry + recoil;
        const int y = weakY - entry / 2 + recoil / 2 + std::max(0, end) / 15;
        dragon(c, x, y, t, hit >= 0 && hit < 180, hp <= 1, charge);
        for (int i = 0; i <= round; ++i) fire(c, dt - shots[i], 8 + round - i * 2);
    }
    const int lift = 460 - round * 80;
    int x = jump(45, weakX, 0, dt - lift, stomp - lift);
    int y = jump(floorY, weakY, 36, dt - lift, stomp - lift);
    if (impact >= 0) {
        x = jump(weakX, hp ? 45 : 90, 0, impact, 820);
        y = jump(weakY, floorY, 29, impact, 820);
        sparks(c, weakX, weakY, impact, mint);
    }
    if (end >= 0) {
        for (int i = 0; i < 5; ++i)
            sparks(c, 126 + wave(19, i * 2.f), 97 + i * 7, end - 90 * i, i % 2 ? gold : 0xFF5040);
        if (end >= 830) {
            y = jump(floorY, floorY, 22, end - 1000, 650);
            for (int d : {-1, 1}) sparks(c, 90 + d * 42, 71, (end - 830) % 740, d == 1 ? mint : gold);
            c.number(76, 46, 2000, 4, ink, 2);
            c.number(75, 45, 2000, 4, gold, 2);
        }
    }
    fox(c, x, y, t, y != floorY);
    if (end >= 450) {
        const int v = jump(65, y - 22, 18, end - 450, 600);
        for (int j = -7; j <= 7; ++j) {
            const int h = 9 - std::abs(j) % 4;
            c.box(90 + j, v - h, 1, h, ink);
            c.box(90 + j, v - h + 1, 1, h - 2, gold);
        }
        c.box(89, v - 5, 3, 3, 0xE42C60);
    }
    if (end < 600) {
        c.box(54, 29, 72, 10, ink);
        for (int i = 0; i < 3; ++i) {
            const int left = 57 + 23 * i;
            c.box(left, 31, 21, 6, i < hp ? 0xFA224A : hit < 150 && i == hp ? white : 0x51304C);
            if (i < hp) c.box(left, 31, 21, 2, 0xFF9850);
        }
    }
    return end >= 0 ? 2000 : 0;
}

// Two pickups per roof. The other routes use the same cadence but place
// each coin on the actual path of the vehicle or swimmer.
int pickups(const Canvas &c, int world, int t) {
    int collected = 0;
    for (int at = 420; at < stage; at += climb / 2) {
        const int age = t - at;
        collected += age >= 0;
        if (age >= 350 || age < -1500) continue;
        int x, y;
        if (world == Temple) {
            const auto pos = ascent(at, t);
            x = pos.x;
            y = pos.y;
        } else {
            x = runner - age / (world == Cavern ? 13 : world == Glacier ? 7 : 10);
            y = world == Cavern ? swimY(at) : ride(world == Glacier, at).y - (world == Canyon ? 14 : 4);
        }
        coin(c, x, y - 16, age, t + at);
    }
    return collected;
}

void summit(const Canvas &c, int ms) {
    const int world = ms / stage, t = ms % stage;
    landscape(c, world, ms);
    int coins = 0, bonus = 0;
    for (int i = 0; i < stage / crossing; ++i) {
        const int age = ms - i * crossing;
        coins += (age >= 600) + (age >= 1000) + (age >= 1400);
        if (enemy(i) != Spikes && age >= contactTime(i)) bonus += 100;
    }
    if (world == Gardens) gardens(c, t);
    else if (world == Castle) bonus += castle(c, t);
    else {
        if (world == Canyon || world == Glacier) track(c, t, world == Glacier);
        if (world == Temple) templeRoofs(c, t);
        coins += pickups(c, world, t);
        if (world == Temple) {
            const auto pos = ascent(t, t);
            const int dt = t % climb - takeoff;
            fox(c, pos.x, pos.y, t, dt >= 0 && dt < airtime, t / climb % 2 ? -1 : 1);
        } else if (world == Cavern) cavern(c, t);
        else vehicle(c, t, world == Glacier);
    }
    if (world > Canyon) coins += (world - Canyon) * (2 * stage / climb);
    c.box(59, 13, 62, 13, ink);
    c.oval(67, 19, 3, 4, gold);
    c.box(66, 16, 2, 4, white);
    c.number(74, 17, coins, 3, white);
    c.box(90, 16, 1, 7, 0x74608D);
    c.number(97, 17, bonus + coins * 10, 5, gold);

    // A diagonal curtain covers the cut between two different camera modes.
    if (ms > stage - 220 && ms < stage * Castle + 220 && (t < 220 || t > stage - 220)) {
        const int dt = t < 220 ? t : t - stage;
        for (int y = 0; y < width; y += 6) {
            const int x = (dt < 0 ? -25 : 205) - dt + (90 - y) / 4;
            if (dt < 0) c.box(x, y, width - x, 6, ink);
            else c.box(0, y, x, 6, ink);
            c.box(x - 5, y, 10, 6, mint);
            c.box(x - 2, y, 4, 6, white);
        }
    }
}

} // namespace Summit

namespace Flappy {
constexpr int birdX = 60, period = 1600, gates = 36;
// The first height is the approach. The last two carry the bird past the finish.
constexpr int height[] = {
    106, 80, 65, 93, 120, 87, 105, 72, 65, 98, 117, 84, 66,
    89, 113, 78, 105, 69, 92, 65, 93, 119, 106, 72, 95, 65,
    100, 71, 107, 120, 83, 65, 95, 115, 77, 104, 85, 68, 60
};
static_assert(std::size(height) == gates + 3);

void coast(const Canvas &c, int ms) {
    const int dusk = std::clamp((ms - 12000) / 70, 0, 256);
    const int night = std::clamp((ms - 31000) / 63, 0, 256);
    const auto sky = [=](Color day, Color sunset, Color dark) {
        return mix(mix(day, sunset, dusk), dark, night);
    };
    const Color high = sky(0x3473DE, 0x6844AF, 0x101542);
    const Color low = sky(0x89EFFF, 0xFF897C, 0x564AA1);
    const Color haze = sky(0xFFF4BB, 0xFFDA77, 0xCE79AE);
    const Color sea = sky(0x239FBE, 0xB85282, 0x363574);
    for (int y = 0; y < 132; y += 2)
        c.box(0, y, width, 2, y < 82 ? mix(high, low, y * 3) : mix(low, haze, (y - 82) * 5));
    if (night) {
        for (int i = 0; i < 32; ++i) {
            const int x = i * 47 % width, y = 5 + i * 31 % 72;
            c.box(x, y, 1, 1, mix(mix(high, low, y * 3), white, night * (3 + wave(1, i + ms / 410.f)) / 4));
        }
    }
    const int sun = 48 + ms / 430;
    if (sun < 156) {
        c.oval(123, sun, 20, 20, mix(low, haze, 116 + dusk / 2));
        c.oval(123, sun, 16, 16, 0xFFF9BD);
        for (int i = 1; i < 4; ++i) c.box(106, sun + i * 4, 35, i, haze);
    }
    if (ms > 32000) {
        const int moon = 150 - (ms - 32000) / 240;
        c.oval(109, moon, 12, 12, 0xFFF6D6);
        c.oval(105, moon - 3, 3, 3, 0xFFDAB2);
        c.oval(112, moon + 5, 2, 2, 0xFFDAB2);
    }
    // Clouds, islands and ripples move at different speeds.
    const Color cloud = sky(0xE2FAFF, 0xFFBF9E, 0x7264B3);
    for (int i = 0; i < 5; ++i) {
        const int x = 214 - (i * 97 + ms / 75) % 252, y = 38 + i * 41 % 76;
        c.oval(x, y, 12, 9, cloud);
        c.oval(x - 12, y + 3, 9, 6, cloud);
        c.oval(x + 13, y + 4, 10, 5, cloud);
        c.box(x - 26, y + 6, 55, 3, cloud);
        c.box(x - 11, y + 11, 34, 1, cloud);
    }
    const Color far = sky(0x6CBCCC, 0xC56789, 0x57498D);
    const Color near = sky(0x387E9C, 0x804076, 0x282863);
    const int beacon = 218 - ms / 39 % 268;
    c.box(beacon - 3, 104, 7, 13, cloud);
    c.box(beacon - 3, 109, 7, 3, near);
    c.box(beacon - 4, 102, 9, 3, near);
    c.box(beacon - 2, 98, 5, 4, ms / 600 % 3 ? gold : white);
    c.box(beacon - 3, 96, 7, 2, near);
    c.box(beacon - 1, 94, 3, 2, near);
    for (int x = 0; x < width; x += 2) {
        const int a = (x + ms / 58) % 98, b = (x + ms / 39) % 134;
        const int ridge = std::max(0, 28 - std::abs(a - 35) * 2 / 3) + std::abs(a % 11 - 5) / 2;
        c.box(x, 132 - ridge, 2, ridge, far);
        const int cliff = std::max(0, 18 - std::abs(b - 84) / 2) + (b / 6) % 3;
        c.box(x, 132 - cliff, 2, cliff, near);
    }
    for (int y = 132; y < width; y += 2) c.box(0, y, width, 2, mix(sea, near, (y - 132) * 5));
    c.box(0, 132, width, 1, haze);
    for (int i = 0; i < 40; ++i) {
        const int x = width - (i * 67 + ms / (44 - i / 2)) % 192;
        c.box(x, 134 + i * 17 % 45, 3 + i % 8, 1, std::abs(x - 112) < 14 ? haze : far);
    }
    const int boat = 206 - ms / 27 % 232, deck = 149 + wave(1, ms / 320.f);
    c.box(boat - 8, deck, 17, 2, near);
    c.box(boat - 6, deck + 2, 13, 1, near);
    for (int i = 0; i < 12; ++i) {
        c.box(boat - i / 2, deck - 13 + i, 1 + i / 2, 1, cloud);
        if (i > 3) c.box(boat + 2, deck - 13 + i, (i - 2) / 2, 1, haze);
    }
}

void pillar(const Canvas &c, int x, int y, int dir) {
    // Mirror the same brass cap above and below each opening.
    const auto band = [&](int start, int h, int half, Color color) {
        c.box(x - half, y + (dir > 0 ? start : 1 - start - h), 2 * half + 1, h, color);
    };
    const int top = dir > 0 ? y + 7 : 0, h = dir > 0 ? width - top : y - 6;
    c.box(x - 10, top, 21, h, ink);
    c.box(x - 8, top, 17, h, 0x14546C);
    c.box(x - 8, top, 13, h, 0x159C99);
    c.box(x - 7, top, 3, h, 0x62E4B3);
    c.box(x + 1, top, 2, h, 0x23BC9F);
    band(0, 10, 12, ink);
    band(1, 7, 11, 0xB15B36);
    band(1, 5, 11, gold);
    band(1, 2, 10, 0xFFF2A4);
    band(3, 4, 7, 0xDC7832);
    band(2, 6, 4, ink);
    for (int i = -3; i <= 3; ++i) band(5 + i, 1, 3 - std::abs(i), i < 0 ? white : mint);
}

void star(const Canvas &c, int x, int y) {
    for (int i = -6; i <= 6; ++i) {
        const int r = std::abs(i) < 2 ? 6 - std::abs(i) * 3 : (6 - std::abs(i)) / 2;
        c.box(x - r - 1, y + i, r * 2 + 3, 1, 0xC14B30);
        c.box(x - r, y + i, r * 2 + 1, 1, gold);
    }
    c.box(x - 2, y, 5, 1, white);
    c.box(x, y - 3, 1, 7, white);
}

void bird(const Canvas &c, int ms) {
    // A wing beat launches each parabola. The short arc peaks at the star.
    const int i = (ms + 250) / period, t = (ms + 250) % period;
    const int delta = height[i + 1] - height[i];
    const int beat = t < 500 ? 500 : 550;
    const float p = (t < 500 ? t : (t - 500) % beat) / float(beat);
    const float slope = t < 500 ? 0 : delta / 1100.f;
    const int y = height[i] + 15 + roundToInt(slope * (t - 500) - 0.00024f * beat * beat * p * (1 - p));
    const int pitch = roundToInt(14 * (slope + 0.00024f * beat * (2 * p - 1)));
    const int exit = std::max(0, ms - gates * period - 400);
    const int x = birdX + exit * exit / 28000;
    constexpr Color coral = 0xFF5260, berry = 0xB32657;
    // Tail, crest, white bib and a gold bill.
    for (int d : {-1, 1}) {
        c.line(x - 6, y + 2, x - 15, y - pitch + 3 * d, ink, 5);
        c.line(x - 6, y + 2, x - 15, y - pitch + 3 * d, 0x19869A, 2);
        c.line(x + 2, y - 6, x - 3 + 3 * d, y - 11 - d, ink, 4);
        c.line(x + 2, y - 6, x - 3 + 3 * d, y - 11 - d, coral, 2);
    }
    c.oval(x, y, 12, 10, ink);
    c.oval(x, y, 10, 9, berry);
    c.oval(x + 1, y - 2, 9, 7, coral);
    c.oval(x + 3, y + 4, 6, 4, white);
    c.box(x - 1, y - 7, 5, 2, 0xFF9C7D);
    c.oval(x + 6, y - 2 + pitch, 4, 4, white);
    c.oval(x + 6, y - 2 + pitch, 3, 3, ink);
    c.box(x + 6, y - 4 + pitch, 2, 2, white);
    c.box(x + 3, y + 2 + pitch, 4, 1, berry);
    for (int j = 0; j < 6; ++j) {
        const int h = (6 - j) / 2;
        c.box(x + 10 + j, y + pitch - h, 1, 2 * h + 1, ink);
        if (h) c.box(x + 10 + j, y + pitch - h + 1, 1, 2 * h - 1, gold);
    }
    const int wing = wave(8, tau * p - 0.9f);
    constexpr int feathers[] = {2, 4, 5, 5, 5, 5, 5, 4, 4, 4, 3, 3, 3, 2, 1};
    for (int j = 0; j < 15; ++j) {
        const int v = y + 1 + wing * j / 12, r = feathers[j];
        c.box(x - j, v - r, 1, 2 * r + 1, ink);
        if (j && r > 1) {
            c.box(x - j, v - r + 1, 1, 2 * r - 1, 0x146086);
            c.box(x - j, v - r + 1, 1, r, 0x28D6C9);
            if (j < 10) c.box(x - j, v - r + 1, 1, 1, mint);
        }
    }
}

void render(const Canvas &c, int ms) {
    coast(c, ms);
    const int score = std::min(ms / period, gates);
    for (int i = std::max(1, score); i <= std::min(gates, score + 2); ++i) {
        const int age = ms - i * period, x = birdX - age / 16;
        const int gap = 35 - i / 9;
        if (x < -12 || x >= width + 12) continue;
        for (int d : {-1, 1}) pillar(c, x, height[i] + d * gap, d);
        if (age < 0) star(c, x, height[i]);
        else sparks(c, x, height[i], age, gold);
    }
    if (ms > gates * period + 400) {
        for (int i = 0; i < 5; ++i)
            sparks(c, 44 + i * 24, 58 + i % 2 * 51, ms - gates * period - 480 - i * 290, mint);
    }
    bird(c, ms);
    c.box(76, 7, 29, 15, ink);
    for (int x : {76, 104}) c.oval(x, 14, 7, 7, ink);
    star(c, 80, 14);
    c.number(91, 10, score, 2, white, 2);
}
} // namespace Flappy

// A maintenance bot returns four charges to the beacon in the canopy.
void barrel(const Canvas &c, int x, int y, int angle) {
    c.oval(x, y, 7, 7, ink);
    c.oval(x, y, 6, 6, 0xFFC65D);
    c.oval(x, y, 5, 5, 0xA74420);
    const int dx = wave(4, angle / 7.0f), dy = wave(4, angle / 7.0f + 1.57f);
    c.line(x - dx, y - dy, x + dx, y + dy, 0xFF9B3A, 2);
    c.box(x - 1, y - 1, 3, 3, white);
    c.box(x - 3, y - 5, 4, 1, white);
}

void dynamite(const Canvas &c, int x, int y, float spin, int t) {
    const int dx = wave(5, spin), dy = wave(5, spin + tau / 4);
    c.line(x - dx, y + dy, x + dx, y - dy, ink, 8);
    c.line(x - dx, y + dy, x + dx, y - dy, 0xC5214E, 6);
    c.line(x - dx - 1, y + dy - 1, x + dx - 1, y - dy - 1, 0xFF5339, 3);
    c.line(x - dy / 2, y - dx / 2, x + dy / 2, y + dx / 2, gold, 2);
    const int sx = x + 2 * dx + dy / 2, sy = y - 2 * dy + dx / 2;
    c.line(x + dx, y - dy, sx, sy, white);
    const int r = 1 + t / 90 % 3;
    c.box(sx - r, sy, 2 * r + 1, 1, gold);
    c.box(sx, sy - r, 1, 2 * r + 1, gold);
    c.box(sx - 1, sy - 1, 2, 2, white);
}

// The crystal on the guardian's brow stays behind for the last jump.
void guardian(const Canvas &c, int t, int dir, int lift) {
    constexpr int release = 900, impact = 2250;
    const int y = 24 + wave(1, t / 190.0f) - lift * lift / 15000;
    const float windup = pulse(t - 610, 520), swing = pulse(t - 1000, 360);
    const int handX = 90 + dir * (23 - roundToInt(5 * windup) + roundToInt(7 * swing));
    const int handY = y + 8 - roundToInt(10 * windup - 3 * swing);
    constexpr Color stone = 0x996BEE, shadow = 0x513591, glint = 0xD6B2FF;
    for (int side : {-1, 1}) {
        const int x = side == dir ? handX : 90 + side * 22;
        const int h = side == dir ? handY : y + 8 + wave(1, t / 120.0f);
        c.line(90 + side * 11, y + 2, x, h, ink, 13);
        c.line(90 + side * 11, y + 2, x, h, shadow, 10);
        c.oval(x, h, 7, 7, ink);
        c.oval(x, h, 6, 6, shadow);
        for (int i = -1; i <= 1; ++i) {
            c.box(x + i * 4 - 1, h - 4, 3, 7, stone);
            c.box(x + i * 4 - 1, h - 4, 3, 2, glint);
        }
        // Curved horns.
        for (int i = 0; i < 10; ++i) {
            const int u = 90 + side * (18 - i * i / 13);
            c.box(u - 1 - i / 2, y - 17 + i, 3 + i, 1, ink);
            c.box(u - i / 2, y - 17 + i, 1 + i, 1, i < 6 ? gold : 0xFF8736);
        }
    }
    c.box(79, y + 9, 23, 7, ink);
    c.oval(90, y, 17, 15, ink);
    c.oval(90, y, 16, 14, shadow);
    c.oval(90, y - 3, 15, 11, stone);
    c.box(84, y - 13, 13, 2, glint);
    c.box(80, y + 4, 21, 8, ink);
    c.box(85, y + 9, 11, 3, 0xE94D72);
    for (int side : {-1, 1}) {
        const int x = 90 + side * 8;
        c.oval(x, y - 1, 6, 5, ink);
        c.box(x - 3, y - 2, 7, t > impact - 20 && t < impact + 180 ? 1 : 4, gold);
        c.box(x + dir - 1, y - 2, 2, 3, ink);
        c.line(x - side * 5, y - 2, x + side * 5, y - 6, shadow, 3);
        for (int i = 0; i < 5; ++i) c.box(x - side - 2 + i / 2, y + 4 + i, 5 - i, 1, white);
    }
    if (t < release) {
        dynamite(c, handX + dir * 2, handY - 5, dir * (swing - windup) * 0.6f, t);
        c.box(handX - 3, handY - 1, 7, 3, glint);
    } else if (t < impact) {
        // Follow the open end of the upper deck, clear of the ladder.
        const float p = (t - release) / static_cast<float>(impact - release);
        dynamite(c, 90 + dir * roundToInt(29 + 27 * p), 25 + roundToInt(p * (66 * p - 22)),
                 dir * (0.25f + tau * p), t);
    } else {
        const int age = t - impact, x = 90 + dir * 56;
        if (age < 350) {
            for (int i = 0; i < 5; ++i) {
                const int r = 7 - age / 55;
                c.oval(x + wave(3 + age / 35, i * tau / 5), 68 + wave(5, i * tau / 5 + 1.57f) - age / 24,
                       r, r, age < 160 ? 0xFF622A : 0xBDA3DA);
            }
        }
        sparks(c, x, 68, age, gold);
    }
}

void climber(const Canvas &c, int x, int y, int direction, int t, bool climbing, bool airborne) {
    const int step = airborne ? 3 : wave(2, t / 95.0f);
    for (int side : {-1, 1}) {
        const int stride = side * step;
        c.box(x + side * 3 - 2, y - 5, 4, 5, ink);
        c.box(x + side * 3 - 2, y - 2 - std::max(0, stride), 5, 2, 0xFFA935);
        const int hand = y - 6 - (climbing ? stride + 3 : airborne ? 6 : stride);
        c.line(x + side * 4, y - 8, x + side * 7, hand, ink, 3);
        c.box(x + side * 7 - 1, hand - 1, 3, 3, gold);
    }
    c.box(x - 5, y - 11, 11, 8, ink);
    c.box(x - 4, y - 10, 9, 6, 0x02BAAB);
    c.box(x - 2, y - 7, 5, 2, mint);
    c.box(x - 7, y - 17, 15, 10, ink);
    c.box(x - 6, y - 16, 13, 8, white);
    c.box(x - 5 + direction, y - 15, 11, 6, 0x163146);
    for (int side : {-1, 1}) c.box(x + side * 2 + direction * 2, y - 14, 2, 3, mint);
    c.box(x, y - 20, 1, 3, ink);
    c.box(x - 1, y - 21, 3, 3, 0xFD6352);
}

void tower(const Canvas &c, int ms) {
    const int stage = ms / 15000, time = ms % 15000;
    const int level = time / 3750, t = time % 3750;
    const int roll = std::min(t, 2700), drop = t - roll;
    const int mirror = stage % 2 ? -1 : 1;
    const auto direction = [=](int floor) { return floor % 2 ? -mirror : mirror; };
    const auto height = [](int floor) { return 148 - 36 * floor; };
    c.box(0, 0, width, width, stage < 2 ? 0x102B43 : 0x321D44);
    c.oval(95, 78, 70, 76, stage < 2 ? 0x184653 : 0x5B355E);
    for (int i = 0; i < 13; ++i) {
        const int x = 14 * i;
        c.box(x, 0, 3 + i % 4, width, 0x14283A);
        c.oval(x, 28 + (i * 41) % 120, 10, 26, 0x153747);
        for (int j = 0; j < 4; ++j) {
            const int y = 8 + (i * 19 + 27 * j + ms / 100) % 162;
            c.box(x + wave(5, i + ms / 750.0f) + 10, y, 2, 2, 0x379F8B);
        }
    }
    for (int side : {-1, 1}) {
        const int x = 90 + side * 65;
        c.box(x - 4, 24, 9, 129, ink);
        c.box(x - 2, 24, 5, 129, 0x416C72);
        for (int i = 0; i < 5; ++i) {
            c.box(x - 5, 40 + i * 22, 11, 4, 0x669798);
            c.oval(x + 5, 51 + i * 22, 4, 2, 0x40B178);
            c.oval(x - 5, 54 + i * 22, 4, 2, 0x68D370);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const int y = height(i), dir = direction(i);
        if (i < 3) {
            const int ladder = 90 + dir * 40;
            for (int k = 0; k < 7; ++k) c.box(ladder - 6, y - 5 - 5 * k, 13, 2, 0xBDD1A6);
            for (int side : {-1, 1}) c.box(ladder + side * 6 - 1, y - 36, 3, 36, 0x48B59B);
        }
        // Open ends let each barrel fall onto the next conveyor.
        const int left = dir > 0 ? 44 : 27;
        c.box(left - 1, y, 111, 7, ink);
        c.box(left, y, 109, 2, 0xFFCC6D);
        c.box(left, y + 2, 109, 3, 0x914065);
        for (int j = 0; j < 13; ++j)
            c.box(left + 3 + j * 8 - dir * ((t / 60) % 8 - 3), y + 3, 3, 2, 0xF57C4D);
        const int x = 90 + dir * (55 - roll * 110 / 2700);
        barrel(c, x, y - 7 + 36 * drop * drop / (1050 * 1050), x);
        if (i == 3 && level < 3) guardian(c, t, mirror, level == 2 ? drop : 0);
        if (i > level || (i == level && t < 1350)) {
            const int v = y - 24 + wave(2, ms / 260.0f + i);
            for (int j = -5; j <= 5; ++j) c.box(85 + std::abs(j), v + j, 11 - 2 * std::abs(j), 1, 0x00C9BB);
            c.box(89, v - 3, 2, 4, white);
        }
    }
    const int dir = direction(level);
    const int x = 90 + dir * (roll * 80 / 2700 - 40);
    const int climb = level < 3 ? drop * 36 / 1050 : 0;
    const float jumpTime = std::clamp((t - 680) / 1340.0f, 0.0f, 1.0f);
    const int jump = roundToInt(62 * jumpTime * (1 - jumpTime));
    const bool lit = level == 3 && t > 2500;
    const int beacon = 90 - mirror * 40;
    c.box(beacon - 1, 17, 3, 21, 0x68ACAD);
    c.oval(beacon, 20, 6, 6, ink);
    c.oval(beacon, 20, 4, 4, lit ? gold : 0x8B5478);
    climber(c, x, height(level) - climb - jump, climb ? 0 : dir, t, climb > 0, jump > 0);
    sparks(c, 90, height(level) - 24, t - 1350, mint);
    for (int i = 0; i < 4; ++i) {
        c.box(72 + i * 10, 160, 8, 8, ink);
        c.box(74 + i * 10, 162, 4, 4, i < level + (t >= 1350) ? mint : 0x455077);
    }
    if (lit) {
        sparks(c, beacon, 20, (t - 2500) % 540, gold);
        sparks(c, 95, 45, (t - 2500) % 700, mint);
    }
}
}

void ArcadeScenes::render(uint16_t *pixels, Avatar::ArcadeGame game, uint32_t elapsedMs, float opacity,
                          bool deferExpansion) {
    const Canvas canvas{pixels, static_cast<unsigned>(opacity * 256)};
    if (game == Avatar::ArcadeGame::Duel) Battle::duel(canvas, elapsedMs);
    if (game == Avatar::ArcadeGame::Flight) flight(canvas, elapsedMs);
    if (game == Avatar::ArcadeGame::Tower) tower(canvas, elapsedMs);
    if (game == Avatar::ArcadeGame::Summit) Summit::summit(canvas, elapsedMs);
    if (game == Avatar::ArcadeGame::Flappy) Flappy::render(canvas, elapsedMs);
    if (game == Avatar::ArcadeGame::Quest) return ArcadeQuest::render(canvas, elapsedMs);
    if (game == Avatar::ArcadeGame::Quest3D)
        ArcadeQuest3D::render(pixels, pixels + width * width, width, width, elapsedMs);
    if (!deferExpansion) Board::expand2x(pixels, pixels, width);
}
