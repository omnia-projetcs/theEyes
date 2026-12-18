#include "ArcadeFlight.h"
#include "Avatar.h"
#include "Board.h"
#include "QuestMotion.h"

#include <algorithm>
#include <cassert>
#include <iterator>

namespace {
using Game = Avatar::ArcadeGame;
constexpr int size = Board::size;
uint16_t pixels[size * size];

void checkFlight() {
    using namespace ArcadeFlight;
    bool incoming = false, outgoing = false, upgraded = false, escaped = false, damaged = false;
    bool twinVolley = false, tripleVolley = false, bossPickup = false;
    int score = 0, losses = 0, repairs = 0, pickups = 0;
    Round previous{};
    for (int ms = 0; ms < int(Avatar::arcadeDurationMs); ms += tickMs) {
        const auto &r = advance(ms);
        assert(r.ms == ms && r.player.hp >= 0 && r.player.hp <= armor);
        int volley = 0;
        for (unsigned j = 0; j < std::size(r.shots); ++j) {
            const auto &s = r.shots[j], &old = previous.shots[j];
            if (!s.damage) continue;
            if (old.damage) {
                assert(s.hostile == old.hostile && s.pos.x == old.pos.x);
                assert(s.hostile ? s.pos.y > old.pos.y : s.pos.y < old.pos.y);
                incoming |= s.hostile;
                outgoing |= !s.hostile;
            } else if (s.hostile) {
                ++volley;
            } else {
                assert(s.damage == (ms < r.poweredUntil ? 2 : 1));
                upgraded |= s.damage > 1;
            }
        }
        for (unsigned j = 0; j < std::size(r.enemies); ++j) {
            const auto &e = r.enemies[j];
            if (e.destroyedAt == ms) {
                assert(!e.hp && e.hitAt == ms);
                score += e.heavy ? 500 : 100;
            } else if (!e.hp && previous.enemies[j].hp) escaped = true;
            if (e.hp && e.hitAt == ms) damaged = true;
        }
        const auto &boss = r.boss;
        if (ms < bossStartMs) {
            assert(!boss.hp);
        } else {
            for (const auto &e : r.enemies) assert(!e.hp);
            if (ms == bossStartMs) assert(boss.hp == bossHp);
            else assert(boss.hp <= previous.boss.hp);
            if (boss.hp < previous.boss.hp) assert(boss.hitAt == ms);
            if (boss.hp > bossHp / 2) {
                assert(volley <= 2);
                twinVolley |= volley == 2;
            } else {
                tripleVolley |= volley == 3;
                bossPickup |= r.pickupAt == ms;
            }
            if (boss.destroyedAt == ms) {
                assert(!boss.hp && boss.hitAt == ms && previous.boss.hp > 0);
                assert(ms + 1200 < int(Avatar::arcadeDurationMs)); // Leave time for the blast and score.
                score += bossPoints;
            }
        }
        assert(r.score == score);
        if (r.player.hp < previous.player.hp) {
            assert(r.player.hitAt == ms);
            ++losses;
        }
        if (r.pickupAt == ms) {
            assert(previous.falling && !r.falling && r.poweredUntil == ms + boostMs);
            ++pickups;
            if (r.player.hp > previous.player.hp) ++repairs;
        }
        previous = r;
    }
    assert(incoming && outgoing && upgraded && escaped && damaged);
    assert(losses && repairs && pickups > 1 && score > 0);
    assert(twinVolley && tripleVolley && bossPickup);
    assert(previous.boss.destroyedAt > bossStartMs && !previous.boss.hp && previous.player.hp);
    // A restart followed by a single late frame produces the same outcome.
    assert(advance(0).score == 0);
    const auto &late = advance(Avatar::arcadeDurationMs - 1);
    assert(late.ms == previous.ms && late.score == score && late.player.hp == previous.player.hp);
    assert(late.boss.destroyedAt == previous.boss.destroyedAt);
    assert(late.poweredUntil == previous.poweredUntil);
}

bool contains(int left, int top, int right, int bottom, uint32_t color) {
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x)
            if (pixels[2 * y * size + 2 * x] == Board::lcdColor(color)) return true;
    return false;
}

