#include <Arduino.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "Avatar.h"
#include "Board.h"
#include "ImaAdpcm.h"
#include "Voice.h"

namespace {
constexpr size_t frameBytes = Board::size * Board::size * sizeof(uint16_t);
constexpr uint32_t frameInterval = 33;
constexpr uint32_t bellFrameInterval = 60;
constexpr uint32_t sleepAfterMs = 60 * 1000;
constexpr uint32_t arcadeIntervalMs = 5 * 60 * 1000;
constexpr uint32_t arcadeFrameIntervalMs = 65;
static_assert(Avatar::arcadeDurationMs < arcadeIntervalMs);
constexpr uint32_t seasonIntervalMs = 3 * 60 * 1000;
constexpr uint32_t visitorIntervalMs = 30 * 1000;
static_assert(Avatar::visitorDurationMs < visitorIntervalMs);
constexpr uint32_t clockOverlayFrameIntervalMs = 65;
uint16_t *frame = nullptr;
Avatar::State state = Avatar::State::Idle;
uint32_t stateStarted = 0;
uint32_t lastDraw = 0;
uint32_t lastTap = 0;
uint32_t lastUse = 0;
uint32_t lastFrameTime = UINT32_MAX;
bool displayedPcMicrophone = false;
int displayedMinute = -1;
uint32_t displayedArcadeTime = UINT32_MAX;
Avatar::ArcadeGame displayedArcadeGame = Avatar::ArcadeGame::Count;
Avatar::ClockBell displayedBell = Avatar::ClockBell::Hidden;
uint32_t displayedBellTime = 0;
uint32_t displayedSeasonTime = UINT32_MAX;
Avatar::VisitorFrame displayedVisitor;
uint32_t visitorPassNumber = 0;
bool autoSleep = false;
bool ready = false;
char command[((ImaAdpcm::packetBytes + 2) / 3) * 4 + 40] = {}; // Base64 plus command header.
unsigned commandLength = 0;
bool discardCommand = false;
bool wasVoiceActive = false;
uint32_t eyeColor = 0;
uint8_t brightness = 0;
bool nightMode = false;
bool night = false;
bool personality = false;
uint32_t lastNightCheck = 0;
Avatar::State expression = Avatar::State::Idle;
uint32_t expressionStart = 0;
uint32_t expressionDuration = 0;
uint32_t lastGlance = 0;

void express(Avatar::State face, uint32_t duration) {
    expression = face;
    expressionStart = millis();
    expressionDuration = duration;
}

void updateLight(uint32_t now) {
    std::tm local = {};
    night = nightMode && Board::localClock(local) && (local.tm_hour >= 22 || local.tm_hour < 7);
    Board::setBrightness(night && (!brightness || brightness > 8) ? 8 : brightness);
    lastNightCheck = now;
}

bool companionCommand() {
    unsigned light, rgb, quiet, animate;
    if (sscanf(command, "companion settings %u %x %u %u", &light, &rgb, &quiet, &animate) == 4
        && light <= 100 && rgb <= 0xFFFFFF && quiet <= 1 && animate <= 1) {
        brightness = light;
        eyeColor = rgb;
        nightMode = quiet;
        personality = animate;
        updateLight(millis());
        lastFrameTime = UINT32_MAX;
        return true;
    }
    constexpr char prefix[] = "companion face ";
    if (strncmp(command, prefix, sizeof(prefix) - 1) == 0) {
        for (auto face : {Avatar::State::Work, Avatar::State::Success, Avatar::State::Worried,
                          Avatar::State::Hot, Avatar::State::Curious, Avatar::State::Yawn, Avatar::State::Think}) {
            if (strcmp(command + sizeof(prefix) - 1, Avatar::name(face)) == 0) {
                express(face, face == Avatar::State::Success ? 1500 : 2400);
                return true;
            }
        }
    }
    return false;
}

void drawFrame(bool pcMicrophoneStreaming) {
    if (pcMicrophoneStreaming) {
        Avatar::renderPcMicrophoneIndicator(frame);
    }
    ready = Board::draw(frame);
    if (ready) {
        displayedPcMicrophone = pcMicrophoneStreaming;
    } else {
        Serial.println("theEyes: LCD transfer failed");
    }
}

void selectState(Avatar::State next) {
    state = next;
    stateStarted = millis();
    lastFrameTime = UINT32_MAX;
    displayedMinute = -1;
    displayedArcadeTime = UINT32_MAX;
    visitorPassNumber = 0;
    Serial.printf("theEyes state=%s\n", Avatar::name(state));
}

void runCommand() {
    if (ready && strncmp(command, "companion ", 10) == 0 && companionCommand()) {
        return;
    }
    if (ready && Voice::runCommand(command)) {
        return;
    }
    if (strcmp(command, "status") == 0) {
        Serial.printf("theEyes ready=%d state=%s\n", ready, Avatar::name(state));
        return;
    }
    if (strcmp(command, "clock status") == 0) {
        if (displayedMinute >= 0) {
            Serial.printf("CLOCK display %02d:%02d\n", displayedMinute / 60, displayedMinute % 60);
        } else {
            Serial.println("CLOCK hidden");
        }
        return;
    }
    if (strncmp(command, "clock ", 6) == 0) {
        char *end = nullptr;
        const long long seconds = strtoll(command + 6, &end, 10);
        const time_t timestamp = static_cast<time_t>(seconds);
        if (ready && !*end && timestamp == seconds && Board::syncClock(timestamp)) {
            Serial.println("CLOCK ok");
        } else {
            Serial.println("CLOCK invalid");
        }
        return;
    }
    constexpr char prefix[] = "state ";
    if (strncmp(command, prefix, sizeof(prefix) - 1) == 0) {
        const char *requested = command + sizeof(prefix) - 1;
        for (unsigned index = 0; index < static_cast<unsigned>(Avatar::State::Count); ++index) {
            const auto candidate = static_cast<Avatar::State>(index);
            if (strcmp(requested, Avatar::name(candidate)) == 0) {
                autoSleep = false;
                lastUse = millis();
                selectState(candidate);
                return;
            }
        }
    }
    Serial.println("theEyes: use status or state <idle|wake|listen|think|speak|work|success|alarm|offline|sleep|music|notification|worried|hot|curious|yawn>");
}

void readCommands() {
    while (Serial.available()) {
        const char byte = Serial.read();
        if (byte == '\r' || byte == '\n') {
            if (commandLength && !discardCommand) {
                command[commandLength] = '\0';
                runCommand();
            }
            commandLength = 0;
            discardCommand = false;
        } else if (commandLength < sizeof(command) - 1) {
            command[commandLength++] = byte;
        } else {
            discardCommand = true;
        }
    }
}
}

