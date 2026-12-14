#include "infrared.h"

#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRutils.h>

#include "pins.h"

namespace infrared {

namespace {
IRrecv g_recv(PIN_IR_RX, 1024, 50, true);
IRsend g_send(PIN_IR_TX);
decode_results g_results;
uint16_t* g_raw = nullptr;
uint16_t g_rawLen = 0;
}  // namespace

void begin() {
  g_send.begin();
  g_recv.enableIRIn();
}

bool poll(String& description) {
  if (!g_recv.decode(&g_results)) return false;
  description = typeToString(g_results.decode_type, g_results.repeat) + "  " +
                resultToHexidecimal(&g_results) + "  (" + String(g_results.bits) + " bits)";
  delete[] g_raw;
  g_raw = resultToRawArray(&g_results);
  g_rawLen = getCorrectedRawLength(&g_results);
  g_recv.resume();
  return true;
}

bool hasLast() { return g_raw != nullptr && g_rawLen > 0; }

void replayLast() {
  if (!hasLast()) return;
  g_recv.disableIRIn();  // do not decode our own transmission
  g_send.sendRaw(g_raw, g_rawLen, 38);
  g_recv.enableIRIn();
}

bool receiverIdleHigh() {
  pinMode(PIN_IR_RX, INPUT);
  return digitalRead(PIN_IR_RX) == HIGH;
}

}  // namespace infrared
