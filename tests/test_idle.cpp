#include "IdleAnimations.h"
#include "BootButton.h"
#include <cassert>
#include <cstring>
#include <initializer_list>

void checkButton() {
    using Event = BootButton::Event;
    BootButton button(true);
    assert(button.poll(true, 2400) == Event::None); // Already held at boot.
    assert(button.poll(false, 2600) == Event::None);
    assert(button.poll(false, 2630) == Event::None);
    assert(button.poll(true, 3000) == Event::None);
    assert(button.poll(false, 3010) == Event::None); // Bounce.
    assert(button.poll(true, 3020) == Event::None);
    assert(button.poll(true, 3050) == Event::None);
    assert(button.poll(false, 5019) == Event::None);
    assert(button.poll(false, 5049) == Event::Tap);
    assert(button.poll(true, 5300) == Event::None);
    assert(button.poll(true, 5330) == Event::None);
    assert(button.poll(true, 7300) == Event::Hold);
    assert(button.poll(true, 11000) == Event::None);
    assert(button.poll(false, 11100) == Event::None);
    assert(button.poll(false, 11140) == Event::None);
    const uint32_t start = UINT32_MAX - 900;
    assert(button.poll(true, start) == Event::None);
    assert(button.poll(true, start + 35) == Event::None);
    assert(button.poll(false, start + 2001) == Event::None);
    assert(button.poll(false, start + 2032) == Event::Hold);
}

void checkStandalone() {
    using namespace IdleAnimations;
    Standalone cycle;
    assert(!cycle.active());
    cycle.advance(false);
    assert(cycle.onClock() && cycle.animation(0).id == count);
    for (unsigned i = 0; i < static_cast<unsigned>(Avatar::State::Count); ++i) {
        cycle.advance(i == 0);
        assert(!cycle.onClock() && cycle.face() == static_cast<Avatar::State>(i));
        assert(cycle.animation(0).id == count);
    }
    for (unsigned i = 0; i < count; ++i) {
        cycle.advance(false);
        assert(cycle.animation(0).id == i);
        assert(cycle.animation(duration(i) - 1).id == i);
        assert(cycle.animation(duration(i)).id == count);
    }
    cycle.advance(false);
    assert(cycle.onClock() && cycle.animation(0).id == count);
    cycle = {};
    cycle.advance(true);
    assert(cycle.face() == Avatar::State::Idle);
}

void checkFractalRotation() {
    using namespace IdleAnimations;
    FractalRotation rotation;
    static int calls = 0;
    auto repeated = []() -> uint32_t { ++calls; return UINT32_MAX; };
    assert(rotation.select(UINT32_MAX, 0, repeated) == UINT32_MAX);
    assert(rotation.select(21, 22, repeated) == UINT32_MAX);
    assert(rotation.select(21, 22, repeated) == UINT32_MAX);
    assert(calls == 1 && rotation.plays == 1);
    const auto second = rotation.select(80, 0, repeated);
    assert(second % 3 != UINT32_MAX % 3);
    assert(rotation.select(60079, 59999, repeated) == second);
    assert(rotation.select(60080, 0, repeated) % 3 != second % 3);
    assert(calls == 3 && rotation.plays == 3);
}

