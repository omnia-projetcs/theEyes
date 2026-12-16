#pragma once

#include <cstdint>
#include <ctime>

namespace WeeklyAlarm {
// The RTC holds UTC. Board::begin installs the Paris timezone for localtime_r.
// Keep the paused flag in the same NVS write. Old alarms have this bit clear.
constexpr int64_t pausedBit = int64_t{1} << 39;
constexpr int64_t pack(time_t deadline, unsigned days, bool paused = false) {
    return (paused ? pausedBit : 0) | (static_cast<int64_t>(days) << 32) | static_cast<uint32_t>(deadline);
}

constexpr unsigned dayMask(int64_t value) {
    return static_cast<unsigned>(value >> 32) & 127;
}

constexpr time_t deadline(int64_t value) {
    return static_cast<uint32_t>(value);
}

inline int minuteOfDay(time_t stamp) {
    std::tm local{};
    return localtime_r(&stamp, &local) ? local.tm_hour * 60 + local.tm_min : -1;
}

inline time_t next(time_t now, unsigned days, int minute) {
    std::tm local{};
    if (!now || !days || days > 127 || minute < 0 || minute >= 1440 || !localtime_r(&now, &local)) {
        return 0;
    }
    const time_t today = now - local.tm_hour * 3600 - local.tm_min * 60 - local.tm_sec;
    // Monday is bit zero. Allow a second week if the requested hour is skipped in March.
    for (int offset = 0; offset <= 14; ++offset) {
        const int weekday = (local.tm_wday + offset) % 7;
        if (!(days & (1u << ((weekday + 6) % 7)))) {
            continue;
        }
        // Check both possible UTC offsets in chronological order. In October
        // use only the first occurrence, even when rearming after it rang.
        for (int shift = -3600; shift <= 3600; shift += 3600) {
            const time_t candidate = today + offset * 86400 + minute * 60 + shift;
            std::tm wall{};
            if (localtime_r(&candidate, &wall) && wall.tm_wday == weekday
                && wall.tm_hour * 60 + wall.tm_min == minute) {
                if (candidate > now) {
                    return candidate;
                }
                break;
            }
        }
    }
    return 0;
}

inline time_t resume(time_t now, time_t saved, unsigned days) {
    if (!now || !saved) return 0;
    if (saved > now) return saved;
    // A missed one-shot can be rearmed at its next local time, still just once.
    return next(now, days ? days : 127, minuteOfDay(saved));
}
}
