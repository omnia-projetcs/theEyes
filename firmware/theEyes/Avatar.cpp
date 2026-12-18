#include "Avatar.h"
#include "ArcadeFractal.h"
#include "ArcadeMaze.h"
#include "ArcadeScenes.h"
#include "Board.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr int size = Board::size;
constexpr int center = size / 2;
constexpr float radians = 0.017453293f;
constexpr uint32_t screenColor = 0x000000;

struct Palette {
    const char *name;
    uint32_t eye;
    uint32_t accent;
    uint16_t duration;
};

constexpr Palette palettes[] = {
    {"idle",    0xC5F8DF, 0xA2D8C0, 1100},
    {"wake",    0xD4FFEA, 0xB0FAD2, 1000},
    {"listen",  0x529DBB, 0x81D9FF, 1300},
    {"think",   0xE2D6FF, 0xBAAAFB, 1800},
    {"speak",   0xC5F8DF, 0xB1F8DA, 2450},
    {"work",    0xC1E8FF, 0x93C5FA, 2500},
    {"success", 0xF0FFCA, 0xEAFE8E,  900},
    {"alarm",   0xFFDEAD, 0xFFC17A, 1620},
    {"offline", 0xACBAC1, 0x88999D, 1120},
    {"sleep",   0x8AB1A7, 0x8EB3AA, Avatar::sleepDurationMs},
    {"music",   0xFFE0A6, 0xE99752, 1400},
    {"notification", 0xC8F3FF, 0x79D4FF, 1300},
    {"worried", 0xFFCFC1, 0xFF9778, 1600},
    {"hot",     0xFFDC97, 0x8DE4FF, 1500},
    {"curious", 0xC5F8DF, 0xA2D8C0, 2400},
    {"yawn",    0xACCACF, 0x8AB1A7, 2100},
};

static_assert(sizeof(palettes) / sizeof(*palettes) == static_cast<unsigned>(Avatar::State::Count));

using Board::lcdColor;

uint32_t blend(uint32_t from, uint32_t to, float amount) {
    uint32_t result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const int base = (from >> shift) & 255;
        const int target = (to >> shift) & 255;
        result |= static_cast<uint32_t>(base + (target - base) * amount) << shift;
    }
    return result;
}

constexpr uint32_t pixelRgb(uint16_t pixel) {
    const uint16_t rgb565 = (pixel >> 8) | (pixel << 8);
    const uint32_t red = (rgb565 >> 11) * 255 / 31;
    const uint32_t green = ((rgb565 >> 5) & 63) * 255 / 63;
    const uint32_t blue = (rgb565 & 31) * 255 / 31;
    return (red << 16) | (green << 8) | blue;
}

void hline(uint16_t *pixels, int left, int right, int y, uint16_t color) {
    if (y < 0 || y >= size) {
        return;
    }
    left = std::max(0, left);
    right = std::min(size - 1, right);
    if (left <= right) {
        std::fill_n(pixels + y * size + left, right - left + 1, color);
    }
}

void ellipse(uint16_t *pixels, int x, int y, int rx, int ry, uint32_t color,
             bool highlight = false, float scanY = -2.0f) {
    const uint16_t base = lcdColor(color);
    for (int row = -ry; row <= ry; ++row) {
        const float fraction = static_cast<float>(row) / ry;
        const int halfWidth = static_cast<int>(rx * std::sqrt(1.0f - fraction * fraction));
        const float sheen = highlight ? 0.23f * (1.0f - fraction) : 0.0f;
        const float scan = std::max(0.0f, 1.0f - std::abs(fraction - scanY) / 0.38f);
        const float light = sheen + (1.0f - sheen) * scan;
        const uint16_t fill = highlight ? lcdColor(blend(color, 0xFFFFFF, light)) : base;
        hline(pixels, x - halfWidth, x + halfWidth, y + row, fill);
    }
}

void arc(uint16_t *pixels, int x, int y, int rx, int ry, float start, float sweep,
         uint32_t color, int thickness = 1) {
    const uint16_t value = lcdColor(color);
    const int steps = std::max(8, static_cast<int>((rx + ry) * sweep * radians / 2));
    for (int i = 0; i <= steps; ++i) {
        const float angle = (start + sweep * i / steps) * radians;
        const int px = x + std::lround(rx * std::cos(angle));
        const int py = y + std::lround(ry * std::sin(angle));
        for (int row = 0; row <= thickness; ++row) {
            hline(pixels, px, px + thickness, py + row, value);
        }
    }
}

void spark(uint16_t *pixels, int x, int y, int radius, uint32_t color) {
    const uint16_t value = lcdColor(color);
    for (int row = -radius; row <= radius; ++row) {
        const int width = (radius - std::abs(row)) / 3;
        hline(pixels, x - width, x + width, y + row, value);
    }
    hline(pixels, x - radius / 2, x + radius / 2, y, value);
}

void envelope(uint16_t *pixels, int x, int y, uint32_t color, float pulse) {
    constexpr int halfWidth = 34;
    constexpr int halfHeight = 20;
    const uint16_t outline = lcdColor(color);
    for (int row = -halfHeight; row <= halfHeight; ++row) {
        const int corner = std::max(0, std::abs(row) - halfHeight + 4);
        if (std::abs(row) >= halfHeight - 2) {
            hline(pixels, x - halfWidth + corner, x + halfWidth - corner, y + row, outline);
        } else {
            hline(pixels, x - halfWidth + corner, x - halfWidth + corner + 2, y + row, outline);
            hline(pixels, x + halfWidth - corner - 2, x + halfWidth - corner, y + row, outline);
        }
        if (row >= -halfHeight + 2 && row <= 4) {
            const int fold = (4 - row) * (halfWidth - 3) / (halfHeight + 2);
            hline(pixels, x - fold - 1, x - fold + 1, y + row, outline);
            hline(pixels, x + fold - 1, x + fold + 1, y + row, outline);
        }
    }
    const int badge = 6 + std::lround(3 * pulse);
    ellipse(pixels, x + halfWidth - 1, y - halfHeight + 1, badge + 2, badge + 2, screenColor);
    ellipse(pixels, x + halfWidth - 1, y - halfHeight + 1, badge, badge, 0xFFCE8A);
}

void waveform(uint16_t *pixels, int centerX, int y, uint32_t elapsed, uint32_t duration,
              uint32_t color, float voiceLevel, float heightScale = 1.0f) {
    constexpr int halfHeights[] = {4, 8, 12, 8, 4};
    const uint16_t fill = lcdColor(color);
    for (int bar = 0; bar < 5; ++bar) {
        const int x = centerX + (bar - 2) * 9;
        const float motion = std::sin(elapsed * (0.017f + bar * 0.002f) + bar * 1.2f);
        const float level = voiceLevel >= 0
            ? 0.15f + voiceLevel * (0.96f + 0.22f * motion)
            : (elapsed < duration ? 0.65f + 0.35f * motion : 0.65f);
        const int halfHeight = std::max(2, static_cast<int>(halfHeights[bar] * level * heightScale));
        for (int row = -halfHeight + 1; row < halfHeight; ++row) {
            hline(pixels, x - 2, x + 2, y + row, fill);
        }
        hline(pixels, x - 1, x + 1, y - halfHeight, fill);
        hline(pixels, x - 1, x + 1, y + halfHeight, fill);
    }
}

float triangle(float p, float peak, float halfWidth) {
    return std::max(0.0f, 1.0f - std::abs(p - peak) / halfWidth);
}

void stroke(uint16_t *pixels, int x, int y, int dx, int dy, uint16_t color) {
    const int steps = std::max({1, std::abs(dx), std::abs(dy)});
    for (int step = 0; step <= steps; ++step) {
        const int px = x + dx * step / steps;
        hline(pixels, px, px, y + dy * step / steps, color);
    }
}

struct Point {
    int x;
    int y;
};

Point fallingParticle(int index, float seconds, int speed, float wind, float sway) {
    const int y = (index * 109 + std::lround(seconds * (speed + 9 * (index % 5)))) % (size + 32) - 16;
    const int x = 27 + (index * 73) % (size - 54) +
        std::lround(wind * (y - center) + sway * std::sin(seconds * 1.8f + index * 0.9f));
    return {x, y};
}

bool insideDial(Point point) {
    const int dx = point.x - center;
    const int dy = point.y - center;
    constexpr int radius = center - 7;
    return dx * dx + dy * dy < radius * radius;
}

void snowfall(uint16_t *pixels, float seconds, float opacity) {
    for (int index = 0; index < 23; ++index) {
        const auto [x, y] = fallingParticle(index, seconds, 27, 0.04f, 9.0f);
        if (!insideDial({x, y})) {
            continue;
        }
        const int radius = 2 + index % 3;
        const uint32_t tint = index % 2 ? 0xD4EEFF : 0x85CEFF;
        const uint16_t color = lcdColor(blend(screenColor, tint, opacity * (0.32f + 0.08f * (index % 4))));
        stroke(pixels, x - radius, y, 2 * radius, 0, color);
        stroke(pixels, x, y - radius, 0, 2 * radius, color);
        const int diagonal = radius - 1;
        stroke(pixels, x - diagonal, y - diagonal, 2 * diagonal, 2 * diagonal, color);
        stroke(pixels, x + diagonal, y - diagonal, -2 * diagonal, 2 * diagonal, color);
    }
}