int main() {
    checkButton();
    checkStandalone();
    checkFractalRotation();
    using namespace IdleAnimations;
    Settings s;
    constexpr unsigned flappy = static_cast<unsigned>(Avatar::ArcadeGame::Flappy);
    constexpr unsigned quest = static_cast<unsigned>(Avatar::ArcadeGame::Quest);
    static_assert(switchBit(flappy) == (1u << 17) && switchBit(cat) == (1u << 16));
    constexpr unsigned astres = static_cast<unsigned>(Avatar::ArcadeGame::Quest3D);
    constexpr unsigned fractal = static_cast<unsigned>(Avatar::ArcadeGame::Fractal);
    static_assert(switchBit(quest) == (1u << 18) && switchBit(astres) == (1u << 19));
    static_assert(switchBit(fractal) == (1u << 20) && games == 11);
    assert(!std::strcmp(name(fractal), "fractal") && duration(fractal) == 60000);
    assert(!std::strcmp(name(astres), "astres") && duration(astres) == 60000);
    assert(!std::strcmp(name(flappy), "flappy") && duration(flappy) == 60000);
    assert(!std::strcmp(name(quest), "quest") && duration(quest) == 60000);
    for (unsigned i = 0; i < count; ++i) {
        if (i < flappy || i >= games) assert(wireIndex(i) == (i < flappy ? i : i - 4));
        s.enabled = switchBit(i);
        for (unsigned j = 0; j < count; ++j) assert(s.includes(j) == (i == j));
    }
    s.enabled = all;
    assert(s.valid() && s.game(299999).id == count);
    for (unsigned i = 0; i < 2 * games; ++i) {
        const auto start = (i + 1) * 300000;
        assert(s.game(start).id == i % games);
        assert(s.game(start + 59999).elapsed == 59999);
        assert(s.game(start + 60000).id == count);
    }
    // A short delay works before the clock takes over. Disabled games take no slots.
    s.delay = 10;
    s.pause = 0;
    for (unsigned mask = 0; mask < (1u << games); ++mask) {
        s.enabled = all;
        for (unsigned i = 0; i < games; ++i)
            if (!(mask & (1u << i))) s.enabled &= ~switchBit(i);
        assert(s.game(9999).id == count);
        if (!mask) assert(s.game(10000).id == count);
        uint32_t start = 10000;
        for (unsigned i = 0; i < 2 * games; ++i) {
            if (mask & (1u << (i % games))) {
                assert(s.game(start).id == i % games);
                start += 60000;
            }
        }
    }
    s.enabled = 0;
    assert(s.valid() && s.game(UINT32_MAX).id == count);
    // Two back-to-back Duel runs select different teams. A redraw, a late
    // first frame, or crossing the millis() rollover must not swap them.
    DuelRotation rotation;
    s.enabled = 1u << static_cast<unsigned>(Avatar::ArcadeGame::Duel);
    for (uint32_t t : {10031u, 13100u, 69999u, 70000u, 70033u, 129999u, 130000u}) {
        const auto game = s.game(t);
        assert(rotation.select(t, game.elapsed) == (t >= 70000 && t < 130000));
    }
    assert(rotation.select(UINT32_MAX - 99, 0));
    assert(rotation.select(50, 150));
    assert(!rotation.select(70, 0));
    assert(duration(0) == 60000 && duration(games) == 5000 && duration(visitors) == 3000);
    assert(duration(cat) == 18000 && s.catFrame(8000).elapsedMs == Avatar::catDurationMs);
    s.enabled = switchBit(cat);
    assert(s.game(10000).id == count);
    assert(s.catFrame(7999).elapsedMs == Avatar::catDurationMs);
    assert(s.catFrame(8000).elapsedMs == 0 && !s.catFrame(8000).mirrored);
    assert(s.catFrame(25999).elapsedMs == 17999);
    assert(s.catFrame(26000).elapsedMs == Avatar::catDurationMs);
    assert(s.catFrame(68000).elapsedMs == 0 && s.catFrame(68000).mirrored);
    constexpr unsigned scenes = static_cast<unsigned>(Avatar::CatScene::Count);
    for (unsigned previous = 0; previous <= scenes; ++previous) {
        unsigned seen = 0;
        for (unsigned seed = 0; seed < scenes; ++seed) {
            const auto chosen = static_cast<unsigned>(nextCatScene(Avatar::CatScene(previous), seed));
            assert(chosen < scenes && chosen != previous);
            seen |= 1u << chosen;
        }
        assert(seen == (((1u << scenes) - 1) & ~(1u << previous)));
    }
    s.catInterval = 30;
    assert(s.valid() && s.catFrame(38000).mirrored && !s.catFrame(68000).mirrored);
    s.catInterval = 29;
    assert(!s.valid());
    s.catInterval = 3601;
    assert(!s.valid());
    s.catInterval = 60;
    s.enabled = all + 1;
    assert(!s.valid());
    s = {};
    s.delay = 9;
    assert(!s.valid());
    s.delay = 3600;
    s.pause = 3601;
    assert(!s.valid());
    s.pause = 3600;
    assert(s.valid() && s.game(3600000).id == 0 && s.game(7260000).id == 1);
    s.season = 0;
    assert(!s.valid());
    s.season = 10;
    s.visitor = 0;
    assert(!s.valid());
}
