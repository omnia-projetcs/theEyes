#include "Avatar.h"
#include "Board.h"
#include "DuelSprites.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
constexpr int size = Board::size;
constexpr int side = size / 2;
constexpr int rows = 15; // 30 physical rows per DMA transfer.
constexpr auto duel = Avatar::ArcadeGame::Duel;
static uint16_t full[size * size], compact[side * side], lcd[size * size];

void checkFrame(uint32_t ms, bool alternate) {
    // Different initial contents reveal any pixels left over from a previous scene.
    std::fill_n(full, size * size, 0xFFFF);
    std::fill_n(compact, side * side, 0);
    Avatar::renderArcade(full, duel, ms, false, alternate);
    Avatar::renderArcade(compact, duel, ms, true, alternate);
    for (int y = 0; y < side; y += rows)
        Board::expand2x(compact + y * side, lcd + 2 * y * size, rows);
    assert(std::equal(full, full + size * size, lcd));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const auto pixel = lcd[y * size + x];
            assert(pixel == compact[(y / 2) * side + x / 2]);
            if (!ms || ms >= Avatar::arcadeDurationMs) assert(pixel == 0);
        }
    }
}

void renderDuel(unsigned ms) {
    Avatar::renderArcade(compact, duel, ms % Avatar::arcadeDurationMs, true, ms >= Avatar::arcadeDurationMs);
}

void checkTeams() {
    // Follow the active portrait on each side, including the frame before
    // and after each tag. The other team stays on stage for another 3.6 s.
    for (int round = 0; round < 4; ++round) {
        for (int t : {900, 3500, 5999, 6000, 9599, 9600, 13199, 13200,
                      16799, 16800, 20399, 20400, 23999, 24000, 29030}) {
            renderDuel(round * 30000 + t);
            for (int team = 0; team < 2; ++team) {
                const int dir = (team ^ (round % 2)) ? 1 : -1;
                const int first = team ? 6000 : 9600;
                const int slot = (t >= first) + (t >= first + 7200) + (t >= first + 14400);
                for (int i = 0; i < 4; ++i) {
                    const int x = 90 + dir * (17 + i * 15);
                    const auto underline = compact[45 * side + x];
                    assert((underline != Board::lcdColor(0x10122C)) == (i == slot));
                }
            }
        }
    }
}

void checkLifeBars() {
    const auto empty = Board::lcdColor(0x68304C);
    for (int round = 0; round < 4; ++round) {
        auto check = [&](int t, int first, int second) {
            renderDuel(round * 30000 + t);
            for (int team = 0; team < 2; ++team) {
                const int x = (team ^ (round % 2)) ? 101 : 37;
                const auto bar = compact + 25 * side + x;
                assert(42 - std::count(bar, bar + 42, empty) == (team ? second : first));
            }
        };
        check(650, 42, 42);   // The opening jab was blocked.
        check(5999, 34, 32); // Both fighters dealt damage before the first tag.
        check(7580, 34, 32); // A jump avoids the sweep.
        check(12299, 28, 30);
        check(12300, 28, 28);
        check(12395, 28, 26);
        check(12490, 28, 22); // Third impact launches the opponent.
        check(29029, 8, 2);  // Both teams survive until the final special.
        check(29030, 0, 2);
    }
}

void checkSupers() {
    const auto unlit = Board::lcdColor(0x403853);
    for (int round = 0; round < 4; ++round) {
        for (int time : {12300, 15740, 26600, 29030}) {
            const int attacker = ((time == 15740 || time == 29030) ? 1 : 0) ^ (round % 2);
            const int x = attacker ? 101 : 24;
            for (int offset : {-400, 0, 175}) {
                renderDuel(round * 30000 + time + offset);
                for (int j = 0; j < 11; ++j)
                    assert((compact[48 * side + x + j * 5] == unlit) == (offset >= 0));
            }
        }
    }
}

void checkSprites() {
    using namespace DuelSprites;
    static_assert(HeroCount == 22);
    for (const auto &hero : characters) {
        auto checkPixels = [&](const char *pixels, int length) {
            assert(std::strlen(pixels) == size_t(length));
            int visible = 0;
            for (int i = 0; i < length; ++i) {
                if (pixels[i] == '.') continue;
                ++visible;
                assert(pixels[i] >= 'A' && pixels[i] - 'A' < hero.colorCount);
            }
            assert(visible > 0);
        };
        checkPixels(hero.face, 24 * 24);
        for (const auto &clip : hero.moves) {
            assert(clip.count >= 2);
            for (int i = 0; i < clip.count; ++i) {
                const auto &frame = clip.frames[i];
                assert(frame.pivot < frame.width && frame.tip < frame.height);
                checkPixels(frame.pixels, frame.width * frame.height);
            }
        }
    }
}

