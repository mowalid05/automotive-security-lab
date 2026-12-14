#include "pn532.h"

namespace {
const uint8_t kAddr = 0x24;  // 7-bit I2C address
const uint8_t kHostToPn = 0xD4, kPnToHost = 0xD5;
const uint8_t kCmdGetFirmware = 0x02, kCmdSamConfig = 0x14, kCmdRfConfig = 0x32;
const uint8_t kCmdInList = 0x4A;
}  // namespace

bool PN532::writeCommand(const uint8_t* cmd, size_t len) {
  uint8_t frameLen = (uint8_t)(len + 1);  // TFI + command bytes
  uint8_t sum = kHostToPn;
  wire_->beginTransmission(kAddr);
  wire_->write((uint8_t)0x00);  // preamble
  wire_->write((uint8_t)0x00);  // start code
  wire_->write((uint8_t)0xFF);
  wire_->write(frameLen);
  wire_->write((uint8_t)(~frameLen + 1));  // LCS: LEN + LCS = 0
  wire_->write(kHostToPn);
  for (size_t i = 0; i < len; ++i) {
    wire_->write(cmd[i]);
    sum += cmd[i];
  }
  wire_->write((uint8_t)(~sum + 1));  // DCS: TFI + data + DCS = 0
  wire_->write((uint8_t)0x00);        // postamble
  return wire_->endTransmission() == 0;
}

bool PN532::isReady() {
  if (wire_->requestFrom(kAddr, (uint8_t)1) != 1) return false;
  return (wire_->read() & 0x01) != 0;
}

bool PN532::waitReady(uint32_t timeoutMs) {
  uint32_t t0 = millis();
  while (!isReady()) {
    if (millis() - t0 > timeoutMs) return false;
    delay(2);
  }
  return true;
}

bool PN532::readAck() {
  if (!waitReady(30)) return false;
  static const uint8_t kAck[6] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};
  if (wire_->requestFrom(kAddr, (uint8_t)7) != 7) return false;
  wire_->read();  // status byte
  for (int i = 0; i < 6; ++i)
    if (wire_->read() != kAck[i]) return false;
  return true;
}

// Returns the number of data bytes after TFI and CMD+1, or -1 on error.
int PN532::readResponse(uint8_t cmd, uint8_t* out, size_t maxLen) {
  uint8_t buf[64];
  size_t want = maxLen + 9 < sizeof(buf) ? maxLen + 9 : sizeof(buf);
  size_t got = wire_->requestFrom(kAddr, (uint8_t)want);
  for (size_t i = 0; i < got; ++i) buf[i] = wire_->read();
  // buf: status, 00, 00, FF, LEN, LCS, D5, CMD+1, data..., DCS, 00
  if (got < 9 || !(buf[0] & 0x01)) return -1;
  if (buf[1] != 0x00 || buf[2] != 0x00 || buf[3] != 0xFF) return -1;
  uint8_t len = buf[4];
  if ((uint8_t)(len + buf[5]) != 0) return -1;
  if (buf[6] != kPnToHost || buf[7] != (uint8_t)(cmd + 1)) return -1;
  int n = (int)len - 2;
  if (n < 0 || (size_t)n > maxLen || (size_t)(8 + n) > got) return -1;
  memcpy(out, buf + 8, n);
  return n;
}

int PN532::command(const uint8_t* cmd, size_t len, uint8_t* out, size_t maxLen, uint32_t timeoutMs) {
  if (!writeCommand(cmd, len) || !readAck()) return -1;
  if (!waitReady(timeoutMs)) return -1;
  return readResponse(cmd[0], out, maxLen);
}

bool PN532::begin(TwoWire* wire) {
  wire_ = wire;
  present_ = false;
  uint8_t fw[8];
  const uint8_t getFw[] = {kCmdGetFirmware};
  for (int attempt = 0; attempt < 3 && !present_; ++attempt) {
    int n = command(getFw, sizeof(getFw), fw, sizeof(fw), 100);
    if (n >= 4) {
      firmware_ = ((uint32_t)fw[0] << 24) | ((uint32_t)fw[1] << 16) | ((uint32_t)fw[2] << 8) | fw[3];
      present_ = true;
    } else {
      delay(50);
    }
  }
  if (!present_) return false;
  uint8_t resp[4];
  // SAM configuration: normal mode, 1 s timeout, use IRQ
  const uint8_t sam[] = {kCmdSamConfig, 0x01, 0x14, 0x01};
  command(sam, sizeof(sam), resp, sizeof(resp), 100);
  // Max retries: ATR 0xFF, PSL 0x01, passive activation 0x02 -> InList returns quickly when no card
  const uint8_t retries[] = {kCmdRfConfig, 0x05, 0xFF, 0x01, 0x02};
  command(retries, sizeof(retries), resp, sizeof(resp), 100);
  return true;
}

bool PN532::startDetect() {
  if (!present_) return false;
  const uint8_t inList[] = {kCmdInList, 0x01, 0x00};  // 1 target, 106 kbps type A
  detecting_ = writeCommand(inList, sizeof(inList)) && readAck();
  detectStartMs_ = millis();
  return detecting_;
}

int PN532::pollDetect(Target& t) {
  if (!detecting_) return -1;
  if (!isReady()) {
    if (millis() - detectStartMs_ > 1500) {
      detecting_ = false;
      return -1;
    }
    return 0;
  }
  detecting_ = false;
  uint8_t d[48];
  int n = readResponse(kCmdInList, d, sizeof(d));
  // d: NbTg, Tg, ATQA(2), SAK, UIDlen, UID..., [ATSlen, ATS...]
  if (n < 6 || d[0] == 0) return -1;
  t.atqa = ((uint16_t)d[2] << 8) | d[3];
  t.sak = d[4];
  t.uidLen = d[5] > sizeof(t.uid) ? sizeof(t.uid) : d[5];
  if (6 + t.uidLen > n) return -1;
  memcpy(t.uid, d + 6, t.uidLen);
  t.atsLen = 0;
  int atsAt = 6 + t.uidLen;
  if (atsAt < n) {
    uint8_t atsLen = d[atsAt];
    if (atsLen > sizeof(t.ats)) atsLen = sizeof(t.ats);
    if (atsAt + atsLen <= n) {
      memcpy(t.ats, d + atsAt, atsLen);
      t.atsLen = atsLen;
    }
  }
  return 1;
}
