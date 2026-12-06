#include "Avatar.h"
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
};

static_assert(sizeof(palettes) / sizeof(*palettes) == static_cast<unsigned>(Avatar::State::Count));

// Pixel data is written in the LCD's big-endian RGB565 order.
constexpr uint16_t lcdColor(uint32_t rgb) {
    const uint16_t rgb565 = ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
    return (rgb565 << 8) | (rgb565 >> 8);
}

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

constexpr int santaTile = 3;

template <size_t Height>
void drawSantaSprite(uint16_t *pixels, const char *const (&sprite)[Height],
                     int originX, int top, bool mirrored, float opacity) {
    // Boot sole, fur, coat, coat shadow, skin, eyes, cheeks, nose, belt, gold,
    // sack fabric and trim, then the two gift colors.
    constexpr uint32_t colors[] = {
        0xA899A6, 0xFFF6E6, 0xF54954, 0xAA2941, 0xF8BA93,
        0x312337, 0xF88079, 0xFCD2AE, 0x4F3D51, 0xFFCA5C,
        0xCE9351, 0x8B593B, 0xF8C774, 0x59D4CA, 0xED6F91,
    };
    for (size_t row = 0; row < Height; ++row) {
        const int y = top + static_cast<int>(row) * santaTile;
        const int firstY = std::max(y, 0);
        const int endY = std::min(y + santaTile, size);
        for (int col = 0; sprite[row][col]; ++col) {
            const char tile = sprite[row][col];
            if (tile == '.') {
                continue;
            }
            const int shade = tile >= 'a' ? 10 + tile - 'a' : tile - '0';
            const uint32_t color = colors[shade];
            const int x = originX + (mirrored ? -col - 1 : col) * santaTile;
            const int firstX = std::max(x, 0);
            const int endX = std::min(x + santaTile, size);
            for (int py = firstY; py < endY; ++py) {
                for (int px = firstX; px < endX; ++px) {
                    uint16_t &pixel = pixels[py * size + px];
                    pixel = lcdColor(blend(pixelRgb(pixel), color, opacity));
                }
            }
        }
    }
}

