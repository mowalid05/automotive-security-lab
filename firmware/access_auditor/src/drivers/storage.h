// storage.h: SD card dataset (results.csv + raw captures) and NVS settings.
//
// Every audit becomes one CSV row in /auditor/results.csv. RF presses are also
// saved as Flipper-compatible RAW .sub files so they open in other tools.
#pragma once

#include <Arduino.h>

#include <vector>

struct ResultRow {
  uint32_t id = 0;
  String time;
  String kind;  // rf | rf_replay | card
  String label;
  float freqMhz = 0;
  String verdict;
  String risk;
  int presses = 0;
  uint32_t teUs = 0;
  int symbols = 0;
  int changed = 0;
  int repeatsMin = 0;
  int rssiDbm = 0;
  String card;
  uint16_t atqa = 0;
  uint8_t sak = 0;
  uint32_t uidHash = 0;
  double lat = 0, lon = 0;
  int sats = 0;
  String note;
};

namespace storage {

bool begin();  // mounts SD on the display bus; NVS always works
bool ok();
uint32_t cardMB();
uint32_t nextAuditId();  // persistent counter in NVS
uint32_t uidSalt();      // random per device, created on first boot
bool appendResult(const ResultRow& r);  // also echoed to Serial as "CSV,..."
bool writeSub(uint32_t auditId, int press, float mhz, const std::vector<int32_t>& raw);

bool loadTouchCal(uint16_t cal[5]);
void saveTouchCal(const uint16_t cal[5]);

}  // namespace storage