void fallingLeaves(uint16_t *pixels, float seconds, float opacity) {
    constexpr uint32_t tints[] = {0xFFB63F, 0xFF733C, 0xE1C65B, 0xD57C58};
    constexpr int halfWidths[] = {0, 2, 3, 4, 4, 3, 2, 1, 0};
    for (int index = 0; index < 15; ++index) {
        const auto [x, y] = fallingParticle(index, seconds, 35, 0.18f, 16.0f);
        if (!insideDial({x, y})) {
            continue;
        }
        const uint32_t tint = tints[index % 4];
        const uint16_t fill = lcdColor(blend(screenColor, tint, opacity * 0.55f));
        const uint16_t vein = lcdColor(blend(screenColor, tint, opacity * 0.82f));
        const float lean = 0.82f * std::sin(seconds * 3.2f + index);
        for (int row = -4; row <= 4; ++row) {
            const int wide = halfWidths[row + 4];
            const int shift = std::lround(lean * row);
            hline(pixels, x + shift - wide, x + shift + wide, y + row, fill);
        }
        stroke(pixels, x, y, std::lround(lean * 6), 6, vein);
    }
}

void rainfall(uint16_t *pixels, float seconds, float opacity) {
    for (int index = 0; index < 29; ++index) {
        const auto [x, y] = fallingParticle(index, seconds, 128, -0.22f, 0.0f);
        if (!insideDial({x, y})) {
            continue;
        }
        const int length = 6 + (index % 5) * 2;
        const uint32_t tint = index % 2 ? 0x5FAEFC : 0x77E0E2;
        const uint16_t tail = lcdColor(blend(screenColor, tint, opacity * 0.24f));
        const uint16_t head = lcdColor(blend(screenColor, tint, opacity * 0.64f));
        stroke(pixels, x, y, -2, length - 3, tail);
        stroke(pixels, x - 1, y + length - 3, -1, 3, tail);
        stroke(pixels, x - 2, y + length - 3, -1, 3, head);
    }
}

void sunshine(uint16_t *pixels, float seconds, float opacity) {
    const int x = 253 + std::lround(7.0f * std::sin(seconds * 1.0f));
    const int y = 95 - std::lround(8.0f * std::sin(seconds * 0.7f));
    const float pulse = 0.5f + 0.5f * std::sin(seconds * 4.0f);
    ellipse(pixels, x, y, 31, 31, blend(screenColor, 0xE28D39, opacity * 0.08f));
    ellipse(pixels, x, y, 22, 22, blend(screenColor, 0xE9A43F, opacity * 0.16f));
    ellipse(pixels, x, y, 12, 12, blend(screenColor, 0xFFE06A, opacity * 0.58f));
    const uint16_t ray = lcdColor(blend(screenColor, 0xFFC654, opacity * (0.49f + 0.16f * pulse)));
    const float rayLength = 6.0f + 5.0f * pulse;
    for (int index = 0; index < 8; ++index) {
        const float angle = index * 45.0f * radians;
        const float dx = std::cos(angle);
        const float dy = std::sin(angle);
        stroke(pixels, x + std::lround(16 * dx), y + std::lround(16 * dy),
               std::lround(rayLength * dx), std::lround(rayLength * dy), ray);
    }
}

void drawSeason(uint16_t *pixels, Avatar::SeasonFrame weather) {
    if (weather.season == Avatar::Season::None || weather.elapsedMs >= Avatar::seasonDurationMs) {
        return;
    }
    constexpr float fadeMs = 620.0f;
    const float opacity = std::min({1.0f, weather.elapsedMs / fadeMs,
                                   (Avatar::seasonDurationMs - weather.elapsedMs) / fadeMs});
    const float seconds = weather.elapsedMs / 1000.0f;
    switch (weather.season) {
        case Avatar::Season::Winter: snowfall(pixels, seconds, opacity); break;
        case Avatar::Season::Spring: rainfall(pixels, seconds, opacity); break;
        case Avatar::Season::Summer: sunshine(pixels, seconds, opacity); break;
        case Avatar::Season::Autumn: fallingLeaves(pixels, seconds, opacity); break;
        case Avatar::Season::None: break;
    }
}

constexpr int visitorTile = 3;

template <size_t Height>
void drawVisitorSprite(uint16_t *pixels, const char *const (&sprite)[Height], const uint32_t *colors,
                       Point origin, bool mirrored, float opacity, int tileSize = visitorTile) {
    for (size_t row = 0; row < Height; ++row) {
        const int y = origin.y + static_cast<int>(row) * tileSize;
        const int firstY = std::max(y, 0);
        const int endY = std::min(y + tileSize, size);
        if (firstY >= endY) {
            continue;
        }
        for (int col = 0; sprite[row][col]; ++col) {
            const char tile = sprite[row][col];
            if (tile == '.') {
                continue;
            }
            const int shade = tile >= 'a' ? 10 + tile - 'a' : tile - '0';
            const uint32_t color = colors[shade];
            const int x = origin.x + (mirrored ? -col - 1 : col) * tileSize;
            const int firstX = std::max(x, 0);
            const int endX = std::min(x + tileSize, size);
            for (int py = firstY; py < endY; ++py) {
                for (int px = firstX; px < endX; ++px) {
                    uint16_t &pixel = pixels[py * size + px];
                    pixel = lcdColor(blend(pixelRgb(pixel), color, opacity));
                }
            }
        }
    }
}

