#pragma once

#include <stdint.h>

namespace ArcadeQuest3D {
// Each buffer holds width * height elements. The LCD shares its existing
// framebuffer between the colour and depth planes before 2x expansion.
void render(uint16_t *pixels, uint16_t *depth, int width, int height, int ms);
}
