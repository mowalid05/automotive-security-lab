// pn532.h: minimal PN532 driver over I2C, enough to identify ISO 14443A cards.
//
// Frame format (host -> PN532):
//   00 00 FF LEN LCS D4 CMD DATA... DCS 00
// The PN532 answers with an ACK frame, then (when ready) the response frame
// with TFI D5 and CMD+1. Over I2C every read starts with a status byte
// (bit 0 = ready).
#pragma once

#include <Arduino.h>
#include <Wire.h>

class PN532 {
 public:
  struct Target {
    uint16_t atqa = 0;
    uint8_t sak = 0;
    uint8_t uid[10] = {0};
    uint8_t uidLen = 0;
    uint8_t ats[32] = {0};
    uint8_t atsLen = 0;
  };

  bool begin(TwoWire* wire);
  bool present() const { return present_; }
  // IC << 24 | version << 16 | revision << 8 | support
  uint32_t firmware() const { return firmware_; }

  // Non-blocking card detection: start, then poll from the UI loop.
  bool startDetect();
  int pollDetect(Target& t);  // 0 = still waiting, 1 = card found, -1 = no card / error

 private:
  bool writeCommand(const uint8_t* cmd, size_t len);
  bool isReady();
  bool waitReady(uint32_t timeoutMs);
  bool readAck();
  int readResponse(uint8_t cmd, uint8_t* out, size_t maxLen);
  int command(const uint8_t* cmd, size_t len, uint8_t* out, size_t maxLen, uint32_t timeoutMs);

  TwoWire* wire_ = nullptr;
  bool present_ = false;
  bool detecting_ = false;
  uint32_t detectStartMs_ = 0;
  uint32_t firmware_ = 0;
};
