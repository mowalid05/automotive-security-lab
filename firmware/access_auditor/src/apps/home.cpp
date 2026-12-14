#include <Arduino.h>

#include "apps.h"
#include "drivers/gps.h"
#include "hw.h"
#include "ui/ui.h"

namespace apps {

namespace {
lv_obj_t* g_status = nullptr;
uint32_t g_lastStatus = 0;

void go(lv_event_t* e) { ui::navigate((ui::Fn)lv_event_get_user_data(e)); }

void tile(lv_obj_t* parent, const char* text, ui::Fn open) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_size(b, 96, 70);
  lv_obj_add_event_cb(b, go, LV_EVENT_CLICKED, (void*)open);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(l);
}

void homeTick() {
  if (millis() - g_lastStatus < 1000) return;
  g_lastStatus = millis();
  float v = batteryVolts();
  char bat[16] = "";
  if (v > 0) snprintf(bat, sizeof(bat), "  %.2f V", v);
  lv_label_set_text_fmt(g_status, "%s SD %s   " LV_SYMBOL_GPS " %d sats%s", LV_SYMBOL_SD_CARD,
                        hw.sd ? "ok" : "missing", gps::sats(), bat);
}
}  // namespace

void openHome() {
  lv_obj_t* c = ui::newScreen("Access Auditor", false);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_column(c, 6, 0);
  tile(c, LV_SYMBOL_WIFI "\nRF audit", openRfAudit);
  tile(c, LV_SYMBOL_EYE_OPEN "\nCard audit", openCardAudit);
  tile(c, LV_SYMBOL_SETTINGS "\nSelf-test", openSelfTest);
  tile(c, LV_SYMBOL_EYE_CLOSE "\nIR", openIr);
  tile(c, LV_SYMBOL_BLUETOOTH "\n2.4 GHz", openScan24);
  tile(c, LV_SYMBOL_GPS "\nGPS", openGps);
  g_status = ui::label(c, "");
  lv_obj_set_width(g_status, lv_pct(100));
  g_lastStatus = 0;
  ui::setTick(homeTick);
}

}  // namespace apps
