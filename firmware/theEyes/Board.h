#pragma once

#include <stdint.h>
#include <ctime>
#include "BootButton.h"

namespace Board {
constexpr int size = 360;
// Pixel data is written in the LCD's big-endian RGB565 order.
constexpr uint16_t lcdColor(uint32_t rgb) {
    const uint16_t rgb565 = ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
    return (rgb565 << 8) | (rgb565 >> 8);
}
bool begin();
// Expand backwards so the source can also be the first quarter of the destination.
inline void expand2x(const uint16_t *source, uint16_t *dest, int rows) {
    for (int y = rows - 1; y >= 0; --y) {
        auto *row = dest + y * 2 * size;
        for (int x = size / 2 - 1; x >= 0; --x) {
            const auto pixel = source[y * (size / 2) + x];
            row[2 * x] = row[2 * x + 1] = pixel;
            row[size + 2 * x] = row[size + 2 * x + 1] = pixel;
        }
    }
}
bool draw(const uint16_t *pixels, bool doublePixels = false);
BootButton::Event bootEvent(uint32_t now);
bool screenTapped();
void lightOn();
void setBrightness(uint8_t percent);
bool syncClock(time_t timestamp);
time_t clockTimestamp();
bool localClock(std::tm &local);
}
