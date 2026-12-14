#include "card_classifier.h"

namespace auditcore {

namespace {

CardInfo make(const char* family, Risk risk, const char* weakness, const char* advice) {
  CardInfo c;
  c.family = family;
  c.risk = risk;
  c.weakness = weakness;
  c.advice = advice;
  c.randomUid = false;
  return c;
}

}  // namespace

CardInfo classifyCard(uint16_t atqa, uint8_t sak, const uint8_t* uid, size_t uidLen) {
  CardInfo c;
  switch (sak) {
    case 0x09:
      c = make("MIFARE Mini", Risk::High, "Crypto1 cipher is broken: keys recoverable in minutes.",
               "Migrate to DESFire EV2/EV3 with diversified AES keys.");
      break;
    case 0x08:
    case 0x88:
      c = make(sak == 0x88 ? "MIFARE Classic 1K (Infineon)" : "MIFARE Classic 1K", Risk::High,
               "Crypto1 cipher is broken: keys recoverable in minutes, card cloneable.",
               "Migrate to DESFire EV2/EV3 with diversified AES keys.");
      break;
    case 0x18:
      c = make("MIFARE Classic 4K", Risk::High,
               "Crypto1 cipher is broken: keys recoverable in minutes, card cloneable.",
               "Migrate to DESFire EV2/EV3 with diversified AES keys.");
      break;
    case 0x28:
    case 0x38:
      c = make(sak == 0x28 ? "Smart card in Classic 1K mode" : "Smart card in Classic 4K mode", Risk::High,
               "Classic-compatible mode still uses broken Crypto1.",
               "Disable Classic emulation; use the card's native secure mode.");
      break;
    case 0x10:
    case 0x11:
      c = make(sak == 0x10 ? "MIFARE Plus 2K (SL2)" : "MIFARE Plus 4K (SL2)", Risk::Medium,
               "Security level 2 keeps Crypto1 on the air interface.",
               "Switch the system to security level 3 (AES).");
      break;
    case 0x00:
      if (atqa == 0x0044)
        c = make("MIFARE Ultralight / NTAG", Risk::High,
                 "No or 32-bit password protection: data and UID are easy to copy.",
                 "Do not use for access control; use DESFire EV2/EV3.");
      else
        c = make("NFC Type 2 tag", Risk::High, "Little or no authentication: easy to copy.",
                 "Do not use for access control.");
      break;
    case 0x20:
      if (atqa == 0x0344)
        c = make("MIFARE DESFire", Risk::Low,
                 "Strong AES/3DES, if keys are diversified and the reader checks more than the UID.",
                 "Confirm EV2/EV3 (EV1 has known attacks) and diversified keys.");
      else if (atqa == 0x0004 || atqa == 0x0002 || atqa == 0x0044 || atqa == 0x0042)
        c = make("MIFARE Plus (SL3) / ISO 14443-4", Risk::Low, "AES-based when run at security level 3.",
                 "Confirm the reader does not fall back to UID-only checks.");
      else
        c = make("ISO 14443-4 smart card", Risk::Low,
                 "Smart card (bank card, eID, phone). Strong if the app authenticates.",
                 "Confirm the access system uses the card's crypto, not only the UID.");
      break;
    default:
      c = make("Unknown ISO 14443A card", Risk::Unknown, "Card type not in the table.",
               "Look up the ATQA/SAK pair in NXP AN10833.");
      break;
  }
  c.randomUid = (uid && uidLen == 4 && uid[0] == 0x08);
  return c;
}

uint32_t hashUid(const uint8_t* uid, size_t uidLen, uint32_t salt) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 4; ++i) {
    h ^= (uint8_t)(salt >> (8 * i));
    h *= 16777619u;
  }
  for (size_t i = 0; i < uidLen; ++i) {
    h ^= uid[i];
    h *= 16777619u;
  }
  return h;
}

}  // namespace auditcore
