/*
 * cc1101_433_test.ino  —  single CC1101 at 433.92 MHz on an ESP32 DEVKIT v1.
 *
 * What it does:
 *   1. Reads the CC1101's ID registers and tells you if the wiring is good.
 *   2. Listens at 433.92 MHz and prints the signal strength (RSSI). Press a
 *      433 MHz remote near the antenna and the number should jump up.
 *
 * No libraries needed. Open in Arduino IDE, pick your ESP32 board + port, Upload,
 * then open Serial Monitor at 115200 baud.
 *
 * Wiring (CC1101 -> ESP32 DEVKIT v1):
 *   VCC->3V3  GND->GND  SCK->D14  MOSI->D13  MISO->VN(39)  CSN->D27  GDO0->D25
 */
#include <SPI.h>

static const int PIN_SCK = 14, PIN_MISO = 39, PIN_MOSI = 13, PIN_CS = 27, PIN_GDO0 = 25;

// strobes
static const uint8_t SRES = 0x30, SRX = 0x34, SIDLE = 0x36;
// header bits
static const uint8_t READ = 0x80, BURST = 0x40;
// registers
static const uint8_t FREQ2 = 0x0D, FREQ1 = 0x0E, FREQ0 = 0x0F, PATABLE = 0x3E;
static const uint8_t PARTNUM = 0x30, VERSION = 0x31, RSSI = 0x34, MARCSTATE = 0x35;

// OOK, asynchronous RX, wide bandwidth (same preset the auditor uses)
static const uint8_t CFG[][2] = {
  {0x02, 0x0D}, {0x03, 0x47}, {0x08, 0x32}, {0x0B, 0x06}, {0x10, 0x17}, {0x11, 0x32},
  {0x12, 0x30}, {0x15, 0x47}, {0x18, 0x18}, {0x19, 0x18}, {0x1B, 0x07}, {0x1D, 0x91},
  {0x21, 0xB6}, {0x22, 0x11}, {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F},
  {0x29, 0x59}, {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09},
};

static SPISettings spiCfg(4000000, MSBFIRST, SPI_MODE0);

static void sel()   { SPI.beginTransaction(spiCfg); digitalWrite(PIN_CS, LOW);  while (digitalRead(PIN_MISO)); }
static void unsel() { digitalWrite(PIN_CS, HIGH); SPI.endTransaction(); }

static void strobe(uint8_t s)            { sel(); SPI.transfer(s); unsel(); }
static void wr(uint8_t a, uint8_t v)     { sel(); SPI.transfer(a); SPI.transfer(v); unsel(); }
static uint8_t rd(uint8_t a)             { sel(); SPI.transfer(a | READ); uint8_t v = SPI.transfer(0); unsel(); return v; }
static uint8_t rdStatus(uint8_t a)       { sel(); SPI.transfer(a | READ | BURST); uint8_t v = SPI.transfer(0); unsel(); return v; }

static void reset() {
  digitalWrite(PIN_CS, HIGH); delayMicroseconds(5);
  digitalWrite(PIN_CS, LOW);  delayMicroseconds(10);
  digitalWrite(PIN_CS, HIGH); delayMicroseconds(45);
  sel(); SPI.transfer(SRES); while (digitalRead(PIN_MISO)); unsel();
  delay(1);
}

static void setFreq433() {
  uint32_t f = (uint32_t)(433.92 * 1e6 * 65536.0 / 26e6 + 0.5);  // FREQ word for 26 MHz xtal
  strobe(SIDLE);
  wr(FREQ2, (f >> 16) & 0xFF);
  wr(FREQ1, (f >> 8) & 0xFF);
  wr(FREQ0, f & 0xFF);
}

static int rssiDbm() {
  uint8_t raw = rdStatus(RSSI);
  int v = raw >= 128 ? ((int)raw - 256) / 2 : raw / 2;
  return v - 74;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_GDO0, INPUT);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);

  Serial.println("\nCC1101 433 MHz test");
  reset();
  uint8_t part = rdStatus(PARTNUM);
  uint8_t ver  = rdStatus(VERSION);
  Serial.printf("PARTNUM = 0x%02X   VERSION = 0x%02X\n", part, ver);

  if (ver == 0x00 || ver == 0xFF) {
    Serial.println(">> NO RADIO FOUND. Check VCC=3V3, GND, and the SCK/MOSI/MISO/CS wires.");
    Serial.println(">> If VERSION is 0x00/0xFF, the most common fix is swapping MOSI (D13) and MISO (VN).");
    return;
  }
  Serial.println(">> Radio OK (VERSION is usually 0x14).");

  for (auto& c : CFG) wr(c[0], c[1]);
  sel(); SPI.transfer(PATABLE | BURST); SPI.transfer(0x00); SPI.transfer(0x60); unsel();
  setFreq433();
  strobe(SIDLE);
  strobe(SRX);
  Serial.println(">> Listening at 433.92 MHz. Press a 433 remote near the antenna; RSSI should jump.");
}

void loop() {
  if (rdStatus(MARCSTATE) == 0) return;  // radio not initialised (no chip)
  static uint32_t t = 0;
  if (millis() - t > 400) {
    t = millis();
    int r = rssiDbm();
    Serial.printf("RSSI %d dBm  %s\n", r, r > -70 ? "<-- signal!" : "");
  }
}
