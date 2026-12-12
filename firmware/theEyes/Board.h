#pragma once

#include <stdint.h>
#include <ctime>

namespace Board {
constexpr int size = 360;
bool begin();
bool draw(const uint16_t *pixels);
bool tapped();
void lightOn();
void setBrightness(uint8_t percent);
bool syncClock(time_t timestamp);
time_t clockTimestamp();
bool localClock(std::tm &local);
}
