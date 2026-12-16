#pragma once

#include <stdint.h>

// Wait for release before reporting a tap. A hold fires once, even if the
// button stays down or the display loop skips the exact two-second mark.
class BootButton {
public:
    enum class Event { None, Tap, Hold };

    explicit BootButton(bool down = false) : raw(down), stable(down) {}

    Event poll(bool down, uint32_t now) {
        if (down != raw) {
            raw = down;
            changedAt = now;
        }
        if (raw != stable && now - changedAt >= 30) {
            stable = raw;
            if (stable) {
                armed = true;
                pressedAt = changedAt;
            } else if (armed) {
                armed = false;
                return changedAt - pressedAt >= holdMs ? Event::Hold : Event::Tap;
            }
        }
        if (armed && raw && now - pressedAt >= holdMs) {
            armed = false;
            return Event::Hold;
        }
        return Event::None;
    }

private:
    static constexpr uint32_t holdMs = 2000;
    bool raw, stable, armed = false;
    uint32_t changedAt = 0, pressedAt = 0;
};
