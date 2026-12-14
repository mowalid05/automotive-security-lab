// replay_classifier.h: decide from a few button presses whether a sub-GHz
// remote sends a FIXED code (replayable) or a ROLLING code.
//
// Pure C++11, no Arduino dependencies: unit-tested on a PC (see test/).
//
// Input per press: the raw OOK edge timings captured from the CC1101 GDO0 pin,
// as signed microsecond durations (+ = carrier on / high, - = off / low).
//
// Method (encoding-agnostic, works for PWM, PPM and Manchester alike):
//   1. denoise: absorb pulses shorter than minPulseUs into their neighbour
//   2. split into frames at long low gaps (2-pass: provisional 8 ms, then 20*te)
//   3. te (base pulse width) = robust estimate over all frames of all presses
//   4. quantize every duration to round(|d| / te) -> a symbol string
//   5. per press, the representative frame is the most repeated symbol string
//      (remotes repeat their frame several times per press)
//   6. compare representatives across presses position by position
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace auditcore {

typedef std::vector<int32_t> Durations;  // signed us: + high, - low
typedef std::vector<uint8_t> Symbols;    // quantized multiples of te, alternating H/L, starting H

enum class Verdict : uint8_t {
  Fixed,            // identical code every press -> replayable
  ToggleOrCounter,  // only a few symbols change -> likely replayable, verify
  Rolling,          // a large block changes every press -> replay should fail
  Inconclusive      // not enough clean signal to decide
};

enum class Risk : uint8_t { High, Medium, Low, Unknown };

struct ReplayParams {
  uint32_t minPulseUs = 100;         // shorter pulses are noise
  uint32_t provisionalGapUs = 8000;  // pass-1 frame split
  uint32_t minGapUs = 2500;          // pass-2 split = max(minGapUs, gapTe * te)
  uint32_t gapTe = 20;
  size_t minFrameSymbols = 16;  // shorter fragments are ignored
  uint8_t maxSymbol = 63;       // quantized values are clamped to this
  size_t toggleMaxChanged = 6;  // <= this many changed positions -> ToggleOrCounter
};

struct PressSummary {
  size_t framesSeen = 0;  // frames >= minFrameSymbols in this press
  size_t repeats = 0;     // how often the representative frame occurred
  Symbols frame;          // representative frame (empty if none)
};

struct ReplayReport {
  Verdict verdict = Verdict::Inconclusive;
  size_t pressesCaptured = 0;  // presses given
  size_t pressesUsed = 0;      // presses that produced a usable frame
  uint32_t teUs = 0;
  size_t symbols = 0;           // length of the compared frame
  size_t changedPositions = 0;  // positions that differ between any two presses
  size_t longestChangedRun = 0;
  size_t distinctFrames = 0;
  size_t minRepeats = 0;
  float changedFraction = 0.0f;
  std::string note;
  std::vector<PressSummary> presses;
};

// ---- building blocks (exposed for unit tests) ----
Durations denoise(const Durations& raw, uint32_t minPulseUs);
std::vector<Durations> splitFrames(const Durations& clean, uint32_t gapUs, size_t minSymbols);
uint32_t estimateTe(const std::vector<Durations>& frames);
Symbols quantize(const Durations& frame, uint32_t teUs, uint8_t maxSymbol);
PressSummary summarizePress(const Durations& raw, uint32_t teUs, const ReplayParams& p);

// ---- the classifier ----
ReplayReport classifyPresses(const std::vector<Durations>& presses,
                             const ReplayParams& p = ReplayParams());

const char* verdictName(Verdict v);
Risk verdictRisk(Verdict v);
const char* riskName(Risk r);
const char* verdictAdvice(Verdict v);

}  // namespace auditcore