// Small two-pixel tiles keep the cat on its own line above the clock.
void drawClockCat(uint16_t *pixels, Avatar::CatFrame frame) {
    if (frame.elapsedMs >= Avatar::catDurationMs) return;
    const int t = frame.elapsedMs;
    constexpr uint32_t colors[] = {
        0x474351, 0x918E9C, 0xC5C3C9, 0xEBE8E2, 0xFFF9E8, 0x211F2A,
        0xFFABA0, 0xFF7351, 0xFFCE55, 0xFFEE9C
    };
    constexpr const char *heads[][7] = {
        {"0.....0.", "030..030", "03200230", "02211220", "02335350", "01233630", ".012330."}, // profile
        {"0......0", "03....30", "03200230", "02122120", "03533530", "02366320", ".013310."}, // curious
        {"0......0", "03....30", "03200230", "02122120", "03233230", "02366320", ".013310."}, // blink
        {"0.....0.", "030..030", "03200230", "02211220", "02355330", "01233360", ".0123376"}, // tongue
        {"0......0", "03....30", "03200230", "02222220", "05533550", "02366320", ".013310."}  // asleep
    };
    constexpr const char *tails[][6] = {
        {".00.", "020.", "020.", "010.", ".021", "..01"},
        {"..00", ".020", ".020", ".010", ".021", "..01"},
        {"....", "....", "....", "00..", "0211", ".000"}
    };
    constexpr const char *back[] = {
        ".0000000000", "01221212230", "02222223330", "01222333320", ".011111120."
    };
    constexpr const char *feet[][2] = {
        {"02.01..02.01", "03.0...03.0."}, {".02.01.01.02", ".03.0..0..03"},
        {"..01.02.01.02", "..0..03.0..03"}, {".01.02.02.01", ".0..03.03.0."}
    };
    constexpr const char *sitting[] = {
        "....012330", "..00122330", ".012222330", "0222122330",
        "0222112320", "0132102300", "0033303300"
    };
    constexpr const char *reach[] = {
        ".....02230..03", "....012230.030", "...0122333330", "..012233300",
        ".01222330", ".0222133330", "..011200030", "..0320", ".03030"
    };
    constexpr const char *paw[] = {"..03", ".030", "030.", "00.."};
    constexpr const char *rest[] = {
        "...00000000", "..0221222320", ".022222233330", "02212233333330", "0122222112233330", ".00000000000000"
    };
    constexpr const char *stretch[] = {
        "..0000", ".0222200", "0222122200", "022222223300", "0120222233330",
        "0120.012333330", "0120..001223330", "0130....0002233333330", "0330.......000000000"
    };
    auto put = [&](const auto &sprite, int x, int y) {
        drawVisitorSprite(pixels, sprite, colors, {frame.mirrored ? size - x : x, y}, frame.mirrored, 1, 2);
    };

    constexpr int ground = 128;
    const bool butterfly = frame.scene == Avatar::CatScene::Butterfly;
    const bool nap = frame.scene == Avatar::CatScene::Nap;
    const bool wash = frame.scene == Avatar::CatScene::Wash;
    const bool walking = t < 5150 || t >= 12500;
    const float jump = butterfly ? std::clamp((t - 7870) / 800.0f, 0.0f, 1.0f) : 0;
    const int stop = butterfly ? 162 : 180;
    const int leave = butterfly ? 192 : stop;
    const int x = t < 5150 ? -18 + (stop + 18) * t / 5150
                : t >= 12500 ? leave + (378 - leave) * (t - 12500) / 5500
                : stop + std::lround(30 * jump);
    const int y = ground - std::lround(4 * 19 * jump * (1 - jump));
    const int tail = (t / 420) % 2;
    const int restStart = nap ? 5600 : 8150;
    const int stretchStart = nap ? 10300 : 5730;
    const int washStart = wash ? 5870 : 9630;
    if (walking) {
        const int stride = (t / 145) % 4;
        put(tails[tail], x - 16, y - 16);
        put(feet[stride], x - 10, y - 4);
        put(back, x - 10, y - 14 + stride % 2);
        put(heads[0], x + 2, y - 24 + stride % 2);
    } else if (butterfly && t >= 7870 && t < 8670) {
        put(tails[2], x - 14, y - 14);
        put(reach, x - 8, y - 18);
        put(heads[0], x + 2, y - 29);
    } else if ((nap || wash) && t >= restStart && t < 10300) {
        // Lower the chin onto the paws, then breathe without moving the feet.
        const int age = t - restStart;
        const int down = std::min({age, 10300 - t, 520});
        const bool asleep = nap && age >= 600 && t < 9750;
        const int breath = asleep && (age / 670) % 2;
        put(tails[2], x - (down < 260 ? 15 : 19), y - 12 - (asleep ? 0 : tail));
        if (down < 260) put(sitting, x - 10, y - 14);
        else {
            put(rest, x - 14, y - 12 - breath);
            put(paw, x + 12, y - 8);
        }
        put(heads[asleep ? 4 : (age / 170) % 10 == 5 ? 2 : 1],
            x - 1 + down / 90, y - 26 + down / (nap ? 52 : 75));
        if (asleep) {
            constexpr const char *sleep[] = {"222", "..2", ".2.", "2..", "222"};
            const int z = (age - 600) % 1540;
            if (z < 1280) {
                const int zx = x + 22 + z / 200;
                drawVisitorSprite(pixels, sleep, colors, {frame.mirrored ? size - zx : zx, y - 20 - z / 95},
                                  false, 1, z < 660 ? 1 : 2);
            }
        }
    } else if (!butterfly && !wash && t >= stretchStart && t < stretchStart + 1800) {
        const int age = t - stretchStart;
        const int extension = std::min({age, 1800 - age, 540}) / 90;
        put(tails[tail], x - 18, y - 17 - extension);
        put(stretch, x - 14, y - 18);
        put(heads[extension >= 5 ? 4 : 0], x + 1 + extension, y - 23 + extension);
    } else {
        const bool crouch = butterfly && ((t >= 7540 && t < 7870) || (t >= 8670 && t < 8950));
        const bool grooming = !nap && t >= washStart && t < washStart + 1680;
        const bool lick = grooming && (t - washStart) % 560 < 245;
        const bool blink = (t >= 5740 && t < 5930) || (t >= 11600 && t < 11830);
        const bool looking = !grooming && (!butterfly || t < 6230 || t >= 11310);
        put(tails[2], x - 15, y - 12 - tail);
        put(sitting, x - 10, y - 14);
        put(heads[lick ? 3 : blink ? 2 : looking ? 1 : 0], x - 1, y - 26 + (crouch ? 5 : lick ? 3 : 0));
        if (grooming) put(paw, x + 10, y - (lick ? 10 : 15));
    }

    if (butterfly && t >= 5860 && t < 9680) {
        constexpr const char *wings[][4] = {
            {"88...88", ".98589.", ".87578.", "..959.."},
            {"..8.8..", "..959..", "..757..", "...5..."},
            {"...5...", "..858..", ".89598.", ".77.77."}
        };
        // Drift towards the nose, climb just out of reach, then flutter away.
        struct Key { int time, x, y; };
        constexpr Key path[] = {{5860, 336, 85}, {6880, 202, 83}, {7550, 181, 99},
                                {8270, 200, 81}, {8750, 244, 67}, {9680, 353, 89}};
        int n = 1;
        while (t > path[n].time) ++n;
        const auto &a = path[n - 1], &b = path[n];
        const float u = static_cast<float>(t - a.time) / (b.time - a.time);
        constexpr int flap[] = {0, 1, 2, 1};
        const int bx = std::lround(a.x + (b.x - a.x) * u + 3 * std::sin(t / 105.0f));
        const int by = std::lround(a.y + (b.y - a.y) * u + 4 * std::sin(t / 87.0f));
        put(wings[flap[(t / 85) % 4]], bx - 7, by - 4);
    }
}

void drawSanta(uint16_t *pixels, Point position, bool mirrored, uint32_t elapsedMs, float opacity) {
    // Boot sole, fur, coat, coat shadow, skin, eyes, cheeks, nose, belt, gold,
    // sack fabric and trim, then the two gift colors.
    constexpr uint32_t colors[] = {
        0xA899A6, 0xFFF6E6, 0xF54954, 0xAA2941, 0xF8BA93,
        0x312337, 0xF88079, 0xFCD2AE, 0x4F3D51, 0xFFCA5C,
        0xCE9351, 0x8B593B, 0xF8C774, 0x59D4CA, 0xED6F91,
    };
    constexpr const char *body[] = {
        ".......2222......",
        "......2222222....",
        "...11222332222...",
        "...112233332222..",
        ".....3333333333..",
        "......111111111..",
        ".......4444444...",
        ".......4444454...",
        ".......44444477..",
        ".......444446444.",
        ".......11141111..",
        "......11111111...",
        ".....31111111....",
        "....33222111.....",
        "....3322222a2....",
        "...3322222a222...",
        "...322222a21224..",
        "....8888898883...",
        "....2222212223...",
        "....1111111111...",
    };
    constexpr const char *sack[] = {
        "...d9d.e9e.",
        "...999.999.",
        "...d9d.e9e.",
        "....c999c..",
        "...bbbbbcc.",
        "..bbaaaccb.",
        ".bbaaaaaab.",
        "bbaaaaaaab.",
        "bbaacaaaab.",
        "bbaaacaaab.",
        ".bbaaaaab..",
        "..bbbbbb...",
    };
    constexpr const char *strides[][5] = {
        {"...333..333...", "..33.....33...", ".388......883.", "8888.......888", "0000.......000"},
        {"...333..333...", "....333333....", ".....38838....", ".....888.888..", ".....000.000.."},
        {"...333..333...", "..333....333..", ".888......888.", ".8888.....8888", ".0000.....0000"},
        {"...333..333...", "...33333......", "...888.388....", "...000.8888...", ".......0000..."},
    };
    const int tileDirection = mirrored ? -visitorTile : visitorTile;
    const int originX = position.x - 8 * tileDirection;
    const int step = (elapsedMs / 105) % 4;
    const int top = position.y - 34 + 2 * (step % 2);
    const int sackY = top + 5 * visitorTile - 3 * (step % 2);
    drawVisitorSprite(pixels, sack, colors, {originX - 4 * tileDirection, sackY}, mirrored, opacity);
    drawVisitorSprite(pixels, strides[step], colors,
                      {originX + 2 * tileDirection, top + 18 * visitorTile}, mirrored, opacity);
    drawVisitorSprite(pixels, body, colors, {originX, top}, mirrored, opacity);
}

void drawElf(uint16_t *pixels, Point position, bool mirrored, uint32_t elapsedMs, float opacity) {
    // Hat shadow, green fabric, hat highlight, skin, ear, eye, boots, gold, collar.
    constexpr uint32_t colors[] = {
        0x285A43, 0x60AC50, 0xAADF69, 0xFFD8A3, 0xDD936F,
        0x283749, 0x6E4939, 0xFFCE55, 0xF5E7B2,
    };
    constexpr const char *body[] = {
        "..77111......",
        "..711221.....",
        "....11221....",
        ".....12221...",
        "....011221...",
        "....0111111..",
        "...001111112.",
        "..02222222222",
        "...43333333..",
        "..443333533..",
        "...443333333.",
        "....4333433..",
        ".....43333...",
        "....018888...",
        "...01118811..",
        "..0111211123.",
        "...066677660.",
        "...011111110.",
        "..0011111110.",
    };
    constexpr const char *strides[][4] = {
        {"...00....00..", "..00......00.", ".666......666", "6666......666"},
        {"...00....00..", "....00..00...", "....666666...", "......66666.."},
        {"...00....00..", "...00....00..", "..666....666.", "..6666...6666"},
        {"...00....00..", "...00...00...", "...666.666...", "....6666666.."},
    };
    constexpr int lift[] = {0, 3, 6, 3};
    const int step = (elapsedMs / 110) % 4;
    const int tileDirection = mirrored ? -visitorTile : visitorTile;
    const Point origin = {position.x - 6 * tileDirection, position.y - 30 - lift[step]};
    drawVisitorSprite(pixels, strides[step], colors, {origin.x, origin.y + 19 * visitorTile}, mirrored, opacity);
    drawVisitorSprite(pixels, body, colors, origin, mirrored, opacity);
}

