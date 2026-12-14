// Access Auditor: entry point.
//
// Boot order matters: the display starts first (it owns the SPI bus the SD
// card shares), then every other module is probed. A missing module never
// blocks boot; the Self-test screen shows what is missing.
#include <Arduino.h>
#include <lvgl.h>

#include "apps/apps.h"
#include "drivers/gps.h"
#include "hw.h"
#include "ui/display.h"
#include "ui/ui.h"

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[boot] Access Auditor");
  display::begin();
  hwBegin();
  hw.touchCalibrated = display::touchCalibrated();
  ui::navigate(apps::openHome);
}

void loop() {
  gps::poll();
  ui::service();
  lv_timer_handler();
  delay(2);
}
