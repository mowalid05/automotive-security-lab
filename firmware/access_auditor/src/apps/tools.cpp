// Supporting tools: IR decode/replay, 2.4 GHz activity scan, GPS status.
#include <Arduino.h>

#include "apps.h"
#include "drivers/gps.h"
#include "drivers/infrared.h"
#include "drivers/radio24.h"
#include "hw.h"
#include "ui/ui.h"

namespace apps {

namespace {
lv_obj_t* g_l1 = nullptr;
lv_obj_t* g_l2 = nullptr;
lv_obj_t* g_l3 = nullptr;
uint32_t g_last = 0;

// ---------------- IR ----------------
void irTick() {
  String desc;
  if (infrared::poll(desc)) {
    lv_label_set_text(g_l1, desc.c_str());
    lv_label_set_text(g_l2, "Captured. Tap Replay to send it back.");
  }
}

void openIrImpl() {
  lv_obj_t* c = ui::newScreen("Infrared");
  ui::wrapLabel(c, "Point a remote at the IR receiver and press a button.");
  g_l1 = ui::wrapLabel(c, "waiting...");
  lv_obj_set_style_text_font(g_l1, &lv_font_montserrat_20, 0);
  g_l2 = ui::wrapLabel(c, "");
  ui::button(c, LV_SYMBOL_UPLOAD " Replay", [](lv_event_t*) {
    if (!infrared::hasLast()) return;
    infrared::replayLast();
    lv_label_set_text(g_l2, "Sent.");
  });
  ui::setTick(irTick);
}

// ---------------- 2.4 GHz ----------------
lv_obj_t* g_chart = nullptr;
lv_chart_series_t* g_series = nullptr;
uint16_t g_level[126];

void scanTick() {
  if (millis() - g_last < 40) return;
  g_last = millis();
  uint8_t hits[126];
  radio24::sweep(hits);
  int busiest = 0;
  for (int ch = 0; ch < 126; ++ch) {
    g_level[ch] = (uint16_t)(g_level[ch] * 7 / 8 + (hits[ch] ? 32 : 0));  // decaying activity, max 256
    if (g_level[ch] > g_level[busiest]) busiest = ch;
    lv_chart_set_value_by_id(g_chart, g_series, ch, g_level[ch]);
  }
  lv_chart_refresh(g_chart);
  lv_label_set_text_fmt(g_l1, "Busiest: channel %d (%d MHz)   2400 .. 2525 MHz", busiest, 2400 + busiest);
}

void openScanImpl() {
  lv_obj_t* c = ui::newScreen("2.4 GHz activity");
  if (!hw.nrf24) {
    ui::wrapLabel(c, LV_SYMBOL_WARNING " NRF24 not found. Check CE/CSN and the 10 uF capacitor, then run Self-test.");
    return;
  }
  g_chart = lv_chart_create(c);
  lv_obj_set_size(g_chart, lv_pct(100), 150);
  lv_chart_set_type(g_chart, LV_CHART_TYPE_BAR);
  lv_chart_set_point_count(g_chart, 126);
  lv_chart_set_range(g_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 256);
  lv_chart_set_div_line_count(g_chart, 0, 0);
  lv_obj_set_style_pad_column(g_chart, 0, 0);
  lv_obj_set_style_pad_column(g_chart, 0, LV_PART_ITEMS);
  g_series = lv_chart_add_series(g_chart, lv_palette_main(LV_PALETTE_CYAN), LV_CHART_AXIS_PRIMARY_Y);
  memset(g_level, 0, sizeof(g_level));
  g_l1 = ui::label(c, "");
  g_last = 0;
  ui::setTick(scanTick);
}

// ---------------- GPS ----------------
void gpsTick() {
  if (millis() - g_last < 1000) return;
  g_last = millis();
  if (gps::hasFix())
    lv_label_set_text_fmt(g_l1, "Fix: %.6f, %.6f", gps::lat(), gps::lon());
  else
    lv_label_set_text(g_l1, "No fix yet (first fix can take minutes; go outdoors)");
  lv_label_set_text_fmt(g_l2, "Satellites %d   HDOP %.1f   UTC %s", gps::sats(), gps::hdop(), gps::isoTime().c_str());
  lv_label_set_text_fmt(g_l3, "NMEA bytes %lu, valid sentences %lu", (unsigned long)gps::charsProcessed(),
                        (unsigned long)gps::validSentences());
}

void openGpsImpl() {
  lv_obj_t* c = ui::newScreen("GPS");
  g_l1 = ui::wrapLabel(c, "");
  lv_obj_set_style_text_font(g_l1, &lv_font_montserrat_20, 0);
  g_l2 = ui::wrapLabel(c, "");
  g_l3 = ui::wrapLabel(c, "");
  g_last = 0;
  ui::setTick(gpsTick);
}
}  // namespace

void openIr() { openIrImpl(); }
void openScan24() { openScanImpl(); }
void openGps() { openGpsImpl(); }

}  // namespace apps