void checkFlappy() {
    auto show = [](int ms) { Avatar::renderArcade(pixels, Game::Flappy, ms); };
    auto pixel = [](int x, int y) { return pixels[2 * (y * size + x)]; };
    // The full-size microphone path and the LCD's compact path must agree.
    static uint16_t compact[size * size / 4], expanded[size * size];
    for (unsigned ms = 0; ms < Avatar::arcadeDurationMs; ms += 33) {
        show(ms);
        std::fill(std::begin(compact), std::end(compact), 0xFFFF);
        Avatar::renderArcade(compact, Game::Flappy, ms, true);
        Board::expand2x(compact, expanded, size / 2);
        assert(std::equal(std::begin(pixels), std::end(pixels), expanded));
    }
    for (int gate = 1; gate <= 36; ++gate) {
        const int time = gate * 1600;
        // Locate the star before the bird reaches it, then check both gate caps.
        show(time - 800);
        int center = 0;
        for (int y = 55; y <= 125; ++y)
            if (pixel(110, y) == Board::lcdColor(0xFFF9E6)
                && pixel(104, y) == Board::lcdColor(0xFFCE55)) center = y;
        assert(center);
        show(time);
        assert(contains(52, center - 10, 65, center + 4, 0xFF5260));
        assert(contains(59, center - 45, 62, center - 30, 0x78FDE5));
        assert(contains(59, center + 30, 62, center + 45, 0x78FDE5));
        // The score changes on the crossing, even if intermediate frames were skipped.
        uint16_t score[5 * 7];
        for (int i = 0; i < 35; ++i) score[i] = pixel(91 + i % 7 * 2, 10 + i / 7 * 2);
        show(time - 1);
        bool changed = false;
        for (int i = 0; i < 35; ++i) changed |= score[i] != pixel(91 + i % 7 * 2, 10 + i / 7 * 2);
        assert(changed);
    }
    show(59300);
    assert(!contains(40, 35, 80, 145, 0xFF5260));
    assert(contains(110, 40, 140, 110, 0xFF5260));
}

void checkQuest() {
    auto show = [](int ms) { Avatar::renderArcade(pixels, Game::Quest, ms); };
    auto pixel = [](int x, int y) { return pixels[2 * (y * size + x)]; };
    // The upper diamonds advance once per encounter.
    for (int wave = 0; wave < 4; ++wave) {
        show(9000 * wave + 1500);
        for (int i = 0; i < 5; ++i)
            assert(pixel(64 + i * 13, 14) == Board::lcdColor(i <= wave ? 0xFFCE55 : 0x66527F));
    }
    // Boss HP cannot drop on a missed frame or a block. All three seals
    // must light up before the finishing blow takes the remaining HP.
    int last = 73, hits = 0;
    for (int ms = 37500; ms < 55600; ms += 33) {
        show(ms);
        int hp = 0;
        for (int x = 54; x < 126; ++x) hp += pixel(x, 16) == Board::lcdColor(0xC91439);
        assert(hp > 0 && hp <= last);
        if (hp < last && last < 73) ++hits;
        last = hp;
    }
    assert(hits == 8);
    show(51900);
    assert(pixel(70, 159) == Board::lcdColor(0x46FF9E));
    assert(pixel(90, 159) == Board::lcdColor(0x68E6FF));
    assert(pixel(110, 159) == Board::lcdColor(0xFF9737));
    show(55600);
    assert(!contains(54, 15, 126, 18, 0xC91439));
    assert(contains(101, 63, 133, 86, 0xFFF9E6));
    show(56180); // The white core has vanished, leaving only the gold rim.
    assert(pixel(121, 71) == Board::lcdColor(0xFFCE55));
    show(58700);
    assert(contains(83, 35, 97, 52, 0xFFF9E6));
    assert(!contains(54, 15, 126, 18, 0x5E2342));
}

void checkChoreography() {
    using namespace QuestMotion;
    // Ground contact stays fixed while the other heel clears the ground.
    for (float distance : {-.22f, 0.f, .22f}) {
        const Step planted(distance,1), passing(distance,-1);
        assert(planted.lift == 0 && std::abs(planted.x + distance) < .0001f);
        assert(passing.lift > 0);
    }
    const Bow draw(-Bow::flight,0,0), released(105-Bow::flight,0,0);
    assert(draw.nock == 1 && draw.pull == 1 && draw.string > .6f);
    assert(released.nock == 0 && released.pull == 0 && released.string < .3f);
    assert(released.release > .95f && released.arm == 1);
    const Spellcast gather(-Spellcast::flight-264), cast(-Spellcast::flight);
    assert(gather.gather == 1 && gather.propel == 0);
    assert(cast.propel == 1 && cast.hover > .9f);
    assert(stagger(-5)==0 && stagger(0)==0 && stagger(130)==1 && stagger(750)==0);

    unsigned styles = 0;
    for (int ms : {4410,7430,14240,25390,31520,34570,40250,45300,49300,55600}) {
        const Sword ready{Fight(ms-316)}, hit{Fight(ms)}, recover{Fight(ms+340)};
        assert(ready.wind > .9f && ready.swing == 0);
        assert(hit.swing == 1 && hit.advance == 1 && hit.height > 0);
        assert(Sword{Fight(ms+64)}.swing == 1);
        assert(recover.follow > .8f && recover.height == 0 && recover.land == 1);
        styles |= 1u << hit.style;
    }
    assert(styles == 15);
}


