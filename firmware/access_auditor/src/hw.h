// hw.h: one place that owns the buses and brings every module up.
// A missing module never stops boot: its flag stays false and the UI says so.
#pragma once

#include <Arduino.h>
#include <SPI.h>

#include "drivers/cc1101.h"
#include "drivers/pn532.h"

struct HwStatus {
  bool sd = false;
  bool cc1101 = false;
  bool nrf24 = false;
  bool pn532 = false;
  bool touchCalibrated = false;
};

extern HwStatus hw;
extern CC1101 cc1101;
extern PN532 pn532;

SPIClass* radioSpi();
void hwBegin();         // after the display is up (SD shares its bus)
void hwRetryMissing();  // re-probe modules that failed (used by self-test)
float batteryVolts();   // < 0 if no divider is fitted
