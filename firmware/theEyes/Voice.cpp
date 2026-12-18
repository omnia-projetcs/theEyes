#include "Voice.h"

#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "esp_heap_caps.h"
#include "mbedtls/base64.h"
#include "Audio.h"
#include "Board.h"
#include "ImaAdpcm.h"
#include "WeeklyAlarm.h"

namespace {
enum class Phase { Demo, Ready, Recording, Waiting, Receiving, Playing, Music, Ringing };
enum class Packet { Accepted, Retry, Busy };
constexpr size_t maxPlayback = Audio::rate * 22;
constexpr size_t maxRecording = Audio::rate * 10;
constexpr uint32_t speechStartTimeout = 4500;
constexpr uint32_t speechEndSilence = 950;
constexpr size_t packetBytes = 512;
constexpr uint32_t pcMicLeaseMs = 1800;
constexpr time_t alarmLateLimit = 120;
constexpr time_t maxAlarmAhead = 48 * 60 * 60;
constexpr uint32_t alarmDuration = 45000;
constexpr uint32_t alarmTonePeriod = 1500;
constexpr size_t alarmToneFrames = Audio::rate * 520 / 1000;

Phase phase = Phase::Demo;
Preferences alarmStorage;
bool alarmStorageReady = false;
time_t alarmAt = 0;
unsigned alarmDays = 0;
bool alarmPaused = false;
bool resumeVoice = false;
uint32_t nextAlarmTone = 0;
int16_t alarmTone[alarmToneFrames] = {};
int16_t *audio = nullptr;
size_t sampleCount = 0;
size_t transferredBytes = 0;
uint32_t started = 0;
uint32_t lastActivity = 0;
uint32_t lastSpeech = 0;
size_t speechFrames = 0;
size_t lastMusicPacketBytes = 0;
uint16_t lastMusicPacketCheck = 0;
bool musicUsesAdpcm = false;
bool liveMusic = false;
bool speechStream = false;
bool speechStarted = false;
bool meeting = false;
bool notificationPlayback = false;
bool heardSpeech = false;
bool retryCapture = false;
float roomNoise = 28;
bool pcMicRequested = false;
bool pcMicStreaming = false;
uint32_t pcMicRenewed = 0;
int16_t pcMicBlock[Audio::blockFrames];
size_t pcMicFrames = 0;

void enter(Phase next, uint32_t now) {
    phase = next;
    started = lastActivity = now;
    if (next != Phase::Receiving && next != Phase::Playing) {
        notificationPlayback = false;
    }
}

void ready(uint32_t now) {
    Audio::stopPlayback();
    enter(Phase::Ready, now);
}

bool saveAlarm(time_t timestamp, unsigned days = 0, bool paused = false) {
    if (alarmAt != timestamp || alarmDays != days || alarmPaused != paused) {
        const int64_t value = WeeklyAlarm::pack(timestamp, days, paused);
        if (!alarmStorageReady || alarmStorage.putLong64("deadline", value) != sizeof(value)) {
            return false;
        }
        alarmAt = timestamp;
        alarmDays = days;
        alarmPaused = paused;
    }
    return true;
}

void startAlarm(uint32_t now) {
    resumeVoice = phase != Phase::Demo;
    Audio::stopPlayback();
    if (!Audio::begin()) {
        Serial.println("ALARM error audio-init");
    }
    constexpr size_t noteFrames = Audio::rate * 180 / 1000;
    constexpr size_t attackFrames = Audio::rate / 100;
    constexpr size_t secondNote = Audio::rate * 240 / 1000;
    for (size_t sample = 0; sample < noteFrames; ++sample) {
        const float envelope = static_cast<float>(std::min({sample, noteFrames - 1 - sample, attackFrames})) / attackFrames;
        const float angle = 6.2831853f * static_cast<float>(sample) / Audio::rate;
        alarmTone[sample] = static_cast<int16_t>(12500 * envelope * std::sin(760 * angle));
        alarmTone[secondNote + sample] = static_cast<int16_t>(12500 * envelope * std::sin(1010 * angle));
    }
    nextAlarmTone = 0;
    enter(Phase::Ringing, now);
    Serial.println("ALARM ringing");
}

void stopAlarm(uint32_t now) {
    Audio::stopPlayback();
    enter(resumeVoice ? Phase::Ready : Phase::Demo, now);
    Serial.println("ALARM stopped");
}

bool alarmCommand(const char *request) {
    if (std::strcmp(request, "status") == 0) {
        const char *status = "quiet";
        if (phase == Phase::Ringing) {
            status = Audio::playback() == Audio::Playback::Playing ? "sounding" : "ringing";
        }
        if (alarmPaused) {
            Serial.println("ALARM status 0 quiet");
        } else if (alarmDays) {
            Serial.printf("ALARM status %lld %s repeat %u\n", static_cast<long long>(alarmAt), status, alarmDays);
        } else {
            Serial.printf("ALARM status %lld %s\n", static_cast<long long>(alarmAt), status);
        }
    } else if (std::strncmp(request, "repeat ", 7) == 0 || std::strncmp(request, "next ", 5) == 0) {
        const bool preview = request[0] == 'n';
        char *end = nullptr;
        const long days = std::strtol(request + (preview ? 5 : 7), &end, 10);
        if (days < 1 || days > 127 || *end != ' ') {
            Serial.println("VOICE error alarm-days");
            return true;
        }
        const char *start = end + 1;
        const long minute = std::strtol(start, &end, 10);
        const time_t next = WeeklyAlarm::next(Board::clockTimestamp(), days, minute);
        if (start == end || *end || !next) {
            Serial.println("VOICE error alarm-time");
        } else if (preview) {
            Serial.printf("ALARM next %lld\n", static_cast<long long>(next));
        } else if (!saveAlarm(next, days)) {
            Serial.println("VOICE error alarm-storage");
        } else {
            Serial.printf("ALARM repeat %u %lld\n", alarmDays, static_cast<long long>(alarmAt));
        }
    } else if (std::strcmp(request, "cancel") == 0) {
        if (!saveAlarm(0)) {
            Serial.println("VOICE error alarm-storage");
            return true;
        }
        if (phase == Phase::Ringing) {
            stopAlarm(millis());
        }
        Serial.println("ALARM cancelled");
    } else if (std::strncmp(request, "set ", 4) == 0) {
        char *end = nullptr;
        const long long seconds = std::strtoll(request + 4, &end, 10);
        const time_t wallTime = Board::clockTimestamp();
        if (*end || !wallTime || seconds <= wallTime || seconds > wallTime + maxAlarmAhead) {
            Serial.println("VOICE error alarm-time");
        } else if (!saveAlarm(static_cast<time_t>(seconds))) {
            Serial.println("VOICE error alarm-storage");
        } else {
            Serial.printf("ALARM set %lld\n", seconds);
        }
    } else {
        return false;
    }
    return true;
}

void startSession() {
    pcMicRequested = false;
    if (!audio) {
        audio = static_cast<int16_t *>(heap_caps_malloc(maxPlayback * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    if (!audio || !Audio::begin()) {
        Serial.println("VOICE error audio-init");
        return;
    }
    if (phase == Phase::Ringing) {
        resumeVoice = true;
    } else {
        ready(millis());
    }
    Serial.printf("VOICE ready %s %lu\n", Audio::revision(), static_cast<unsigned long>(Audio::rate));
    Serial.println("VOICE features notifications");
    Serial.println("VOICE features pc-speaker");
    Serial.println("VOICE features pc-microphone");
    Serial.println("VOICE features companion");
    Serial.println("VOICE features weekly");
    Serial.println("VOICE features arcade");
    Serial.println("VOICE features clock-cat");
    Serial.println("VOICE features flappy");
    Serial.println("VOICE features quest");
    Serial.println("VOICE features astres");
    Serial.println("VOICE features fractal");
    Serial.println("VOICE features idle-animations");
}

void record(uint32_t now, bool retry = false) {
    Audio::discardInput();
    sampleCount = 0;
    heardSpeech = false;
    retryCapture = retry;
    roomNoise = 24;
    speechFrames = 0;
    lastSpeech = now;
    enter(Phase::Recording, now);
    Serial.println("VOICE recording");
}

void finishRecording() {
    // Discard very short recordings and retries that contain no speech.
    if (sampleCount < Audio::rate / 5 || (retryCapture && !heardSpeech)) {
        ready(millis());
        Serial.println("VOICE cancelled");
        return;
    }
    Serial.printf("VOICE record %u\n", static_cast<unsigned>(sampleCount));
    const auto *bytes = reinterpret_cast<const uint8_t *>(audio);
    const size_t total = sampleCount * sizeof(int16_t);
    for (size_t offset = 0; offset < total;) {
        const size_t length = std::min(packetBytes, total - offset);
        const size_t sent = Serial.write(bytes + offset, length);
        if (!sent) {
            enter(Phase::Demo, millis());
            return;
        }
        offset += sent;
    }
    enter(Phase::Waiting, millis());
}

void sampleMicrophone(uint32_t now, bool tapped) {
    for (unsigned block = 0; block < 3 && sampleCount < maxRecording; ++block) {
        const size_t frames = Audio::read(audio + sampleCount, maxRecording - sampleCount);
        if (!frames) {
            break;
        }
        uint32_t absoluteSum = 0;
        for (size_t i = 0; i < frames; ++i) {
            absoluteSum += std::abs(static_cast<int>(audio[sampleCount + i]));
        }
        const float mean = static_cast<float>(absoluteSum) / frames;
        sampleCount += frames;
        // Ignore the initial tap when detecting speech.
        if (sampleCount < Audio::rate * 15 / 100) {
            continue;
        }
        if (mean >= std::max(30.0f, roomNoise * 2.0f)) {
            speechFrames += frames;
            heardSpeech = heardSpeech || speechFrames >= Audio::rate * 12 / 100;
            lastSpeech = now;
        } else if (!heardSpeech) {
            roomNoise = roomNoise * 0.96f + mean * 0.04f;
            speechFrames -= std::min(speechFrames, frames / 2);
        }
    }

    if (tapped || sampleCount == maxRecording || now - started >= 10500
        || (heardSpeech && now - lastSpeech >= speechEndSilence)
        || (!heardSpeech && now - started >= speechStartTimeout)) {
        finishRecording();
    }
}

void streamPcMicrophone(uint32_t now) {
    if (now - pcMicRenewed >= pcMicLeaseMs) {
        pcMicRequested = false;
    }
    const bool streaming = pcMicRequested && (phase == Phase::Ready || (phase == Phase::Music && liveMusic));
    if (streaming != pcMicStreaming) {
        pcMicStreaming = streaming;
        pcMicFrames = 0;
        if (streaming) {
            Audio::discardInput();
        }
    }
    if (!streaming) {
        return;
    }

    constexpr char prefix[] = "MIC ";
    constexpr size_t prefixBytes = sizeof(prefix) - 1;
    constexpr size_t encodedBytes = ((sizeof(pcMicBlock) + 2) / 3) * 4;
    uint8_t line[prefixBytes + encodedBytes + 1];
    std::memcpy(line, prefix, prefixBytes);
    for (unsigned block = 0; block < 3; ++block) {
        pcMicFrames += Audio::read(pcMicBlock + pcMicFrames, Audio::blockFrames - pcMicFrames);
        if (pcMicFrames != Audio::blockFrames) {
            break;
        }
        pcMicFrames = 0;
        // Leave headroom for command acknowledgements and skip old audio if the PC stalls.
        if (Serial.availableForWrite() < static_cast<int>(sizeof(line) + packetBytes)) {
            continue;
        }
        size_t length = 0;
        if (mbedtls_base64_encode(line + prefixBytes, encodedBytes + 1, &length,
                                 reinterpret_cast<const uint8_t *>(pcMicBlock), sizeof(pcMicBlock)) == 0) {
            line[prefixBytes + length] = '\n';
            Serial.write(line, prefixBytes + length + 1);
        }
    }
}

void play(uint32_t now) {
    if (Audio::startPlayback(audio, sampleCount)) {
        enter(Phase::Playing, now);
        Serial.println("VOICE playing");
    } else {
        ready(now);
        Serial.println("VOICE error playback-start");
    }
}

bool receivePlayback(const char *samples, bool notification) {
    char *end = nullptr;
    const unsigned long count = std::strtoul(samples, &end, 10);
    if (!count || count > maxPlayback || *end != '\0') {
        Serial.println("VOICE error playback-size");
        return false;
    }
    if (phase != Phase::Receiving || count != sampleCount || notification != notificationPlayback) {
        sampleCount = count;
        transferredBytes = 0;
        notificationPlayback = notification;
        enter(Phase::Receiving, millis());
    }
    return true;
}

uint16_t checksum(const uint8_t *bytes, size_t count) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < count; ++i) {
        crc ^= static_cast<uint16_t>(bytes[i]) << 8;
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
        }
    }
    return crc;
}

Packet takePacket(const char *request) {
    char *end = nullptr;
    const unsigned long offset = std::strtoul(request, &end, 10);
    if (end == request || *end != ' ') {
        return Packet::Retry;
    }
    const char *checkStart = end + 1;
    const unsigned long check = std::strtoul(checkStart, &end, 16);
    if (end == checkStart || *end != ' ' || check > UINT16_MAX) {
        return Packet::Retry;
    }
    const auto *encoded = reinterpret_cast<const uint8_t *>(end + 1);
    static uint8_t decoded[ImaAdpcm::packetBytes];
    size_t length = 0;
    const bool compressedMusic = phase == Phase::Music && musicUsesAdpcm;
    const size_t packetLimit = compressedMusic || speechStream || phase == Phase::Receiving ? sizeof(decoded) : packetBytes;
    if (offset % packetBytes != 0
        || mbedtls_base64_decode(decoded, packetLimit, &length, encoded, std::strlen(end + 1)) != 0
        || !length || length % sizeof(int16_t) || checksum(decoded, length) != check) {
        return Packet::Retry;
    }
    if (phase == Phase::Music) {
        if (offset != transferredBytes) {
            const bool duplicate = offset < transferredBytes && transferredBytes - offset == lastMusicPacketBytes
                && length == lastMusicPacketBytes && check == lastMusicPacketCheck;
            return duplicate ? Packet::Accepted : Packet::Retry;
        }
        if (compressedMusic) {
            if (length % ImaAdpcm::blockBytes != 0) {
                return Packet::Retry;
            }
            for (size_t block = 0; block < length; block += ImaAdpcm::blockBytes) {
                if (!ImaAdpcm::validHeader(decoded + block)) {
                    return Packet::Retry;
                }
            }
        }
        const bool queued = compressedMusic
            ? Audio::appendMusicAdpcm(decoded, length)
            : Audio::appendMusic(decoded, length);
        if (!queued) {
            return Packet::Busy;
        }
        transferredBytes += length;
        lastMusicPacketBytes = length;
        lastMusicPacketCheck = check;
        return Packet::Accepted;
    }
    const size_t total = sampleCount * sizeof(int16_t);
    if (offset >= total || length > total - offset
        || (length % packetBytes != 0 && length != total - offset)) {
        return Packet::Retry;
    }
    auto *bytes = reinterpret_cast<uint8_t *>(audio);
    if (offset == transferredBytes) {
        std::memcpy(bytes + offset, decoded, length);
        transferredBytes += length;
        return Packet::Accepted;
    }
    // The host may resend a valid packet if its acknowledgement was lost.
    const bool duplicate = offset + length <= transferredBytes && std::memcmp(bytes + offset, decoded, length) == 0;
    return duplicate ? Packet::Accepted : Packet::Retry;
}
}

