#include "ArcadeQuest.h"
#include "QuestSprites.h"
#include "QuestTimeline.h"

namespace {
using namespace ArcadeArt;
using namespace QuestTimeline;
constexpr Color dark = 0x160F29, ruby = 0xFF4156, jade = 0x46FF9E, arcane = 0xB88AFF;


template<int scale>
void star(const Surface<scale> &c, int x, int y, int r, Color col) {
    c.box(x - r, y, 2 * r + 1, 1, col);
    c.box(x, y - r, 1, 2 * r + 1, col);
    if (r >= 4) c.box(x - 1, y - 1, 3, 3, white);
    if (r > 1) c.box(x, y, 1, 1, white);
}

template<int scale>
void jewel(const Surface<scale> &c, int x, int y, int r, Color col) {
    for (int i = -r; i <= r; ++i) {
        const int half = r - std::abs(i);
        c.box(x - half, y + i, 2 * half + 1, 1, dark);
        c.box(x - half + 1, y + i, 2 * half - 1, 1, i > 0 ? mix(col, dark, 92) : col);
    }
    c.box(x - 1, y - 1, 2, 1, white);
}

// The horizon scrolls at three different speeds as the party travels.
struct Sky { Color zenith, horizon, ridge, valley, near, edge; };
constexpr Sky skies[] = {
    {0x1A224F,0xE69981,0x7F628A,0x3D416C,0x102942,0x74CA9C},
    {0x2F184D,0xEE7442,0x983957,0x551D47,0x271A39,0xFFAD67},
    {0x0F1143,0x26C3DA,0x316BA7,0x193977,0x171744,0x53F5EE},
    {0x120E40,0xDF79B1,0x734783,0x482352,0x271531,0xF5A2D0},
    {0x190B38,0xFF523D,0xAC2549,0x671644,0x2F1138,0xFF7533}
};

void tower(const Canvas &c, int x, int y, int r, Color col, Color lit) {
    c.box(x - r, y, 2 * r + 1, 110 - y, col);
    for (int i = 0; i <= r + 2; ++i) c.box(x - i, y - 2 * (r + 2 - i), i * 2 + 1, 2, col);
    c.box(x, y - 2 * r - 9, 1, 7, col);
    c.box(x + 1, y - 2 * r - 9, 5, 2, lit);
    for (int v = y + 3; v < 100; v += 9) c.box(x - 2, v, 2, 4, lit);
}

void world(const Canvas &c, Stage stage, int ms, int shift, int dy, int flash, int dawn) {
    const auto &s = skies[stage];
    const Color sky = mix(s.zenith, 0x413699, dawn);
    const Color horizon = mix(s.horizon, 0xFFDA90, dawn);
    const Color light = mix(s.edge, gold, dawn);
    for (int y = 0; y < 112; y += 3)
        c.box(0, y, width, 3, mix(mix(sky, horizon, std::min(y * 3, 256)), white, flash));
    for (int i = 1; i < 34; ++i) {
        const int x = (37 * i + 180 - shift / 9 % 180) % 180;
        star(c, x, 12 + i * 67 % 51 + dy, (ms / 220 + i) % 9 == 0 ? 2 : 0, white);
    }
    const int sun = 92 - shift / 16 % 16;
    const int y = 47 + dy;
    const int radius = stage == Abyss ? 24 : 15;
    for (int i = 2; i >= 0; --i) {
        const int r = radius + 4 * i;
        c.oval(sun, y, r, r, i ? mix(horizon, sky, i * 38) : 0xFFF0BB);
    }
    if (stage == Abyss && dawn < 240) c.oval(sun, y, 21 - dawn / 12, 21 - dawn / 12, mix(0x401242, gold, dawn));
    if (stage == Citadel) c.oval(sun - 5, y - 4, 14, 14, mix(sky, horizon, 107));
    for (int i = 0; i < 7; ++i) {
        const int x = (i * 43 + 3200 - ms / 105 - shift / 5) % 220 - 30;
        const int v = 37 + i * 37 % 35 + dy;
        c.box(x, v, 31, 2, horizon);
        c.box(x + 9, v - 2, 17, 2, horizon);
        c.box(x + 18, v + 3, 22, 1, mix(horizon, white, 80));
    }
    for (int layer = 0; layer < 2; ++layer) {
        const Color col = layer ? s.valley : s.ridge;
        for (int x = 0; x < width; x += 2) {
            const int d = x + shift / (layer ? 3 : 6) + layer * 27;
            const int v = 55 + dy + 17 * layer + std::abs(29 - d % 58) + std::abs(6 - d % 12);
            c.box(x, v, 2, 110 - v, col);
            if (d % 58 < 29) c.box(x, v, 2, 3, mix(col, horizon, 115));
        }
    }
    if (stage != Crystal) {
        const int x = (stage == Abyss ? 47 : 117) - shift / 4 % 31;
        for (int i = -2; i <= 2; ++i)
            tower(c, x + 10 * i, 50 + dy + std::abs(i) * 9, i ? 4 : 6, s.valley, horizon);
    }
    c.box(0, 98 + dy, width, 30, s.near);
    for (int x = -24 - shift / 2 % 23; x < 198; x += 23) {
        const int i = (x + 24 + shift / 2) / 23;
        const int v = 62 + dy + (i * 17) % 30;
        if (stage == Meadow) {
            c.box(x - 1, v, 3, 108 - v, s.near);
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 13; ++k)
                    c.box(x - k / 2 - j, v + k + j * 7, k + j * 2 + 1, 1, s.near);
        } else if (stage == Crystal) {
            const int h = 16 + i * 27 % 54;
            for (int k = 0; k < 12; ++k) {
                c.box(x + k, 0, 1, h - 4 * std::abs(6 - k), s.near);
                c.box(x + k, v + 2 * std::abs(6 - k), 1, 110 - v, k < 5 ? s.ridge : s.valley);
            }
            c.line(x, v + 12, x + 6, v, light);
            c.line(x + 6, v, x + 6, 102, s.horizon);
        } else if (stage == Ruins || i % 3 == 0) {
            c.box(x - 5, v, 11, 106 - v, s.near);
            c.box(x - 8, v - 3, 17, 5, s.near);
            c.box(x - 8, v - 3, 17, 1, s.ridge);
            c.box(x - 3, v + 3, 2, 99 - v, s.valley);
            if (stage == Ruins) {
                for (int j = 0; j < 3; ++j) c.box(x + j * 2, v - 2, 2, 3 + i * (j + 4) % 11, 0x492F50);
            }
        } else tower(c, x, v, 7, s.near, light);
    }

