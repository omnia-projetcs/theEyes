#include "ArcadeFractal.h"
#include "ArcadeCanvas.h"

namespace {
using namespace ArcadeArt;
constexpr unsigned segment = 20000;

// Dark field, diffuse glow, hot filament and a second reflected hue.
constexpr Color ramps[][9] = {
    {0x02041A, 0x121353, 0x3241A9, 0x11BCD6, 0xCFFFF0, 0xFFBD56, 0xC34148, 0x381044, 0x02041A},
    {0x090323, 0x270B53, 0x7233CF, 0xF361C8, 0xFFF9E5, 0xFF9A4F, 0xB92852, 0x400E48, 0x090323},
    {0x02051C, 0x0B2967, 0x007997, 0x1BE9AB, 0xFAFFD3, 0x72BCFF, 0x5444DC, 0x26134F, 0x02051C},
    {0x08031C, 0x330D5C, 0x9E1665, 0xFF552C, 0xFFF199, 0xFFB338, 0xC92F48, 0x381345, 0x08031C},
    {0x03051D, 0x161263, 0x6B3DF2, 0x6399FF, 0xDEFFFF, 0x1EE7DB, 0x1471C1, 0x131659, 0x03051D},
    {0x030718, 0x032A53, 0x035D80, 0x12DCCF, 0xF9FFF1, 0xF674CA, 0x8B239C, 0x2F1454, 0x030718}
};

uint32_t scramble(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

// Compute the angles once per frame in double precision before rounding to
// float. Differences in sinf/cosf between platforms grow with each iteration.
float sine(float angle) { return static_cast<float>(std::sin(double(angle))); }
float cosine(float angle) { return static_cast<float>(std::cos(double(angle))); }

struct Pattern {
    float a, b, c, d;

    // Interpolate the escape threshold to soften bands between iterations.
    int julia(float x, float y) const {
        float xx = x*x, yy = y*y, trap = 1;
        for (int i = 0; i < 32; ++i) {
            if (xx + yy > 4) return int(19 * i + 112 / (xx + yy + 2));
            trap = std::min(trap, xx + yy);
            y = 2*x*y + b;
            x = xx - yy + a;
            xx = x*x;
            yy = y*y;
        }
        return int(104 / (1 + 52*trap));
    }

    // Fold into an octant, rotate, expand and translate. Measure the closest
    // approach to the crease across all scales for the fine luminous seams.
    int crystal(float x, float y) const {
        float trap = 1;
        int i = 0;
        for (; i < 6; ++i) {
            x = std::abs(x);
            y = std::abs(y);
            if (x < y) std::swap(x, y);
            trap = std::min(trap, y * (i == 0 ? 2 : i));
            if (x > 2.5f) break;
            const float u = a*x - b*y - c;
            y = b*x + a*y - d;
            x = u;
        }
        return int(5 * i + 126 / (1 + 14*trap));
    }

    // A sixfold or eightfold mirror followed by repeated circle inversion. The offset in
    // the denominator bounds the magnification near the centre of each lens.
    int rose(float x, float y, bool eight) const {
        x = std::abs(x);
        y = std::abs(y);
        if (eight) {
            if (x < y) std::swap(x, y);
            if (y > 0.41421356f*x) {
                const float u = 0.70710678f*(x + y);
                y = 0.70710678f*(x - y);
                x = u;
            }
        } else if (y > 0.57735027f*x) {
            const float u = 0.5f*x + 0.8660254f*y;
            y = std::abs(0.8660254f*x - 0.5f*y);
            x = u;
        }
        float trap = 1;
        for (int i = 0; i < 5; ++i) {
            const float r = x*x + y*y;
            trap = std::min(trap, std::abs(r - d)*(i == 0 ? 3 : i));
            const float k = a / (r + 0.11f);
            x = std::abs(x)*k - b;
            y = std::abs(y)*k - c;
        }
        return int(148 / (1 + 8*trap) + 15 / (1 + 2*(x*x + y*y)));
    }
};
}

void ArcadeFractal::render(uint16_t *pixels, uint32_t elapsedMs, uint32_t seed) {
    const unsigned part = elapsedMs / segment;
    const unsigned ms = elapsedMs % segment;
    const unsigned family = (seed % 3 + part * (1 + ((seed >> 8) & 1))) % 3;
    const uint32_t variation = scramble(seed + 0x9e3779b9u * (part + 1));
    const float t = ms * 0.001f;
    const float phase = (variation & 65535) * (tau / 65536);
    const float speed = 0.13f + ((variation >> 16) & 255) * 0.00055f;
    const float angle = phase + t * (variation & 0x1000000 ? speed : -speed);
    const float motion = phase + t * 0.34f;
    const float zoom = 0.5f - 0.5f*cosine(t * (tau / 20));
    Pattern p{};
    float radius;
    if (family == 0) {
        constexpr float centres[][2] = {{-.8f,.156f}, {-.745f,.113f}, {-.4f,.6f}, {-.12f,.75f},
                                         {.285f,.01f}, {-.54f,.53f}, {-.72f,.24f}, {-.39f,.59f}};
        const auto &centre = centres[variation >> 29];
        p.a = centre[0] + 0.024f*cosine(motion);
        p.b = centre[1] + 0.032f*sine(motion);
        radius = 1.65f - 0.96f*zoom;
    } else if (family == 1) {
        const float turn = 0.32f + 0.37f*sine(motion);
        const float scale = 2.51f + 0.21f*cosine(motion*0.7f);
        const float offset = 1.08f + (variation >> 25) * 0.002f;
        p = {scale*cosine(turn), scale*sine(turn), offset, 0.6f + 0.38f*cosine(motion)};
        radius = 1.44f - 0.64f*zoom;
    } else {
        p = {1.26f + 0.2f*sine(motion), 1.08f + 0.17f*cosine(motion),
             0.45f + 0.24f*sine(motion*0.7f), 0.52f + 0.2f*cosine(motion*0.6f)};
        radius = 2.1f - 0.93f*zoom;
    }

    const auto &ramp = ramps[(scramble(seed) % 6 + part * 5) % 6];
    const unsigned light = std::min(256u, std::min(ms, segment-ms)*256 / 550);
    uint16_t palette[256];
    const int drift = int(20*sine(motion*1.6f));
    for (int i = 0; i < 256; ++i) {
        const int n = (i + drift) & 255;
        const Color color = mix(ramp[n/32], ramp[n/32 + 1], (n%32)*8);
        palette[i] = Board::lcdColor(mix(0, color, light));
    }

    // All three maps are invariant under a half-turn. Compute each pair once.
    const float dx = radius * cosine(angle) / (width/2);
    const float dy = radius * sine(angle) / (width/2);
    for (int row = 0; row < width/2; ++row) {
        const float v = row - (width-1)*0.5f;
        for (int col = 0; col < width; ++col) {
            const float u = col - (width-1)*0.5f;
            const float x = u*dx - v*dy, y = u*dy + v*dx;
            const int index = family == 0 ? p.julia(x, y) : family == 1 ? p.crystal(x, y) : p.rose(x, y, variation & 0x80000000u);
            const int i = row*width + col;
            pixels[i] = pixels[width*width - 1 - i] = palette[index & 255];
        }
    }
}
