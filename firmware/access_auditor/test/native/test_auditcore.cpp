// Native unit tests for lib/auditcore: run on a PC, no hardware needed.
//   python tools/run_native_tests.py
//
// Synthetic remotes are generated with realistic timing jitter, glitches and
// gate noise, then fed through the same classifier the device uses.
#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

#include "card_classifier.h"
#include "replay_classifier.h"

using namespace auditcore;

static int g_failed = 0, g_passed = 0;
#define CHECK(cond)                                            \
  do {                                                         \
    if (cond) {                                                \
      ++g_passed;                                              \
    } else {                                                   \
      ++g_failed;                                              \
      printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                          \
  } while (0)
#define CHECK_EQ(a, b)                                                                       \
  do {                                                                                       \
    long long _a = (long long)(a), _b = (long long)(b);                                      \
    if (_a == _b) {                                                                          \
      ++g_passed;                                                                            \
    } else {                                                                                 \
      ++g_failed;                                                                            \
      printf("  FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); \
    }                                                                                        \
  } while (0)

// ---------------- deterministic signal synthesis ----------------
static uint32_t g_seed = 12345;
static uint32_t rnd() {
  g_seed = g_seed * 1103515245u + 12345u;
  return (g_seed >> 8) & 0xFFFFFF;
}
static int32_t jit(uint32_t us, int pct) {
  int span = (int)us * pct / 100;
  int off = span ? (int)(rnd() % (2 * span + 1)) - span : 0;
  return (int32_t)us + off;
}
static void hi(Durations& d, uint32_t us) { d.push_back(jit(us, 8)); }
static void lo(Durations& d, uint32_t us) { d.push_back(-jit(us, 8)); }

// random junk before/after the real signal (what an RSSI gate lets through)
static void gateNoise(Durations& d, int n) {
  for (int i = 0; i < n; ++i) {
    d.push_back((int32_t)(100 + rnd() % 1900));
    d.push_back(-(int32_t)(100 + rnd() % 1900));
  }
}
// short glitches sprinkled into a capture
static Durations addGlitches(const Durations& in, int everyN) {
  Durations out;
  for (size_t i = 0; i < in.size(); ++i) {
    if (everyN && i % everyN == 5 && in[i] > 200) {
      int32_t a = in[i] / 2, g = 40;
      out.push_back(a);
      out.push_back(-g);
      out.push_back(in[i] - a - g);
    } else {
      out.push_back(in[i]);
    }
  }
  return out;
}

// EV1527 / PT2262-style fixed code: sync (H te, L 31te) then 24 PWM bits
static void ev1527Frame(Durations& d, uint32_t code, uint32_t te) {
  hi(d, te);
  lo(d, 31 * te);
  for (int b = 23; b >= 0; --b) {
    if ((code >> b) & 1) {
      hi(d, 3 * te);
      lo(d, te);
    } else {
      hi(d, te);
      lo(d, 3 * te);
    }
  }
}
static Durations fixedPress(uint32_t code, uint32_t te, int repeats) {
  Durations d;
  gateNoise(d, 6);
  for (int r = 0; r < repeats; ++r) ev1527Frame(d, code, te);
  hi(d, te);
  lo(d, 31 * te);
  gateNoise(d, 6);
  return addGlitches(d, 17);
}

// KeeLoq-style rolling code: 23 preamble pulses, 10te header, 66 bits PWM 1:2,
// 39te guard. 32 hopping bits change on every press.
static void keeloqFrame(Durations& d, uint32_t hop, uint32_t serial, uint32_t te) {
  for (int i = 0; i < 23; ++i) {
    hi(d, te);
    lo(d, te);
  }
  d.back() = -(int32_t)jit(10 * te, 5);  // header
  uint64_t bits = ((uint64_t)(serial & 0x3FFFFFFFu) << 32) | hop;
  for (int b = 0; b < 66; ++b) {
    bool one = b < 64 ? ((bits >> b) & 1) : (b == 64);
    if (one) {
      hi(d, te);
      lo(d, 2 * te);
    } else {
      hi(d, 2 * te);
      lo(d, te);
    }
  }
  lo(d, 39 * te);
}
static Durations keeloqPress(uint32_t hop, uint32_t serial, uint32_t te, int repeats) {
  Durations d;
  gateNoise(d, 5);
  for (int r = 0; r < repeats; ++r) keeloqFrame(d, hop, serial, te);
  gateNoise(d, 5);
  return addGlitches(d, 23);
}

// ---------------- tests ----------------
static void test_denoise() {
  Durations in;
  in.push_back(500);
  in.push_back(-40);  // glitch inside a high
  in.push_back(460);
  in.push_back(-1000);
  in.push_back(300);
  Durations out = denoise(in, 100);
  CHECK_EQ(out.size(), 3);
  CHECK_EQ(out[0], 1000);
  CHECK_EQ(out[1], -1000);
  CHECK_EQ(out[2], 300);
}

static void test_keeloq_header_does_not_split_frame() {
  Durations d;
  keeloqFrame(d, 0xA5A5A5A5u, 0x1234567u, 400);
  std::vector<Durations> f = splitFrames(denoise(d, 100), 20 * 400, 16);
  CHECK_EQ(f.size(), 1);
  CHECK(f.size() == 1 && f[0].size() > 150);  // preamble + header + 66 bits stay together
}

static void test_te_estimate() {
  Durations d = fixedPress(0x5A3C21, 320, 6);
  std::vector<Durations> f = splitFrames(denoise(d, 100), 8000, 16);
  uint32_t te = estimateTe(f);
  CHECK(te > 290 && te < 350);
}

static void test_fixed_code_is_fixed() {
  std::vector<Durations> presses;
  for (int i = 0; i < 4; ++i) presses.push_back(fixedPress(0x5A3C21, 320, 5 + i));
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::Fixed);
  CHECK_EQ(r.pressesUsed, 4);
  CHECK_EQ(r.symbols, 49);  // 24 bits * 2 + trailing sync high (the sync low is the frame gap)
  CHECK(r.minRepeats >= 4);
  CHECK(verdictRisk(r.verdict) == Risk::High);
}

static void test_short_te_fixed_code() {
  std::vector<Durations> presses;
  for (int i = 0; i < 3; ++i) presses.push_back(fixedPress(0x0F0F0F, 180, 8));
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::Fixed);
}

static void test_rolling_code_is_rolling() {
  std::vector<Durations> presses;
  uint32_t hops[4] = {0x1C3B9F02u, 0xE4D0177Au, 0x5B26C8E1u, 0x9A71F34Cu};
  for (int i = 0; i < 4; ++i) presses.push_back(keeloqPress(hops[i], 0x2ABCDEFu, 400, 4));
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::Rolling);
  CHECK_EQ(r.distinctFrames, 4);
  CHECK(r.changedPositions > 20);
  CHECK(verdictRisk(r.verdict) == Risk::Low);
}

static void test_counter_is_toggle_or_counter() {
  std::vector<Durations> presses;
  // low 2 bits count 0,1,2,3 -> at most 2 bits = 4 symbol positions change
  for (uint32_t i = 0; i < 4; ++i) presses.push_back(fixedPress(0x5A3C20 + i, 320, 5));
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::ToggleOrCounter);
  CHECK(r.changedPositions <= 6);
}

