/*
 * nrf24_scan_test.ino  —  NRF24L01(+PA/LNA) check + 2.4 GHz scanner on ESP32 DEVKIT v1.
 *
 * What it does:
 *   1. Writes and reads back a register to prove the NRF24 is wired right.
 *   2. Scans the 2.4 GHz band (2400-2525 MHz) using the radio's carrier detector
 *      and prints a live bar graph. Nearby WiFi / Bluetooth shows up as bars.
 *
 * No libraries needed. Flash it, open the serial monitor at 115200 baud.
 *
 * Wiring (NRF24 -> ESP32 DEVKIT v1):
 *   GND->GND  VCC->3V3  CE->D12  CSN->D26  SCK->D14  MOSI->D13  MISO->VN(39)  IRQ-> not used
 *   Put a 10 uF capacitor across the NRF24's VCC and GND (the PA/LNA version needs it).
 */
#include <SPI.h>

static const int PIN_SCK = 14, PIN_MISO = 39, PIN_MOSI = 13, PIN_CSN = 26, PIN_CE = 12;

// SPI commands / registers
static const uint8_t R_REGISTER = 0x00, W_REGISTER = 0x20;
static const uint8_t CONFIG = 0x00, EN_AA = 0x01, SETUP_RETR = 0x04, RF_CH = 0x05, RF_SETUP = 0x06, RPD = 0x09;
static const uint8_t PWR_UP = 0x02, PRIM_RX = 0x01;

static const int MAXCH = 126;          // channels 0..125 -> 2400..2525 MHz
static int counts[MAXCH];
static bool gOk = false;

static SPISettings spiCfg(4000000, MSBFIRST, SPI_MODE0);

static void csn(bool hi) { digitalWrite(PIN_CSN, hi ? HIGH : LOW); }
static void ce(bool hi)  { digitalWrite(PIN_CE,  hi ? HIGH : LOW); }

static void writeReg(uint8_t reg, uint8_t val) {
  SPI.beginTransaction(spiCfg); csn(false);
  SPI.transfer(W_REGISTER | reg); SPI.transfer(val);
  csn(true); SPI.endTransaction();
}
static uint8_t readReg(uint8_t reg) {
  SPI.beginTransaction(spiCfg); csn(false);
  SPI.transfer(R_REGISTER | reg); uint8_t v = SPI.transfer(0xFF);
  csn(true); SPI.endTransaction();
  return v;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_CSN, OUTPUT); csn(true);
  pinMode(PIN_CE, OUTPUT);  ce(false);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CSN);

  Serial.println("\nNRF24L01 test");
  writeReg(CONFIG, 0x00); delay(5);          // power down
  writeReg(EN_AA, 0x00);                      // no auto-ack (scanner)
  writeReg(SETUP_RETR, 0x00);                 // no retransmit

  // Wiring check: write a value to RF_CH and read it back.
  writeReg(RF_CH, 0x4C);
  uint8_t rb = readReg(RF_CH);
  Serial.printf("RF_CH readback = 0x%02X (expected 0x4C)\n", rb);

  if (rb != 0x4C) {
    Serial.println(">> NO NRF24 FOUND.");
    Serial.println(">> Check VCC=3V3 (not 5V), GND, and add a 10uF cap across VCC-GND.");
    Serial.println(">> If still dead, swap MOSI (D13) and MISO (VN), and check CSN=D26 / CE=D12.");
    return;
  }
  gOk = true;
  Serial.println(">> NRF24 OK (register read/write works).");

  writeReg(CONFIG, PWR_UP | PRIM_RX);         // power up as receiver
  delay(5);
  Serial.println(">> Scanning 2.4 GHz. Nearby WiFi / Bluetooth shows as bars.");
  Serial.println("   2400 MHz |............................................................| 2525 MHz");
}

void loop() {
  if (!gOk) { delay(2000); Serial.println("no NRF24 - fix wiring and reflash"); return; }

  static int sweeps = 0;
  static uint32_t lastPrint = 0;

  // one sweep across all channels
  for (int ch = 0; ch < MAXCH; ch++) {
    writeReg(RF_CH, ch);
    ce(true);
    delayMicroseconds(140);                   // settle + listen
    ce(false);
    if (readReg(RPD) & 0x01) counts[ch]++;     // carrier detected (> ~-64 dBm)
  }
  sweeps++;

  uint32_t now = millis();
  if (now - lastPrint > 1000 && sweeps > 0) {
    const char* ramp = " .:-=+*#";
    char line[70];
    int col = 0;
    for (int ch = 0; ch < MAXCH && col < 63; ch += 2, col++) {
      int v = counts[ch] > counts[ch + 1] ? counts[ch] : counts[ch + 1];
      int idx = (v * 7) / sweeps;
      if (idx > 7) idx = 7;
      line[col] = ramp[idx];
    }
    line[col] = 0;
    Serial.printf("          |%s|\n", line);
    for (int i = 0; i < MAXCH; i++) counts[i] = 0;
    sweeps = 0;
    lastPrint = now;
  }
}
