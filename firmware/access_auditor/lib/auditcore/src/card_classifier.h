// card_classifier.h: map an ISO 14443A card's ATQA / SAK to its family and
// a known weakness. Pure C++11, unit-tested on a PC.
//
// The PN532 returns ATQA (SENS_RES, 2 bytes), SAK (SEL_RES, 1 byte) and the UID
// for every 13.56 MHz type-A card it selects. SAK alone already separates the
// broken MIFARE Classic family from ISO 14443-4 smart cards such as DESFire.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "replay_classifier.h"  // Risk

namespace auditcore {

struct CardInfo {
  const char* family;
  Risk risk;
  const char* weakness;
  const char* advice;
  bool randomUid;  // 4-byte UID starting 0x08 = random per session (cannot identify the card)
};

CardInfo classifyCard(uint16_t atqa, uint8_t sak, const uint8_t* uid, size_t uidLen);

// Salted FNV-1a hash so datasets never store the raw UID.
uint32_t hashUid(const uint8_t* uid, size_t uidLen, uint32_t salt);

}  // namespace auditcore
