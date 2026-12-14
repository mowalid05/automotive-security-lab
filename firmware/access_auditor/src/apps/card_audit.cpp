// Card audit: identify a 13.56 MHz ISO 14443A card from its ATQA/SAK and
// log one row per new card (UID stored only as a salted hash).
#include <Arduino.h>

#include "apps.h"
#include "card_classifier.h"
#include "drivers/gps.h"
#include "drivers/storage.h"
#include "hw.h"
#include "ui/ui.h"

namespace apps {

namespace {

struct Ctx {
  lv_obj_t* ta = nullptr;
  lv_obj_t* status = nullptr;
  lv_obj_t* family = nullptr;
  lv_obj_t* meta = nullptr;
  lv_obj_t* weakness = nullptr;
  lv_obj_t* advice = nullptr;
  bool detecting = false;
  uint32_t lastHash = 0;
  uint32_t lastSeen = 0;
  uint32_t nextTry = 0;
  uint32_t salt = 0;
};
Ctx g;

void show(const PN532::Target& t) {
  using namespace auditcore;
  CardInfo info = classifyCard(t.atqa, t.sak, t.uid, t.uidLen);
  lv_label_set_text(g.family, info.family);
  lv_obj_set_style_text_color(g.family, ui::riskColor(info.risk), 0);
  lv_label_set_text_fmt(g.meta, "Risk: %s   ATQA %04X  SAK %02X  UID %d bytes%s%s", riskName(info.risk), t.atqa,
                        t.sak, t.uidLen, info.randomUid ? " (random)" : "", t.atsLen ? "  ATS" : "");
  lv_label_set_text(g.weakness, info.weakness);
  lv_label_set_text_fmt(g.advice, "%s If the reader checks only the UID, any card can be cloned.", info.advice);

  uint32_t h = hashUid(t.uid, t.uidLen, g.salt);
  if (h == g.lastHash) return;  // same card still on the reader: log once
  g.lastHash = h;

  String label = lv_textarea_get_text(g.ta);
  label.trim();
  ResultRow r;
  r.id = storage::nextAuditId();
  r.time = gps::isoTime();
  r.kind = "card";
  r.label = label.length() ? label : String("unlabelled");
  r.verdict = info.family;
  r.risk = riskName(info.risk);
  r.card = info.family;
  r.atqa = t.atqa;
  r.sak = t.sak;
  r.uidHash = info.randomUid ? 0 : h;
  if (gps::hasFix()) {
    r.lat = gps::lat();
    r.lon = gps::lon();
    r.sats = gps::sats();
  }
  r.note = info.weakness;
  bool saved = storage::appendResult(r);
  lv_label_set_text_fmt(g.status, "Card found. Logged as audit #%lu%s.", (unsigned long)r.id,
                        saved ? "" : " (serial only, SD missing)");
}

void cardTick() {
  uint32_t now = millis();
  if (!g.detecting) {
    if (now < g.nextTry) return;
    g.detecting = pn532.startDetect();
    if (!g.detecting) g.nextTry = now + 500;
    return;
  }
  PN532::Target t;
  int r = pn532.pollDetect(t);
  if (r == 0) return;
  g.detecting = false;
  if (r == 1) {
    g.lastSeen = now;
    show(t);
    g.nextTry = now + 400;
  } else {
    g.nextTry = now + 100;
    if (g.lastSeen && now - g.lastSeen > 2000) {
      lv_label_set_text(g.status, "Hold the next card on the reader.");
      g.lastHash = 0;  // the same card may be logged again once it was removed
      g.lastSeen = 0;
    }
  }
}

}  // namespace

void openCardAudit() {
  lv_obj_t* c = ui::newScreen("Card audit");
  if (!hw.pn532) {
    ui::wrapLabel(c, LV_SYMBOL_WARNING " PN532 not found. Set its switches to I2C, check SDA/SCL, then run Self-test.");
    return;
  }
  g.ta = lv_textarea_create(c);
  lv_textarea_set_one_line(g.ta, true);
  lv_textarea_set_max_length(g.ta, 32);
  lv_textarea_set_placeholder_text(g.ta, "label, e.g. office-door");
  lv_obj_set_width(g.ta, lv_pct(100));
  ui::attachKeyboard(g.ta);
  g.status = ui::wrapLabel(c, "Hold a card on the reader. Own cards, or with written permission.");
  g.family = ui::label(c, "", &lv_font_montserrat_20);
  g.meta = ui::wrapLabel(c, "");
  g.weakness = ui::wrapLabel(c, "");
  g.advice = ui::wrapLabel(c, "");
  g.detecting = false;
  g.lastHash = 0;
  g.lastSeen = 0;
  g.nextTry = 0;
  g.salt = storage::uidSalt();
  ui::setTick(cardTick);
}

}  // namespace apps