void checkQuest3D() {
    using namespace QuestRenderer;
    // A nearer triangle wins regardless of draw order. A camera orbit swaps depth.
    const Lens side({0,0,0}, 0, 0, 5, 64, 64, 0, 0);
    uint16_t color[64 * 64]{}, depth[64 * 64]{};
    View view{color, depth, 64, 64, side, 256, 0};
    for (int angle : {0, 1}) {
        view.cam = Lens({0,0,0}, angle * tau / 2, 0, 5, 64, 64, 0, 0);
        std::fill_n(depth, 64 * 64, 0);
        for (int d : {1, -1, 1})
            view.face({-1,-1,float(d)}, {0,1,float(d)}, {1,-1,float(d)}, d > 0 ? 0xFFA935 : 0x54EDFF);
        assert(color[32 * 64 + 32] == Board::lcdColor(angle ? 0x54EDFF : 0xFFA935));
    }
    auto show = [](int ms) { Avatar::renderArcade(pixels, Game::Quest3D, ms); };
    for (int ms : {840, 12220, 24000, 30000, 38000, 52400, 58800}) {
        show(ms);
        assert(pixels[size * size / 2 + size / 2]);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                assert(pixels[y * size + x] == pixels[(y & ~1) * size + (x & ~1)]);
    }
    // Check the distinct portraits and gold armour trim at LCD resolution.
    show(630);
    assert(contains(30, 45, 80, 85, 0xD2F3F4));
    assert(contains(30, 45, 80, 85, 0xF6AF78));
    assert(contains(98, 50, 163, 106, 0xFFD476));
    show(18540);
    assert(contains(71, 82, 115, 129, 0xDBDFFF));
    show(36500);
    assert(contains(60, 12, 97, 42, 0xFFD476));
    show(12220);
    assert(contains(31, 40, 125, 118, 0x74FF98)); // Arrow between the two goblins.
    show(37700);
    assert(contains(24, 16, 160, 153, 0xFF552C)); // Demon heart and eyes.
    show(55600);
    assert(std::all_of(std::begin(pixels), std::end(pixels), [](uint16_t p) {
        return (__builtin_bswap16(p) >> 11) >= 28;
    }));
    show(59300);
    assert(contains(20, 22, 158, 95, 0xFFF9BD)); // Sparks after the flash.
    assert(!contains(24, 16, 160, 153, 0xFF552C));
}

void checkSummit() {
    auto show = [](int ms) { Avatar::renderArcade(pixels, Game::Summit, ms); };
    // These are foreground features, independent of the sky gradient.
    constexpr uint32_t landmarks[] = {0x40CB75, 0x22624D, 0xAC1740, 0xD12AC4, 0xB9FDFF, 0xE42C60};
    for (int i = 0; i < 6; ++i) {
        show(i * 10000 + 700);
        assert(contains(15, 70, 165, 165, landmarks[i]));
    }
    show(1000);
    assert(contains(60, 96, 78, 114, 0x933ACF)); // Stomp the bat.
    show(1250);
    assert(contains(52, 124, 72, 143, 0x933ACF)); // It falls as the fox rebounds.
    assert(contains(60, 48, 77, 70, 0xFF9B38));
    show(3500);
    assert(contains(80, 78, 110, 100, 0xF03B4B));
    show(3750);
    assert(!contains(80, 78, 110, 100, 0xF03B4B)); // Crab knocked off the platform.
    show(5000);
    assert(contains(58, 84, 78, 103, 0x394467)); // Spikes pass below the fox.
    assert(contains(60, 33, 77, 58, 0xFF9B38));

    // The cart clears a broken rail, then the fox climbs in both directions.
    show(10700);
    assert(contains(55, 100, 82, 115, 0x5280A0));
    show(11700);
    assert(contains(55, 68, 82, 80, 0x5280A0));
    assert(contains(48, 110, 82, 154, 0x394467));
    show(21100);
    assert(contains(120, 76, 142, 100, 0xFF9B38));
    show(21875);
    assert(contains(80, 36, 110, 60, 0xFF9B38));
    assert(contains(80, 100, 110, 130, 0x933ACF));
    show(22400);
    assert(contains(50, 80, 70, 100, 0xFF9B38));

    // Swim below the first urchin and above the next, then jump on the board.
    show(30700);
    assert(contains(60, 95, 78, 125, 0xFF9B38));
    assert(contains(50, 46, 90, 75, 0x394467));
    show(32310);
    assert(contains(60, 45, 78, 70, 0xFF9B38));
    assert(contains(50, 110, 90, 144, 0x394467));
    show(40700);
    assert(contains(55, 123, 80, 136, 0xF52D65));
    show(41320);
    assert(contains(55, 70, 80, 82, 0xF52D65));
}

