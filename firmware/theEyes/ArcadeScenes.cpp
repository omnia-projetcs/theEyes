#include "ArcadeScenes.h"
#include "Board.h"
#include "DuelSprites.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int width = Board::size / 2;
static_assert(width == 180);
using Color = uint32_t;
constexpr Color ink = 0x10122C;
constexpr Color white = 0xFFF9E6;
constexpr Color gold = 0xFFCE55;
constexpr Color mint = 0x78FDE5;
constexpr float tau = 6.2831853f;

int roundToInt(float n) {
    return static_cast<int>(std::lround(n));
}

int wave(int distance, float phase) {
    return roundToInt(distance * std::sin(phase));
}

float pulse(int t, int duration) {
    const float p = std::max(0.0f, 1.0f - std::abs(t) / static_cast<float>(duration));
    return p * p * (3 - 2 * p);
}

// Use the first quarter of the existing framebuffer for a 180x180 pixel-art
// canvas. Expanding backwards avoids a second buffer and per-frame allocations.
struct Canvas {
    uint16_t *pixels;
    unsigned light;

    uint16_t shade(Color rgb) const {
        if (light < 256) {
            rgb = ((((rgb & 0xFF00FF) * light) >> 8) & 0xFF00FF)
                | ((((rgb & 0x00FF00) * light) >> 8) & 0x00FF00);
        }
        return Board::lcdColor(rgb);
    }

    void box(int x, int y, int w, int h, Color rgb) const {
        const int right = std::min(width, x + w), bottom = std::min(width, y + h);
        x = std::max(0, x);
        if (x >= right) return;
        const auto color = shade(rgb);
        for (int row = std::max(0, y); row < bottom; ++row) {
            std::fill(pixels + row * width + x, pixels + row * width + right, color);
        }
    }

    void oval(int x, int y, int rx, int ry, Color rgb) const {
        for (int i = -ry; i <= ry; ++i) {
            const int r = roundToInt(rx * std::sqrt(1.0f - static_cast<float>(i * i) / (ry * ry)));
            box(x - r, y + i, r * 2 + 1, 1, rgb);
        }
    }

    void line(int x, int y, int u, int v, Color rgb, int size = 1) const {
        const int length = std::max({std::abs(u - x), std::abs(v - y), 1});
        for (int i = 0; i <= length; ++i) {
            box(x + (u - x) * i / length - size / 2, y + (v - y) * i / length - size / 2, size, size, rgb);
        }
    }

    void number(int x, int y, int value, int digits, Color color, int scale = 1) const {
        constexpr unsigned glyph[] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717};
        while (digits--) {
            const int left = x + digits * 4 * scale;
            const auto code = glyph[value % 10];
            for (int i = 0; i < 15; ++i) {
                if (code & (1 << (14 - i))) {
                    box(left + i % 3 * scale, y + i / 3 * scale, scale, scale, color);
                }
            }
            value /= 10;
        }
    }
};

// Hand-drawn sprites use digits for palette indices and dots for empty pixels.
void sprite(const Canvas &c, int left, int top, int dir, const char *rows, const Color (&palette)[10]) {
    int x = left;
    for (const char *p = rows; *p;) {
        const char cell = *p++;
        if (cell == '\n') {
            ++top;
            x = left;
            continue;
        }
        int run = 1;
        while (*p == cell) { ++run; ++p; }
        if (cell != '.') c.box(dir > 0 ? x : x - run + 1, top, run, 1, palette[cell - '0']);
        x += dir * run;
    }
}

void sparks(const Canvas &c, int x, int y, int age, Color color) {
    if (age < 0 || age > 460) return;
    if (age < 140) {
        c.oval(x, y, 7, 7, color);
        c.oval(x, y, 4, 4, white);
    }
    for (int i = 0; i < 10; ++i) {
        const float a = i * tau / 10 + 0.3f;
        const int r = 4 + age * (i % 3 + 2) / 88;
        c.line(x + wave(r, a), y + wave(r, a + 1.57f), x + wave(r + 3, a),
               y + wave(r + 3, a + 1.57f), i % 2 ? white : color, age < 220 ? 2 : 1);
    }
}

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

void heroSprite(const Canvas &c, Hero id, int x, int foot, int dir, const Frame &frame, int step = 1) {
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
            c.box(left + dx, top + row / step, (u - start) / step, 1, hero.palette[cell - 'A']);
        }
    }
}

void portrait(const Canvas &c, Hero id, int x, int foot, int dir, int step = 1) {
    heroSprite(c, id, x, foot, dir, {characters[id].face, 24, 24, 12, 0}, step);
}