// Find the expected pose in a rendered scene, allowing for sparks
// and the other fighter to cover part of the silhouette.
void checkPose(unsigned ms, DuelSprites::Hero id, DuelSprites::Motion motion, int dir, int index = -1) {
    using namespace DuelSprites;
    renderDuel(ms);
    const auto &hero = DuelSprites::characters[id];
    const auto &clip = hero.moves[static_cast<int>(motion)];
    assert(index >= -1 && index < clip.count);
    const auto &pose = clip.frames[index < 0 ? clip.count - 1 : index];
    const int lift = id == Storm || id == Magneto ? 4 :
                     motion == Motion::Special && (id == Bison || id == Blanka) ? 15 : 0;
    for (int dy = 0; dy <= lift; ++dy) {
        for (int x = 0; x + pose.width <= side; ++x) {
            int visible = 0, match = 0;
            for (int v = 0; v < pose.height; ++v) {
                for (int u = 0; u < pose.width; ++u) {
                    const char code = pose.pixels[v * pose.width + u];
                    if (code == '.') continue;
                    const int col = x + (dir > 0 ? u : pose.width - 1 - u);
                    const int row = 129 - dy - pose.height + v;
                    ++visible;
                    match += compact[row * side + col] == Board::lcdColor(hero.palette[code - 'A']);
                }
            }
            if (match * 10 >= visible * 7) return;
        }
    }
    std::fprintf(stderr, "Missing pose at %u ms, hero %d, motion %d\n", ms, int(id), int(motion));
    assert(false && "Missing fighter pose");
}

void checkSpecials() {
    using namespace DuelSprites;
    constexpr int contacts[] = {2880, 4720, 8750, 12300, 15740, 19460, 26600, 29030};
    constexpr int directions[] = {1, -1, -1, 1, -1, 1, 1, -1};
    constexpr Hero order[][8] = {
        {SpiderMan, Ryu, Sagat, Storm, Bison, Wolverine, Hulk, Zangief},
        {Juggernaut, Hulk, Captain, IronMan, Cyclops, Cable, Magneto, Storm},
        {Ryu, Sentinel, Colossus, Dhalsim, Wolverine, Honda, Blanka, Captain},
        {Magneto, Captain, Spiral, Anakaris, Venom, Hulk, Wolverine, SpiderMan}
    };
    bool seen[HeroCount]{};
    for (int round = 0; round < 4; ++round) {
        for (int i = 0; i < 8; ++i) {
            const auto id = order[round][i];
            const int dir = directions[i] * (round % 2 ? -1 : 1);
            const int ms = round * 30000 + contacts[i];
            seen[id] = true;
            // Hold the release pose across impact, even on a tag or knockout.
            for (int offset : {-60, 0, 120}) checkPose(ms + offset, id, Motion::Special, dir);
        }
    }
    for (bool used : seen) assert(used);
}
}

int main() {
    using namespace DuelSprites;
    checkSprites();
    checkSpecials();
    checkPose(650, SpiderMan, Motion::Jab, 1);
    checkPose(1190, Ryu, Motion::Sweep, -1);
    checkPose(1760, SpiderMan, Motion::Cross, 1);
    checkPose(2970, Ryu, Motion::Hurt, -1);
    checkPose(4050, Ryu, Motion::Special, -1, 1);
    checkPose(5400, SpiderMan, Motion::High, 1);
    checkPose(6200, SpiderMan, Motion::Guard, 1);
    checkPose(9800, Storm, Motion::High, 1);
    checkPose(17000, Wolverine, Motion::Sweep, 1);
    checkPose(29790, Zangief, Motion::Win, -1);
    checkPose(46964, IronMan, Motion::Cross, -1);
    checkTeams();
    checkLifeBars();
    checkSupers();
    for (bool alternate : {false, true}) {
        for (uint32_t ms = 0; ms < Avatar::arcadeDurationMs; ms += 33) checkFrame(ms, alternate);
        for (uint32_t ms : {519u, 520u, 14999u, 15000u, 29999u, 30000u, 45000u, 59999u, 60000u, UINT32_MAX})
            checkFrame(ms, alternate);
    }

    // The preview and full-size microphone overlay need distinct frames within a 65 ms tick.
    Avatar::renderArcade(full, duel, 780);
    Avatar::renderArcade(lcd, duel, 813);
    assert(!std::equal(full, full + size * size, lcd));
}
