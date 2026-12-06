/*
 * esp32_cc1101_rke.ino
 * -------------------------------------------------------------------------
 * Educational CC1101 scaffold for an academic cyber-physical security project.
 * Target: ESP32 dev board + 2x CC1101 modules on a shared SPI bus.
 *
 *   Library: ELECHOUSE_CC1101 (install via Arduino Library Manager)
 *   Toolchain: Arduino IDE or PlatformIO. Flash ("burn") over USB — no
 *              external programmer needed (ESP32 has a USB bootloader).
 *
 *  >>> READ ../../docs/SAFETY.md FIRST. <<<
 *  This scaffold wires up the radios and the capture/replay plumbing. The
 *  attack-critical pieces (precise jamming tune, rolling-code counter logic)
 *  are left as documented TODOs on purpose. Only ever use against your OWN
 *  key fob on a shielded bench. Transmitting a jammer is illegal in most
 *  countries.
 * -------------------------------------------------------------------------
 *
 * Why two CC1101s?
 *   RollJam needs two radios live at once: one to JAM the car's receiver while
 *   the other RECORDS the fob press. A single radio can only do Replay/RollBack.
 *
 * Wiring (shared SPI; give each radio its own CS + GDO0):
 *   SPI:  SCK=GPIO18  MISO=GPIO19  MOSI=GPIO23
 *   Radio A (jammer/TX):  CS=GPIO5   GDO0=GPIO2
 *   Radio B (receiver):   CS=GPIO15  GDO0=GPIO4
 *   Both: VCC=3.3V (NOT 5V), GND=GND
 */

#include <ELECHOUSE_CC1101_SRC_DRV.h>

// ---- Configuration -------------------------------------------------------
constexpr float FOB_FREQ_MHZ = 433.92f;   // common fob band; also try 315 / 868
constexpr int   RADIO_A_CS   = 5;          // transmitter / jammer
constexpr int   RADIO_A_GDO0 = 2;
constexpr int   RADIO_B_CS   = 15;         // receiver
constexpr int   RADIO_B_GDO0 = 4;

// Raw capture buffer: we store edge timings (microseconds), not "packets",
// because we do not know the fob's framing. This is OOK/ASK raw sampling.
constexpr size_t CAP_MAX = 2048;
volatile uint32_t capBuf[CAP_MAX];
volatile size_t   capLen = 0;
volatile uint32_t lastEdgeUs = 0;

enum Mode { IDLE, SNIFF, REPLAY, ROLLJAM, ROLLBACK };
Mode mode = IDLE;

// ---- CC1101 setup helpers ------------------------------------------------
void selectRadio(int cs, int gdo0) {
  ELECHOUSE_cc1101.setSpiPin(18, 19, 23, cs);
  ELECHOUSE_cc1101.setGDO0(gdo0);
}

void configRadioCommon() {
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setMHZ(FOB_FREQ_MHZ);
  ELECHOUSE_cc1101.setModulation(2);   // 2 = ASK/OOK (typical cheap fobs)
  ELECHOUSE_cc1101.setRxBW(58);        // narrow-ish RX bandwidth
  ELECHOUSE_cc1101.setPA(10);          // low TX power — keep it on the bench
}

// ---- Raw capture via GDO0 edge interrupt --------------------------------
void IRAM_ATTR onEdge() {
  uint32_t now = micros();
  if (capLen < CAP_MAX) {
    capBuf[capLen++] = now - lastEdgeUs;
  }
  lastEdgeUs = now;
}

void startCapture(int cs, int gdo0) {
  selectRadio(cs, gdo0);
  configRadioCommon();
  capLen = 0;
  lastEdgeUs = micros();
  ELECHOUSE_cc1101.SetRx();
  attachInterrupt(digitalPinToInterrupt(gdo0), onEdge, CHANGE);
}

void stopCapture(int gdo0) {
  detachInterrupt(digitalPinToInterrupt(gdo0));
}

// Replays raw edge timings by bit-banging the TX pin. (Skeleton: wire this to
// your radio's TX/GDO0 line and validate timing on a scope before trusting it.)
void replayRaw(int cs, int gdo0, volatile uint32_t* buf, size_t len) {
  selectRadio(cs, gdo0);
  configRadioCommon();
  ELECHOUSE_cc1101.SetTx();
  pinMode(gdo0, OUTPUT);
  bool level = false;
  for (size_t i = 0; i < len; i++) {
    digitalWrite(gdo0, level);
    delayMicroseconds(buf[i]);
    level = !level;
  }
  digitalWrite(gdo0, LOW);
  ELECHOUSE_cc1101.setSidle();
}

// ---- Attack orchestration (SKELETONS — see SAFETY.md) --------------------
void doRollJam() {
  // Concept: Radio A jams the car's receiver while Radio B records the fob.
  // Replay capture #1 so the user presses again; keep capture #2 unused.
  //
  // TODO(authorized-bench-only): bring up Radio A as a narrow jamming carrier
  // slightly offset from FOB_FREQ_MHZ so Radio B can still demodulate the fob.
  // This repo intentionally does NOT implement a functional jammer.
  Serial.println("[rolljam] scaffold only — jamming stage not implemented. See SAFETY.md");
}

void doRollBack() {
  // Concept: capture several consecutive fob presses, then re-transmit them in
  // a crafted order to roll the receiver's rolling-code counter back so older
  // codes are accepted again (cf. the 2022 'RollBack' paper).
  //
  // TODO(authorized-bench-only): capture N sequences, then call replayRaw() in
  // the specific order your target's resync window accepts. Scheme-specific
  // counter logic is intentionally left out.
  Serial.println("[rollback] scaffold only — resync sequence not implemented. See SAFETY.md");
}

// ---- Serial menu ---------------------------------------------------------
void printMenu() {
  Serial.println(F("\n== CC1101 RKE scaffold =="));
  Serial.println(F("  s = sniff/capture one burst on Radio B"));
  Serial.println(F("  r = replay last capture on Radio A"));
  Serial.println(F("  j = rolljam  (scaffold)"));
  Serial.println(F("  b = rollback (scaffold)"));
  Serial.println(F("  p = print capture length"));
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println(F("Boot. Educational scaffold — read docs/SAFETY.md."));
  printMenu();
}

void loop() {
  if (!Serial.available()) return;
  char c = Serial.read();
  switch (c) {
    case 's':
      Serial.println("[sniff] capturing ~1s on Radio B...");
      startCapture(RADIO_B_CS, RADIO_B_GDO0);
      delay(1000);
      stopCapture(RADIO_B_GDO0);
      Serial.printf("[sniff] captured %u edges\n", (unsigned)capLen);
      break;
    case 'r':
      if (capLen == 0) { Serial.println("[replay] nothing captured"); break; }
      Serial.println("[replay] transmitting last capture on Radio A...");
      replayRaw(RADIO_A_CS, RADIO_A_GDO0, capBuf, capLen);
      Serial.println("[replay] done");
      break;
    case 'j': doRollJam(); break;
    case 'b': doRollBack(); break;
    case 'p': Serial.printf("[cap] %u edges\n", (unsigned)capLen); break;
    default: printMenu(); break;
  }
}