void checkDragon() {
    auto show = [](int ms) { Avatar::renderArcade(pixels, Game::Summit, ms); };
    auto gauge = [](int hp) {
        for (int i = 0; i < 3; ++i)
            assert(contains(57 + i * 23, 33, 78 + i * 23, 37, 0xFA224A) == (i < hp));
    };
    show(51580);
    assert(contains(88, 83, 135, 125, 0xDC2351));
    assert(contains(54, 108, 75, 129, 0xBD1641)); // First fireball under the jump.
    for (int i = 0; i < 3; ++i) {
        const int impact = 52450 + i * 2600;
        show(impact - 1);
        gauge(3 - i);
        assert(contains(101, 55, 117, 72, 0xFF9B38));
        assert(contains(102, 80, 112, 91, 0x13AAAD));
        show(impact);
        gauge(2 - i);
        assert(contains(100, 73, 116, 88, 0x78FDE5));
    }
    show(57100);
    assert(contains(105, 85, 140, 123, 0xFF4A24)); // Final phase, three flames.
    for (int x : {26, 56, 80}) assert(contains(x - 6, 96, x + 7, 138, 0xBD1641));
    assert(!contains(101, 17, 102, 18, 0xFFCE55)); // 01190 before victory.
    show(59100);
    gauge(0);
    assert(!contains(100, 80, 150, 135, 0xFF4A24));
    assert(contains(101, 17, 102, 18, 0xFFCE55)); // 03190 with the bonus.
    assert(contains(87, 88, 93, 95, 0xE42C60)); // Crown on the fox.
}

void checkFractal() {
    constexpr int area = size * size / 4;
    static uint16_t compact[size * size];
    static_assert(Avatar::compactArcade(Game::Fractal));
    for (uint32_t seed : {0u, 1u, 2u, 0xabcdef01u, UINT32_MAX}) {
        for (int t : {2300, 22300, 42300}) {
            std::fill(std::begin(compact), std::end(compact), 0xABCD);
            Avatar::renderArcade(compact, Game::Fractal, t, true, false, seed);
            assert(std::all_of(compact + area, std::end(compact), [](uint16_t p) { return p == 0xABCD; }));
            assert(std::equal(compact, compact + area / 2, std::make_reverse_iterator(compact + area)));
            assert(std::count(compact, compact + area, 0) < area / 2);
            Board::expand2x(compact, compact, size / 2);
            Avatar::renderArcade(pixels, Game::Fractal, t + 130, false, false, seed);
            assert(!std::equal(std::begin(pixels), std::end(pixels), compact));
            Avatar::renderArcade(pixels, Game::Fractal, t, false, false, seed ^ 1u);
            assert(!std::equal(std::begin(pixels), std::end(pixels), compact));
            Avatar::renderArcade(pixels, Game::Fractal, t, false, false, seed);
            assert(std::equal(std::begin(pixels), std::end(pixels), compact));
        }
    }
}

void checkRedraws(Game game) {
    static uint16_t replay[size * size];
    for (uint32_t t : {0u, 520u, 1575u, 4631u, 9999u, 30000u, 49999u, 50000u, 52800u,
                       56300u, 57650u, 58400u, 59999u, 60000u, UINT32_MAX}) {
        Avatar::renderArcade(pixels, game, t);
        Avatar::renderArcade(replay, game, 0);
        Avatar::renderArcade(replay, game, t);
        assert(std::equal(std::begin(pixels), std::end(pixels), replay));
        if (!t || t >= Avatar::arcadeDurationMs)
            assert(std::all_of(std::begin(pixels), std::end(pixels), [](uint16_t v) { return !v; }));
    }
}
}

int main() {
    checkFlight();
    checkFlappy();
    checkQuest();
    checkChoreography();
    checkQuest3D();
    checkFractal();
    checkSummit();
    checkDragon();
    checkRedraws(Game::Flight);
    checkRedraws(Game::Summit);
    checkRedraws(Game::Flappy);
    checkRedraws(Game::Quest);
    checkRedraws(Game::Quest3D);
    checkRedraws(Game::Fractal);
}
