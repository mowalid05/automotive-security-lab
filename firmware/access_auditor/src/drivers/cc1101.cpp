#include "cc1101.h"

namespace {

// command strobes
const uint8_t kSRES = 0x30, kSRX = 0x34, kSTX = 0x35, kSIDLE = 0x36;
// header bits
const uint8_t kRead = 0x80, kBurst = 0x40;
// registers used directly
const uint8_t kFREQ2 = 0x0D, kFREQ1 = 0x0E, kFREQ0 = 0x0F, kPATABLE = 0x3E;
// status registers (read with the burst bit set)
const uint8_t kPARTNUM = 0x30, kVERSION = 0x31, kRSSI = 0x34, kMARCSTATE = 0x35;

struct RegVal {
  uint8_t reg, val;
};

// OOK, asynchronous serial mode, 650 kHz RX bandwidth (wide on purpose: unknown
// remotes are often off-centre). Same idea as the common "AM650" preset.
const RegVal kOokAsync[] = {
    {0x00, 0x2E},  // IOCFG2: GDO2 high-Z (unused)
    {0x01, 0x2E},  // IOCFG1: GDO1 high-Z (pin shared with SO)
    {0x02, 0x0D},  // IOCFG0: GDO0 = async serial data out (RX)
    {0x03, 0x47},  // FIFOTHR
    {0x08, 0x32},  // PKTCTRL0: async serial mode, infinite length, no CRC
    {0x0A, 0x00},  // CHANNR
    {0x0B, 0x06},  // FSCTRL1: IF frequency
    {0x0C, 0x00},  // FSCTRL0
    {0x10, 0x17},  // MDMCFG4: RX BW 650 kHz
    {0x11, 0x32},  // MDMCFG3
    {0x12, 0x30},  // MDMCFG2: ASK/OOK, no sync word
    {0x13, 0x00},  // MDMCFG1
    {0x14, 0x00},  // MDMCFG0
    {0x15, 0x47},  // DEVIATN (unused for OOK)
    {0x17, 0x30},  // MCSM1
    {0x18, 0x18},  // MCSM0: auto-calibrate on IDLE -> RX/TX
    {0x19, 0x18},  // FOCCFG
    {0x1A, 0x6C},  // BSCFG
    {0x1B, 0x07},  // AGCCTRL2
    {0x1C, 0x00},  // AGCCTRL1
    {0x1D, 0x91},  // AGCCTRL0: OOK-friendly AGC
    {0x20, 0xFB},  // WORCTRL
    {0x21, 0xB6},  // FREND1
    {0x22, 0x11},  // FREND0: PA_POWER=1 -> PATABLE[0] for "off", PATABLE[1] for "on"
    {0x23, 0xE9},  // FSCAL3
    {0x24, 0x2A},  // FSCAL2
    {0x25, 0x00},  // FSCAL1
    {0x26, 0x1F},  // FSCAL0
    {0x29, 0x59},  // FSTEST
    {0x2C, 0x81},  // TEST2
    {0x2D, 0x35},  // TEST1
    {0x2E, 0x09},  // TEST0
};

const SPISettings kSpi(4000000, MSBFIRST, SPI_MODE0);

}  // namespace

void CC1101::select() {
  spi_->beginTransaction(kSpi);
  digitalWrite(cs_, LOW);
  waitMiso();
}

void CC1101::deselect() {
  digitalWrite(cs_, HIGH);
  spi_->endTransaction();
}

// After CS goes low the chip pulls SO low once its crystal is running.
bool CC1101::waitMiso() {
  uint32_t t0 = micros();
  while (digitalRead(miso_)) {
    if (micros() - t0 > 5000) return false;
  }
  return true;
}

void CC1101::reset() {
  // manual power-on reset sequence from the datasheet (section 19.1.2)
  digitalWrite(cs_, HIGH);
  delayMicroseconds(5);
  digitalWrite(cs_, LOW);
  delayMicroseconds(10);
  digitalWrite(cs_, HIGH);
  delayMicroseconds(45);
  select();
  spi_->transfer(kSRES);
  waitMiso();
  deselect();
  delay(1);
}

