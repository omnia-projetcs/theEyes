#include "WeeklyAlarm.h"
#include <cassert>
#include <cstdlib>

int main() {
    using namespace WeeklyAlarm;
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    constexpr time_t sunday = 1797195600; // 13 Dec 2026 22:00 in Paris
    static_assert(pack(sunday, 0) == sunday);
    static_assert(dayMask(pack(sunday, 85)) == 85);
    static_assert(deadline(pack(sunday, 85)) == sunday);
    static_assert((pack(sunday, 127) & pausedBit) == 0);
    constexpr auto paused = pack(sunday, 85, true);
    static_assert((paused & pausedBit) && deadline(paused) == sunday && dayMask(paused) == 85);
    assert(resume(0, sunday, 127) == 0 && resume(sunday, 0, 0) == 0);
    assert(resume(sunday - 120, sunday, 0) == sunday);
    assert(resume(sunday + 1, sunday, 0) == sunday + 86400);
    assert(resume(sunday, sunday, 64) == sunday + 7 * 86400);
    assert(next(sunday, 0, 0) == 0 && next(sunday, 128, 300) == 0);
    assert(next(sunday, 1, 1440) == 0 && next(0, 1, 0) == 0);
    assert(next(sunday, 64, 22 * 60) == sunday + 7 * 86400);
    assert(next(sunday, 31, 450) == sunday + 9 * 3600 + 1800);
    assert(next(sunday, 96, 450) == sunday + 5 * 86400 + 9 * 3600 + 1800);
    assert(next(sunday, 127, 22 * 60 + 1) == sunday + 60);
    assert(next(sunday, 1, 0) == sunday + 7200);
    assert(next(sunday + 3 * 86400, 5, 600) == sunday + 7 * 86400 + 12 * 3600);
    // Paris jumps from 01:59 to 03:00 in March, and repeats 02:00 in October.
    constexpr time_t march = 1806192000; // 28 March 2027, 00:00 UTC
    constexpr time_t october = 1824940800; // 31 October 2027, 00:00 UTC
    assert(next(march, 64, 150) == march + 7 * 86400 + 1800);
    assert(next(march, 127, 150) == march + 86400 + 1800);
    assert(next(march, 127, 210) == march + 5400);
    const auto first = next(october - 7200, 64, 150);
    assert(first == october + 1800);
    assert(next(first, 64, 150) == october + 7 * 86400 + 5400);
    assert(resume(first, first, 64) == october + 7 * 86400 + 5400);
    assert(minuteOfDay(first) == 150);
}
