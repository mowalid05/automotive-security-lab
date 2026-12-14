#include "storage.h"

#include <Preferences.h>
#include <SD.h>
#include <SPI.h>

#include "pins.h"

namespace storage {

namespace {
bool g_ok = false;
const char* kDir = "/auditor";
const char* kCapDir = "/auditor/captures";
const char* kCsv = "/auditor/results.csv";
const char* kHeader =
    "id,time,kind,label,freq_mhz,verdict,risk,presses,te_us,symbols,changed,repeats_min,"
    "rssi_dbm,card,atqa,sak,uid_hash,lat,lon,sats,note";

String q(const String& s) {  // CSV-quote a text field
  String t = s;
  t.replace("\"", "'");
  t.replace("\n", " ");
  return "\"" + t + "\"";
}

String hex(uint32_t v, int digits) {
  char b[12];
  snprintf(b, sizeof(b), "%0*lX", digits, (unsigned long)v);
  return String(b);
}
}  // namespace

bool begin() {
  g_ok = SD.begin(PIN_SD_CS, SPI, 20000000);
  if (!g_ok) return false;
  if (!SD.exists(kDir)) SD.mkdir(kDir);
  if (!SD.exists(kCapDir)) SD.mkdir(kCapDir);
  if (!SD.exists(kCsv)) {
    File f = SD.open(kCsv, FILE_WRITE);
    if (f) {
      f.println(kHeader);
      f.close();
    }
  }
  return true;
}

bool ok() { return g_ok; }

uint32_t cardMB() { return g_ok ? (uint32_t)(SD.cardSize() / (1024ULL * 1024ULL)) : 0; }

uint32_t nextAuditId() {
  Preferences p;
  p.begin("auditor", false);
  uint32_t id = p.getUInt("next_id", 1);
  p.putUInt("next_id", id + 1);
  p.end();
  return id;
}

uint32_t uidSalt() {
  Preferences p;
  p.begin("auditor", false);
  uint32_t s = p.getUInt("uid_salt", 0);
  if (s == 0) {
    s = esp_random() | 1;
    p.putUInt("uid_salt", s);
  }
  p.end();
  return s;
}

bool appendResult(const ResultRow& r) {
  String line;
  line.reserve(256);
  line += String(r.id) + "," + q(r.time) + "," + r.kind + "," + q(r.label) + ",";
  line += (r.freqMhz > 0 ? String(r.freqMhz, 2) : String("")) + "," + q(r.verdict) + "," + r.risk + ",";
  line += String(r.presses) + "," + String(r.teUs) + "," + String(r.symbols) + "," + String(r.changed) + ",";
  line += String(r.repeatsMin) + "," + String(r.rssiDbm) + "," + q(r.card) + ",";
  line += (r.kind == "card" ? hex(r.atqa, 4) + "," + hex(r.sak, 2) + "," + hex(r.uidHash, 8) : String(",,")) + ",";
  line += (r.sats > 0 ? String(r.lat, 6) + "," + String(r.lon, 6) : String(",")) + "," + String(r.sats) + ",";
  line += q(r.note);
  Serial.print("CSV,");
  Serial.println(line);
  if (!g_ok) return false;
  File f = SD.open(kCsv, FILE_APPEND);
  if (!f) return false;
  f.println(line);
  f.close();
  return true;
}

bool writeSub(uint32_t auditId, int press, float mhz, const std::vector<int32_t>& raw) {
  if (!g_ok || raw.empty()) return false;
  char path[64];
  snprintf(path, sizeof(path), "%s/rf_%04lu_p%d.sub", kCapDir, (unsigned long)auditId, press);
  File f = SD.open(path, FILE_WRITE);
  if (!f) return false;
  f.println("Filetype: Flipper SubGhz RAW File");
  f.println("Version: 1");
  f.printf("Frequency: %lu\n", (unsigned long)(mhz * 1e6f + 0.5f));
  f.println("Preset: FuriHalSubGhzPresetOok650Async");
  f.println("Protocol: RAW");
  for (size_t i = 0; i < raw.size(); i += 256) {
    f.print("RAW_Data:");
    for (size_t j = i; j < raw.size() && j < i + 256; ++j) f.printf(" %ld", (long)raw[j]);
    f.println();
  }
  f.close();
  return true;
}

bool loadTouchCal(uint16_t cal[5]) {
  Preferences p;
  p.begin("auditor", true);
  size_t n = p.getBytes("touch_cal", cal, 5 * sizeof(uint16_t));
  p.end();
  return n == 5 * sizeof(uint16_t);
}

void saveTouchCal(const uint16_t cal[5]) {
  Preferences p;
  p.begin("auditor", false);
  p.putBytes("touch_cal", cal, 5 * sizeof(uint16_t));
  p.end();
}

}  // namespace storage
