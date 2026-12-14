// infrared.h: decode IR remotes and replay the last capture as raw timings.
#pragma once

#include <Arduino.h>

namespace infrared {

void begin();
bool poll(String& description);  // true when a new code was decoded
bool hasLast();
void replayLast();
bool receiverIdleHigh();  // self-test: an idle receiver module outputs HIGH

}  // namespace infrared