void drawSwallows(uint16_t *pixels, Point position, bool mirrored, uint32_t elapsedMs, float opacity) {
    // Navy back, blue wing, wing highlight, white belly, rust throat, beak.
    constexpr uint32_t colors[] = {0x3D597D, 0x5479AA, 0x7EA4D4, 0xEEF4F9, 0xCF7260, 0xD5B89D};
    constexpr const char *body[] = {
        "0.......000000..",
        ".00...000000000.",
        "..00000000100005",
        "....00000133344.",
        "..000.0333333...",
        ".00.....333.....",
        "0...............",
    };
    constexpr const char *wings[][8] = {
        {"..2.........", "..22........", "...221......", "...1221.....",
         "....1221....", "....01221...", ".....01221..", "......01110."},
        {"............", "............", "............", "............",
         "............", "222211......", ".11222211...", "...01111110."},
        {".......0110.", "......01221.", ".....01221..", "....01221...",
         "....1221....", "...1221.....", "...221......", "...2........"},
    };
    constexpr int wingPose[] = {0, 1, 2, 1};
    constexpr int wingTop[] = {-5, -5, 2};
    constexpr Point flock[] = {{31, -8}, {-7, 13}, {-42, -15}};
    constexpr int tile = 2;
    const int facing = mirrored ? -1 : 1;
    for (int bird = 0; bird < 3; ++bird) {
        const uint32_t flightMs = elapsedMs + bird * 73;
        const int pose = wingPose[(flightMs / 85) % 4];
        const int drift = std::lround(5.0f * std::sin(flightMs * 0.008f));
        const Point origin = {
            position.x + facing * (flock[bird].x - 8 * tile),
            position.y + flock[bird].y + drift,
        };
        drawVisitorSprite(pixels, body, colors, origin, mirrored, opacity, tile);
        drawVisitorSprite(pixels, wings[pose], colors,
                          {origin.x, origin.y + wingTop[pose] * tile}, mirrored, opacity, tile);
    }
}

void drawSquirrel(uint16_t *pixels, Point position, bool mirrored, uint32_t elapsedMs, float opacity) {
    // Outline, russet shadow, orange fur, bright fur, cream, eye, ear.
    constexpr uint32_t colors[] = {0x753525, 0xAB5031, 0xDD7537, 0xF2994B, 0xFFDBA8, 0x3B252C, 0xEF9B84};
    constexpr const char *tail[] = {
        "......0110..",
        "....0123330.",
        "...012333330",
        "..012333210.",
        ".01233321...",
        ".12333210...",
        "012333210...",
        "012333210...",
        "012333210...",
        ".12333210...",
        ".012333210..",
        "..012333210.",
        "...012333210",
        "....01233210",
        ".....0111110",
    };
    constexpr const char *body[] = {
        ".....10.....",
        "....1260....",
        "....12600...",
        "....123210..",
        "...12333510.",
        "...123333440",
        "....1234444.",
        "....1234440.",
        "...1223440..",
        "..122234440.",
        ".12233343440",
        "01233323400.",
        "0123332340..",
        "0122332340..",
        ".01223240...",
        "..001100....",
    };
    constexpr const char *strides[][2] = {
        {"..1122..11..", "001111..220."},
        {"....112211..", ".....111220."},
        {"....1122.11.", "......112220"},
        {"...1122.11..", "....1111220."},
    };
    constexpr int lift[] = {0, 5, 9, 5};
    const int step = (elapsedMs / 90) % 4;
    const int tileDirection = mirrored ? -visitorTile : visitorTile;
    const Point origin = {position.x - 2 * tileDirection, position.y - 22 - lift[step]};
    drawVisitorSprite(pixels, tail, colors, {origin.x - 9 * tileDirection, origin.y - 7 + lift[step] / 2},
                      mirrored, opacity);
    drawVisitorSprite(pixels, strides[step], colors, {origin.x, origin.y + 15 * visitorTile}, mirrored, opacity);
    drawVisitorSprite(pixels, body, colors, origin, mirrored, opacity);
}

void drawReaper(uint16_t *pixels, Point position, bool mirrored, uint32_t elapsedMs, float opacity) {
    // Hood shadow, cloak, folds, rim, bone, bone shadow, handle, blade, blade edge.
    constexpr uint32_t colors[] = {
        0x332D46, 0x524769, 0x76658C, 0x9B84AD, 0xF7EBCF,
        0xC8B99A, 0xA98365, 0x95AECE, 0xE2F0FF,
    };
    constexpr const char *body[] = {
        ".......11......",
        ".....112211....",
        "....12233321...",
        "...1223000321..",
        "...1230044031..",
        "...1230444431..",
        "...1230404031..",
        "...1230544531..",
        "...1220055031..",
        "....12233321...",
        "...112222211...",
        "...112122211...",
        "..1121122321...",
        "..112112233145.",
        "..112112233154.",
        ".112211222211..",
        ".112211222211..",
        ".112211221211..",
        "1122211221211..",
        "1122211221211..",
    };
    constexpr const char *hems[][3] = {
        {"1122211221211..", "112211.221211..", "11.11...211...."},
        {"1122211221211..", ".11221122121...", "..111..11.1...."},
    };
    constexpr const char *sickle[] = {
        "..88888....",
        ".88777888..",
        ".677777788.",
        ".6....77788",
        ".6.......78",
        ".6........8",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
        ".6",
    };
    const int tileDirection = mirrored ? -visitorTile : visitorTile;
    const int drift = std::lround(4.0f * std::sin(elapsedMs * 0.012f));
    const Point origin = {position.x - 9 * tileDirection, position.y - 29 + drift};
    const int gripLift = (elapsedMs / 160) % 2;
    drawVisitorSprite(pixels, sickle, colors, {origin.x + 12 * tileDirection, origin.y - gripLift * visitorTile},
                      mirrored, opacity);
    drawVisitorSprite(pixels, body, colors, origin, mirrored, opacity);
    drawVisitorSprite(pixels, hems[gripLift], colors,
                      {origin.x, origin.y + 20 * visitorTile}, mirrored, opacity);
}

void drawClockVisitor(uint16_t *pixels, Avatar::VisitorFrame visitor) {
    using Avatar::ClockVisitor;
    const uint32_t elapsedMs = visitor.elapsedMs;
    if (visitor.visitor == ClockVisitor::None || elapsedMs >= Avatar::visitorDurationMs) {
        return;
    }
    const int margin = visitor.visitor == ClockVisitor::Swallows ? 72 : 52;
    const int topLane = 83 + visitor.laneOffset;
    const int bottomLane = size - 63 + visitor.laneOffset;
    const int leftLane = 53 + visitor.laneOffset;
    const int rightLane = size - 53 + visitor.laneOffset;
    struct Path { Point start; Point end; bool mirrored; };
    // Two paths for each entry edge, in left, right, top and bottom order.
    const Path paths[Avatar::visitorDirections] = {
        {{-margin, topLane - 4}, {size + margin, topLane + 4}, false},
        {{-margin, bottomLane + 4}, {size + margin, bottomLane - 4}, false},
        {{size + margin, topLane + 4}, {-margin, topLane - 4}, true},
        {{size + margin, bottomLane - 4}, {-margin, bottomLane + 4}, true},
        {{leftLane - 4, -margin}, {leftLane + 4, size + margin}, false},
        {{rightLane + 4, -margin}, {rightLane - 4, size + margin}, true},
        {{leftLane + 4, size + margin}, {leftLane - 4, -margin}, false},
        {{rightLane - 4, size + margin}, {rightLane + 4, -margin}, true},
    };
    const auto &path = paths[visitor.direction % Avatar::visitorDirections];
    const float progress = static_cast<float>(elapsedMs) / Avatar::visitorDurationMs;
    const Point position = {
        path.start.x + static_cast<int>(std::lround(progress * (path.end.x - path.start.x))),
        path.start.y + static_cast<int>(std::lround(progress * (path.end.y - path.start.y))),
    };
    constexpr float fadeMs = 250.0f;
    const float opacity = 0.74f * std::min({1.0f, elapsedMs / fadeMs,
                                          (Avatar::visitorDurationMs - elapsedMs) / fadeMs});
    switch (visitor.visitor) {
        case ClockVisitor::Santa: drawSanta(pixels, position, path.mirrored, elapsedMs, opacity); break;
        case ClockVisitor::Elf: drawElf(pixels, position, path.mirrored, elapsedMs, opacity); break;
        case ClockVisitor::Swallows: drawSwallows(pixels, position, path.mirrored, elapsedMs, opacity); break;
        case ClockVisitor::Squirrel: drawSquirrel(pixels, position, path.mirrored, elapsedMs, opacity); break;
        case ClockVisitor::Reaper: drawReaper(pixels, position, path.mirrored, elapsedMs, opacity); break;
        case ClockVisitor::None: break;
    }
}

struct ArcadeDrone {
    Point offset;
    uint32_t hitMs;
};