void setup() {
    Serial.setRxBufferSize(8192);
    Serial.setTxBufferSize(4096);
    Serial.setTxTimeoutMs(500);
    Serial.begin(115200);
    frame = static_cast<uint16_t *>(heap_caps_malloc(frameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!frame) {
        Serial.println("theEyes: framebuffer allocation failed; enable octal PSRAM");
        return;
    }
    if (!Board::begin()) {
        return;
    }
    Avatar::render(frame, state, 0);
    if (!Board::draw(frame)) {
        Serial.println("theEyes: initial LCD transfer failed");
        return;
    }
    Board::lightOn();
    Voice::begin();
    stateStarted = millis();
    lastUse = stateStarted;
    lastTap = stateStarted - 300;
    ready = true;
    Serial.println("theEyes ready=1 state=idle");
}

void loop() {
    readCommands();
    if (ready) {
        const uint32_t touchTime = millis();
        const bool tapped = Board::tapped() && (Voice::alarmRinging() || touchTime - lastTap >= 300);
        if (tapped) {
            lastTap = touchTime;
        }

        Voice::tick(touchTime, tapped);
        const bool voiceActive = Voice::active();
        const bool pcMicrophoneStreaming = Voice::pcMicrophoneStreaming();
        const Avatar::State voiceState = Voice::state();
        const uint32_t now = millis();
        if (nightMode && now - lastNightCheck >= 30000) {
            updateLight(now);
        }
        const bool waking = autoSleep && tapped;
        if (tapped || (voiceActive && voiceState != Avatar::State::Idle)) {
            lastUse = now;
            autoSleep = false;
            expressionDuration = 0;
            lastGlance = now;
        } else if (now - lastUse >= sleepAfterMs) {
            autoSleep = true;
        }

        if (personality && wasVoiceActive && !voiceActive) {
            express(Avatar::State::Offline, 1800);
        }
        if (voiceActive && personality && !autoSleep && now - lastGlance >= 18000
            && now - expressionStart >= expressionDuration) {
            express(night || now - lastUse > 49000 ? Avatar::State::Yawn : Avatar::State::Curious, 2400);
            lastGlance = now;
        }
        // A temporary face never changes the audio phase or resets the idle clock.
        if (expressionDuration && now - expressionStart < expressionDuration && !night
            && (voiceActive || expression == Avatar::State::Offline)) {
            if (state != expression) {
                selectState(expression);
            }
        } else if (autoSleep) {
            if (state != Avatar::State::Sleep) {
                selectState(Avatar::State::Sleep);
            }
        } else if (voiceActive) {
            if (state != voiceState) {
                selectState(voiceState);
            }
        } else if (waking) {
            selectState(Avatar::State::Wake);
        } else if (wasVoiceActive || (state == Avatar::State::Offline && expressionDuration)) {
            expressionDuration = 0;
            selectState(Avatar::State::Idle);
        } else if (tapped) {
            const unsigned next = (static_cast<unsigned>(state) + 1) % static_cast<unsigned>(Avatar::State::Count);
            selectState(static_cast<Avatar::State>(next));
        }
        wasVoiceActive = voiceActive;

        const uint32_t drawAt = millis();
        if (drawAt - lastDraw >= frameInterval) {
            const bool microphoneChanged = pcMicrophoneStreaming != displayedPcMicrophone;
            const uint32_t elapsed = drawAt - stateStarted;
            const bool ringing = Voice::alarmRinging();
            const bool sleeping = state == Avatar::State::Sleep && elapsed >= Avatar::sleepDurationMs;
            const uint32_t idleTime = drawAt - lastUse;
            const uint32_t arcadePhase = idleTime % arcadeIntervalMs;
            if (sleeping && !night && !ringing && idleTime >= arcadeIntervalMs && arcadePhase < Avatar::arcadeDurationMs) {
                const uint32_t arcadeTime = arcadePhase / arcadeFrameIntervalMs * arcadeFrameIntervalMs;
                const uint32_t arcadePass = idleTime / arcadeIntervalMs - 1;
                const auto game = static_cast<Avatar::ArcadeGame>(
                    arcadePass % static_cast<unsigned>(Avatar::ArcadeGame::Count));
                if (arcadeTime != displayedArcadeTime || game != displayedArcadeGame || microphoneChanged) {
                    Avatar::renderArcade(frame, game, arcadeTime);
                    drawFrame(pcMicrophoneStreaming);
                    displayedArcadeTime = arcadeTime;
                    displayedArcadeGame = game;
                    displayedMinute = -1;
                }
                lastDraw = drawAt;
                delay(2);
                return;
            }
            displayedArcadeTime = UINT32_MAX;

            std::tm local = {};
            if ((ringing || sleeping) && Board::localClock(local)) {
                const int minute = local.tm_hour * 60 + local.tm_min;
                const auto bell = ringing ? Avatar::ClockBell::Ringing
                    : Voice::alarmPending() ? Avatar::ClockBell::Pending : Avatar::ClockBell::Hidden;
                const uint32_t bellTime = ringing ? elapsed / bellFrameInterval * bellFrameInterval : 0;
                const uint32_t phase = idleTime % seasonIntervalMs;
                const bool animateSeason = sleeping && !night && !ringing && idleTime >= seasonIntervalMs
                    && phase < Avatar::seasonDurationMs;
                const uint32_t seasonTime = animateSeason
                    ? phase / clockOverlayFrameIntervalMs * clockOverlayFrameIntervalMs
                    : UINT32_MAX;
                const uint32_t clockAge = sleeping ? elapsed - Avatar::sleepDurationMs : 0;
                const uint32_t visitorPhase = clockAge % visitorIntervalMs;
                Avatar::VisitorFrame visitor = displayedVisitor;
                visitor.visitor = !night && !ringing && clockAge >= visitorIntervalMs && visitorPhase < Avatar::visitorDurationMs
                    ? Avatar::visitorForMonth(local.tm_mon)
                    : Avatar::ClockVisitor::None;
                const bool visiting = visitor.visitor != Avatar::ClockVisitor::None;
                visitor.elapsedMs = visiting
                    ? visitorPhase / clockOverlayFrameIntervalMs * clockOverlayFrameIntervalMs
                    : Avatar::visitorDurationMs;
                const uint32_t visitorPass = clockAge / visitorIntervalMs;
                const bool newVisitorPass = visiting && visitorPassNumber != visitorPass;
                if (newVisitorPass) {
                    visitorPassNumber = visitorPass;
                    const uint32_t random = esp_random();
                    constexpr int pathsPerEdge = 2;
                    constexpr int edgeCount = Avatar::visitorDirections / pathsPerEdge;
                    const int previousEdge = visitor.direction / pathsPerEdge;
                    const int edge = previousEdge < edgeCount
                        ? (previousEdge + 1 + random % (edgeCount - 1)) % edgeCount
                        : random % edgeCount;
                    visitor.direction = edge * pathsPerEdge + (random >> 4) % pathsPerEdge;
                    visitor.laneOffset = static_cast<int>((random >> 8) % 13) - 6;
                }
                if (minute != displayedMinute || bell != displayedBell || bellTime != displayedBellTime
                    || seasonTime != displayedSeasonTime || visitor.elapsedMs != displayedVisitor.elapsedMs
                    || visitor.visitor != displayedVisitor.visitor || newVisitorPass
                    || microphoneChanged) {
                    const Avatar::SeasonFrame weather = animateSeason
                        ? Avatar::SeasonFrame{Avatar::seasonForMonth(local.tm_mon), seasonTime}
                        : Avatar::SeasonFrame{};
                    Avatar::renderClock(frame, local.tm_hour, local.tm_min, bell, bellTime, weather, visitor);
                    drawFrame(pcMicrophoneStreaming);
                    if (ready) {
                        displayedMinute = minute;
                        displayedBell = bell;
                        displayedBellTime = bellTime;
                        displayedSeasonTime = seasonTime;
                        displayedVisitor = visitor;
                    }
                }
                lastDraw = drawAt;
                delay(2);
                return;
            }
            const float voiceLevel = Voice::level(now);
            const uint32_t time = state == Avatar::State::Speak && voiceLevel >= 0
                ? elapsed
                : Avatar::frameTime(state, elapsed);
            if (time != lastFrameTime || microphoneChanged) {
                lastDraw = drawAt;
                lastFrameTime = time;
                Avatar::render(frame, state, time, voiceLevel, eyeColor);
                drawFrame(pcMicrophoneStreaming);
            }
        }
    }
    delay(2);
}
