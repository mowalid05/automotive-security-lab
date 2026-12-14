// cc1101.h: minimal CC1101 driver for asynchronous OOK receive and transmit.
//
// In asynchronous serial mode the CC1101 does no packet handling at all:
//   RX: the demodulated on/off signal appears live on GDO0 (an output).
//   TX: whatever level the MCU drives onto GDO0 switches the carrier on/off.
// That is exactly what a protocol-agnostic auditor needs: raw edge timings.
#pragma once

#include <Arduino.h>
#include <SPI.h>

class CC1101 {
 public:
  bool begin(SPIClass* spi, int csPin, int gdo0Pin, int misoPin);
  bool present() const { return present_; }
  uint8_t version() const { return version_; }

  // Valid bands: 300-348, 387-464, 779-928 MHz. Returns false if out of band.
  bool setFrequency(float mhz);
  float frequency() const { return freqMhz_; }

  void rxOok();                        // async OOK RX: demodulated data on GDO0
  void txOok(uint8_t paLevel = 0x60);  // async OOK TX: drive GDO0 (0x60 ~ 0 dBm at 433 MHz)
  void idle();
  int rssiDbm();
  uint8_t marcState();
  int gdo0() const { return gdo0_; }

 private:
  void select();
  void deselect();
  bool waitMiso();
  void reset();
  void strobe(uint8_t s);
  void writeReg(uint8_t addr, uint8_t v);
  uint8_t readReg(uint8_t addr);
  uint8_t readStatus(uint8_t addr);
  void writePaTable(uint8_t level);

  SPIClass* spi_ = nullptr;
  int cs_ = -1, gdo0_ = -1, miso_ = -1;
  bool present_ = false;
  uint8_t version_ = 0;
  float freqMhz_ = 433.92f;
};
