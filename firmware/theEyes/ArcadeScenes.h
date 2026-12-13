#pragma once

#include "Avatar.h"

namespace ArcadeScenes {
void render(uint16_t *pixels, Avatar::ArcadeGame game, uint32_t elapsedMs, float opacity,
            bool deferExpansion = false);
}