void Voice::begin() {
    alarmStorageReady = alarmStorage.begin("bob-alarm", false);
    if (alarmStorageReady && alarmStorage.isKey("deadline")) {
        const int64_t value = alarmStorage.getLong64("deadline", 0);
        alarmAt = WeeklyAlarm::deadline(value);
        alarmDays = WeeklyAlarm::dayMask(value);
        alarmPaused = (value & WeeklyAlarm::pausedBit) != 0;
    }
}

bool Voice::active() {
    return phase != Phase::Demo;
}

bool Voice::pcMicrophoneStreaming() {
    return pcMicStreaming;
}

bool Voice::alarmPending() {
    return alarmAt != 0 && !alarmPaused;
}

int Voice::alarmMinute() {
    return alarmAt ? WeeklyAlarm::minuteOfDay(alarmAt) : -1;
}

bool Voice::toggleAlarm() {
    if (!alarmAt) return false;
    const time_t next = alarmPaused ? WeeklyAlarm::resume(Board::clockTimestamp(), alarmAt, alarmDays) : alarmAt;
    if (!next || !saveAlarm(next, alarmDays, !alarmPaused)) {
        Serial.println("ALARM error toggle");
        return false;
    }
    Serial.printf("ALARM changed %lld %u\n", static_cast<long long>(alarmPending() ? alarmAt : 0),
                  alarmPending() ? alarmDays : 0);
    return true;
}