    // A band of flagstones separates the silhouettes from the near arches.
    const int top = 105 + dy;
    c.box(0, top, width, width, dark);
    for (int k = 0; k < 4; ++k) {
        const int v = top + k * 8;
        const int w = 19 + k * 5;
        for (int x = -(shift + 11 * k) % w; x < width; x += w) {
            c.box(x, v, w - 1, 7, mix(s.near, 0x9C7FA1, 47 + (x + shift + w) % 34));
            c.box(x, v, w - 1, 1, mix(s.valley, light, 70));
            c.box(x + 2, v + 2, w / 3, 1, s.valley);
        }
    }
    c.box(0, top + 32, width, 2, light);
    c.box(0, top + 34, width, 3, s.valley);
    for (int x = -shift % 42; x < 200; x += 42) {
        const int v = top + 37;
        c.box(x - 4, v, 9, 42, s.near);
        for (int i = 0; i < 7; ++i) {
            c.box(x + 5, v + i * 2, 13 - i * 2, 2, s.valley);
            c.box(x + 25 + i * 2, v + i * 2, 13 - i * 2, 2, s.valley);
        }
        jewel(c, x, v + 4, 4, light);
    }
    for (int i = 0; i < 18; ++i) {
        const int age = (ms / 28 + i * 47) % 91;
        star(c, (i * 73 + age / 4) % 180, 119 - age + dy, i % 6 == 0 ? 1 : 0, light);
    }
}

struct Point { int x, y; };

using Screen = Surface<2>;

void shadow(const Screen &c, int x, int y, int r) {
    c.oval(x, y, r, 3, 0x221731);
    c.oval(x, y, r - 3, 2, dark);
}

// Positions use the scenery grid. Character art keeps all 360 LCD columns.
using namespace QuestSprites;