void CC1101::strobe(uint8_t s) {
  select();
  spi_->transfer(s);
  deselect();
}

void CC1101::writeReg(uint8_t addr, uint8_t v) {
  select();
  spi_->transfer(addr);
  spi_->transfer(v);
  deselect();
}

uint8_t CC1101::readReg(uint8_t addr) {
  select();
  spi_->transfer(addr | kRead);
  uint8_t v = spi_->transfer(0);
  deselect();
  return v;
}

uint8_t CC1101::readStatus(uint8_t addr) {
  select();
  spi_->transfer(addr | kRead | kBurst);
  uint8_t v = spi_->transfer(0);
  deselect();
  return v;
}

void CC1101::writePaTable(uint8_t level) {
  select();
  spi_->transfer(kPATABLE | kBurst);
  spi_->transfer(0x00);   // PATABLE[0]: carrier off
  spi_->transfer(level);  // PATABLE[1]: carrier on
  deselect();
}

bool CC1101::begin(SPIClass* spi, int csPin, int gdo0Pin, int misoPin) {
  spi_ = spi;
  cs_ = csPin;
  gdo0_ = gdo0Pin;
  miso_ = misoPin;
  pinMode(cs_, OUTPUT);
  digitalWrite(cs_, HIGH);
  pinMode(gdo0_, INPUT);

  reset();
  uint8_t part = readStatus(kPARTNUM);
  version_ = readStatus(kVERSION);
  present_ = (part == 0x00 && version_ != 0x00 && version_ != 0xFF);
  if (!present_) return false;

  for (size_t i = 0; i < sizeof(kOokAsync) / sizeof(kOokAsync[0]); ++i)
    writeReg(kOokAsync[i].reg, kOokAsync[i].val);
  writePaTable(0x60);
  setFrequency(freqMhz_);
  idle();
  return true;
}

bool CC1101::setFrequency(float mhz) {
  bool ok = (mhz >= 300 && mhz <= 348) || (mhz >= 387 && mhz <= 464) || (mhz >= 779 && mhz <= 928);
  if (!ok) return false;
  freqMhz_ = mhz;
  if (!present_) return true;
  // FREQ = f_carrier * 2^16 / f_xosc, f_xosc = 26 MHz
  uint32_t f = (uint32_t)((double)mhz * 1e6 * 65536.0 / 26e6 + 0.5);
  strobe(kSIDLE);
  writeReg(kFREQ2, (f >> 16) & 0xFF);
  writeReg(kFREQ1, (f >> 8) & 0xFF);
  writeReg(kFREQ0, f & 0xFF);
  return true;
}

void CC1101::rxOok() {
  if (!present_) return;
  pinMode(gdo0_, INPUT);
  strobe(kSIDLE);
  strobe(kSRX);
  uint32_t t0 = millis();
  while (marcState() != 0x0D && millis() - t0 < 10) {
  }
}

void CC1101::txOok(uint8_t paLevel) {
  if (!present_) return;
  pinMode(gdo0_, INPUT);  // never fight the chip while it still drives GDO0
  strobe(kSIDLE);
  writePaTable(paLevel);
  strobe(kSTX);  // in TX, GDO0 becomes the data input
  uint32_t t0 = millis();
  while (marcState() != 0x13 && millis() - t0 < 10) {
  }
  pinMode(gdo0_, OUTPUT);
  digitalWrite(gdo0_, LOW);
}

void CC1101::idle() {
  if (!present_) return;
  pinMode(gdo0_, INPUT);
  strobe(kSIDLE);
}

int CC1101::rssiDbm() {
  if (!present_) return -128;
  uint8_t raw = readStatus(kRSSI);
  int v = raw >= 128 ? ((int)raw - 256) / 2 : raw / 2;
  return v - 74;  // RSSI offset ~74 dB at 433 MHz (datasheet table 31)
}

uint8_t CC1101::marcState() { return present_ ? (readStatus(kMARCSTATE) & 0x1F) : 0; }
