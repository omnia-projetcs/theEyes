#pragma once

#include "Board.h"
#include <algorithm>
#include <cmath>

namespace ArcadeArt {
constexpr int width = Board::size / 2;
static_assert(width == 180);
using Color = uint32_t;
constexpr Color ink = 0x10122C;
constexpr Color white = 0xFFF9E6;
constexpr Color gold = 0xFFCE55;
constexpr Color mint = 0x78FDE5;
constexpr float tau = 6.2831853f;

inline int roundToInt(float n) {
    return static_cast<int>(std::lround(n));
}

inline int wave(int distance, float phase) {
    return roundToInt(distance * std::sin(phase));
}

inline float pulse(int t, int duration) {
    const float p = std::max(0.0f, 1.0f - std::abs(t) / static_cast<float>(duration));
    return p * p * (3 - 2 * p);
}

// Use the first quarter of the existing framebuffer for a 180x180 pixel-art
// canvas. Expanding backwards avoids a second buffer and per-frame allocations.
template<int zoom>
struct Surface {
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
        for (int row = std::max(0, y) * zoom; row < bottom * zoom; ++row) {
            std::fill(pixels + (row * width + x) * zoom, pixels + (row * width + right) * zoom, color);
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

using Canvas = Surface<1>;

// Hand-drawn sprites use digits for palette indices and dots for empty pixels.
inline void sprite(const Canvas &c, int left, int top, int dir, const char *rows, const Color (&palette)[10]) {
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

inline void sparks(const Canvas &c, int x, int y, int age, Color color) {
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

inline Color mix(Color a, Color b, unsigned p) {
    constexpr unsigned rb = 0xFF00FF, green = 0xFF00;
    return ((((a & rb) * (256 - p) + (b & rb) * p) >> 8) & rb)
         | ((((a & green) * (256 - p) + (b & green) * p) >> 8) & green);
}

}