bool Voice::alarmRinging() {
    return phase == Phase::Ringing;
}

bool Voice::runCommand(const char *command) {
    if (std::strncmp(command, "alarm ", 6) == 0) {
        return alarmCommand(command + 6);
    }
    if (std::strncmp(command, "voice ", 6) != 0) {
        return false;
    }
    const char *request = command + 6;
    if (std::strcmp(request, "on") == 0) {
        startSession();
    } else if (std::strcmp(request, "off") == 0) {
        pcMicRequested = false;
        if (phase == Phase::Ringing) {
            resumeVoice = false;
        } else {
            Audio::stopPlayback();
            enter(Phase::Demo, millis());
        }
    } else if (std::strcmp(request, "mic on") == 0 || std::strcmp(request, "mic call") == 0) {
        if (active()) {
            meeting = std::strcmp(request, "mic call") == 0;
            pcMicRequested = true;
            pcMicRenewed = millis();
            if (meeting && notificationPlayback) {
                ready(pcMicRenewed);
                Serial.println("VOICE deferred");
            }
            if (phase == Phase::Ready) {
                lastActivity = pcMicRenewed;
            }
        }
    } else if (std::strcmp(request, "mic off") == 0) {
        pcMicRequested = false;
    } else if (std::strcmp(request, "ping") == 0) {
        if (active()) {
            lastActivity = millis();
            Serial.println("VOICE pong");
        }
    } else if (std::strncmp(request, "notify ", 7) == 0) {
        if ((pcMicRequested && meeting) || (phase != Phase::Ready && !(phase == Phase::Receiving && notificationPlayback))) {
            Serial.println("VOICE notify busy");
        } else if (receivePlayback(request + 7, true)) {
            Serial.println("VOICE notify ready");
        }
    } else if (phase == Phase::Ringing) {
        Serial.println("ALARM ringing");
    } else if (std::strcmp(request, "listen") == 0) {
        if (active() && phase != Phase::Recording) {
            Audio::stopPlayback();
            record(millis(), true);
        }
    } else if (std::strcmp(request, "ready") == 0
               && (phase == Phase::Waiting || phase == Phase::Receiving || phase == Phase::Music)) {
        ready(millis());
    } else if (std::strcmp(request, "speech") == 0 || std::strcmp(request, "music") == 0 || std::strcmp(request, "music ima") == 0
               || std::strcmp(request, "music pc") == 0) {
        const bool live = std::strcmp(request, "music pc") == 0;
        const bool speech = std::strcmp(request, "speech") == 0;
        const bool compressed = live || std::strcmp(request, "music ima") == 0;
        if (phase == Phase::Music && transferredBytes == 0) {
            if (musicUsesAdpcm == compressed && liveMusic == live && speechStream == speech) {
                Serial.println("VOICE music-ready");
            }
        } else if ((phase == Phase::Waiting || phase == Phase::Ready) && Audio::startMusic(live || speech)) {
            musicUsesAdpcm = compressed;
            liveMusic = live;
            speechStream = speech;
            speechStarted = false;
            transferredBytes = 0;
            lastMusicPacketBytes = 0;
            enter(Phase::Music, millis());
            Serial.println("VOICE music-ready");
        }
    } else if (std::strcmp(request, "music-end") == 0 && phase == Phase::Music) {
        Audio::finishMusic();
        lastActivity = millis();
        Serial.println("VOICE music-draining");
    } else if (std::strncmp(request, "play ", 5) == 0
               && (phase == Phase::Waiting || phase == Phase::Ready || phase == Phase::Receiving)) {
        if (receivePlayback(request + 5, false)) {
            Serial.println("VOICE send bulk");
        }
    } else if (std::strncmp(request, "data ", 5) == 0 && (phase == Phase::Receiving || phase == Phase::Music)) {
        lastActivity = millis();
        const auto packet = takePacket(request + 5);
        const char *result = packet == Packet::Accepted ? "ack" : (packet == Packet::Busy ? "busy" : "retry");
        Serial.printf("VOICE %s %u\n", result, static_cast<unsigned>(transferredBytes));
    } else if (std::strcmp(request, "commit") == 0) {
        if (phase == Phase::Playing) {
            Serial.println("VOICE playing");
        } else if (phase == Phase::Receiving && transferredBytes == sampleCount * sizeof(int16_t)) {
            play(millis());
        } else {
            Serial.println("VOICE error incomplete-audio");
        }
    }
    return true;
}

