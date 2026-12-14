#include "gps.h"

#include <TinyGPSPlus.h>

#include "pins.h"

namespace gps {

namespace {
TinyGPSPlus g_gps;
HardwareSerial& g_port = Serial2;
}  // namespace

void begin() { g_port.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX); }

void poll() {
  while (g_port.available()) g_gps.encode(g_port.read());
}

bool hasFix() { return g_gps.location.isValid() && g_gps.location.age() < 5000; }
double lat() { return g_gps.location.lat(); }
double lon() { return g_gps.location.lng(); }
int sats() { return g_gps.satellites.isValid() ? (int)g_gps.satellites.value() : 0; }
double hdop() { return g_gps.hdop.isValid() ? g_gps.hdop.hdop() : 0.0; }
uint32_t charsProcessed() { return g_gps.charsProcessed(); }
uint32_t validSentences() { return g_gps.passedChecksum(); }

String isoTime() {
  if (g_gps.date.isValid() && g_gps.time.isValid() && g_gps.date.year() >= 2024) {
    char b[24];
    snprintf(b, sizeof(b), "%04d-%02d-%02dT%02d:%02d:%02dZ", g_gps.date.year(), g_gps.date.month(),
             g_gps.date.day(), g_gps.time.hour(), g_gps.time.minute(), g_gps.time.second());
    return String(b);
  }
  return "boot+" + String(millis() / 1000) + "s";
}

}  // namespace gps
