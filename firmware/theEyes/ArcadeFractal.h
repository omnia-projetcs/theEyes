#pragma once

#include <stdint.h>

namespace ArcadeFractal {
// Render one compact frame. The seed belongs to the playback, not to the frame.
void render(uint16_t *pixels, uint32_t elapsedMs, uint32_t seed);
}