void Voice::tick(uint32_t now, bool tapped) {
    if (alarmPending() && phase != Phase::Ringing) {
        const time_t wallTime = Board::clockTimestamp();
        if (wallTime >= alarmAt) {
            const time_t late = wallTime - alarmAt;
            const time_t next = alarmDays
                ? WeeklyAlarm::next(wallTime, alarmDays, WeeklyAlarm::minuteOfDay(alarmAt)) : 0;
            if (!saveAlarm(next, next ? alarmDays : 0)) {
                // Keep the next occurrence in RAM even if the NVS write failed.
                alarmAt = next;
                Serial.println("ALARM error alarm-storage");
            }
            if (late < alarmLateLimit) {
                startAlarm(now);
            }
        }
    }
    switch (phase) {
        case Phase::Demo:
            break;
        case Phase::Ready:
            if (now - lastActivity >= 13000) {
                enter(Phase::Demo, now);
            } else if (tapped) {
                record(now);
            }
            break;
        case Phase::Recording:
            sampleMicrophone(now, tapped);
            break;
        case Phase::Waiting:
            if (now - started >= 90000) {
                ready(now);
                Serial.println("VOICE error response-timeout");
            }
            break;
        case Phase::Receiving:
            if (notificationPlayback && tapped) {
                Serial.println("VOICE interrupt");
                record(now);
            } else if (now - lastActivity >= 10000) {
                ready(now);
                Serial.println("VOICE error transfer-timeout");
            }
            break;
        case Phase::Ringing: {
            const uint32_t elapsed = now - started;
            if (tapped || elapsed >= alarmDuration) {
                stopAlarm(now);
            } else if (elapsed >= nextAlarmTone) {
                nextAlarmTone = elapsed + alarmTonePeriod;
                Audio::startPlayback(alarmTone, alarmToneFrames);
            }
            break;
        }
        case Phase::Playing:
        case Phase::Music:
            if (phase == Phase::Music && speechStream && !speechStarted && Audio::streamStarted()) {
                Serial.println("VOICE speech-start");
                speechStarted = true;
            }
            if (tapped) {
                Audio::stopPlayback();
                Serial.println("VOICE interrupt");
                record(millis());
            } else if (const auto status = Audio::playback(); status != Audio::Playback::Playing) {
                if (phase == Phase::Music) {
                    Serial.printf("VOICE music-stats %u\n", Audio::musicUnderruns());
                }
                ready(now);
                Serial.println(status == Audio::Playback::Done ? "VOICE done" : "VOICE error playback-i2s");
            } else if (phase == Phase::Music && now - lastActivity >= 8000) {
                ready(now);
                Serial.println("VOICE error music-timeout");
            }
            break;
    }
    streamPcMicrophone(now);
}