void drawSanta(uint16_t *pixels, Avatar::SantaFrame santa) {
    const uint32_t elapsedMs = santa.elapsedMs;
    if (elapsedMs >= Avatar::santaDurationMs) {
        return;
    }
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
    constexpr int margin = 52;
    const int topLane = 83 + santa.laneOffset;
    const int bottomLane = size - 63 + santa.laneOffset;
    const int leftLane = 53 + santa.laneOffset;
    const int rightLane = size - 53 + santa.laneOffset;
    struct Path { Point start; Point end; bool mirrored; };
    // Two paths for each entry edge, in left, right, top and bottom order.
    const Path paths[Avatar::santaDirections] = {
        {{-margin, topLane - 4}, {size + margin, topLane + 4}, false},
        {{-margin, bottomLane + 4}, {size + margin, bottomLane - 4}, false},
        {{size + margin, topLane + 4}, {-margin, topLane - 4}, true},
        {{size + margin, bottomLane - 4}, {-margin, bottomLane + 4}, true},
        {{leftLane - 4, -margin}, {leftLane + 4, size + margin}, false},
        {{rightLane + 4, -margin}, {rightLane - 4, size + margin}, true},
        {{leftLane + 4, size + margin}, {leftLane - 4, -margin}, false},
        {{rightLane - 4, size + margin}, {rightLane + 4, -margin}, true},
    };
    const auto &path = paths[santa.direction % Avatar::santaDirections];
    const float progress = static_cast<float>(elapsedMs) / Avatar::santaDurationMs;
    const int x = path.start.x + std::lround(progress * (path.end.x - path.start.x));
    const int y = path.start.y + std::lround(progress * (path.end.y - path.start.y));
    constexpr float fadeMs = 250.0f;
    const float opacity = 0.74f * std::min({1.0f, elapsedMs / fadeMs,
                                          (Avatar::santaDurationMs - elapsedMs) / fadeMs});
    const int tileDirection = path.mirrored ? -santaTile : santaTile;
    const int originX = x - 8 * tileDirection;
    const int step = (elapsedMs / 105) % 4;
    const int top = y - 34 + 2 * (step % 2);
    const int sackY = top + 5 * santaTile - 3 * (step % 2);
    drawSantaSprite(pixels, sack, originX - 4 * tileDirection, sackY, path.mirrored, opacity);
    drawSantaSprite(pixels, strides[step], originX + 2 * tileDirection, top + 18 * santaTile, path.mirrored, opacity);
    drawSantaSprite(pixels, body, originX, top, path.mirrored, opacity);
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

void clockDigit(uint16_t *pixels, int digit, int x, int y, uint16_t color) {
    constexpr uint8_t masks[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    struct Segment { int x; int y; int width; int height; };
    constexpr Segment segments[] = {
        {7, 0, 30, 7}, {37, 7, 7, 29}, {37, 43, 7, 29}, {7, 72, 30, 7},
        {0, 43, 7, 29}, {0, 7, 7, 29}, {7, 36, 30, 7},
    };
    for (unsigned index = 0; index < 7; ++index) {
        if (masks[digit] & (1u << index)) {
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
        || state == State::Alarm || state == State::Notification) {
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

void Avatar::render(uint16_t *pixels, State state, uint32_t timeMs, float voiceLevel,
                    bool pcMicrophoneStreaming) {
    std::memset(pixels, 0, size * size * sizeof(uint16_t));
    const Palette &palette = palettes[static_cast<unsigned>(state)];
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
    } else if (state == State::Notification) {
        envelope(pixels, center, mouthY + 25 - std::lround(6 * notificationPulse),
                 palette.accent, notificationPulse);
    }

    if (pcMicrophoneStreaming) {
        ellipse(pixels, center, 48, 5, 5, 0xFFB63F);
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

constexpr Point mazeTurns[] = {
    {1, 1}, {5, 1}, {5, 2}, {8, 2}, {8, 1}, {9, 1}, {9, 4}, {7, 4}, {7, 5},
    {9, 5}, {9, 7}, {7, 7}, {7, 9}, {9, 9}, {5, 9}, {5, 7}, {3, 7}, {3, 9},
    {1, 9}, {1, 6}, {3, 6}, {3, 5}, {1, 5}, {1, 3}, {3, 3}, {3, 4}, {5, 4},
    {5, 6}, {6, 6}, {6, 3}, {4, 3}, {4, 1}, {1, 1},
};
constexpr DemoRoute mazeRoute = arcadeRoute(mazeTurns);

constexpr Point snakeTurns[] = {
    {1, 1}, {9, 1}, {9, 2}, {2, 2}, {2, 3}, {9, 3}, {9, 4}, {2, 4}, {2, 5},
    {9, 5}, {9, 6}, {2, 6}, {2, 7}, {9, 7}, {9, 8}, {2, 8}, {2, 9}, {1, 9}, {1, 1},
};
constexpr DemoRoute snakeRoute = arcadeRoute(snakeTurns);

constexpr uint8_t mazeWall = UINT8_MAX;
struct MazeVisits {
    uint8_t first[arcadeGridSize][arcadeGridSize]{};
};

constexpr MazeVisits mazeVisits() {
    MazeVisits visits;
    for (auto &row : visits.first) {
        for (auto &cell : row) {
            cell = mazeWall;
        }
    }
    for (unsigned index = 0; index < mazeRoute.length; ++index) {
        const auto [x, y] = mazeRoute.cells[index];
        if (visits.first[y][x] == mazeWall) {
            visits.first[y][x] = index;
        }
    }
    return visits;
}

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

void drawMazeDemo(uint16_t *pixels, uint32_t elapsedMs, float opacity) {
    constexpr auto visits = mazeVisits();
    constexpr uint32_t mazeRoundMs = 10000;
    const uint32_t scaledTime = (elapsedMs % mazeRoundMs) * mazeRoute.length;
    const unsigned step = scaledTime / mazeRoundMs;
    const float fraction = static_cast<float>(scaledTime % mazeRoundMs) / mazeRoundMs;
    const uint16_t wall = lcdColor(litColor(0x282E68, opacity));
    const uint16_t wallLight = lcdColor(litColor(0x5965B0, opacity * 0.81f));
    const uint32_t crystal = litColor(0xFDCB76, opacity * 0.73f);
    for (int y = 0; y < arcadeGridSize; ++y) {
        for (int x = 0; x < arcadeGridSize; ++x) {
            const auto cell = arcadeCell({x, y});
            const unsigned visitedAt = visits.first[y][x];
            if (visitedAt == mazeWall) {
                drawArcadeTile(pixels, cell, 9, wall);
                hline(pixels, cell.x - 6, cell.x + 6, cell.y - 7, wallLight);
            } else if (visitedAt > step) {
                spark(pixels, cell.x, cell.y, 3, crystal);
            }
        }
    }

    for (unsigned offset : {mazeRoute.length / 3, mazeRoute.length * 5 / 8}) {
        const Point scout = arcadeRoutePosition(mazeRoute, step + offset, fraction);
        for (int row = -6; row <= 6; ++row) {
            const int wide = 7 - std::abs(row);
            hline(pixels, scout.x - wide, scout.x + wide, scout.y + row,
                   lcdColor(litColor(0xBE78ED, opacity)));
        }
        hline(pixels, scout.x - 3, scout.x + 3, scout.y, lcdColor(litColor(0xFBC4FF, opacity)));
    }
    const Point runner = arcadeRoutePosition(mazeRoute, step, fraction);
    ellipse(pixels, runner.x, runner.y, 8, 8, litColor(0x63D6E4, opacity));
    ellipse(pixels, runner.x, runner.y, 5, 4, litColor(0x194462, opacity));
    hline(pixels, runner.x - 3, runner.x + 3, runner.y, lcdColor(litColor(0xC1FEF1, opacity)));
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

void Avatar::renderArcade(uint16_t *pixels, ArcadeGame game, uint32_t elapsedMs) {
    std::memset(pixels, 0, size * size * sizeof(uint16_t));
    if (elapsedMs >= arcadeDurationMs) {
        return;
    }
    constexpr float fadeMs = 520.0f;
    const float opacity = std::min({1.0f, elapsedMs / fadeMs, (arcadeDurationMs - elapsedMs) / fadeMs});
    switch (game) {
        case ArcadeGame::Space: drawSpaceDemo(pixels, elapsedMs, opacity); break;
        case ArcadeGame::Maze: drawMazeDemo(pixels, elapsedMs, opacity); break;
        case ArcadeGame::Snake: drawSnakeDemo(pixels, elapsedMs, opacity); break;
        case ArcadeGame::Count: break;
    }
}

void Avatar::renderClock(uint16_t *pixels, int hour, int minute, ClockBell bell, uint32_t bellTimeMs,
                         SeasonFrame weather, SantaFrame santa) {
    std::memset(pixels, 0, size * size * sizeof(uint16_t));
    drawSeason(pixels, weather);
    drawSanta(pixels, santa);
    constexpr int top = center - 39;
    constexpr uint32_t clockColor = 0xB6DACB;
    constexpr uint16_t color = lcdColor(clockColor);
    clockDigit(pixels, hour / 10, center - 109, top, color);
    clockDigit(pixels, hour % 10, center - 56, top, color);
    clockDigit(pixels, minute / 10, center + 12, top, color);
    clockDigit(pixels, minute % 10, center + 65, top, color);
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