Color mix(Color a, Color b, unsigned p) {
    constexpr unsigned rb = 0xFF00FF, green = 0xFF00;
    return ((((a & rb) * (256 - p) + (b & rb) * p) >> 8) & rb)
         | ((((a & green) * (256 - p) + (b & green) * p) >> 8) & green);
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

struct Hit {
    int time, center, side;
    Motion move;
    bool blocked = false, relay = false;
};

constexpr int roundMs = Avatar::arcadeDurationMs / 2;
// Contact times in ms. The opening pair trades seven blows before the
// first tag. From there the teams take turns tagging every 3.6 seconds.
constexpr Hit sequence[] = {
    {  650, 94, 0, Motion::Jab, true}, { 1190, 86, 1, Motion::Sweep},
    { 1760, 92, 0, Motion::Cross},     { 2880, 93, 0, Motion::Special},
    { 3550, 90, 1, Motion::Jab, true}, { 4720, 87, 1, Motion::Special},
    { 5400, 95, 0, Motion::High},

    { 6200, 80, 1, Motion::Flight, true, true},
    { 6950, 90, 0, Motion::Cross, true}, { 7580, 83, 1, Motion::Sweep},
    { 8750, 93, 1, Motion::Special},

    { 9800, 90, 0, Motion::High, false, true},
    {10460, 84, 1, Motion::Cross, true}, {11120, 92, 0, Motion::Sweep},
    {12300, 88, 0, Motion::Special},

    {13400, 82, 1, Motion::Jab, false, true},
    {14000, 78, 1, Motion::Cross, true}, {14580, 88, 0, Motion::Jab},
    {15740, 96, 1, Motion::Special},

    {17000, 99, 0, Motion::Sweep, true, true},
    {17720, 88, 1, Motion::Jab}, {18280, 95, 0, Motion::Jab},
    {19460, 88, 0, Motion::Special},

    {20600, 82, 1, Motion::High, false, true},
    {21300, 92, 0, Motion::Cross, true}, {21950, 84, 1, Motion::Sweep},
    {22640, 96, 0, Motion::Flight, true}, {23300, 87, 1, Motion::Jab},

    {24200, 92, 0, Motion::Flight, false, true},
    {24900, 84, 1, Motion::Cross, true}, {25440, 90, 0, Motion::Jab},
    {26600, 96, 0, Motion::Special}, {27240, 87, 1, Motion::Jab},
    {27850, 92, 0, Motion::Cross, true}, {29030, 86, 1, Motion::Special}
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
    return std::clamp(contact.width - contact.pivot + 19, 40, 82) + (hit.blocked ? 5 : 0);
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
    if (!attacks && hit.blocked && std::abs(t) < 160)
        return sample(Motion::Guard, 160 - std::abs(t), 120);
    if (!attacks && !hit.blocked && t >= 0 && (ko || t < 200))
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
    const bool hover = id == Storm || id == Magneto;
    int foot = floorY - rise - lift - (hover ? 2 + wave(2, time / 245.0f) : 0);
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
    heroSprite(c, id, x, foot, dir, frame);
    if (special) {
        const int center = hit.side == (dir < 0) ? hit.center : width - hit.center;
        power(c, id, x, foot, dir, t, center + dir * 31, impactHeight(id, hit.move));
    } else if (!attacks && hit.blocked && std::abs(t) < 160) {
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
        const int text = center + dir * 14 - 22;
        for (int i = 0; i < 4; ++i) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (!(tag[i][row] & (16 >> col))) continue;
                    const int u = text + i * 12 + col * 2 + (6 - row) / 2;
                    c.box(u + 1, 143 + row * 2, 2, 2, ink);
                    c.box(u, 141 + row * 2, 2, 2, row < 4 ? white : gold);
                }
            }
        }
    }
}

