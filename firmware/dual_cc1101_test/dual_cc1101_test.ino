/*
 * dual_cc1101_test.ino  —  TWO CC1101 modules on one ESP32 DEVKIT v1 / WROOM.
 *
 * Both radios share the SPI bus; each has its own CSN. GDO0/GDO2 are not used here
 * (SPI detection and RSSI don't need them). It checks that BOTH radios answer, then
 * puts both into 433.92 MHz receive and prints each one's signal strength so you can
 * confirm they both work.
 *
 * No libraries needed. Flash it, open the serial monitor at 115200 baud.
 *
 * Wiring (both CC1101 -> ESP32 DEVKIT v1):
 *   VCC->3V3  GND->GND  SCK->D14  MOSI->D13  MISO->VN(39)   (all shared)
 *   CC1101 #1 CSN -> D27      CC1101 #2 CSN -> D26
 *   GDO0 and GDO2 -> leave unconnected
 */
#include <SPI.h>

static const int PIN_SCK = 14, PIN_MISO = 39, PIN_MOSI = 13;
static const int CS1 = 27, CS2 = 26;          // the two chip-selects

// strobes
static const uint8_t SRES = 0x30, SRX = 0x34, SIDLE = 0x36;
// header bits
static const uint8_t READ = 0x80, BURST = 0x40;
// registers
static const uint8_t FREQ2 = 0x0D, FREQ1 = 0x0E, FREQ0 = 0x0F, PATABLE = 0x3E;
static const uint8_t PARTNUM = 0x30, VERSION = 0x31, RSSI = 0x34, MARCSTATE = 0x35;

static const uint8_t CFG[][2] = {
  {0x02, 0x0D}, {0x03, 0x47}, {0x08, 0x32}, {0x0B, 0x06}, {0x10, 0x17}, {0x11, 0x32},
  {0x12, 0x30}, {0x15, 0x47}, {0x18, 0x18}, {0x19, 0x18}, {0x1B, 0x07}, {0x1D, 0x91},
  {0x21, 0xB6}, {0x22, 0x11}, {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F},
  {0x29, 0x59}, {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09},
};

static SPISettings spiCfg(4000000, MSBFIRST, SPI_MODE0);

static void sel(int cs)   { SPI.beginTransaction(spiCfg); digitalWrite(cs, LOW);  uint32_t t0 = micros(); while (digitalRead(PIN_MISO)) if (micros() - t0 > 2000) break; }
static void unsel(int cs) { digitalWrite(cs, HIGH); SPI.endTransaction(); }

static void strobe(int cs, uint8_t s)            { sel(cs); SPI.transfer(s); unsel(cs); }
static void wr(int cs, uint8_t a, uint8_t v)     { sel(cs); SPI.transfer(a); SPI.transfer(v); unsel(cs); }
static uint8_t rdStatus(int cs, uint8_t a)       { sel(cs); SPI.transfer(a | READ | BURST); uint8_t v = SPI.transfer(0); unsel(cs); return v; }

static void reset(int cs) {
  digitalWrite(cs, HIGH); delayMicroseconds(5);
  digitalWrite(cs, LOW);  delayMicroseconds(10);
  digitalWrite(cs, HIGH); delayMicroseconds(45);
  sel(cs); SPI.transfer(SRES); { uint32_t t0 = micros(); while (digitalRead(PIN_MISO)) if (micros() - t0 > 2000) break; } unsel(cs);
  delay(1);
}

static void setFreq433(int cs) {
  uint32_t f = (uint32_t)(433.92 * 1e6 * 65536.0 / 26e6 + 0.5);
  strobe(cs, SIDLE);
  wr(cs, FREQ2, (f >> 16) & 0xFF);
  wr(cs, FREQ1, (f >> 8) & 0xFF);
  wr(cs, FREQ0, f & 0xFF);
}

static int rssiDbm(int cs) {
  uint8_t raw = rdStatus(cs, RSSI);
  int v = raw >= 128 ? ((int)raw - 256) / 2 : raw / 2;
  return v - 74;
}

static bool initRadio(int cs, const char* name) {
  reset(cs);
  uint8_t ver = rdStatus(cs, VERSION);
  Serial.printf("%s (CSN on pin %d): VERSION = 0x%02X -> ", name, cs, ver);
  if (ver == 0x00 || ver == 0xFF) {
    Serial.println("NOT FOUND");
    return false;
  }
  Serial.println("OK");
  for (auto& c : CFG) wr(cs, c[0], c[1]);
  sel(cs); SPI.transfer(PATABLE | BURST); SPI.transfer(0x00); SPI.transfer(0x60); unsel(cs);
  setFreq433(cs);
  strobe(cs, SIDLE);
  strobe(cs, SRX);
  return true;
}

static bool ok1 = false, ok2 = false;

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(CS1, OUTPUT); digitalWrite(CS1, HIGH);
  pinMode(CS2, OUTPUT); digitalWrite(CS2, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, CS1);

  Serial.println("\nDual CC1101 test");
  ok1 = initRadio(CS1, "Radio 1");
  ok2 = initRadio(CS2, "Radio 2");

  if (!ok1 || !ok2) {
    Serial.println(">> At least one radio was not found.");
    Serial.println(">> Check: both share SCK/MOSI/MISO/VCC(3V3)/GND; each CSN is on its own pin;");
    Serial.println(">> a bad radio usually reads 0x00/0xFF -> swap that one's MOSI(D13) and MISO(VN).");
  } else {
    Serial.println(">> Both radios OK. Listening at 433.92 MHz - press a remote near either antenna.");
  }
}

void loop() {
  static uint32_t t = 0;
  if (millis() - t < 1000) return;
  t = millis();

  // Re-read VERSION live every second so you can wiggle wires and watch.
  uint8_t v1 = rdStatus(CS1, VERSION);
  uint8_t v2 = rdStatus(CS2, VERSION);
  bool g1 = (v1 != 0x00 && v1 != 0xFF);
  bool g2 = (v2 != 0x00 && v2 != 0xFF);

  if (g1 && g2) {
    Serial.printf("BOTH OK   Radio1 %d dBm | Radio2 %d dBm\n", rssiDbm(CS1), rssiDbm(CS2));
  } else {
    Serial.printf("Radio1(CS27)=0x%02X %-9s   Radio2(CS26)=0x%02X %-9s   [0x14=good, 0x00/0xFF=bad wiring]\n",
                  v1, g1 ? "OK" : "NOT FOUND", v2, g2 ? "OK" : "NOT FOUND");
  }
}
