// RF replay audit:
//   setup (label, frequency, presses)
//   -> capture: measure noise floor, then for each press open the capture gate
//      while RSSI is above floor + 12 dB
//   -> classify with auditcore::classifyPresses, log to SD, show the verdict
//   -> optional replay test toward the user's OWN receiver, logged as rf_replay
#include <Arduino.h>

#include <vector>

#include "apps.h"
#include "drivers/gps.h"
#include "drivers/rf_capture.h"
#include "drivers/storage.h"
#include "hw.h"
#include "replay_classifier.h"
#include "ui/ui.h"

using auditcore::Durations;

namespace apps {

namespace {

enum class St { Noise, WaitPress, Capturing, Release };

const float kFreqs[] = {315.00f, 433.92f, 868.35f};
const uint32_t kNoiseMs = 400, kReleaseMs = 600, kSilenceMs = 300, kMaxPressMs = 4000;

struct Ctx {
  // settings
  String label;
  float mhz = 433.92f;
  int wanted = 4;
  // capture state
  St st = St::Noise;
  std::vector<Durations> presses;
  long noiseSum = 0;
  int noiseN = 0;
  int threshold = -80;
  int peakRssi = -128;
  uint32_t t0 = 0, lastActive = 0, lastUi = 0;
  // result
  uint32_t auditId = 0;
  bool saved = false;
  auditcore::ReplayReport report;
  bool replayPending = false;
  // widgets
  lv_obj_t* ta = nullptr;
  lv_obj_t* ddFreq = nullptr;
  lv_obj_t* ddPresses = nullptr;
  lv_obj_t* status = nullptr;
  lv_obj_t* bar = nullptr;
  lv_obj_t* rssiLabel = nullptr;
  lv_obj_t* detail = nullptr;
};
Ctx g;

void openCapture();
void openResult();

// ---------------- setup screen ----------------
void onStart(lv_event_t*) {
  g.label = lv_textarea_get_text(g.ta);
  g.label.trim();
  if (g.label.length() == 0) g.label = "unlabelled";
  g.mhz = kFreqs[lv_dropdown_get_selected(g.ddFreq)];
  g.wanted = 3 + (int)lv_dropdown_get_selected(g.ddPresses);
  ui::navigate(openCapture);
}

// ---------------- capture screen ----------------
void stopRadio() {
  rfcap::detach();
  cc1101.idle();
}

void setStatus(const char* text) { lv_label_set_text(g.status, text); }

void finish() {
  stopRadio();
  g.report = auditcore::classifyPresses(g.presses);
  g.auditId = storage::nextAuditId();
  for (size_t i = 0; i < g.presses.size(); ++i) storage::writeSub(g.auditId, (int)i + 1, g.mhz, g.presses[i]);

  ResultRow r;
  r.id = g.auditId;
  r.time = gps::isoTime();
  r.kind = "rf";
  r.label = g.label;
  r.freqMhz = g.mhz;
  r.verdict = auditcore::verdictName(g.report.verdict);
  r.risk = auditcore::riskName(auditcore::verdictRisk(g.report.verdict));
  r.presses = (int)g.report.pressesUsed;
  r.teUs = g.report.teUs;
  r.symbols = (int)g.report.symbols;
  r.changed = (int)g.report.changedPositions;
  r.repeatsMin = (int)g.report.minRepeats;
  r.rssiDbm = g.peakRssi;
  if (gps::hasFix()) {
    r.lat = gps::lat();
    r.lon = gps::lon();
    r.sats = gps::sats();
  }
  r.note = g.report.note.c_str();
  g.saved = storage::appendResult(r);
  ui::navigate(openResult);
}

void captureTick() {
  uint32_t now = millis();
  int rssi = cc1101.rssiDbm();
  size_t got = g.presses.size();

  switch (g.st) {
    case St::Noise:
      g.noiseSum += rssi;
      g.noiseN++;
      if (now - g.t0 >= kNoiseMs) {
        int floorDbm = (int)(g.noiseSum / (g.noiseN ? g.noiseN : 1));
        g.threshold = floorDbm + 12;
        g.st = St::WaitPress;
        g.t0 = now;
        lv_label_set_text_fmt(g.status, "Press and hold the button\n(press 1 of %d)", g.wanted);
        lv_label_set_text_fmt(g.detail, "Noise floor %d dBm, trigger above %d dBm. %.2f MHz.", floorDbm,
                              g.threshold, g.mhz);
      }
      break;

    case St::WaitPress:
      if (rssi > g.threshold) {
        rfcap::setGate(true);
        g.st = St::Capturing;
        g.t0 = now;
        g.lastActive = now;
        setStatus("Capturing...");
      } else if (now - g.t0 > 20000) {
        g.t0 = now;
        lv_label_set_text_fmt(g.detail,
                              "No signal yet. Is the remote on %.2f MHz? Hold it within 30 cm of the antenna.",
                              g.mhz);
      }
      break;

    case St::Capturing:
      if (rssi > g.peakRssi) g.peakRssi = rssi;
      if (rssi > g.threshold) g.lastActive = now;
      if (now - g.lastActive > kSilenceMs || now - g.t0 > kMaxPressMs || rfcap::overflowed()) {
        rfcap::setGate(false);
        Durations raw;
        rfcap::take(raw);
        if (raw.size() < 32) {
          g.st = St::WaitPress;
          g.t0 = now;
          setStatus("Too short. Press and hold again.");
          break;
        }
        g.presses.push_back(raw);
        lv_label_set_text_fmt(g.status, "Got press %d of %d (%d edges).\nRelease the button.", (int)got + 1,
                              g.wanted, (int)raw.size());
        g.st = St::Release;
        g.t0 = now;
      }
      break;

    case St::Release:
      if (rssi > g.threshold) g.t0 = now;  // still transmitting
      if (now - g.t0 > kReleaseMs) {
        if ((int)got >= g.wanted) {
          setStatus("Analysing...");
          finish();
          return;
        }
        g.st = St::WaitPress;
        g.t0 = now;
        lv_label_set_text_fmt(g.status, "Press and hold again\n(press %d of %d)", (int)got + 1, g.wanted);
      }
      break;
  }

  if (now - g.lastUi > 150) {
    g.lastUi = now;
    lv_bar_set_value(g.bar, rssi, LV_ANIM_OFF);
    lv_label_set_text_fmt(g.rssiLabel, "RSSI %d dBm", rssi);
  }
}

void openCapture() {
  lv_obj_t* c = ui::newScreen("RF audit: capture");
  g.status = ui::label(c, "Measuring noise floor...", &lv_font_montserrat_20);
  g.bar = lv_bar_create(c);
  lv_obj_set_size(g.bar, lv_pct(100), 14);
  lv_bar_set_range(g.bar, -110, -20);
  g.rssiLabel = ui::label(c, "RSSI");
  g.detail = ui::wrapLabel(c, "");
  ui::button(c, LV_SYMBOL_CLOSE " Cancel", [](lv_event_t*) { ui::goHome(); });

  g.presses.clear();
  g.noiseSum = 0;
  g.noiseN = 0;
  g.peakRssi = -128;
  g.st = St::Noise;
  g.t0 = millis();
  g.lastUi = 0;
  cc1101.setFrequency(g.mhz);
  cc1101.rxOok();
  rfcap::attach(cc1101.gdo0());
  ui::setTick(captureTick);
  ui::setExitHook(stopRadio);
}

// ---------------- result screen ----------------
void sendCapture() {
  // replay the press whose frame repeated most often, exactly as recorded (denoised)
  size_t best = 0;
  for (size_t i = 0; i < g.report.presses.size(); ++i)
    if (g.report.presses[i].repeats > g.report.presses[best].repeats) best = i;
  if (best >= g.presses.size()) return;
  Durations sig = auditcore::denoise(g.presses[best], 100);
  int pin = cc1101.gdo0();
  cc1101.setFrequency(g.mhz);
  cc1101.txOok(0x60);
  for (size_t i = 0; i < sig.size(); ++i) {
    int32_t d = sig[i];
    uint32_t us = (uint32_t)(d < 0 ? -d : d);
    if (us > 50000) us = 50000;
    digitalWrite(pin, d > 0 ? HIGH : LOW);
    if (us >= 10000) {  // delayMicroseconds is only accurate for short waits
      delay(us / 1000);
      delayMicroseconds(us % 1000);
    } else {
      delayMicroseconds(us);
    }
  }
  digitalWrite(pin, LOW);
  cc1101.idle();
}

void logReplay(bool opened) {
  ResultRow r;
  r.id = g.auditId;
  r.time = gps::isoTime();
  r.kind = "rf_replay";
  r.label = g.label;
  r.freqMhz = g.mhz;
  r.verdict = opened ? "REPLAY OPENED" : "REPLAY FAILED";
  r.risk = opened ? "HIGH" : "LOW";
  r.note = String("classifier said ") + auditcore::verdictName(g.report.verdict);
  storage::appendResult(r);
}

void onReplayOutcome(lv_event_t* e) {
  lv_obj_t* m = lv_event_get_current_target(e);
  String txt = lv_msgbox_get_active_btn_text(m);
  lv_msgbox_close_async(m);
  if (txt == "Opened") logReplay(true);
  if (txt == "No reaction") logReplay(false);
  if (txt != "Skip") setStatus("Replay result logged.");
}

void askOutcome() {
  static const char* btns[] = {"Opened", "No reaction", "Skip", ""};
  lv_obj_t* m = lv_msgbox_create(nullptr, "Replay sent", "Did your receiver react?", btns, false);
  lv_obj_add_event_cb(m, onReplayOutcome, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_center(m);
}

void onReplayConfirm(lv_event_t* e) {
  lv_obj_t* m = lv_event_get_current_target(e);
  String txt = lv_msgbox_get_active_btn_text(m);
  lv_msgbox_close_async(m);
  if (txt == "Transmit") {
    g.replayPending = true;
    setStatus("Transmitting...");
  }
}

void onReplay(lv_event_t*) {
  static const char* btns[] = {"Transmit", "Cancel", ""};
  lv_obj_t* m = lv_msgbox_create(nullptr, "Replay test",
                                 "Send the captured press once. Only toward a receiver you own.", btns, false);
  lv_obj_add_event_cb(m, onReplayConfirm, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_center(m);
}

void resultTick() {
  if (!g.replayPending) return;
  static uint32_t requestedAt = 0;
  if (requestedAt == 0) {  // let LVGL draw "Transmitting..." first
    requestedAt = millis();
    return;
  }
  if (millis() - requestedAt < 100) return;
  requestedAt = 0;
  g.replayPending = false;
  sendCapture();
  setStatus("Replay sent.");
  askOutcome();
}

void freeCaptures() {
  g.presses.clear();
  g.presses.shrink_to_fit();
}

void openResult() {
  using namespace auditcore;
  const ReplayReport& r = g.report;
  Risk risk = verdictRisk(r.verdict);
  lv_obj_t* c = ui::newScreen("RF audit: result");

  lv_obj_t* v = ui::label(c, verdictName(r.verdict), &lv_font_montserrat_20);
  lv_obj_set_style_text_color(v, ui::riskColor(risk), 0);
  lv_obj_t* rk = ui::label(c, "");
  lv_label_set_text_fmt(rk, "Risk: %s   \"%s\"   %.2f MHz", riskName(risk), g.label.c_str(), g.mhz);

  lv_obj_t* d = ui::wrapLabel(c, "");
  lv_label_set_text_fmt(d,
                        "te %lu us, %d symbols, %d changed (%d%%), %d distinct frames, "
                        "min %d repeats/press, %d of %d presses used, peak %d dBm",
                        (unsigned long)r.teUs, (int)r.symbols, (int)r.changedPositions,
                        (int)(r.changedFraction * 100 + 0.5f), (int)r.distinctFrames, (int)r.minRepeats,
                        (int)r.pressesUsed, (int)r.pressesCaptured, g.peakRssi);
  ui::wrapLabel(c, verdictAdvice(r.verdict));
  if (!r.note.empty()) ui::wrapLabel(c, r.note.c_str());

  g.status = ui::wrapLabel(c, "");
  if (g.saved)
    lv_label_set_text_fmt(g.status, "Saved as audit #%lu on SD.", (unsigned long)g.auditId);
  else
    lv_label_set_text_fmt(g.status, "Audit #%lu: SD missing, row printed to serial only.",
                          (unsigned long)g.auditId);

  lv_obj_t* row = ui::row(c);
  if (!g.presses.empty()) ui::button(row, LV_SYMBOL_UPLOAD " Replay", onReplay);
  ui::button(row, LV_SYMBOL_REFRESH " New", [](lv_event_t*) { ui::navigate(openRfAudit); });
  ui::button(row, LV_SYMBOL_HOME, [](lv_event_t*) { ui::goHome(); });

  g.replayPending = false;
  ui::setTick(resultTick);
  ui::setExitHook(freeCaptures);
}

}  // namespace

void openRfAudit() {
  lv_obj_t* c = ui::newScreen("RF audit");
  if (!hw.cc1101) {
    ui::wrapLabel(c, LV_SYMBOL_WARNING " CC1101 not found. Check its wiring, then run Self-test.");
    return;
  }
  ui::wrapLabel(c, "Press the remote's button 3-5 times. Only audit devices you own or may test.");
  g.ta = lv_textarea_create(c);
  lv_textarea_set_one_line(g.ta, true);
  lv_textarea_set_max_length(g.ta, 32);
  lv_textarea_set_placeholder_text(g.ta, "label, e.g. garage-home");
  lv_obj_set_width(g.ta, lv_pct(100));
  if (g.label.length() && g.label != "unlabelled") lv_textarea_set_text(g.ta, g.label.c_str());
  ui::attachKeyboard(g.ta);

  lv_obj_t* row = ui::row(c);
  g.ddFreq = lv_dropdown_create(row);
  lv_dropdown_set_options(g.ddFreq, "315.00 MHz\n433.92 MHz\n868.35 MHz");
  lv_dropdown_set_selected(g.ddFreq, 1);
  lv_obj_set_width(g.ddFreq, 150);
  g.ddPresses = lv_dropdown_create(row);
  lv_dropdown_set_options(g.ddPresses, "3 presses\n4 presses\n5 presses");
  lv_dropdown_set_selected(g.ddPresses, 1);
  lv_obj_set_width(g.ddPresses, 140);

  ui::button(c, LV_SYMBOL_PLAY " Start", onStart);
}

}  // namespace apps