void duel(const Canvas &c, int ms) {
    const int round = (ms / roundMs) % 4, time = ms % roundMs;
    waterfront(c, time, round);

    // Interpolate the spacing between successive contacts. A longer break gives
    // both players time to retreat; two quick strikes form a close-range combo.
    constexpr int last = sizeof(sequence) / sizeof(*sequence) - 1;
    const int flip = round % 2;
    const Squads squads(time, flip);
    int hp[] = {42, 42};
    int next = 0;
    while (next <= last && time >= sequence[next].time) {
        const auto &hit = sequence[next];
        const int defender = 1 - (hit.side ^ flip);
        if (!hit.blocked) {
            const int damage = hit.move == Motion::Special ? 6 : 2;
            hp[defender] = next == last ? 0 : hp[defender] - damage;
        }
        ++next;
    }
    const bool ko = next > last;
    auto strike = [=](int index) {
        auto hit = sequence[index];
        // Frame the two widest releases before mirroring the stage.
        if (hit.move == Motion::Special) {
            const Hero id = striker(hit, round);
            if (id == Venom) hit.center = 78;
            if (id == IronMan) hit.center = 96;
        }
        // Vary the combinations in the second pair of matches.
        if (round >= 2 && !hit.blocked) {
            if (hit.move == Motion::Jab) hit.move = Motion::Sweep;
            else if (hit.move == Motion::Sweep) hit.move = Motion::Cross;
            else if (hit.move == Motion::Cross) hit.move = Motion::High;
        }
        return hit;
    };
    const auto prev = strike(std::max(0, next - 1));
    const auto upcoming = strike(std::min(next, last));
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
    const int recoil = t > 0 ? roundToInt((hit.blocked ? 3 : 7) * pulse(t - 96, 100)) : 0;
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
    const int impactY = impactHeight(member(attacker, round, squads.active[attacker]), hit.move);
    if (finisher >= -480) {
        teamPanel(c, attacker, round, 3, finisher, true);
    } else if (squads.relay) {
        const int side = squads.relay->side ^ flip;
        const int age = time - squads.relay->time;
        teamPanel(c, side, round, squads.active[side] + (age < -200), age, false);
    }
    if (t >= 0 && t < 115) {
        const int r = 6 - t / 21;
        const Color color = hit.blocked ? mint : gold;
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

void plane(const Canvas &c, int x, int y, bool hero, int bank, int ms, bool leader = false) {
    const int dir = hero ? -1 : 1;
    const int span = hero ? 21 : leader ? 22 : 12;
    const Color hull = hero ? 0xE2F0FA : leader ? 0x975DE0 : 0xF45841;
    const Color edge = hero ? 0x6683AC : leader ? 0x593B98 : 0xAA3041;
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

struct Position { int x, y; };

Position pilot(int ms) {
    return {90 + wave(46, ms / 1150.0f) + wave(14, ms / 476.0f), 135 + wave(9, ms / 730.0f)};
}

Position squad(int i, int t, int waveIndex) {
    const int side = (i + waveIndex) % 2 ? 1 : -1;
    const float sweep = t / 770.0f;
    return {90 + side * wave(i == 5 ? 41 : 67, sweep + waveIndex * 1.2f),
            -20 + t / (i == 5 ? 38 : 20) + wave(8, t / 310.0f)};
}

void flight(const Canvas &c, int ms) {
    ocean(c, ms);
    const auto player = pilot(ms);
    for (int i = 1; i < 17; ++i) {
        auto prev = pilot(ms - 32 * i);
        for (int side : {-1, 1}) c.box(prev.x + side * 11, prev.y + i * 2 + 5, 1, 2, i < 6 ? white : 0x68CADB);
    }
    int score = 0;
    for (int waveIndex = 0; waveIndex < 6; ++waveIndex) {
        for (int i = 0; i < 6; ++i) {
            const int entry = waveIndex * 10000 + i * 1240;
            const int t = ms - entry;
            const int hit = i == 5 ? 3120 : 1570 + (i % 3) * 145;
            if (t >= hit) score += i == 5 ? 500 : 100;
            if (t < 0 || t >= hit + 460) continue;
            const auto target = squad(i, hit, waveIndex);
            if (t >= hit) {
                sparks(c, target.x, target.y, t - hit, gold);
                continue;
            }
            const auto p = squad(i, t, waveIndex);
            const int bank = (squad(i, t + 60, waveIndex).x - p.x) / 4;
            plane(c, p.x, p.y, false, bank, ms, i == 5);
            // Pulses travel from the actual earlier positions to the rendezvous point.
            for (int j = 0; j < 3; ++j) {
                const int start = hit - 415 - 130 * j;
                if (t < start || t > start + 415) continue;
                const auto from = pilot(entry + start);
                const auto to = squad(i, start + 415, waveIndex);
                for (int side : {-1, 1}) {
                    int x = from.x + side * 8;
                    int y = from.y - 9;
                    x += (to.x - x) * (t - start) / 415;
                    y += (to.y - y) * (t - start) / 415;
                    c.oval(x, y, 2, 3, 0x1077CB);
                    c.box(x - 1, y - 2, 2, 4, white);
                }
            }
            if (t > 780) {
                const auto origin = squad(i, 780, waveIndex);
                const int age = t - 780;
                for (int side : {-1, 1}) {
                    const int x = origin.x + side * age / 45;
                    const int y = origin.y + age / 8;
                    c.oval(x, y, 3, 3, 0xE3354D);
                    c.oval(x, y, 1, 1, gold);
                }
            }
        }
    }
    plane(c, player.x, player.y, true, (pilot(ms + 100).x - player.x) / 4, ms);
    c.box(62, 12, 56, 12, ink);
    for (int i = 0; i < 3; ++i) {
        c.box(68 + 7 * i, 16, 5, 2, gold);
        c.box(70 + 7 * i, 15, 1, 5, gold);
    }
    c.number(92, 15, score, 5, white);
}

// Floating gardens. The fox runs to the edge of each island, jumps, then lands
// on the next one. Use the same path for the coins and their pickup flashes.
int islandY(int index) {
    constexpr int levels[] = {124, 112, 98, 119, 133, 111, 92, 109};
    return levels[(index + 8) % 8];
}

int foxY(int island, int t) {
    const float p = std::clamp((t - 400) / 1200.0f, 0.0f, 1.0f);
    return roundToInt(islandY(island) * (1 - p) + islandY(island + 1) * p - 156 * p * (1 - p));
}

void fox(const Canvas &c, int x, int y, int ms, bool airborne) {
    constexpr Color fur[] = {ink, 0xA72D39, 0xF35D29, 0xFF9B38, 0xFFD26C,
                             white, 0x875073, 0x037483, 0x12D2C1, mint};
    const int stride = airborne ? 3 : wave(3, ms / 55.0f);
    y += airborne ? 0 : std::abs(stride) / 2;
    sprite(c, x - 20, y - 14 + wave(2, ms / 138.0f), 1,
           "..00000\n.05555500\n05555544400\n055543333330\n.0543332233300\n"
           ".02332222222220\n..0222221112220\n...01211111110\n....000000000", fur);
    for (int d : {-1, 1}) {
        const int foot = x + d * (2 + stride / 2);
        c.line(x, y - 6, foot, y - 2, ink, 4);
        c.box(foot - 1, y - 3 - (d * stride < 0 ? 1 : 0), 4, 2, fur[1]);
    }
    sprite(c, x - 5, y - 11, 1, ".00000000\n0222244440\n0122255550\n0122255550\n.01225550\n.00111100", fur);
    for (int k = 0; k < 15; ++k)
        c.box(x - k - 2, y - 13 + wave(2, ms / 86.0f - k * 0.38f), 2, 3, k <= 10 ? fur[8] : fur[9]);
    sprite(c, x - 8, y - 26, 1,
           "..00..........00\n..0300......0030\n..03430000003330\n..03123333332130\n"
           "..02223444433220\n..02333333333330\n.023333333330030\n.022333333330500\n"
           "02223333443300050\n.01222555555555000\n05555555555555550\n.065555555555550\n"
           "..0066555555500\n....077888880\n....00899980", fur);
    c.line(x - 2, y - 9, x - 4 - stride, y - (airborne ? 12 : 6), ink, 4);
    c.box(x - 5 - stride, y - (airborne ? 13 : 7), 3, 3, white);
}

void summit(const Canvas &c, int ms) {
    constexpr Color skies[][6] = {
        {0x214C9D, 0x56C8EE, 0xC4F9EE, 0x579DC8, 0x336796, 0x153869},
        {0x533599, 0xF67F91, 0xFFDB8B, 0xB65787, 0x693779, 0x382050},
        {0x151639, 0x3B409A, 0x81E0EC, 0x363176, 0x251D54, 0x191434}
    };
    const int world = ms / 20000, island = ms / 2000, t = ms % 2000;
    const auto &sky = skies[world];
    for (int i = 0; i < 32; ++i) {
        const int k = i / 16, f = i % 16;
        Color color = 0;
        for (int shift : {0, 8, 16})
            color |= (((sky[k] >> shift & 255) * (16 - f) + (sky[k + 1] >> shift & 255) * f) / 16) << shift;
        c.box(0, i * 4, width, 4, color);
    }
    c.box(0, 128, width, 52, sky[2]);
    c.oval(136 - ms % 20000 / 650, 54, 16, 16, world == 2 ? white : 0xFFE585);
    for (int i = 0; i < 20; ++i) {
        const int x = (241 + i * 53 - ms / 390) % 180;
        const int y = 17 + (i * 37) % 60;
        if (world == 2) {
            c.box(x, y, 1, 1, white);
            if ((ms / 350 + i) % 8 == 0) c.box(x - 1, y, 3, 1, mint);
        } else if (i % 3 == 0) {
            c.oval(x, y, 16, 3, sky[2]);
            c.oval(x + 2, y - 3, 8, 5, sky[2]);
        }
    }
    for (int layer = 0; layer < 3; ++layer) {
        const int scroll = ms / (170 - layer * 55);
        for (int x = 0; x < width; x += 2) {
            const int pos = x + scroll;
            const int slope = std::abs((pos + layer * 22) % 72 - 36);
            const int y = 103 + layer * 24 + slope / 2
                        + wave(10, pos / 24.0f + layer);
            c.box(x, y, 2, width - y, sky[3 + layer]);
            if (layer == 0 && slope < 14) c.box(x, y, 2, (14 - slope) / 2 + pos % 4, sky[2]);
        }
    }
    constexpr int runner = 68;
    for (int i = island - 1; i <= island + 2; ++i) {
        const int x = runner + 72 * (i - island) - t * 72 / 2000, y = islandY(i);
        if (x < -26 || x > 206) continue;
        if (i % 3 == 1) {
            c.box(x - 9, y + 14, 10, 70, 0x397AC4);
            c.box(x - 6, y + 14, 5, 70, 0x52C6EE);
            for (int k = 0; k < 5; ++k)
                c.box(x - 8 + k * 2, y + 16 + (ms / 13 + k * 11) % 54, 1, 8, mint);
        }
        for (int j = 0; j < 9; ++j) {
            const int u = x - 22 + j * 5, h = 16 + (i + 8 + j * 7) % 11 - 3 * std::abs(4 - j);
            c.box(u, y + 3, 5, h + 2, ink);
            c.box(u + 1, y + 3, 4, h, 0x67417A);
            c.box(u + 1, y + 4, 2, h / 2, 0xBE6791);
            c.box(u, y + 2, 5, 3 + j % 3, 0x008577);
        }
        c.box(x - 24, y, 49, 4, ink);
        c.box(x - 23, y, 47, 3, 0x40CB75);
        c.box(x - 21, y, 43, 1, 0xDAFD76);
        for (int d : {-1, 1}) {
            c.line(x + 19 * d, y, x + 20 * d, y - 6, 0x208666, 2);
            c.oval(x + 20 * d, y - 7, 3, 3, i % 2 ? 0xFF6593 : white);
            c.box(x + 20 * d - 1, y - 8, 3, 3, gold);
        }
        if (i % 2 == 0) {
            const int u = x + 36, v = (y + islandY(i + 1)) / 2 - 8 + wave(4, ms / 260.0f);
            for (int side : {-1, 1}) {
                const int flap = wave(3, ms / 70.0f);
                c.oval(u + side * 7, v - 3 + flap, 4, 2, white);
                c.oval(u + side * 6, v - 1 + flap, 3, 1, mint);
            }
            c.oval(u, v, 6, 6, ink);
            c.oval(u, v, 5, 5, 0xBA3865);
            c.oval(u, v - 1, 5, 4, 0xFC6894);
            for (int side : {-1, 1}) c.box(u + side * 2 - 1, v - 2, 2, 3, ink);
        }
        if (i < island || i > island + 1) continue;
        for (int k = 0; k < 3; ++k) {
            const int pickup = 600 + 400 * k, u = x + 72 * pickup / 2000, v = foxY(i, pickup) - 13;
            const int age = ms - (i * 2000 + pickup);
            if (age < 0) {
                const int r = 1 + std::abs(wave(3, ms / 150.0f + k));
                c.oval(u, v, r + 1, 6, 0x8B4625);
                c.oval(u, v - 1, r, 5, gold);
                c.box(u - r / 2, v - 4, 2, 5, white);
            } else if (age < 350) {
                for (int s : {-1, 1}) {
                    c.box(u + s * (4 + age / 45), v - age / 20, 2, 3, white);
                    c.box(u + s * (7 + age / 48), v + 3 - age / 24, 2, 2, gold);
                }
            }
        }
    }
    fox(c, runner, foxY(island, t), ms, t >= 400 && t < 1600);
    c.box(71, 13, 38, 13, ink);
    c.oval(79, 19, 3, 4, gold);
    c.box(78, 16, 2, 4, white);
    c.number(88, 17, island * 3 + (t >= 600) + (t >= 1000) + (t >= 1400), 3, white);
}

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
    if (game == Avatar::ArcadeGame::Summit) summit(canvas, elapsedMs);
    if (!deferExpansion) Board::expand2x(pixels, pixels, width);
}