Avatar::State Voice::state() {
    switch (phase) {
        case Phase::Recording: return Avatar::State::Listen;
        case Phase::Waiting: return Avatar::State::Think;
        case Phase::Receiving: return notificationPlayback ? Avatar::State::Notification : Avatar::State::Think;
        case Phase::Playing: return notificationPlayback ? Avatar::State::Notification : Avatar::State::Speak;
        case Phase::Music: return speechStream ? Avatar::State::Speak : Avatar::State::Music;
        case Phase::Ringing: return Avatar::State::Alarm;
        default: return Avatar::State::Idle;
    }
}

float Voice::level(uint32_t now) {
    if (phase == Phase::Music) {
        return Audio::musicLevel();
    }
    if (phase != Phase::Playing) {
        return -1;
    }
    const uint32_t elapsed = now - started;
    // Animate the avatar from the PCM queued to the speaker.
    const size_t offset = std::min<size_t>(sampleCount, (elapsed > 68 ? elapsed - 68 : 0) * (Audio::rate / 1000));
    const size_t end = std::min(sampleCount, offset + Audio::blockFrames);
    int peak = 0;
    for (size_t i = offset; i < end; ++i) {
        peak = std::max(peak, std::abs(static_cast<int>(audio[i])));
    }
    return std::min(1.0f, peak / 19000.0f);
}