static void test_one_bad_press_still_fixed() {
  std::vector<Durations> presses;
  for (int i = 0; i < 3; ++i) presses.push_back(fixedPress(0x5A3C21, 320, 5));
  presses.push_back(fixedPress(0x13579B, 320, 5));  // misread press
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::Fixed);
  CHECK(!r.note.empty());
}

static void test_noise_only_is_inconclusive() {
  std::vector<Durations> presses;
  for (int i = 0; i < 4; ++i) {
    Durations d;
    gateNoise(d, 200);
    presses.push_back(d);
  }
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::Inconclusive);
}

static void test_single_press_is_inconclusive() {
  std::vector<Durations> presses;
  presses.push_back(fixedPress(0x5A3C21, 320, 5));
  ReplayReport r = classifyPresses(presses);
  CHECK(r.verdict == Verdict::Inconclusive);
}

static void test_cards() {
  uint8_t uid4[4] = {0xDE, 0xAD, 0xBE, 0xEF};
  uint8_t uidRand[4] = {0x08, 0x11, 0x22, 0x33};
  uint8_t uid7[7] = {0x04, 1, 2, 3, 4, 5, 6};
  CHECK(classifyCard(0x0004, 0x08, uid4, 4).risk == Risk::High);
  CHECK(std::string(classifyCard(0x0004, 0x08, uid4, 4).family) == "MIFARE Classic 1K");
  CHECK(std::string(classifyCard(0x0002, 0x18, uid4, 4).family) == "MIFARE Classic 4K");
  CHECK(classifyCard(0x0344, 0x20, uid7, 7).risk == Risk::Low);
  CHECK(std::string(classifyCard(0x0344, 0x20, uid7, 7).family) == "MIFARE DESFire");
  CHECK(std::string(classifyCard(0x0044, 0x00, uid7, 7).family) == "MIFARE Ultralight / NTAG");
  CHECK(classifyCard(0x0004, 0x10, uid4, 4).risk == Risk::Medium);
  CHECK(classifyCard(0x0004, 0x08, uidRand, 4).randomUid);
  CHECK(!classifyCard(0x0004, 0x08, uid4, 4).randomUid);
  CHECK(classifyCard(0x1234, 0x77, uid4, 4).risk == Risk::Unknown);
  CHECK(hashUid(uid4, 4, 1) != hashUid(uid4, 4, 2));
  CHECK(hashUid(uid4, 4, 1) == hashUid(uid4, 4, 1));
}

int main() {
  struct T {
    const char* name;
    void (*fn)();
  } tests[] = {
      {"denoise", test_denoise},
      {"keeloq header does not split frame", test_keeloq_header_does_not_split_frame},
      {"te estimate", test_te_estimate},
      {"fixed code -> FIXED", test_fixed_code_is_fixed},
      {"short te fixed code -> FIXED", test_short_te_fixed_code},
      {"rolling code -> ROLLING", test_rolling_code_is_rolling},
      {"counter -> TOGGLE/COUNTER", test_counter_is_toggle_or_counter},
      {"one bad press still FIXED", test_one_bad_press_still_fixed},
      {"noise only -> INCONCLUSIVE", test_noise_only_is_inconclusive},
      {"single press -> INCONCLUSIVE", test_single_press_is_inconclusive},
      {"card classifier", test_cards},
  };
  for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
    int before = g_failed;
    tests[i].fn();
    printf("%s %s\n", g_failed == before ? "[ OK ]" : "[FAIL]", tests[i].name);
  }
  printf("\n%d checks passed, %d failed\n", g_passed, g_failed);
  return g_failed ? 1 : 0;
}
