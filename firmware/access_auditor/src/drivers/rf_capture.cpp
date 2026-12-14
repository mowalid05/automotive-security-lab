#include "rf_capture.h"

#include <Arduino.h>

namespace rfcap {

namespace {
const size_t kMax = 3072;
volatile int32_t g_buf[kMax];
volatile size_t g_n = 0;
volatile bool g_gate = false;
volatile bool g_ovf = false;
volatile uint32_t g_lastUs = 0;
int g_pin = -1;
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR onEdge() {
  uint32_t now = micros();
  uint32_t d = now - g_lastUs;
  g_lastUs = now;
  if (!g_gate) return;
  if (g_n >= kMax) {
    g_ovf = true;
    return;
  }
  int32_t v = d > 1000000 ? 1000000 : (int32_t)d;
  // the level is read AFTER the edge, so the pulse that just ended had the opposite level
  g_buf[g_n++] = digitalRead(g_pin) ? -v : v;
}
}  // namespace

void attach(int pin) {
  detach();
  g_pin = pin;
  g_lastUs = micros();
  attachInterrupt(digitalPinToInterrupt(pin), onEdge, CHANGE);
}

void detach() {
  if (g_pin >= 0) detachInterrupt(digitalPinToInterrupt(g_pin));
  g_gate = false;
}

void setGate(bool open) {
  portENTER_CRITICAL(&g_mux);
  if (open && !g_gate) {
    g_n = 0;
    g_ovf = false;
    g_lastUs = micros();
  }
  g_gate = open;
  portEXIT_CRITICAL(&g_mux);
}

size_t count() { return g_n; }
bool overflowed() { return g_ovf; }

void take(std::vector<int32_t>& out) {
  out.resize(kMax);  // allocate before interrupts are disabled
  portENTER_CRITICAL(&g_mux);
  size_t n = g_n;
  for (size_t i = 0; i < n; ++i) out[i] = g_buf[i];
  g_n = 0;
  g_ovf = false;
  portEXIT_CRITICAL(&g_mux);
  out.resize(n);  // shrinking never allocates
}

}  // namespace rfcap
