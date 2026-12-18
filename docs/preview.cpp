// Browser and gallery entry point. Keep LCD drawing in the firmware.
#include "Avatar.h"
#include "Board.h"

extern "C" const uint32_t *render(unsigned group, unsigned index, uint32_t ms, uint32_t seed) {
    using namespace Avatar;
    constexpr int count = Board::size * Board::size;
    static uint16_t lcd[count];
    static uint32_t rgba[count];
    constexpr int hour = 7, minute = 30;
    switch (group) {
        case 0: {
            if (index >= unsigned(State::Count)) return nullptr;
            const auto state = State(index);
            Avatar::render(lcd, state, frameTime(state, ms));
            break;
        }
        case 1:
            if (index > unsigned(ClockBell::Ringing)) return nullptr;
            renderClock(lcd, hour, minute, ClockBell(index), ms);
            break;
        case 2:
            if (index >= unsigned(Season::Autumn)) return nullptr;
            renderClock(lcd, hour, minute, ClockBell::Hidden, 0, {Season(index + 1), ms});
            break;
        case 3:
            if (index >= unsigned(ClockVisitor::Reaper)) return nullptr;
            renderClock(lcd, hour, minute, ClockBell::Hidden, 0, {},
                        {ClockVisitor(index + 1), ms, 0, 0});
            break;
        case 4:
            if (index >= unsigned(CatScene::Count)) return nullptr;
            renderClock(lcd, hour, minute, ClockBell::Hidden, 0, {}, {},
                        {ms, index % 2 != 0, CatScene(index)});
            break;
        case 5: {
            if (index > unsigned(ArcadeGame::Count)) return nullptr;
            const bool alternate = index == unsigned(ArcadeGame::Count);
            renderArcade(lcd, alternate ? ArcadeGame::Duel : ArcadeGame(index), ms, false, alternate, seed);
            break;
        }
        default: return nullptr;
    }

    // Both WebAssembly and ImageData store the red byte first in memory.
    for (int i = 0; i < count; ++i) {
        const uint16_t pixel = __builtin_bswap16(lcd[i]);
        const unsigned r = (pixel >> 11) * 255 / 31;
        const unsigned g = ((pixel >> 5) & 63) * 255 / 63;
        const unsigned b = (pixel & 31) * 255 / 31;
        rgba[i] = 0xFF000000 | (b << 16) | (g << 8) | r;
    }
    return rgba;
}
