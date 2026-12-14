// display.h: ILI9341 + XPT2046 via TFT_eSPI, wired into LVGL 8.3.
#pragma once

#include <TFT_eSPI.h>

extern TFT_eSPI tft;

namespace display {

// Inits the panel (landscape 320x240), loads or runs touch calibration
// (touch the screen during the boot splash to force recalibration),
// then starts LVGL with a partial draw buffer.
void begin();
bool touchCalibrated();

}  // namespace display
