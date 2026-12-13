#include "Avatar.h"
#include "Board.h"
#include <algorithm>
#include <cassert>

int main() {
    constexpr int size = Board::size;
    static uint16_t clock[size * size], frame[size * size];
    using Bell = Avatar::ClockBell;
    using Scene = Avatar::CatScene;
    constexpr unsigned count = static_cast<unsigned>(Scene::Count);
    uint32_t hashes[count] = {};
    for (auto bell : {Bell::Hidden, Bell::Pending, Bell::Ringing}) {
        Avatar::renderClock(clock, 12, 34, bell);
        for (unsigned i = 0; i < count; ++i) {
            for (unsigned ms = 0; ms <= Avatar::catDurationMs + 65; ms += 65) {
                for (bool mirrored : {false, true}) {
                    Avatar::renderClock(frame, 12, 34, bell, 0, {}, {}, {ms, mirrored, Scene(i)});
                    // Keep the microphone indicator, digits and alarm clear.
                    assert(std::equal(frame, frame + 55 * size, clock));
                    assert(std::equal(frame + 135 * size, frame + size * size, clock + 135 * size));
                    const bool changed = !std::equal(frame, frame + size * size, clock);
                    if (bell == Bell::Ringing || ms >= Avatar::catDurationMs) assert(!changed);
                    else if (ms > 1000 && ms < 17000) assert(changed);
                    if (bell == Bell::Hidden && ms >= 5150 && ms < 12500)
                        for (int p = 55 * size; p < 135 * size; ++p) hashes[i] = hashes[i] * 31 + frame[p];
                }
            }
        }
    }
    for (unsigned i = 0; i < count; ++i)
        assert(std::find(hashes, hashes + i, hashes[i]) == hashes + i);
}