void actor(const Screen &screen, int pose, int x, int feet, int tint = 0, int dissolve = 0) {
    constexpr char keys[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+/";
    const auto &f = frames[pose];
    uint16_t colors[128];
    for (int i = 0; i < f.count; ++i)
        colors[unsigned(keys[i])] = screen.shade(mix(f.colors[i], 0xFFE7A1, tint));
    const int left = x * 2 - f.pivot, top = feet * 2 - f.height;
    // Each row stores only the span between its first and last opaque pixels.
    const auto *row = reinterpret_cast<const uint8_t *>(f.pixels);
    for (int y = 0; y < f.height && top + y < Board::size; ++y) {
        const int offset = *row++, length = *row++;
        const auto *src = row;
        row += length;
        const int first = std::max(offset, -left);
        const int last = std::min(offset + length, Board::size - left);
        if (top + y < 0 || last <= first) continue;
        auto *dst = screen.pixels + (top + y) * Board::size + (left + first);
        for (int i = first; i < last; ++i, ++dst) {
            const unsigned p = src[i - offset];
            if (p == '.') continue;
            if (dissolve && ((i * 197 + y * 83 + i * y * 13) & 255) < dissolve) continue;
            *dst = colors[p];
        }
    }
}

constexpr Color accents[] = {jade,0x68E6FF,0xFF9737,0xFFAD67,ruby,gold};

Point contact(const Fight &f, bool back) {
    if (f.stage == Abyss) return {121 + f.dx, 77 + f.dy};
    constexpr int center[] = {11,18,14,25};
    return {(back ? 146 : 119) + f.dx, (back ? 128 : 110) + f.dy - center[f.stage]};
}

void ring(const Screen &c, int x, int y, int r, Color col, int thickness = 1) {
    // Midpoint circle, with no floating point operations per pixel.
    int v = 0, err = 1 - r;
    while (v <= r) {
        for (int i : {-1,1}) for (int j : {-1,1}) {
            c.box(x + i * r, y + j * v, thickness, thickness, col);
            c.box(x + i * v, y + j * r, thickness, thickness, col);
        }
        ++v;
        if (err < 0) err += 2 * v + 1;
        else { --r; err += 2 * (v - r) + 1; }
    }
}

void shatter(const Screen &c, Point p, int t, Color hue, int count) {
    if (t < 0 || t >= 990) return;
    for (int i = 0; i < count; ++i) {
        const int u = p.x + (i * 43 % 85 - 42) * t / 980;
        const int v = p.y - (50 + i * 31 % 94) * t / 1000 + t * t / 7300;
        if (v < 135 && t < 530 + (i * 67) % 460)
            star(c, u, v, (i + t / 55) % 4 == 0 ? 2 : 1, i % 3 ? hue : white);
    }
}

void enemies(const Screen &c, const Fight &f) {
    const int t = f.t, rush = f.age[Rush];
    constexpr int types[] = {Slime, Goblin, Ant, Ogre};
    for (int back = 0; back < 2; ++back) {
        const int death = t - f.beats[back ? 2 : 6].time;
        const int hit = back ? f.rear : f.front;
        const Point target = contact(f, back);
        if (death >= 0) shatter(c, target, death, skies[f.stage].edge, 22);
        if (death >= 240) continue;
        const int stride = back ? 0 : ramp(rush + 470, 450, 26) - ramp(rush - 70, 480, 26);
        const int windup = back ? 0 : roundToInt(6 * pulse(rush + 510, 300));
        const int enter = ramp(1020 - t + back * 100, 920, 60);
        const int knock = roundToInt(8 * pulse(hit - 130, 180));
        const int x = target.x + enter - stride + windup + knock + (back && f.stage == Citadel ? 3 : 0);
        const int y = (back ? 128 : 110) + f.dy;
        const int phase = t + back * 385;
        const int bob = wave(1, phase / 145.0f);
        int pose = 0, jump = 0;
        if (f.stage == Meadow) {
            jump = std::max(0, wave(9, phase / 183.0f));
            pose = jump ? 0 : 1;
        } else if (f.stage == Crystal) pose = phase / 380 % 2;
        else if (f.stage == Ruins && enter) pose = 1;
        if (!back && rush >= -710 && rush < 300) {
            pose = rush < -100 ? 1 : 2;
            jump = roundToInt((f.stage == Citadel ? 6 : 14) * pulse(rush + 240, 260));
        }
        shadow(c, x, y, f.stage == Citadel ? 19 : 12);
        actor(c, types[f.stage] + pose, x, y + bob - jump, hit < 96 ? 196 : 0, ramp(death, 240, 256));
    }
}

void demon(const Screen &c, const Fight &f) {
    const int t = f.t, end = t - finale, rush = f.age[Rush], fire = f.age[Fire];
    if (end > 1040) return;
    const bool roar = (fire > -1180 && fire < -150) || end >= -1150;
    const int pose = roar ? Slam + 1 : rush < -100 && rush >= -810 ? Demon + 1 :
                     rush >= -100 && rush < 380 ? Slam : Demon;
    const int forward = ramp(rush + 310, 260, 15) - ramp(rush - 100, 430, 15);
    const int x = 128 + f.dx - forward + roundToInt(5 * pulse(f.front - 100, 160));
    const int y = 124 + f.dy - ramp(1190 - t, 1060, 115) + wave(2, t / 240.0f);
    shadow(c, 129 + f.dx, 125 + f.dy, 33);
    const int blink = f.front < 100 ? 196 : end < 0 ? 0 : std::max(0, 230 - end / 5);
    actor(c, pose, x, y, blink, ramp(end, 1040, 256));
    if (end < 0) {
        const int u = x + (pose == Slam ? -8 : -6), v = y - (pose == Slam ? 36 : roar ? 63 : 49);
        star(c, u, v, 3 + wave(2, t / 87.0f), gold);
        if (pose == Demon) c.box(x - 14, y - 64, 2, 1, gold);
    }
    if (rush >= 0 && rush < 490) {
        for (int i = 0; i < 7; ++i) {
            const int u = 77 + i * 6 - rush / 17;
            const int h = roundToInt(26 * pulse(rush - 170 + i * 18, 220));
            c.line(u, 125, u - 5, 125 - h, ruby, 4);
            c.line(u, 125, u - 5, 125 - h, gold);
        }
    }
}

void glyph(const Screen &c, Point p, int r, int t, Color col) {
    if (r < 3) return;
    ring(c, p.x, p.y, r, col);
    for (int i = 0; i < 6; ++i) {
        const float a = i * tau / 6 + t / 420.0f;
        const int u = p.x + wave(r, a), v = p.y + wave(r, a + 1.57f);
        c.line(u, v, p.x + wave(r, a + 2.094f), p.y + wave(r, a + 3.665f), col);
        star(c, u, v, 1, white);
    }
}

void party(const Screen &c, const Fight &f) {
    const int t = f.t, end = t - finale, run = f.stage != Abyss && t > 7980 ? t - 7980 : 0;
    const int walk = ramp(960 - t, 960, 48) - ramp(run, 1040, 46);
    const int victory = ramp(end - 1100, 1200, 35);
    const int arrow = f.age[Arrow], spell = f.age[Spell], slash = f.age[Slash];
    const int guard = std::min(std::abs(f.age[Rush]), std::abs(f.age[Fire]));
    const int stagger = roundToInt(10 * pulse(guard - 110, 290));
    const bool charge = end >= -3000 && end < -910;
    const bool combo = end >= -910 && end < 450;
    const bool travel = walk || (victory > 0 && victory < 35);
    const bool cheer = end > 2390;
    const int x = f.dx - walk + victory, y = f.dy;
    const int cycle = (t / 93) % 4;
    constexpr int walkMage[] = {Wizard + 1, Walk, Walk + 1, Walk};
    constexpr int runKnight[] = {Knight + 1, Knee, Knee + 1, Knee};
    constexpr int runElf[] = {Stride + 1, Stride, Ranger + 1, Stride};

    const int mage = x + 24, bow = x + 45;
    const int k = x + 76 - stagger + ramp(slash + 420, 400, 18) - ramp(slash - 80, 460, 18)
        + ramp(end + 720, 660, 21) - ramp(end - 300, 650, 21);
    shadow(c, mage, y + 105, 13);
    shadow(c, k, y + 115, 15);
    shadow(c, bow, y + 132, 13);

    const bool cast = spell >= -1150 && spell < 110;
    const int floating = cast || charge || combo ? 6 : 0;
    const int mageY = y + 103 + wave(2, t / 193.0f) - floating;
    int magicPose = Wizard;
    if (travel) magicPose = walkMage[cycle];
    else if (cheer) magicPose = Cast + 1;
    else if (combo) magicPose = Wizard + 3;
    else if (charge || (cast && spell < -710)) magicPose = Wizard + 2;
    else if (cast) magicPose = spell < -520 || spell > -100 ? Cast : Wizard + 3;
    actor(c, magicPose, mage, mageY);
    if (magicPose == Wizard + 2) glyph(c, {mage, mageY - 51}, 9 + wave(2, t / 81.0f), t, mint);
    if (magicPose == Wizard) star(c, mage + 14, mageY - 46, 2 + wave(2, t / 128.0f), mint);

    const int rise = roundToInt((f.stage == Abyss ? 17 : 10) * pulse(slash + 110, 370));
    const int leap = roundToInt(19 * pulse(end + 80, 600));
    const int warriorY = y + 115 - rise - leap + (travel ? wave(3,t / 63.0f) : wave(1,t / 151.0f));
    int stance = Knight;
    if (travel) stance = runKnight[cycle];
    else if (guard < 445) stance = Guard;
    else if ((slash >= 160 && slash < 426) || (end >= 160 && end < 810)) stance = Guard + 1;
    else if ((combo && end >= -110) || (slash >= -96 && slash < 160)) stance = Knight + 3;
    else if ((slash >= -604 && slash < -96) || charge || combo || cheer) stance = Knight + 2;
    actor(c, stance, k, warriorY, guard < 78 ? 130 : 0);
    if (stance == Guard) {
        for (int j = -18; j <= 18; ++j) {
            const int u = k + 21 - j * j / 39;
            c.box(u, warriorY - 22 + j, 2, 1, mint);
            c.box(u + 2, warriorY - 22 + j, 1, 1, white);
        }
    }
    const int archerY = y + 132 + wave(travel ? 3 : 1, t / (travel ? 68.0f : 176.0f));
    int aim = Ranger;
    if (travel) aim = runElf[cycle];
    else if (combo) aim = Ranger + 3;
    else if (charge) aim = Quiver + 1;
    else if (arrow >= -1220 && arrow < -980) aim = Quiver;
    else if (arrow >= -980 && arrow < -390) aim = f.stage == Abyss ? Quiver + 1 : Ranger + 2;
    else if (arrow >= -390 && arrow < 100) aim = Ranger + 3;
    actor(c, aim, bow, archerY);
    if (aim == Ranger + 2 || aim == Quiver + 1) star(c, bow + 18, archerY - 33, 3 + wave(1, t / 60.0f), jade);
    if (travel) {
        for (int i = 0; i < 9; ++i) {
            const int age = (t + i * 105) % 431;
            c.box(x + 19 + (i % 3) * 24 - age / 22, y + 105 + i % 3 * 13 - age / 64, 2, 2, 0xA48386);
        }
    }
}

void impact(const Screen &c, Point p, int t, Color hue) {
    if (t < 0 || t >= 410) return;
    if (t < 180) {
        ring(c, p.x, p.y, 3 + t / 9, white);
        star(c, p.x, p.y, 14 - t / 14, hue);
    }
    for (int i = 0; i < 12; ++i) {
        const float a = i * tau / 12 + .29f;
        const int radius = 3 + (3 + i % 4) * t / 74, length = 11 - t / 39;
        c.line(p.x + wave(radius,a), p.y + wave(radius,a + 1.57f),
               p.x + wave(radius + length,a), p.y + wave(radius + length,a + 1.57f),
               i % 2 ? hue : white, t < 169 ? 2 : 1);
    }
}

void strike(const Screen &c, const Fight &f, Beat beat) {
    const int t = f.t - beat.time;
    if (t < -930 || t >= 800 || beat.action == Trinity) return;
    const auto action = beat.action;
    const auto col = accents[action];
    const bool enemy = action == Fire || action == Rush;
    Point target = enemy ? Point{93 + f.dx, 94 + f.dy} : contact(f, beat.rear);
    const int x = target.x, y = target.y;
    if (action == Arrow && t >= -390 && t < 0) {
        for (int i = 0; i < 3; ++i) {
            const int d = t - i * 55;
            if (d < -390) break;
            const int u = x + d * (x - 64) / 390, v = y + d * (y - 99) / 390 - i * 3;
            const int h = (99 - y) / 4;
            c.line(u - 15, v + h, u, v, jade, 2);
            c.line(u - 12, v + h, u, v, white);
            c.line(u - 5, v - 2, u, v, jade);
            c.line(u - 5, v + 3, u, v, jade);
            if (!i) star(c, u, v, 3, white);
        }
    }
    if (action == Spell && t >= -540 && t < 160) {
        for (int i = 10; i >= 0; --i) {
            const int d = t + 540 - i * 24;
            if (d < 0 || d > 540) continue;
            const int u = 58 + (x - 58) * d / 540;
            const int v = 63 + (y - 63) * d / 540 - 90 * d * (540 - d) / (540 * 540);
            const int r = 7 - i / 2;
            c.oval(u, v, r, r, i % 2 ? arcane : 0x448EFF);
            c.oval(u, v, r - 1, r - 1, i < 4 ? white : mint);
        }
    }
    if (action == Slash && t >= -180 && t < 230) {
        const float head = -2.05f + (t + 180) * .0105f;
        for (int i = 0; i < 35; ++i) {
            const float a = head - i * .053f;
            if (a < -2.1f || a > 1.35f) continue;
            const int u = x - 24 + wave(32,a + 1.57f), v = y + wave(31,a);
            c.box(u, v, 6 - i / 7, 3, i < 14 ? gold : ruby);
            c.box(u + 1, v, 2, 2, white);
        }
    }
    if (action == Fire && t < 250) {
        for (int i = 12; i >= 0; --i) {
            const int d = t - i * 32;
            if (d < -850 || d > 0) continue;
            const int u = x - d * 27 / 850 + wave(2, d / 54.0f);
            const int v = y + d * 48 / 850;
            const int r = 10 - i * 2 / 3;
            c.oval(u, v, r, r, i % 2 ? ruby : 0xEB4915);
            c.oval(u, v, r - 2, r - 1, gold);
            if (i == 0) c.oval(u, v, 5, 6, white);
        }
    }
    impact(c, target, t, col);
    if (!enemy && t >= 0 && t < 750) {
        const int u = std::min(x, 135) - 7, v = y - 25 - t / 39;
        const int amount = f.stage == Abyss ? beat.damage() : 21 + beat.time / 10 % 34 + f.stage * 7;
        const int digits = amount < 10 ? 1 : 2;
        for (int d : {-1,1}) {
            c.number(u + d, v, amount, digits, dark, 2);
            c.number(u, v + d, amount, digits, dark, 2);
        }
        c.number(u, v, amount, digits, col, 2);
    }
}

void hud(const Screen &c, const Fight &f) {
    if (f.stage != Abyss) {
        for (int i = 0; i < 5; ++i) {
            const int u = 64 + i * 13;
            if (i != 4) c.box(u, 14, 13, 1, gold);
            jewel(c, u, 14, i == f.stage ? 6 : 4, i <= f.stage ? gold : 0x66527F);
        }
        return;
    }
    if (f.t > finale + 550) return;
    c.box(52, 12, 76, 8, dark);
    c.box(54, 13, 72, 1, 0xBA854B);
    c.box(54, 15, 72, 3, 0x5E2342);
    const int hp = std::max(0, 100 - f.damage);
    const int length = std::min(ramp(f.t, 1400, 72), (hp * 72 + 99) / 100);
    c.box(54, 15, length, 3, 0xC91439);
    c.box(54, 15, length, 1, f.front < 140 ? white : 0xFF946E);
    for (int dir : {-1,1}) {
        const int u = 90 + 38 * dir;
        c.line(u, 16, u + dir * 7, 12, gold, 2);
        jewel(c, u, 16, 5, ruby);
    }
    // Three seals light up as the party prepares the final attack.
    for (int i = 0; i < 3; ++i) {
        const int x = 70 + 20 * i;
        const bool ready = f.t > 4600 * (i + 1);
        jewel(c, x, 159, 6, ready ? accents[i] : 0x4D465E);
        if (ready && f.t > finale - 3000) star(c, x, 159, 5 + wave(2,f.t / 100.0f), white);
    }
}

void trinity(const Screen &c, int t) {
    if (t < -3000) return;
    constexpr Point origin[] = {{64,99},{57,63},{91,70}};
    constexpr Point core{93,53};
    if (t < 0) {
        const int radius = 4 + ramp(t + 3000, 2450, 17);
        glyph(c, core, radius, t, gold);
        for (int i = 0; i < 3; ++i) {
            const auto p = origin[i];
            const float a = t / 213.0f + i * tau / 3;
            const int u = core.x + wave(radius, a), v = core.y + wave(radius, a + 1.57f);
            jewel(c, u, v, 4, accents[i]);
            if (t < -910) {
                for (int k = 0; k < 10; ++k) {
                    const int r = (k * 17 - t / 26) % 33;
                    star(c, p.x + wave(r, k * 2.4f), p.y + wave(r, k * 2.4f + 1.57f),
                         1 + k % 2, accents[i]);
                }
            } else if (t < -205) {
                c.line(p.x, p.y, core.x, core.y, accents[i], 4);
                c.line(p.x, p.y, core.x, core.y, white);
            }
        }
        if (t >= -910) {
            const int r = 4 + ramp(t + 910, 630, 11);
            const int x = core.x + ramp(t + 326, 326, 29);
            const int y = core.y + ramp(t + 326, 326, 14);
            c.oval(x, y, r, r, gold);
            c.oval(x, y, r - 3, r - 3, white);
            star(c, x, y, r + 5, white);
        }
        return;
    }

    // Concentric shock fronts, then arcing shards, then drifting embers at dawn.
    if (t < 1280) {
        for (int j = 0; j < 3; ++j) {
            const int r = (t - j * 105) / 8;
            if (r > 0) ring(c, 121, 71, r, j ? accents[j] : white, j ? 1 : 3);
        }
        for (int i = 0; i < 24; ++i) {
            const float a = i * tau / 24 + .2f;
            const int r = t / 15, len = r + (1280 - t) / (16 + i % 5 * 4);
            c.line(121 + wave(r,a), 71 + wave(r,a + 1.57f),
                   121 + wave(len,a), 71 + wave(len,a + 1.57f), i % 2 ? gold : white, t < 280 ? 3 : 1);
        }
        if (t < 620) {
            const int r = 38 - t / 17;
            c.oval(121, 71, r, r, gold);
            if (r > 4) c.oval(121, 71, r - 4, r - 4, white);
        }
        for (int i = 0; i < 7; ++i) {
            const Point p{93 + i * 41 % 63, 38 + i * 31 % 71};
            impact(c, p, t - 107 * i, accents[i % 3]);
            shatter(c, p, t - 97 * i, gold, 19);
        }
    }
    for (int i = 0; i < 78; ++i) {
        const int age = (t + i * 377) % 2600;
        const int x = 11 + i * 89 % 158 + wave(8, t / 397.0f + i);
        const int y = 172 - age / 15;
        star(c, x, y, (i + t / 103) % 13 == 0 ? 3 : i % 2, i % 3 ? gold : white);
    }
    if (t > 1300) {
        const int r = ramp(t - 1300, 670, 17);
        glyph(c, {90,43}, r, t, gold);
        star(c, 90, 43, r - r / 3, white);
        for (int i = 0; i < 3; ++i)
            jewel(c, 90 + wave(r, i * tau / 3), 43 - wave(r, i * tau / 3 + 1.57f), 5, accents[i]);
    }
}
}

void ArcadeQuest::render(const Canvas &canvas, int ms) {
    const Fight f(ms);
    const int t = f.t;
    const int scroll = 64 + f.stage * 131 + ramp(t, 1150, 57)
        + (f.stage == Abyss ? 0 : ramp(t - 7900, 1100, 74));
    const int dawn = f.stage == Abyss ? ramp(t - finale, 2000, 256) : 0;
    const int fade = std::min(ramp(t, 320, 256), f.stage == Abyss ? 256 : ramp(crossing - t, 320, 256));
    const auto light = canvas.light * fade / 256;
    world({canvas.pixels, light}, f.stage, ms, scroll - f.dx, f.dy, f.flash, dawn);
    Board::expand2x(canvas.pixels, canvas.pixels, width);
    const Screen screen{canvas.pixels, light};
    if (f.stage == Abyss) demon(screen, f);
    else enemies(screen, f);
    party(screen, f);
    for (int i = 0; i < f.count; ++i) strike(screen, f, f.beats[i]);
    hud(screen, f);
    if (f.stage == Abyss) trinity(screen, t - finale);
}