constexpr ArcadeDrone arcadeDrones[] = {
    {{0, 0}, 3150}, {{-35, -17}, 4050}, {{35, -17}, 4850}, {{-63, -34}, 5650},
    {{63, -34}, 6350}, {{-84, -55}, 7300}, {{84, -55}, 8200}, {{0, -57}, 9200},
};
constexpr uint32_t arcadeWaveMs = 10000;

uint32_t litColor(uint32_t tint, float brightness) {
    return blend(screenColor, tint, brightness);
}

Point between(Point start, Point end, float fraction) {
    return {start.x + static_cast<int>(std::lround((end.x - start.x) * fraction)),
            start.y + static_cast<int>(std::lround((end.y - start.y) * fraction))};
}

Point arcadePilot(uint32_t elapsedMs) {
    const float seconds = elapsedMs / 1000.0f;
    return {
        center + static_cast<int>(std::lround(69 * std::sin(seconds * 1.74f) + 22 * std::sin(seconds * 0.79f))),
        279 + static_cast<int>(std::lround(10 * std::sin(seconds * 1.12f))),
    };
}

Point arcadeDronePosition(const ArcadeDrone &drone, uint32_t waveTime, unsigned wave) {
    const float seconds = waveTime / 1000.0f;
    const float phase = seconds * 0.91f + wave * 1.45f;
    return {
        center + drone.offset.x + static_cast<int>(std::lround(44 * std::sin(phase))),
        50 + drone.offset.y + static_cast<int>(waveTime / 55)
            + static_cast<int>(std::lround(5 * std::sin(phase * 2 + drone.offset.x * 0.12f))),
    };
}

void drawArcadeStars(uint16_t *pixels, uint32_t elapsedMs, float opacity) {
    for (unsigned index = 0; index < 68; ++index) {
        const int x = 8 + (index * 137 + 34) % (size - 16);
        const int y = (index * 89 + elapsedMs * (12 + index % 4 * 8) / 1000) % size;
        if (!insideDial({x, y})) {
            continue;
        }
        const uint32_t tint = index % 3 == 0 ? 0x7F9CFF : 0x4C77BA;
        const float twinkle = 0.36f + 0.14f * std::sin(elapsedMs * 0.004f + index);
        if (index % 11 == 0) {
            spark(pixels, x, y, 2, litColor(tint, opacity * 0.72f));
        } else {
            hline(pixels, x, x, y, lcdColor(litColor(tint, opacity * twinkle)));
        }
    }
}

void drawArcadePilot(uint16_t *pixels, Point pilot, uint32_t elapsedMs, float opacity) {
    const auto [x, y] = pilot;
    constexpr int widths[] = {1, 2, 3, 5, 6, 8, 11, 14, 14, 11, 7};
    const uint16_t hull = lcdColor(litColor(0x337F9C, opacity));
    const uint16_t edge = lcdColor(litColor(0x70DBFF, opacity));
    for (int row = 0; row < 22; ++row) {
        const int wide = widths[row / 2];
        hline(pixels, x - wide, x + wide, y - 12 + row, hull);
    }
    stroke(pixels, x, y - 14, -16, 20, edge);
    stroke(pixels, x, y - 14, 16, 20, edge);
    hline(pixels, x - 13, x - 7, y + 7, edge);
    hline(pixels, x + 7, x + 13, y + 7, edge);
    ellipse(pixels, x, y - 2, 3, 5, litColor(0xE4FAFF, opacity));
    const uint16_t exhaust = lcdColor(litColor(0x5F9EFF, opacity * 0.68f));
    const int flameLength = 6 + (elapsedMs / 48) % 8;
    stroke(pixels, x - 6, y + 10, 4, flameLength, exhaust);
    stroke(pixels, x + 6, y + 10, -4, flameLength, exhaust);
}

void drawArcadeDrone(uint16_t *pixels, Point drone, uint32_t tint, float opacity) {
    const auto [x, y] = drone;
    const uint16_t fill = lcdColor(litColor(tint, opacity * 0.33f));
    const uint16_t edge = lcdColor(litColor(tint, opacity));
    for (int row = -8; row <= 8; ++row) {
        const int wide = 10 - std::abs(row);
        hline(pixels, x - wide, x + wide, y + row, fill);
    }
    stroke(pixels, x, y - 8, -11, 8, edge);
    stroke(pixels, x, y - 8, 11, 8, edge);
    stroke(pixels, x - 11, y, 11, 8, edge);
    stroke(pixels, x + 11, y, -11, 8, edge);
    stroke(pixels, x - 15, y - 3, 4, 3, edge);
    stroke(pixels, x + 15, y - 3, -4, 3, edge);
    ellipse(pixels, x, y, 3, 3, litColor(0xFFE0A6, opacity));
}

void drawArcadeBurst(uint16_t *pixels, Point origin, uint32_t sinceHit, float opacity) {
    const float fraction = sinceHit / 600.0f;
    const float distance = 4 + 19 * fraction;
    const uint16_t ember = lcdColor(litColor(0xFFB36C, opacity * (1 - fraction)));
    for (int ray = 0; ray < 7; ++ray) {
        const float angle = ray * (360.0f / 7) * radians + 0.35f;
        const float dx = std::cos(angle);
        const float dy = std::sin(angle);
        stroke(pixels, origin.x + std::lround(distance * dx), origin.y + std::lround(distance * dy),
               std::lround(5 * dx), std::lround(5 * dy), ember);
    }
}

void clockSegment(uint16_t *pixels, int x, int y, int width, int height, uint16_t color) {
    for (int row = 0; row < height; ++row) {
        const int corner = row == 0 || row == height - 1 ? 2 : 0;
        hline(pixels, x + corner, x + width - 1 - corner, y + row, color);
    }
}

constexpr uint8_t digitMasks[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

void clockDigit(uint16_t *pixels, int digit, int x, int y, uint16_t color) {
    struct Segment { int x; int y; int width; int height; };
    constexpr Segment segments[] = {
        {7, 0, 30, 7}, {37, 7, 7, 29}, {37, 43, 7, 29}, {7, 72, 30, 7},
        {0, 43, 7, 29}, {0, 7, 7, 29}, {7, 36, 30, 7},
    };
    for (unsigned index = 0; index < 7; ++index) {
        if (digitMasks[digit] & (1u << index)) {
            const auto &segment = segments[index];
            clockSegment(pixels, x + segment.x, y + segment.y, segment.width, segment.height, color);
        }
    }
}
}

const char *Avatar::name(State state) {
    return palettes[static_cast<unsigned>(state)].name;
}

uint32_t Avatar::frameTime(State state, uint32_t elapsedMs) {
    const uint32_t duration = palettes[static_cast<unsigned>(state)].duration;
    if (state == State::Listen || state == State::Think || state == State::Music
        || state == State::Alarm || state == State::Notification || state == State::Hot) {
        return elapsedMs % duration;
    }
    if (state == State::Idle) {
        elapsedMs %= 4200;
    }
    return std::min(elapsedMs, duration);
}

Avatar::Season Avatar::seasonForMonth(int zeroBasedMonth) {
    constexpr Season seasons[] = {
        Season::Winter, Season::Winter, Season::Spring, Season::Spring, Season::Spring,
        Season::Summer, Season::Summer, Season::Summer, Season::Autumn, Season::Autumn,
        Season::Autumn, Season::Winter,
    };
    return zeroBasedMonth >= 0 && zeroBasedMonth < 12 ? seasons[zeroBasedMonth] : Season::None;
}

Avatar::ClockVisitor Avatar::visitorForMonth(int zeroBasedMonth) {
    constexpr ClockVisitor visitors[] = {
        ClockVisitor::None, ClockVisitor::None, ClockVisitor::Elf, ClockVisitor::Elf, ClockVisitor::Elf,
        ClockVisitor::Swallows, ClockVisitor::Swallows, ClockVisitor::Swallows, ClockVisitor::Squirrel,
        ClockVisitor::Reaper, ClockVisitor::Squirrel, ClockVisitor::Santa,
    };
    return zeroBasedMonth >= 0 && zeroBasedMonth < 12 ? visitors[zeroBasedMonth] : ClockVisitor::None;
}

