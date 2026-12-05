#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace ImaAdpcm {
constexpr size_t blockBytes = 512;
constexpr size_t blockFrames = 1 + (blockBytes - 4) * 2;
constexpr size_t blocksPerPacket = 8;
constexpr size_t packetBytes = blockBytes * blocksPerPacket;

inline bool validHeader(const uint8_t *block) {
    return block[2] <= 88 && block[3] == 0;
}

// A mono WAV block starts with a little-endian predictor and a step index.
inline bool decode(const uint8_t *block, int16_t *samples) {
    constexpr int steps[] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
        34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
        157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
        598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878,
        2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
        6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
        18500, 20350, 22385, 24623, 27086, 29794, 32767,
    };
    constexpr int adjustments[] = {-1, -1, -1, -1, 2, 4, 6, 8};
    constexpr int maxIndex = sizeof(steps) / sizeof(*steps) - 1;

    int index = block[2];
    if (!validHeader(block)) {
        return false;
    }
    const int initial = block[0] | (block[1] << 8);
    int predictor = initial < 32768 ? initial : initial - 65536;
    *samples++ = predictor;
    for (size_t byte = 4; byte < blockBytes; ++byte) {
        for (const int code : {block[byte] & 15, block[byte] >> 4}) {
            const int step = steps[index];
            const int delta = (step >> 3) + ((code & 4) ? step : 0)
                + ((code & 2) ? step >> 1 : 0) + ((code & 1) ? step >> 2 : 0);
            predictor = std::clamp(predictor + (code & 8 ? -delta : delta), -32768, 32767);
            index = std::clamp(index + adjustments[code & 7], 0, maxIndex);
            *samples++ = predictor;
        }
    }
    return true;
}
}
