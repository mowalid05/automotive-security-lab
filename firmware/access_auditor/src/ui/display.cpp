#include "display.h"

#include <lvgl.h>

#include "drivers/storage.h"

TFT_eSPI tft;

namespace display {

namespace {
const uint16_t kW = 320, kH = 240;
lv_disp_draw_buf_t g_drawBuf;
lv_color_t g_buf[kW * 24];  // 24 lines: ~15 KB, no PSRAM needed
lv_disp_drv_t g_dispDrv;
lv_indev_drv_t g_indevDrv;
bool g_calibrated = false;

void flush(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* colors) {
  uint32_t w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  tft.startWrite();
  tft.setAddrWindow(a->x1, a->y1, w, h);
  tft.pushColors((uint16_t*)&colors->full, w * h, true);
  tft.endWrite();
  lv_disp_flush_ready(drv);
}

void readTouch(lv_indev_drv_t*, lv_indev_data_t* data) {
  uint16_t x, y;
  if (tft.getTouch(&x, &y)) {
    data->state = LV_INDEV_STATE_PR;
    data->point.x = x;
    data->point.y = y;
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

void calibrate(uint16_t cal[5]) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString("Touch calibration", kW / 2, 90, 2);
  tft.drawCentreString("Tap each corner arrow as it appears", kW / 2, 115, 2);
  tft.calibrateTouch(cal, TFT_MAGENTA, TFT_BLACK, 15);
  storage::saveTouchCal(cal);
}
}  // namespace

void begin() {
  tft.init();
  tft.setRotation(1);  // landscape, 320x240
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString("Access Auditor", kW / 2, 96, 4);
  tft.drawCentreString("touch the screen now to recalibrate", kW / 2, 140, 2);

  uint16_t cal[5];
  bool haveCal = storage::loadTouchCal(cal);
  bool forceCal = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 1500) {
    if (tft.getTouchRawZ() > 600) {
      forceCal = true;
      break;
    }
    delay(20);
  }
  if (!haveCal || forceCal) calibrate(cal);
  tft.setTouch(cal);
  g_calibrated = true;
  tft.fillScreen(TFT_BLACK);

  lv_init();
  lv_disp_draw_buf_init(&g_drawBuf, g_buf, nullptr, kW * 24);
  lv_disp_drv_init(&g_dispDrv);
  g_dispDrv.hor_res = kW;
  g_dispDrv.ver_res = kH;
  g_dispDrv.flush_cb = flush;
  g_dispDrv.draw_buf = &g_drawBuf;
  lv_disp_drv_register(&g_dispDrv);

  lv_indev_drv_init(&g_indevDrv);
  g_indevDrv.type = LV_INDEV_TYPE_POINTER;
  g_indevDrv.read_cb = readTouch;
  lv_indev_drv_register(&g_indevDrv);
}

bool touchCalibrated() { return g_calibrated; }

}  // namespace display
