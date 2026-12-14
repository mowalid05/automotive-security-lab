// rf_capture.h: interrupt-driven edge timing capture on the CC1101 GDO0 pin.
// Records signed microsecond durations (+ high, - low) only while the gate is
// open; the RF audit app opens the gate when the RSSI rises above the noise floor.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

namespace rfcap {

void attach(int pin);
void detach();
void setGate(bool open);  // opening the gate clears the buffer
size_t count();
bool overflowed();
void take(std::vector<int32_t>& out);  // copy out and clear

}  // namespace rfcap
