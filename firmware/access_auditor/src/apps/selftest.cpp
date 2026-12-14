// Self-test: one line per module, also printed to serial. Run this first after
// wiring: every module must pass before the survey starts (project gate 1).
#include <Arduino.h>

#include "apps.h"
#include "drivers/gps.h"
#include "drivers/infrared.h"
#include "drivers/storage.h"
#include "hw.h"
#include "pins.h"
#include "ui/display.h"
#include "ui/ui.h"

namespace apps {

namespace {
lv_obj_t* g_list = nullptr;
lv_obj_t* g_gpsLine = nullptr;
uint32_t g_gpsChars0 = 0, g_t0 = 0;
bool g_gpsDone = false;

lv_obj_t* line(bool ok, const char* name, const char* detail) {
  lv_obj_t* l = ui::wrapLabel(g_list, "");
  lv_label_set_recolor(l, true);
  lv_label_set_text_fmt(l, "%s %s#  %s: %s", ok ? "#4caf50" : "#f44336", ok ? LV_SYMBOL_OK : LV_SYMBOL_CLOSE, name,
                        detail);
  Serial.printf("[selftest] %-8s %s  %s\n", name, ok ? "PASS" : "FAIL", detail);
  return l;
}

void selfTestTick() {
  if (g_gpsDone || millis() - g_t0 < 3000) return;
  g_gpsDone = true;
  uint32_t got = gps::charsProcessed() - g_gpsChars0;
  bool ok = got > 0;
  char d[96];
  if (ok)
    snprintf(d, sizeof(d), "%lu NMEA bytes in 3 s, %d sats", (unsigned long)got, gps::sats());
  else
    snprintf(d, sizeof(d), "no data: check GPS TX -> GPIO%d and %d baud", PIN_GPS_RX, GPS_BAUD);
  lv_label_set_recolor(g_gpsLine, true);
  lv_label_set_text_fmt(g_gpsLine, "%s %s#  GPS: %s", ok ? "#4caf50" : "#f44336", ok ? LV_SYMBOL_OK : LV_SYMBOL_CLOSE, d);
  Serial.printf("[selftest] GPS      %s  %s\n", ok ? "PASS" : "FAIL", d);
}
}  // namespace

void openSelfTest() {
  lv_obj_t* c = ui::newScreen("Self-test");
  g_list = c;
  char d[96];

  line(true, "Display", "you are reading it");
  line(display::touchCalibrated(), "Touch", display::touchCalibrated() ? "calibrated" : "not calibrated");

  snprintf(d, sizeof(d), hw.sd ? "%lu MB card, /auditor/results.csv" : "not mounted: check CS GPIO5, card FAT32",
           (unsigned long)storage::cardMB());
  line(hw.sd, "SD", d);

  if (hw.cc1101)
    snprintf(d, sizeof(d), "version 0x%02X, RSSI %d dBm", cc1101.version(), cc1101.rssiDbm());
  else
    snprintf(d, sizeof(d), "no answer: check CS, MISO, 3.3 V");
  line(hw.cc1101, "CC1101", d);

  line(hw.nrf24, "NRF24", hw.nrf24 ? "chip connected" : "no answer: check CE/CSN, add 10 uF cap");

  if (hw.pn532)
    snprintf(d, sizeof(d), "PN5%02lX firmware %lu.%lu", (unsigned long)(pn532.firmware() >> 24),
             (unsigned long)((pn532.firmware() >> 16) & 0xFF), (unsigned long)((pn532.firmware() >> 8) & 0xFF));
  else
    snprintf(d, sizeof(d), "no answer: switches to I2C, SDA 21 / SCL 22");
  line(hw.pn532, "PN532", d);

  bool irOk = infrared::receiverIdleHigh();
  line(irOk, "IR RX", irOk ? "receiver idles high" : "output low: check receiver power and pin");

  float v = batteryVolts();
  if (v < 0)
    line(true, "Battery", "sense divider not fitted (optional)");
  else {
    snprintf(d, sizeof(d), "%.2f V", v);
    line(v > 3.4f, "Battery", d);
  }

  g_gpsLine = ui::wrapLabel(c, "...  GPS: listening for 3 s");
  g_gpsChars0 = gps::charsProcessed();
  g_t0 = millis();
  g_gpsDone = false;

  ui::button(c, LV_SYMBOL_REFRESH " Retry missing modules", [](lv_event_t*) {
    hwRetryMissing();
    ui::navigate(openSelfTest);
  });
  ui::setTick(selfTestTick);
}

}  // namespace apps
