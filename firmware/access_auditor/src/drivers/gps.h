// gps.h: NEO-6M on UART2, parsed with TinyGPSPlus.
#pragma once

#include <Arduino.h>

namespace gps {

void begin();
void poll();  // call every loop: feeds NMEA bytes to the parser
bool hasFix();
double lat();
double lon();
int sats();
double hdop();
uint32_t charsProcessed();
uint32_t validSentences();
String isoTime();  // UTC from GPS, or "boot+<s>s" without a fix

}  // namespace gps