void Avatar::render(uint16_t *pixels, State state, uint32_t timeMs, float voiceLevel, uint32_t eyeColor) {
    std::memset(pixels, 0, size * size * sizeof(uint16_t));
    Palette palette = palettes[static_cast<unsigned>(state)];
    if (eyeColor && (state == State::Idle || state == State::Speak || state == State::Curious)) {
        palette.eye = eyeColor;
    }
    const float p = static_cast<float>(timeMs) / palette.duration;

    float openness = 1;
    int xShift = 0;
    int yShift = 0;
    int eyeTilt = 0;
    float scanY = -2.0f;
    float notificationPulse = 0;

    switch (state) {
        case State::Idle:
            openness -= 0.92f * triangle(p, 0.52f, 0.12f);
            break;
        case State::Wake:
            openness = std::min(1.08f, 0.22f + 1.8f * p) - 0.08f * triangle(p, 0.84f, 0.16f);
            yShift = std::lround(21 * (1 - p) - 18 * triangle(p, 0.57f, 0.35f));
            break;
        case State::Listen:
            yShift = -5;
            scanY = -1.38f + 2.76f * p;
            break;
        case State::Think:
            xShift = std::lround(11 * std::sin(p * 360 * radians));
            yShift = -11;
            break;
        case State::Speak:
            break;
        case State::Work: {
            const float nod = (1 - std::cos(p * 720 * radians)) * 0.5f;
            openness = 0.92f - 0.12f * nod;
            yShift = std::lround(13 * nod);
            break;
        }
        case State::Success:
            openness = 0.76f;
            yShift = std::lround(-32 * triangle(p, 0.52f, 0.40f));
            break;
        case State::Alarm:
            eyeTilt = std::lround(10 * std::sin(p * 1080 * radians));
            break;
        case State::Offline:
            openness = 0.66f;
            yShift = std::lround(p * 12);
            break;
        case State::Sleep:
            openness = 1.0f - 0.91f * p;
            yShift = std::lround(p * 12);
            break;
        case State::Music: {
            const float sway = std::sin(p * 360 * radians);
            xShift = std::lround(9 * sway);
            eyeTilt = std::lround(5 * sway);
            openness = 0.82f;
            break;
        }
        case State::Notification:
            notificationPulse = (1 - std::cos(p * 360 * radians)) * 0.5f;
            openness = 0.86f + 0.14f * notificationPulse;
            yShift = -7 - std::lround(9 * notificationPulse);
            break;
        case State::Worried:
            openness = 0.67f;
            yShift = 7;
            eyeTilt = std::lround(5 * std::sin(p * 360 * radians));
            break;
        case State::Hot:
            openness = 0.56f + 0.08f * std::sin(p * 720 * radians);
            yShift = 6;
            break;
        case State::Curious:
            xShift = std::lround(21 * std::sin(p * 360 * radians));
            eyeTilt = xShift / 4;
            yShift = -std::abs(xShift) / 2;
            break;
        case State::Yawn:
            openness = 1 - 0.9f * triangle(p, 0.5f, 0.48f);
            yShift = std::lround(10 * (1 - openness));
            break;
        case State::Count:
            return;
    }

    const int eyeY = 166 + yShift;
    const int eyeHeight = std::max(4, static_cast<int>(58 * openness));
    ellipse(pixels, center - 63 + xShift, eyeY - eyeTilt, 34, eyeHeight, palette.eye, true, scanY);
    ellipse(pixels, center + 63 + xShift, eyeY + eyeTilt, 34, eyeHeight, palette.eye, true, scanY);

    const int mouthY = 246 + yShift;
    if (state == State::Speak) {
        waveform(pixels, center, mouthY, timeMs, palette.duration, palette.eye, voiceLevel);
    } else if (state == State::Music) {
        const float level = voiceLevel >= 0
            ? std::sqrt(std::min(voiceLevel, 1.0f))
            : 0.48f + 0.42f * std::sin(p * 1080 * radians);
        waveform(pixels, center + xShift, mouthY, timeMs, palette.duration, palette.accent, level, 1.5f);
    } else if (state == State::Wake || state == State::Success) {
        arc(pixels, center - 1, mouthY - 5, 15, 11, 12, 156, palette.eye, 2);
    } else if (state == State::Alarm) {
        ellipse(pixels, center, mouthY + 1, 9, 10, palette.eye);
    } else if (state == State::Worried) {
        arc(pixels, center, mouthY, 18, 10, 192, 156, palette.eye, 3);
        for (int side : {-1, 1}) {
            arc(pixels, center + side * 63, eyeY - 47, 28, 16, side < 0 ? 185 : 255, 100, palette.accent, 3);
        }
    } else if (state == State::Hot) {
        const int dropY = 77 + std::lround(p * 95);
        const uint32_t color = blend(screenColor, palette.accent, triangle(p, 0.5f, 0.5f));
        ellipse(pixels, 296, dropY, 7, 9, color);
        ellipse(pixels, 296, dropY - 8, 4, 7, color);
        arc(pixels, center, mouthY, 17, 7, 195, 150, palette.eye, 2);
    } else if (state == State::Yawn) {
        ellipse(pixels, center, mouthY, 11, 3 + std::lround(19 * (1 - openness)), palette.accent);
    } else if (state == State::Notification) {
        envelope(pixels, center, mouthY + 25 - std::lround(6 * notificationPulse),
                 palette.accent, notificationPulse);
    }

    if (state == State::Think) {
        for (int dot = 0; dot < 3; ++dot) {
            const float phase = p * 2.0f - dot * 0.16f;
            const float motion = std::max(0.0f, std::sin(phase * 360 * radians));
            ellipse(pixels, 218 + dot * 11, 76 - static_cast<int>(6 * motion), 3, 3,
                    blend(screenColor, palette.accent, 0.46f + 0.5f * motion));
        }
    } else if (state == State::Success) {
        const int radius = 7 + std::lround(9 * triangle(p, 0.65f, 0.39f));
        spark(pixels, 53, 206, radius, palette.accent);
        spark(pixels, 295, 101, radius, palette.accent);
    }
}

