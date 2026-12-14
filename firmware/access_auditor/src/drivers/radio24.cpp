#include "radio24.h"

#include <RF24.h>

#include "pins.h"

namespace radio24 {

namespace {
RF24 g_radio(PIN_NRF24_CE, PIN_NRF24_CSN);
bool g_present = false;
}  // namespace

bool begin(SPIClass* spi) {
  g_present = g_radio.begin(spi) && g_radio.isChipConnected();
  if (!g_present) return false;
  g_radio.setAutoAck(false);
  g_radio.setDataRate(RF24_1MBPS);
  g_radio.setPALevel(RF24_PA_MIN);
  g_radio.stopListening();
  return true;
}

bool present() { return g_present; }

void sweep(uint8_t hits[126]) {
  for (uint8_t ch = 0; ch < 126; ++ch) {
    hits[ch] = 0;
    if (!g_present) continue;
    g_radio.setChannel(ch);
    g_radio.startListening();
    delayMicroseconds(140);  // carrier detect needs >= 128 us in RX
    g_radio.stopListening();
    hits[ch] = g_radio.testCarrier() ? 1 : 0;
  }
}

}  // namespace radio24
