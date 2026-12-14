#include "hw.h"

#include <Wire.h>

#include "drivers/gps.h"
#include "drivers/infrared.h"
#include "drivers/radio24.h"
#include "drivers/storage.h"
#include "pins.h"

HwStatus hw;
CC1101 cc1101;
PN532 pn532;

SPIClass* radioSpi() {
#if (PIN_RADIO_SCK == TFT_SCLK)
  return &SPI;  // radios share the display bus (global SPI, already started by TFT_eSPI)
#else
  static SPIClass bus(HSPI);
  static bool started = false;
  if (!started) {
    bus.begin(PIN_RADIO_SCK, PIN_RADIO_MISO, PIN_RADIO_MOSI, -1);
    started = true;
  }
  return &bus;
#endif
}

static void deselectAllSpi() {
  // keep every chip-select high before any bus traffic
  const int cs[] = {PIN_SD_CS, PIN_CC1101_CS, PIN_NRF24_CSN, TOUCH_CS, TFT_CS};
  for (size_t i = 0; i < sizeof(cs) / sizeof(cs[0]); ++i) {
    pinMode(cs[i], OUTPUT);
    digitalWrite(cs[i], HIGH);
  }
}

static void report(const char* name, bool ok) { Serial.printf("[hw] %-8s %s\n", name, ok ? "OK" : "not found"); }

void hwBegin() {
  deselectAllSpi();
  hw.sd = storage::begin();
  report("SD", hw.sd);

  hw.cc1101 = cc1101.begin(radioSpi(), PIN_CC1101_CS, PIN_CC1101_GDO0, PIN_RADIO_MISO);
  report("CC1101", hw.cc1101);

  hw.nrf24 = radio24::begin(radioSpi());
  report("NRF24", hw.nrf24);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  hw.pn532 = pn532.begin(&Wire);
  report("PN532", hw.pn532);

  gps::begin();
  infrared::begin();
  storage::uidSalt();  // create the salt on first boot
}

void hwRetryMissing() {
  deselectAllSpi();
  if (!hw.sd) hw.sd = storage::begin();
  if (!hw.cc1101) hw.cc1101 = cc1101.begin(radioSpi(), PIN_CC1101_CS, PIN_CC1101_GDO0, PIN_RADIO_MISO);
  if (!hw.nrf24) hw.nrf24 = radio24::begin(radioSpi());
  if (!hw.pn532) hw.pn532 = pn532.begin(&Wire);
}

float batteryVolts() {
#if PIN_BATTERY_ADC >= 0
  return analogReadMilliVolts(PIN_BATTERY_ADC) * 2 / 1000.0f;  // 1:2 divider
#else
  return -1.0f;
#endif
}
