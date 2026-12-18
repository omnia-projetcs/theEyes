#include <Arduino.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "Avatar.h"
#include "Board.h"
#include "IdleAnimations.h"
#include "ImaAdpcm.h"
#include "Voice.h"

namespace {
constexpr size_t frameBytes = Board::size * Board::size * sizeof(uint16_t);
constexpr uint32_t frameInterval = 33;
constexpr uint32_t bellFrameInterval = 60;
constexpr uint32_t sleepAfterMs = 60 * 1000;
constexpr uint32_t arcadeFrameIntervalMs = 65;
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
uint32_t duelFrames = 0;
uint32_t astresFrames = 0;
uint32_t fractalFrames = 0;
IdleAnimations::FractalRotation fractalRotation;
IdleAnimations::DuelRotation duelRotation;
IdleAnimations::Settings animations;
IdleAnimations::Standalone standalone;
bool alarmNotice = false;
bool alarmNoticeDirty = false;
uint32_t alarmNoticeStart = 0;
int alarmNoticeMinute = -1;
uint32_t arcadeSince = 0;
unsigned displayedAnimation = IdleAnimations::count;
unsigned automaticGame = IdleAnimations::count;
unsigned preview = IdleAnimations::count;
uint32_t previewStart = 0;
const char *previewName = nullptr;
Avatar::ClockBell displayedBell = Avatar::ClockBell::Hidden;
uint32_t displayedBellTime = 0;
uint32_t displayedSeasonTime = UINT32_MAX;
Avatar::VisitorFrame displayedVisitor;
Avatar::CatFrame displayedCat;
Avatar::CatScene catScene = Avatar::CatScene::Count;
uint32_t clockVisibleSince = 0;
bool catShown = false;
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
    if (strncmp(command, "companion idle ", 15) == 0) {
        IdleAnimations::Settings next;
        char extra;
        const bool legacy = sscanf(command + 15, "%u %u %u %u %u %c", &next.enabled, &next.delay,
                                   &next.pause, &next.season, &next.visitor, &extra) == 5;
        if ((!legacy && sscanf(command + 15, "%u %u %u %u %u %u %c", &next.enabled, &next.delay,
                               &next.pause, &next.season, &next.visitor, &next.catInterval, &extra) != 6)
            || !next.valid()) {
            Serial.println("IDLE invalid");
            return true;
        }
        if (((next.enabled ^ animations.enabled) & ~IdleAnimations::switchBit(IdleAnimations::cat)) != 0
            || next.delay != animations.delay || next.pause != animations.pause)
            arcadeSince = millis();
        animations = next;
        Serial.printf("IDLE settings %u %u %u %u %u", next.enabled, next.delay, next.pause, next.season, next.visitor);
        if (!legacy) Serial.printf(" %u", next.catInterval);
        Serial.println();
        return true;
    }
    constexpr char arcade[] = "companion arcade ";
    if (strncmp(command, arcade, sizeof(arcade) - 1) == 0) {
        const char *name = command + sizeof(arcade) - 1;
        if (strcmp(name, "stop") == 0) {
            preview = IdleAnimations::count;
            previewName = nullptr;
            arcadeSince = millis();
            Serial.println("ARCADE stopped");
            return true;
        }
        for (unsigned i = 0; i < IdleAnimations::count; ++i) {
            if (strcmp(name, IdleAnimations::name(i)) == 0 && Voice::state() == Avatar::State::Idle) {
                standalone = {};
                preview = i;
                previewStart = millis();
                if (i == IdleAnimations::cat) catScene = IdleAnimations::nextCatScene(catScene, esp_random());
                previewName = IdleAnimations::name(i);
                displayedArcadeTime = UINT32_MAX;
                return true;
            }
        }
        Serial.println("ARCADE unavailable");
        return true;
    }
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

void drawFrame(bool pcMicrophoneStreaming, bool doublePixels) {
    if (pcMicrophoneStreaming) {
        Avatar::renderPcMicrophoneIndicator(frame);
    }
    ready = Board::draw(frame, doublePixels);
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
    if (strcmp(command, "duel status") == 0) {
        Serial.printf("DUEL frames %lu %lu\n", static_cast<unsigned long>(duelFrames), millis());
        return;
    }
    if (strcmp(command, "fractal status") == 0) {
        Serial.printf("FRACTAL frames %lu %lu %lu %u\n", static_cast<unsigned long>(fractalFrames), millis(),
                      static_cast<unsigned long>(fractalRotation.plays), unsigned(fractalRotation.seed % 3));
        return;
    }
    if (strcmp(command, "astres status") == 0) {
        Serial.printf("ASTRES frames %lu %lu\n", static_cast<unsigned long>(astresFrames), millis());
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
                standalone = {};
                autoSleep = false;
                arcadeSince = lastUse = millis();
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
    arcadeSince = lastUse = stateStarted;
    lastTap = stateStarted - 300;
    ready = true;
    Serial.println("theEyes ready=1 state=idle");
}

void loop() {
    readCommands();
    if (ready) {
        const uint32_t touchTime = millis();
        const auto button = Board::bootEvent(touchTime);
        const bool holding = button == BootButton::Event::Hold;
        const bool wasRinging = Voice::alarmRinging();
        const bool screenTap = Board::screenTapped() && (wasRinging || touchTime - lastTap >= 300);
        const bool tapped = screenTap || button == BootButton::Event::Tap || (wasRinging && holding);
        if (tapped) {
            lastTap = touchTime;
        }

        Voice::tick(touchTime, tapped);
        const bool voiceActive = Voice::active();
        const bool pcMicrophoneStreaming = Voice::pcMicrophoneStreaming();
        const Avatar::State voiceState = Voice::state();
        const uint32_t now = millis();
        const bool browse = button == BootButton::Event::Tap && !voiceActive && !wasRinging && !screenTap;
        if (voiceActive || screenTap || now - lastUse >= sleepAfterMs) standalone = {};
        if (holding) {
            alarmNoticeMinute = Voice::toggleAlarm() ? Voice::alarmMinute() : -1;
            alarmNoticeStart = now;
            alarmNotice = alarmNoticeDirty = true;
        } else if (tapped || now - alarmNoticeStart >= 2200) {
            alarmNotice = false;
        }
        if (preview != IdleAnimations::count
            && (tapped || voiceState != Avatar::State::Idle || now - previewStart >= IdleAnimations::duration(preview))) {
            preview = IdleAnimations::count;
            previewName = nullptr;
            arcadeSince = now;
            Serial.println("ARCADE stopped");
        }
        if (nightMode && now - lastNightCheck >= 30000) {
            updateLight(now);
        }
        const bool waking = autoSleep && tapped;
        if (tapped || (voiceActive && voiceState != Avatar::State::Idle)) {
            arcadeSince = lastUse = now;
            autoSleep = false;
            expressionDuration = 0;
            lastGlance = now;
        } else if (now - lastUse >= sleepAfterMs) {
            autoSleep = true;
        }

        if (personality && wasVoiceActive && !voiceActive && !browse) {
            express(Avatar::State::Offline, 1800);
        }
        if (voiceActive && personality && !autoSleep && now - lastGlance >= 18000
            && now - expressionStart >= expressionDuration) {
            express(night || now - lastUse > 49000 ? Avatar::State::Yawn : Avatar::State::Curious, 2400);
            lastGlance = now;
        }
        // A temporary face never changes the audio phase or resets the idle clock.
        if (browse) {
            standalone.advance(displayedMinute >= 0);
            autoSleep = standalone.onClock();
            selectState(standalone.face());
            if (standalone.animation(0).id == IdleAnimations::cat)
                catScene = IdleAnimations::nextCatScene(catScene, esp_random());
        } else if (expressionDuration && now - expressionStart < expressionDuration && !night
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
            if (alarmNotice && !ringing) {
                if (alarmNoticeDirty || microphoneChanged) {
                    Avatar::renderAlarmSwitch(frame, alarmNoticeMinute, Voice::alarmPending());
                    drawFrame(pcMicrophoneStreaming, false);
                    alarmNoticeDirty = false;
                    lastFrameTime = displayedArcadeTime = UINT32_MAX;
                    displayedMinute = -1;
                }
                lastDraw = drawAt;
                delay(2);
                return;
            }
            const bool sleeping = state == Avatar::State::Sleep
                && (standalone.active() ? standalone.onClock() : elapsed >= Avatar::sleepDurationMs);
            const uint32_t idleTime = drawAt - lastUse;
            const bool previewing = preview != IdleAnimations::count;
            IdleAnimations::Frame scene;
            if (previewing) scene = {preview, drawAt - previewStart};
            else if (standalone.active()) scene = standalone.animation(idleTime);
            else if (!night && !ringing && voiceState == Avatar::State::Idle)
                scene = animations.game(drawAt - arcadeSince);
            if (catShown && (scene.id != IdleAnimations::count || !sleeping || night || ringing)) {
                catShown = false;
                Serial.println("IDLE stopped");
            }
            if (automaticGame != IdleAnimations::count && (previewing || scene.id != automaticGame)) {
                automaticGame = IdleAnimations::count;
                Serial.println("IDLE stopped");
            }
            if (scene.id != IdleAnimations::count) {
                // Use the display loop's actual elapsed time for fast motion, without
                // snapping the same frame to both the 33 ms and the 65 ms clocks.
                const bool duel = scene.id == static_cast<unsigned>(Avatar::ArcadeGame::Duel);
                const auto game = static_cast<Avatar::ArcadeGame>(scene.id);
                const bool astres = game == Avatar::ArcadeGame::Quest3D;
                const bool smooth = Avatar::compactArcade(game) || game == Avatar::ArcadeGame::Quest || astres;
                const uint32_t arcadeTime = smooth ? scene.elapsed : scene.elapsed / arcadeFrameIntervalMs * arcadeFrameIntervalMs;
                if (arcadeTime != displayedArcadeTime || scene.id != displayedAnimation || microphoneChanged) {
                    const bool doublePixels = Avatar::compactArcade(game) && !pcMicrophoneStreaming;
                    if (scene.id < IdleAnimations::games) {
                        const bool alternate = duel && duelRotation.select(drawAt, scene.elapsed);
                        const uint32_t seed = game == Avatar::ArcadeGame::Fractal
                            ? fractalRotation.select(drawAt, scene.elapsed, esp_random) : 0;
                        Avatar::renderArcade(frame, game, arcadeTime, doublePixels, alternate, seed);
                    } else {
                        std::tm local{};
                        const bool validTime = Board::localClock(local);
                        Avatar::SeasonFrame weather;
                        Avatar::VisitorFrame visitor;
                        Avatar::CatFrame cat;
                        if (scene.id == IdleAnimations::cat)
                            cat = {arcadeTime, false, catScene};
                        else if (scene.id < IdleAnimations::visitors)
                            weather = {static_cast<Avatar::Season>(scene.id - IdleAnimations::games + 1), arcadeTime};
                        else
                            visitor = {static_cast<Avatar::ClockVisitor>(scene.id - IdleAnimations::visitors + 1), arcadeTime, 0, 0};
                        Avatar::renderClock(frame, validTime ? local.tm_hour : -1, local.tm_min, Voice::alarmPending()
                            ? Avatar::ClockBell::Pending : Avatar::ClockBell::Hidden, 0, weather, visitor, cat);
                    }
                    drawFrame(pcMicrophoneStreaming, doublePixels);
                    if (ready && duel) ++duelFrames;
                    if (ready && astres) ++astresFrames;
                    if (ready && game == Avatar::ArcadeGame::Fractal) ++fractalFrames;
                    if (ready && previewing && previewName && arcadeTime >= 520) {
                        Serial.printf("ARCADE shown %s\n", previewName);
                        previewName = nullptr;
                    } else if (ready && !previewing && automaticGame != scene.id && arcadeTime >= 520) {
                        automaticGame = scene.id;
                        Serial.printf("IDLE shown %s\n", IdleAnimations::name(scene.id));
                    }
                    displayedArcadeTime = arcadeTime;
                    displayedAnimation = scene.id;
                    displayedMinute = -1;
                    lastFrameTime = UINT32_MAX;
                }
                lastDraw = drawAt;
                delay(2);
                return;
            }
            displayedArcadeTime = UINT32_MAX;

            std::tm local = {};
            const bool validTime = (ringing || sleeping) && Board::localClock(local);
            if (validTime || (sleeping && standalone.active())) {
                if (displayedMinute < 0 || night || ringing) clockVisibleSince = drawAt;
                auto cat = animations.catFrame(drawAt - clockVisibleSince);
                const bool catActive = cat.elapsedMs < Avatar::catDurationMs;
                if (catActive) {
                    if (!catShown) catScene = IdleAnimations::nextCatScene(catScene, esp_random());
                    cat.scene = catScene;
                    cat.elapsedMs = cat.elapsedMs / clockOverlayFrameIntervalMs * clockOverlayFrameIntervalMs;
                }
                const int minute = validTime ? local.tm_hour * 60 + local.tm_min : -2;
                const auto bell = ringing ? Avatar::ClockBell::Ringing
                    : Voice::alarmPending() ? Avatar::ClockBell::Pending : Avatar::ClockBell::Hidden;
                const uint32_t bellTime = ringing ? elapsed / bellFrameInterval * bellFrameInterval : 0;
                const uint32_t seasonIntervalMs = animations.season * 1000;
                const uint32_t phase = idleTime % seasonIntervalMs;
                const auto season = Avatar::seasonForMonth(local.tm_mon);
                const bool animateSeason = sleeping && !night && !ringing && idleTime >= seasonIntervalMs
                    && animations.includes(IdleAnimations::games + static_cast<unsigned>(season) - 1)
                    && phase < Avatar::seasonDurationMs;
                const uint32_t seasonTime = animateSeason
                    ? phase / clockOverlayFrameIntervalMs * clockOverlayFrameIntervalMs
                    : UINT32_MAX;
                const uint32_t clockAge = sleeping ? (standalone.active() ? elapsed : elapsed - Avatar::sleepDurationMs) : 0;
                const uint32_t visitorIntervalMs = animations.visitor * 1000;
                const uint32_t visitorPhase = clockAge % visitorIntervalMs;
                Avatar::VisitorFrame visitor = displayedVisitor;
                const auto character = Avatar::visitorForMonth(local.tm_mon);
                visitor.visitor = !night && !ringing && clockAge >= visitorIntervalMs && visitorPhase < Avatar::visitorDurationMs
                    && animations.includes(IdleAnimations::visitors + static_cast<unsigned>(character) - 1)
                    ? character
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
                    || cat.elapsedMs != displayedCat.elapsedMs || cat.mirrored != displayedCat.mirrored
                    || cat.scene != displayedCat.scene
                    || microphoneChanged) {
                    const Avatar::SeasonFrame weather = animateSeason
                        ? Avatar::SeasonFrame{season, seasonTime}
                        : Avatar::SeasonFrame{};
                    Avatar::renderClock(frame, validTime ? local.tm_hour : -1, local.tm_min, bell, bellTime, weather, visitor, cat);
                    drawFrame(pcMicrophoneStreaming, false);
                    if (ready) {
                        displayedMinute = minute;
                        displayedBell = bell;
                        displayedBellTime = bellTime;
                        displayedSeasonTime = seasonTime;
                        displayedVisitor = visitor;
                        displayedCat = cat;
                        if (catShown != catActive) {
                            catShown = catActive;
                            Serial.println(catShown ? "IDLE shown cat" : "IDLE stopped");
                        }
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
                drawFrame(pcMicrophoneStreaming, false);
            }
        }
    }
    delay(2);
}
