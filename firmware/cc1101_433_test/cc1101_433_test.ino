/*
 * cc1101_433_test.ino  —  single CC1101 at 433.92 MHz on an ESP32 DEVKIT v1.
 *
 * What it does:
 *   1. Reads the CC1101's ID registers and tells you if the wiring is good.
 *   2. Measures the ambient 433 MHz noise floor at startup, then listens and only
 *      reports a REAL remote press: a burst clearly above the noise. Each press is
 *      reported once, with its strongest reading, instead of flickering on noise.
 *
 * No libraries needed. Flash it, open the serial monitor at 115200 baud.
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

// OOK, asynchronous RX, wide bandwidth
static const uint8_t CFG[][2] = {
  {0x02, 0x0D}, {0x03, 0x47}, {0x08, 0x32}, {0x0B, 0x06}, {0x10, 0x17}, {0x11, 0x32},
  {0x12, 0x30}, {0x15, 0x47}, {0x18, 0x18}, {0x19, 0x18}, {0x1B, 0x07}, {0x1D, 0x91},
  {0x21, 0xB6}, {0x22, 0x11}, {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F},
  {0x29, 0x59}, {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09},
};

// --- detector tuning ---
static const int   CAL_SAMPLES = 200;   // ~1 s of noise sampling at startup
static const int   MARGIN_DB   = 14;    // a press must beat the noise floor by this much
static const int   WIN         = 40;    // rolling peak window (~200 ms at 5 ms/sample)
static const int   CLEAR_MS    = 300;   // silence this long ends a press
static const int   HYST_DB     = 6;     // drop below (threshold - this) counts as silence

static SPISettings spiCfg(4000000, MSBFIRST, SPI_MODE0);

static void sel()   { SPI.beginTransaction(spiCfg); digitalWrite(PIN_CS, LOW);  uint32_t t0 = micros(); while (digitalRead(PIN_MISO)) if (micros() - t0 > 2000) break; }
static void unsel() { digitalWrite(PIN_CS, HIGH); SPI.endTransaction(); }

static void strobe(uint8_t s)        { sel(); SPI.transfer(s); unsel(); }
static void wr(uint8_t a, uint8_t v) { sel(); SPI.transfer(a); SPI.transfer(v); unsel(); }
static uint8_t rd(uint8_t a)         { sel(); SPI.transfer(a | READ); uint8_t v = SPI.transfer(0); unsel(); return v; }
static uint8_t rdStatus(uint8_t a)   { sel(); SPI.transfer(a | READ | BURST); uint8_t v = SPI.transfer(0); unsel(); return v; }

static void reset() {
  digitalWrite(PIN_CS, HIGH); delayMicroseconds(5);
  digitalWrite(PIN_CS, LOW);  delayMicroseconds(10);
  digitalWrite(PIN_CS, HIGH); delayMicroseconds(45);
  sel(); SPI.transfer(SRES); { uint32_t t0 = micros(); while (digitalRead(PIN_MISO)) if (micros() - t0 > 2000) break; } unsel();
  delay(1);
}

static void setFreq433() {
  uint32_t f = (uint32_t)(433.92 * 1e6 * 65536.0 / 26e6 + 0.5);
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

static bool gNoRadio  = false;
static int gThreshold = -55;
static int gFloor     = -70;
static int winBuf[WIN];
static int winIdx = 0;

static void pushSample(int r) { winBuf[winIdx] = r; winIdx = (winIdx + 1) % WIN; }
static int  windowPeak()      { int m = -200; for (int i = 0; i < WIN; i++) if (winBuf[i] > m) m = winBuf[i]; return m; }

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
    gNoRadio = true;
    return;
  }
  Serial.println(">> Radio OK (VERSION is usually 0x14).");

  for (auto& c : CFG) wr(c[0], c[1]);
  sel(); SPI.transfer(PATABLE | BURST); SPI.transfer(0x00); SPI.transfer(0x60); unsel();
  setFreq433();
  strobe(SIDLE);
  strobe(SRX);

  for (int i = 0; i < WIN; i++) winBuf[i] = -200;

  // Learn the room's noise floor (keep remotes quiet for ~1 second).
  Serial.println(">> Measuring noise floor for 1 s - don't press anything yet...");
  long sum = 0;
  for (int i = 0; i < CAL_SAMPLES; i++) { sum += rssiDbm(); delay(5); }
  gFloor = (int)(sum / CAL_SAMPLES);
  gThreshold = gFloor + MARGIN_DB;
  if (gThreshold < -70) gThreshold = -70;   // sanity clamp
  Serial.printf(">> Noise floor ~%d dBm. A press must beat %d dBm to count.\n", gFloor, gThreshold);
  Serial.println(">> Ready. Press a 433 MHz remote near the antenna.");
}

void loop() {
  if (gNoRadio) {                          // keep reporting so the console never looks blank
    static uint32_t t = 0;
    if (millis() - t > 1000) {
      t = millis();
      uint8_t v = rdStatus(VERSION);
      Serial.printf("still no radio: VERSION = 0x%02X   [0x14 = good; if 0x00/0xFF swap MOSI(D13) & MISO(VN), check VCC=3V3 + GND]\n", v);
    }
    return;
  }
  if (rdStatus(MARCSTATE) == 0) return;   // radio not initialised (no chip)

  static bool     active    = false;
  static int      peakSeen  = -200;
  static uint32_t lastAbove = 0;
  static uint32_t idleMsg   = 0;

  pushSample(rssiDbm());
  delay(5);

  int peak = windowPeak();
  uint32_t now = millis();

  if (peak >= gThreshold) {
    lastAbove = now;
    if (!active) { active = true; peakSeen = peak; Serial.printf(">> REMOTE DETECTED   %d dBm\n", peak); }
    else if (peak > peakSeen) { peakSeen = peak; }
  } else if (active && peak < (gThreshold - HYST_DB) && (now - lastAbove) > CLEAR_MS) {
    active = false;
    Serial.printf("   ... ended (strongest %d dBm)\n", peakSeen);
    peakSeen = -200;
  }

  if (!active && (now - idleMsg) > 5000) {
    idleMsg = now;
    Serial.printf("listening... quiet (floor ~%d dBm)\n", gFloor);
  }
}