namespace {
void drawSpaceDemo(uint16_t *pixels, uint32_t elapsedMs, float opacity) {
    const unsigned wave = elapsedMs / arcadeWaveMs;
    const uint32_t waveTime = elapsedMs % arcadeWaveMs;
    constexpr uint32_t droneTints[] = {0xC497FF, 0xF59B78, 0xFF82AF, 0xB798F9, 0xF6AF78, 0xCDA6FF};
    static_assert(Avatar::arcadeDurationMs <= (sizeof(droneTints) / sizeof(*droneTints)) * arcadeWaveMs);
    drawArcadeStars(pixels, elapsedMs, opacity);

    constexpr uint32_t flightMs = 650;
    for (const auto &drone : arcadeDrones) {
        if (waveTime < drone.hitMs) {
            drawArcadeDrone(pixels, arcadeDronePosition(drone, waveTime, wave), droneTints[wave], opacity);
            if (waveTime >= drone.hitMs - flightMs) {
                const Point start = arcadePilot(wave * arcadeWaveMs + drone.hitMs - flightMs);
                const Point end = arcadeDronePosition(drone, drone.hitMs, wave);
                const float progress = static_cast<float>(waveTime + flightMs - drone.hitMs) / flightMs;
                const Point head = between(start, end, progress);
                const Point tail = between(start, end, std::max(0.0f, progress - 0.12f));
                stroke(pixels, tail.x, tail.y, head.x - tail.x, head.y - tail.y,
                       lcdColor(litColor(0x6CE8FC, opacity)));
                ellipse(pixels, head.x, head.y, 2, 2, litColor(0xD6FBFF, opacity));
            }
        } else if (waveTime - drone.hitMs < 600) {
            drawArcadeBurst(pixels, arcadeDronePosition(drone, drone.hitMs, wave), waveTime - drone.hitMs, opacity);
        }
    }

    constexpr uint32_t pulseFlights[] = {2250, 3870, 5500, 7120};
    for (unsigned index = 0; index < sizeof(pulseFlights) / sizeof(*pulseFlights); ++index) {
        const uint32_t launch = pulseFlights[index];
        constexpr uint32_t pulseMs = 1540;
        if (waveTime >= launch && waveTime - launch < pulseMs) {
            const auto &drone = arcadeDrones[4 + index];
            const Point start = arcadeDronePosition(drone, launch, wave);
            const Point exit{start.x + (index % 2 ? -35 : 35), size};
            const Point pulse = between(start, exit, static_cast<float>(waveTime - launch) / pulseMs);
            ellipse(pixels, pulse.x, pulse.y, 2, 4, litColor(0xFF7DAB, opacity));
        }
    }
    drawArcadePilot(pixels, arcadePilot(elapsedMs), elapsedMs, opacity);
}

constexpr int arcadeGridSize = 11;
constexpr int arcadeCellSize = 22;
constexpr int arcadeGridOrigin = (size - arcadeGridSize * arcadeCellSize) / 2;

struct DemoRoute {
    Point cells[128]{};
    unsigned length = 0;
};

// Each list of turns closes a route. Expand the straight sections at compile time.
template <size_t Count>
constexpr DemoRoute arcadeRoute(const Point (&turns)[Count]) {
    DemoRoute route;
    Point cell = turns[0];
    route.cells[route.length++] = cell;
    for (size_t i = 1; i < Count; ++i) {
        while (cell.x != turns[i].x) {
            cell.x += cell.x < turns[i].x ? 1 : -1;
            route.cells[route.length++] = cell;
        }
        while (cell.y != turns[i].y) {
            cell.y += cell.y < turns[i].y ? 1 : -1;
            route.cells[route.length++] = cell;
        }
    }
    --route.length;
    return route;
}

constexpr Point snakeTurns[] = {
    {1, 1}, {9, 1}, {9, 2}, {2, 2}, {2, 3}, {9, 3}, {9, 4}, {2, 4}, {2, 5},
    {9, 5}, {9, 6}, {2, 6}, {2, 7}, {9, 7}, {9, 8}, {2, 8}, {2, 9}, {1, 9}, {1, 1},
};
constexpr DemoRoute snakeRoute = arcadeRoute(snakeTurns);

Point arcadeCell(Point grid) {
    return {arcadeGridOrigin + grid.x * arcadeCellSize + arcadeCellSize / 2,
            arcadeGridOrigin + grid.y * arcadeCellSize + arcadeCellSize / 2};
}

Point arcadeRoutePosition(const DemoRoute &route, unsigned step, float fraction) {
    const Point start = arcadeCell(route.cells[step % route.length]);
    const Point end = arcadeCell(route.cells[(step + 1) % route.length]);
    return between(start, end, fraction);
}

void drawArcadeTile(uint16_t *pixels, Point cell, int radius, uint16_t color) {
    for (int row = -radius; row <= radius; ++row) {
        const int corner = std::abs(row) == radius ? 2 : 0;
        hline(pixels, cell.x - radius + corner, cell.x + radius - corner, cell.y + row, color);
    }
}

constexpr int mazeTileSize = 18;

Point mazeCell(int column, int row) {
    constexpr int offset = center - ArcadeMaze::side / 2 * mazeTileSize;
    return {offset + column * mazeTileSize, offset + row * mazeTileSize};
}

Point mazePosition(ArcadeMaze::Motion motion, float fraction) {
    using ArcadeMaze::side;
    return between(mazeCell(motion.from % side, motion.from / side),
                   mazeCell(motion.to % side, motion.to / side), fraction);
}

bool mazeBorder(char tile) {
    return tile == '#' || tile == ' ';
}

void drawMazeBoard(uint16_t *pixels, const ArcadeMaze::Round &round, uint32_t elapsedMs, float opacity) {
    const bool powered = round.step < round.poweredUntil;
    const bool cleared = round.pause == ArcadeMaze::Pause::Cleared;
    const uint16_t wall = lcdColor(litColor(0x0C2431, opacity));
    const uint16_t edge = lcdColor(litColor(cleared ? 0xFFE293 : powered ? 0x6DE5D2 : 0x407F98, opacity));
    const uint32_t pellet = litColor(0xEBB887, opacity * 0.78f);
    const float pulse = 0.81f + 0.19f * std::sin(elapsedMs * 0.012f);
    const uint32_t charge = litColor(0x8EFFDE, opacity * pulse);
    constexpr int half = mazeTileSize / 2;
    for (int y = 0; y < ArcadeMaze::side; ++y) {
        for (int x = 0; x < ArcadeMaze::side; ++x) {
            const auto [cx, cy] = mazeCell(x, y);
            const char tile = ArcadeMaze::tile(x, y);
            if (tile == '#') {
                for (int row = cy - half; row < cy + half; ++row) {
                    hline(pixels, cx - half, cx + half - 1, row, wall);
                }
            } else if (tile != ' ') {
                const int left = cx - half, right = cx + half - 1;
                const int top = cy - half, bottom = cy + half - 1;
                if (mazeBorder(ArcadeMaze::tile(x, y - 1))) hline(pixels, left, right, top, edge);
                if (mazeBorder(ArcadeMaze::tile(x, y + 1))) hline(pixels, left, right, bottom, edge);
                if (mazeBorder(ArcadeMaze::tile(x - 1, y))) stroke(pixels, left, top, 0, bottom - top, edge);
                if (mazeBorder(ArcadeMaze::tile(x + 1, y))) stroke(pixels, right, top, 0, bottom - top, edge);

                const char pickup = round.pickups[y * ArcadeMaze::side + x];
                if (pickup == '.') {
                    ellipse(pixels, cx, cy, 2, 2, pellet);
                } else if (pickup == 'o') {
                    spark(pixels, cx, cy, 6, charge);
                    ellipse(pixels, cx, cy, 2, 2, charge);
                }
            }
        }
    }
}

void drawMazeHud(uint16_t *pixels, const ArcadeMaze::Round &round, float opacity) {
    struct Segment { int x; int y; int dx; int dy; };
    constexpr Segment segments[] = {
        {1, 0, 5, 0}, {7, 1, 0, 5}, {7, 8, 0, 5}, {1, 14, 5, 0},
        {0, 8, 0, 5}, {0, 1, 0, 5}, {1, 7, 5, 0},
    };
    unsigned score = round.score;
    for (int index = 4; index >= 0; --index) {
        const uint8_t mask = digitMasks[score % 10];
        const uint16_t color = lcdColor(litColor(0xC8EAEB, opacity * (score == 0 ? 0.48f : 1.0f)));
        for (unsigned i = 0; i < sizeof(segments) / sizeof(*segments); ++i) {
            const auto &segment = segments[i];
            if (mask & (1u << i)) {
                stroke(pixels, center - 25 + index * 11 + segment.x, 33 + segment.y,
                       segment.dx, segment.dy, color);
            }
        }
        score /= 10;
    }
    const uint16_t energyTrack = lcdColor(litColor(0x244651, opacity));
    hline(pixels, center - 26, center + 26, 54, energyTrack);
    if (round.step < round.poweredUntil) {
        const uint16_t energy = lcdColor(litColor(0x85FFE0, opacity));
        const int length = 52 * (round.poweredUntil - round.step) / ArcadeMaze::powerSteps;
        hline(pixels, center - 26, center - 26 + length, 54, energy);
    }
    for (unsigned i = 0; i < ArcadeMaze::startingLives; ++i) {
        const uint16_t lamp = lcdColor(litColor(i < round.lives ? 0xFFA961 : 0x382B2E, opacity));
        for (int row = 317; row <= 321; ++row) {
            const int x = center - 14 + 14 * static_cast<int>(i);
            hline(pixels, x - 4, x + 4, row, lamp);
        }
    }
}

void drawMazeRunner(uint16_t *pixels, ArcadeMaze::Motion motion, float fraction, uint32_t elapsedMs,
                    bool powered, float opacity) {
    const Point position = mazePosition(motion, fraction);
    constexpr Point axes[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    const Point axis = axes[static_cast<unsigned>(motion.facing)];
    const auto panel = [&](int start, int end, int side, uint16_t color) {
        stroke(pixels, position.x + axis.x * start - axis.y * side,
               position.y + axis.y * start + axis.x * side,
               axis.x * (end - start), axis.y * (end - start), color);
    };
    const uint16_t body = lcdColor(litColor(0xE8965B, opacity));
    const uint16_t rim = lcdColor(litColor(powered ? 0x9EFFD9 : 0xFFE0A6, opacity));
    const uint16_t visor = lcdColor(litColor(0x603B40, opacity));
    const int opening = 2 + static_cast<int>((elapsedMs / 58) % 3);
    for (int side = -4; side <= 4; ++side) {
        panel(-6, 3, side, body);
    }
    panel(-5, 4, -5, rim);
    panel(-5, 4, 5, rim);
    panel(-2, 0, -2, visor);
    panel(-2, 0, 2, visor);
    panel(3, 7, -opening, rim);
    panel(3, 7, opening, rim);
}

void drawMazeDemo(uint16_t *pixels, uint32_t elapsedMs, float opacity) {
    using ArcadeMaze::Pause;
    const auto &round = ArcadeMaze::advance(elapsedMs);
    const float fraction = static_cast<float>(elapsedMs % ArcadeMaze::stepMs) / ArcadeMaze::stepMs;
    const bool powered = round.step < round.poweredUntil;
    drawMazeBoard(pixels, round, elapsedMs, opacity);
    drawMazeHud(pixels, round, opacity);
    constexpr uint32_t tints[] = {0xF4839E, 0xC4A0FF, 0x70D5F9};
    for (unsigned i = 0; i < ArcadeMaze::droneCount; ++i) {
        const auto &drone = round.drones[i];
        const Point position = mazePosition(drone.motion, fraction);
        if (drone.returning) {
            spark(pixels, position.x, position.y, 4, litColor(0xC7F5F7, opacity));
        } else {
            const bool fading = powered && round.poweredUntil - round.step < 8 && (round.step % 2);
            const uint32_t tint = powered && !fading ? 0x537F9A : tints[i];
            const float light = round.step < drone.releaseAt ? opacity * 0.42f : opacity;
            const uint16_t shell = lcdColor(litColor(tint, light));
            const uint16_t eye = lcdColor(litColor(0xF7EFF0, light));
            for (int row = -5; row <= 5; ++row) {
                const int width = 8 - std::abs(row);
                hline(pixels, position.x - width, position.x + width, position.y + row, shell);
            }
            hline(pixels, position.x - 3, position.x + 3, position.y, eye);
            hline(pixels, position.x - 2, position.x - 2, position.y + 1, eye);
            hline(pixels, position.x + 2, position.x + 2, position.y + 1, eye);
        }
    }
    if (round.pause == Pause::Hit) {
        const uint32_t sinceHit = (ArcadeMaze::hitSteps - (round.resumeAt - round.step)) * ArcadeMaze::stepMs
            + elapsedMs % ArcadeMaze::stepMs;
        if (sinceHit < 600) {
            drawArcadeBurst(pixels, mazePosition(round.runner, fraction), sinceHit, opacity);
        }
    } else {
        drawMazeRunner(pixels, round.runner, fraction, elapsedMs, powered, opacity);
    }
}

void drawSnakeDemo(uint16_t *pixels, uint32_t elapsedMs, float opacity) {
    const uint16_t grid = lcdColor(litColor(0x22423C, opacity * 0.57f));
    constexpr int gridWidth = arcadeCellSize * arcadeGridSize;
    for (int i = 0; i <= arcadeGridSize; ++i) {
        const int edge = arcadeGridOrigin + i * arcadeCellSize;
        hline(pixels, arcadeGridOrigin, arcadeGridOrigin + gridWidth, edge, grid);
        stroke(pixels, edge, arcadeGridOrigin, 0, gridWidth, grid);
    }

    constexpr uint32_t stepMs = 155;
    constexpr unsigned fruitInterval = 11;
    constexpr unsigned initialHead = 12;
    const unsigned steps = elapsedMs / stepMs;
    const unsigned head = initialHead + steps;
    const float fraction = static_cast<float>(elapsedMs % stepMs) / stepMs;
    const unsigned length = std::min(6 + steps / fruitInterval, snakeRoute.length - fruitInterval);
    const unsigned nextFruit = initialHead + (steps / fruitInterval + 1) * fruitInterval;
    const Point fruit = arcadeCell(snakeRoute.cells[nextFruit % snakeRoute.length]);
    ellipse(pixels, fruit.x, fruit.y, 5, 5, litColor(0xFF748F, opacity));
    hline(pixels, fruit.x, fruit.x + 2, fruit.y - 5, lcdColor(litColor(0xBDFBA5, opacity)));

    for (unsigned part = length; part > 0; --part) {
        const Point segment = arcadeRoutePosition(snakeRoute, head + snakeRoute.length - part + 1, fraction);
        const float brightness = opacity * (0.32f + 0.68f * (length - part) / (length - 1));
        drawArcadeTile(pixels, segment, 8, lcdColor(litColor(0x8CF394, brightness)));
    }
    const auto &current = snakeRoute.cells[head % snakeRoute.length];
    const auto &next = snakeRoute.cells[(head + 1) % snakeRoute.length];
    const int dx = next.x - current.x;
    const int dy = next.y - current.y;
    const Point eyes = arcadeRoutePosition(snakeRoute, head, fraction);
    const uint16_t pupil = lcdColor(litColor(0x163D35, opacity));
    hline(pixels, eyes.x + 3 * dx + 3 * dy, eyes.x + 3 * dx + 3 * dy, eyes.y + 3 * dy - 3 * dx, pupil);
    hline(pixels, eyes.x + 3 * dx - 3 * dy, eyes.x + 3 * dx - 3 * dy, eyes.y + 3 * dy + 3 * dx, pupil);
}
}

void Avatar::renderArcade(uint16_t *pixels, ArcadeGame game, uint32_t elapsedMs, bool deferExpansion,
                          bool alternateDuel, uint32_t seed) {
    const bool compact = deferExpansion && compactArcade(game);
    if (elapsedMs >= arcadeDurationMs) {
        const int side = compact ? size / 2 : size;
        std::memset(pixels, 0, side * side * sizeof(uint16_t));
        return;
    }
    // These scenes repaint every row, including during the fades.
    if (!compactArcade(game) && game != ArcadeGame::Flight && game != ArcadeGame::Summit
        && game != ArcadeGame::Quest && game != ArcadeGame::Quest3D)
        std::memset(pixels, 0, size * size * sizeof(uint16_t));
    constexpr float fadeMs = 520.0f;
    const float opacity = std::min({1.0f, elapsedMs / fadeMs, (arcadeDurationMs - elapsedMs) / fadeMs});
    switch (game) {
        case ArcadeGame::Space: drawSpaceDemo(pixels, elapsedMs, opacity); break;
        case ArcadeGame::Maze: drawMazeDemo(pixels, elapsedMs, opacity); break;
        case ArcadeGame::Snake: drawSnakeDemo(pixels, elapsedMs, opacity); break;
        case ArcadeGame::Fractal:
            ArcadeFractal::render(pixels, elapsedMs, seed);
            if (!compact) Board::expand2x(pixels, pixels, size / 2);
            break;
        case ArcadeGame::Duel:
        case ArcadeGame::Flight:
        case ArcadeGame::Tower:
        case ArcadeGame::Summit:
        case ArcadeGame::Flappy:
        case ArcadeGame::Quest:
        case ArcadeGame::Quest3D:
            // Both Duel lineups have the same one-minute playback and fades.
            if (game == ArcadeGame::Duel && alternateDuel) elapsedMs += arcadeDurationMs;
            ArcadeScenes::render(pixels, game, elapsedMs, opacity, compact);
            break;
        case ArcadeGame::Count: break;
    }
}

void Avatar::renderClock(uint16_t *pixels, int hour, int minute, ClockBell bell, uint32_t bellTimeMs,
                         SeasonFrame weather, VisitorFrame visitor, CatFrame cat) {
    std::memset(pixels, 0, size * size * sizeof(uint16_t));
    drawSeason(pixels, weather);
    drawClockVisitor(pixels, visitor);
    if (bell != ClockBell::Ringing) drawClockCat(pixels, cat);
    constexpr int top = center - 39;
    constexpr uint32_t clockColor = 0xB6DACB;
    constexpr uint16_t color = lcdColor(clockColor);
    if (hour < 0) {
        for (int x : {-109, -56, 12, 65}) clockSegment(pixels, center + x + 7, top + 36, 30, 7, color);
    } else {
        clockDigit(pixels, hour / 10, center - 109, top, color);
        clockDigit(pixels, hour % 10, center - 56, top, color);
        clockDigit(pixels, minute / 10, center + 12, top, color);
        clockDigit(pixels, minute % 10, center + 65, top, color);
    }
    ellipse(pixels, center, center - 15, 4, 4, clockColor);
    ellipse(pixels, center, center + 15, 4, 4, clockColor);

    if (bell != ClockBell::Hidden) {
        constexpr int bellTop = center + 61;
        constexpr uint32_t swingPeriod = 720;
        constexpr int halfWidths[] = {2, 4, 6, 7, 8, 9, 9, 9, 9, 10, 10, 11, 12, 12};
        const uint32_t bellColor = bell == ClockBell::Ringing ? 0xFFD59A : 0xD5B57D;
        const uint16_t fill = lcdColor(bellColor);
        const float phase = static_cast<float>(bellTimeMs % swingPeriod) / swingPeriod;
        const float slope = bell == ClockBell::Ringing ? 0.42f * std::sin(phase * 360 * radians) : 0.0f;
        ellipse(pixels, center, bellTop - 1, 2, 3, bellColor);
        for (unsigned row = 0; row < sizeof(halfWidths) / sizeof(*halfWidths); ++row) {
            const int x = center + std::lround(slope * row);
            hline(pixels, x - halfWidths[row], x + halfWidths[row], bellTop + row, fill);
        }
        ellipse(pixels, center + std::lround(slope * 17), bellTop + 17, 3, 2, bellColor);
    }
}

void Avatar::renderAlarmSwitch(uint16_t *pixels, int minuteOfDay, bool enabled) {
    const bool valid = minuteOfDay >= 0;
    renderClock(pixels, valid ? minuteOfDay / 60 : -1, minuteOfDay % 60);
    const uint32_t color = !valid ? 0xFFB63F : enabled ? 0x59E698 : 0xFF525C;
    const auto fill = lcdColor(color);
    ellipse(pixels, center, 74, 5, 6, color);
    ellipse(pixels, center, 92, 18, 18, color);
    for (int y = 92; y <= 110; ++y) {
        const int half = 18 + std::max(0, y - 102);
        hline(pixels, center - half, center + half, y, fill);
    }
    ellipse(pixels, center, 117, 6, 4, color);
    if (valid && enabled) {
        arc(pixels, center, 92, 29, 29, 199, 48, color, 3);
        arc(pixels, center, 92, 29, 29, 293, 48, color, 3);
    } else if (valid) {
        for (int i = -5; i <= 5; ++i) stroke(pixels, center - 26 + i, 67, 52, 52, 0);
        for (int i = -2; i <= 2; ++i) stroke(pixels, center - 26 + i, 67, 52, 52, fill);
    } else {
        clockSegment(pixels, center - 2, 84, 5, 14, 0);
        ellipse(pixels, center, 103, 2, 2, 0);
    }
}

void Avatar::renderPcMicrophoneIndicator(uint16_t *pixels) {
    ellipse(pixels, center, 48, 5, 5, 0xFFB63F);
}
