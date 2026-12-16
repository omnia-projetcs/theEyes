#pragma once

#include <stdint.h>
#include "Avatar.h"

namespace Voice {
void begin();
bool runCommand(const char *command);
bool active();
bool pcMicrophoneStreaming();
bool alarmPending();
bool alarmRinging();
bool toggleAlarm();
int alarmMinute();
void tick(uint32_t now, bool tapped);
Avatar::State state();
float level(uint32_t now);
}
