// pins.h: the single pin map for everything except the display bus.
//
// Display bus (SPI A / VSPI) pins are build flags in platformio.ini, because
// TFT_eSPI needs them at compile time:
//   SCK 18, MOSI 23, MISO 19, TFT_CS 15, TFT_DC 2, TFT_RST 4, TOUCH_CS 33
//
// If your build guide wires things differently, change THIS file (and the
// TFT_* flags in platformio.ini) to match the guide. Nothing else needs to change.
//
// ESP32 rules this map follows:
//   - GPIO 6-11 are the flash chip: never used.
//   - GPIO 34-39 are input-only: used only for MISO / IR receiver.
//   - Strapping pins (0, 2, 5, 12, 15) only go to inputs of other chips or to
//     CS lines that are pulled high, so boot is not disturbed.
#pragma once

// ---------------- SD card (on the display bus, SPI A) ----------------
// Prefer the SD slot on the back of the TFT board. Many blue "SD card module"
// boards have a level shifter that never releases MISO and breaks a shared bus.
#define PIN_SD_CS 5

// ---------------- Radio bus (SPI B / HSPI via GPIO matrix) ----------------
// Kept separate from the display bus so SD/TFT traffic never collides with RF.
// To put the radios on the display bus instead (some guides do), set these
// three to 18 / 19 / 23; the firmware then shares the global SPI object.
#define PIN_RADIO_SCK 14
#define PIN_RADIO_MISO 39  // input-only pin, fine for MISO
#define PIN_RADIO_MOSI 13

#define PIN_CC1101_CS 27
#define PIN_CC1101_GDO0 25  // async OOK data: output in RX, input in TX (must be bidirectional)

#define PIN_NRF24_CSN 26
#define PIN_NRF24_CE 12  // strapping pin, but only an input on the NRF24 side

// ---------------- I2C (PN532 in I2C mode: set its switches to I2C) ----------------
#define PIN_I2C_SDA 21
#define PIN_I2C_SCL 22

// ---------------- GPS (NEO-6M on UART2) ----------------
#define PIN_GPS_RX 16  // ESP32 RX  <- GPS TX
#define PIN_GPS_TX 17  // ESP32 TX  -> GPS RX
#define GPS_BAUD 9600

// ---------------- Infrared ----------------
#define PIN_IR_TX 32  // through an NPN transistor (e.g. 2N2222) to the IR LED
#define PIN_IR_RX 35  // IR receiver module OUT (input-only pin is fine)

// ---------------- Battery sense (optional) ----------------
// Divider LiPo+ -> 100k -> GPIO36 -> 100k -> GND. Set to -1 if not fitted.
#define PIN_BATTERY_ADC -1
