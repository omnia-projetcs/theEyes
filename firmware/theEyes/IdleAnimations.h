#pragma once

#include "Avatar.h"

namespace IdleAnimations {
// Bit order on the wire matches the games, seasons and visitors in Avatar.h.
constexpr const char *names[] = {
    "space", "maze", "snake", "duel", "flight", "tower", "summit",
    "snow", "rain", "sun", "leaves", "santa", "elf", "swallows", "squirrel", "reaper", "cat"
};
constexpr unsigned games = static_cast<unsigned>(Avatar::ArcadeGame::Count);
constexpr unsigned visitors = games + static_cast<unsigned>(Avatar::Season::Autumn);
constexpr unsigned count = sizeof(names) / sizeof(*names);
constexpr unsigned cat = visitors + static_cast<unsigned>(Avatar::ClockVisitor::Reaper);
static_assert(count == cat + 1);
constexpr unsigned all = (1u << count) - 1;

// Choose once per visit, excluding the previous scene even for manual previews.
constexpr Avatar::CatScene nextCatScene(Avatar::CatScene previous, uint32_t random) {
    constexpr unsigned scenes = static_cast<unsigned>(Avatar::CatScene::Count);
    const unsigned last = static_cast<unsigned>(previous);
    return static_cast<Avatar::CatScene>(last == scenes ? random % scenes
        : (last + 1 + random % (scenes - 1)) % scenes);
}

constexpr uint32_t duration(unsigned id) {
    return id == cat ? Avatar::catDurationMs : id < games ? Avatar::arcadeDurationMs
         : id < visitors ? Avatar::seasonDurationMs : Avatar::visitorDurationMs;
}

struct Frame {
    unsigned id = count;
    uint32_t elapsed = 0;
};

// Manual BOOT sequence, independent of the switches for automatic playback.
struct Standalone {
    static constexpr unsigned faces = static_cast<unsigned>(Avatar::State::Count);
    static constexpr unsigned end = 1 + faces + count;
    unsigned position = end;

    bool active() const { return position != end; }
    bool onClock() const { return position == 0 || (active() && position > faces); }
    Avatar::State face() const {
        if (!active()) return Avatar::State::Idle;
        return onClock() ? Avatar::State::Sleep : static_cast<Avatar::State>(position - 1);
    }
    void advance(bool clockVisible) {
        if (!active()) position = clockVisible ? 1 : 0;
        else position = (position + 1) % end;
    }
    Frame animation(uint32_t elapsed) const {
        if (!active() || position <= faces) return {};
        const unsigned id = position - faces - 1;
        return elapsed < duration(id) ? Frame{id, elapsed} : Frame{};
    }
};

// Use the playback start, independent of redraws, sleep and the microphone.
// This also catches consecutive automatic games with no pause between them.
struct DuelRotation {
    uint32_t started = UINT32_MAX;
    bool alternate = true;

    bool select(uint32_t now, uint32_t elapsed) {
        if (now - elapsed != started) {
            started = now - elapsed;
            alternate = !alternate;
        }
        return alternate;
    }
};

struct Settings {
    unsigned enabled = all;
    unsigned delay = 300, pause = 240, season = 180, visitor = 30, catInterval = 60; // seconds

    bool valid() const {
        return enabled <= all && delay >= 10 && delay <= 3600 && pause <= 3600
            && season >= 10 && season <= 3600 && visitor >= 5 && visitor <= 3600
            && catInterval >= 30 && catInterval <= 3600;
    }

    bool includes(unsigned id) const {
        return id < count && (enabled & (1u << id));
    }

    Avatar::CatFrame catFrame(uint32_t visibleMs) const {
        // Start between the usual seasonal visits, only after the clock settles.
        if (!includes(cat) || visibleMs < 8000) return {};
        const uint32_t age = visibleMs - 8000, period = catInterval * 1000;
        if (age % period >= Avatar::catDurationMs) return {};
        return {age % period, (age / period) % 2 != 0};
    }

    Frame game(uint32_t inactive) const {
        if (inactive < delay * 1000) return {};
        const uint32_t period = Avatar::arcadeDurationMs + pause * 1000;
        const uint32_t age = inactive - delay * 1000;
        if (age % period >= Avatar::arcadeDurationMs) return {};
        unsigned size = 0;
        for (unsigned i = 0; i < games; ++i) size += includes(i);
        if (!size) return {};
        unsigned index = (age / period) % size;
        for (unsigned i = 0; i < games; ++i) {
            if (!includes(i)) continue;
            if (!index) return {i, age % period};
            --index;
        }
        return {};
    }
};
}
