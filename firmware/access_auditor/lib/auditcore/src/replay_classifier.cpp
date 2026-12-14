#include "replay_classifier.h"

#include <stdlib.h>

#include <algorithm>
#include <map>

namespace auditcore {

namespace {

const int64_t kClamp = 100000000;  // 100 s: keeps sums far from int32 overflow

int32_t clampDur(int64_t v) {
  if (v > kClamp) return (int32_t)kClamp;
  if (v < -kClamp) return (int32_t)-kClamp;
  return (int32_t)v;
}

uint32_t absDur(int32_t d) { return (uint32_t)(d < 0 ? -(int64_t)d : d); }

// Most repeated symbol string; ties -> longer, then lexicographically smaller.
const Symbols* modalFrame(const std::map<Symbols, size_t>& counts, size_t* countOut) {
  const Symbols* best = nullptr;
  size_t bestCount = 0;
  for (std::map<Symbols, size_t>::const_iterator it = counts.begin(); it != counts.end(); ++it) {
    bool better = false;
    if (!best || it->second > bestCount) {
      better = true;
    } else if (it->second == bestCount && it->first.size() > best->size()) {
      better = true;
    }
    if (better) {
      best = &it->first;
      bestCount = it->second;
    }
  }
  if (countOut) *countOut = bestCount;
  return best;
}

}  // namespace

Durations denoise(const Durations& raw, uint32_t minPulseUs) {
  Durations out;
  out.reserve(raw.size());
  for (size_t i = 0; i < raw.size(); ++i) {
    int32_t d = raw[i];
    if (d == 0) continue;
    if (out.empty()) {
      if (absDur(d) >= minPulseUs) out.push_back(d);
      continue;
    }
    int32_t& back = out.back();
    bool sameLevel = (d > 0) == (back > 0);
    if (sameLevel) {
      back = clampDur((int64_t)back + d);
    } else if (absDur(d) < minPulseUs) {
      // a glitch of the opposite level inside a pulse: absorb it
      back = clampDur((int64_t)back + (back > 0 ? 1 : -1) * (int64_t)absDur(d));
    } else {
      out.push_back(d);
    }
  }
  return out;
}

std::vector<Durations> splitFrames(const Durations& clean, uint32_t gapUs, size_t minSymbols) {
  std::vector<Durations> frames;
  Durations cur;
  struct Flush {
    static void run(Durations& c, std::vector<Durations>& f, size_t minSym) {
      while (!c.empty() && c.back() < 0) c.pop_back();
      if (c.size() >= minSym) f.push_back(c);
      c.clear();
    }
  };
  for (size_t i = 0; i < clean.size(); ++i) {
    int32_t d = clean[i];
    if (d < 0 && absDur(d) >= gapUs) {
      Flush::run(cur, frames, minSymbols);
      continue;
    }
    if (cur.empty() && d < 0) continue;  // a frame starts with a high
    cur.push_back(d);
  }
  Flush::run(cur, frames, minSymbols);
  return frames;
}

uint32_t estimateTe(const std::vector<Durations>& frames) {
  std::vector<uint32_t> v;
  for (size_t f = 0; f < frames.size(); ++f)
    for (size_t i = 0; i < frames[f].size(); ++i) v.push_back(absDur(frames[f][i]));
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  uint32_t p25 = v[v.size() / 4];
  if (p25 == 0) return 0;
  // refine: mean of the cluster around the 25th percentile
  uint64_t sum = 0;
  size_t n = 0;
  for (size_t i = 0; i < v.size(); ++i) {
    if (v[i] * 2 >= p25 && v[i] * 2 <= p25 * 3) {
      sum += v[i];
      ++n;
    }
  }
  return n ? (uint32_t)((sum + n / 2) / n) : p25;
}

Symbols quantize(const Durations& frame, uint32_t teUs, uint8_t maxSymbol) {
  Symbols s;
  s.reserve(frame.size());
  if (teUs == 0) return s;
  for (size_t i = 0; i < frame.size(); ++i) {
    uint32_t q = (absDur(frame[i]) + teUs / 2) / teUs;
    if (q < 1) q = 1;
    if (q > maxSymbol) q = maxSymbol;
    s.push_back((uint8_t)q);
  }
  return s;
}

PressSummary summarizePress(const Durations& raw, uint32_t teUs, const ReplayParams& p) {
  PressSummary ps;
  if (teUs == 0) return ps;
  uint32_t gap = std::max(p.minGapUs, p.gapTe * teUs);
  std::vector<Durations> frames = splitFrames(denoise(raw, p.minPulseUs), gap, p.minFrameSymbols);
  ps.framesSeen = frames.size();
  std::map<Symbols, size_t> counts;
  for (size_t i = 0; i < frames.size(); ++i) counts[quantize(frames[i], teUs, p.maxSymbol)]++;
  size_t c = 0;
  const Symbols* best = modalFrame(counts, &c);
  if (best) {
    ps.frame = *best;
    ps.repeats = c;
  }
  return ps;
}

ReplayReport classifyPresses(const std::vector<Durations>& presses, const ReplayParams& p) {
  ReplayReport r;
  r.pressesCaptured = presses.size();

  // pass 1: provisional frames from every press -> one shared te
  std::vector<Durations> all;
  for (size_t i = 0; i < presses.size(); ++i) {
    std::vector<Durations> f =
        splitFrames(denoise(presses[i], p.minPulseUs), p.provisionalGapUs, p.minFrameSymbols);
    all.insert(all.end(), f.begin(), f.end());
  }
  r.teUs = estimateTe(all);
  if (r.teUs == 0) {
    r.note = "No signal frames found. Check the frequency and hold the remote closer.";
    return r;
  }

  // pass 2: per-press representative frame
  std::vector<const PressSummary*> usable;
  r.presses.reserve(presses.size());
  for (size_t i = 0; i < presses.size(); ++i) r.presses.push_back(summarizePress(presses[i], r.teUs, p));
  for (size_t i = 0; i < r.presses.size(); ++i)
    if (!r.presses[i].frame.empty()) usable.push_back(&r.presses[i]);
  r.pressesUsed = usable.size();
  if (usable.size() < 2) {
    r.note = "Fewer than 2 presses gave a clean frame. Capture again.";
    return r;
  }

  // keep the presses whose frame has the most common length
  std::map<size_t, size_t> lenCount;
  for (size_t i = 0; i < usable.size(); ++i) lenCount[usable[i]->frame.size()]++;
  size_t bestLen = 0, bestLenCount = 0;
  for (std::map<size_t, size_t>::const_iterator it = lenCount.begin(); it != lenCount.end(); ++it) {
    if (it->second >= bestLenCount) {  // ties -> the longer length (map is ascending)
      bestLen = it->first;
      bestLenCount = it->second;
    }
  }
  std::vector<const Symbols*> group;
  r.minRepeats = 0;
  for (size_t i = 0; i < usable.size(); ++i) {
    if (usable[i]->frame.size() != bestLen) continue;
    group.push_back(&usable[i]->frame);
    if (r.minRepeats == 0 || usable[i]->repeats < r.minRepeats) r.minRepeats = usable[i]->repeats;
  }
  r.symbols = bestLen;
  if (group.size() < 2) {
    r.note = "Frame length differs on every press (noisy capture). Capture again, closer.";
    return r;
  }
  if (group.size() < usable.size()) {
    r.note = std::to_string(usable.size() - group.size()) +
             " press(es) ignored: different frame length. ";
  }

  // distinct frames and the most common one
  std::map<Symbols, size_t> frameCount;
  for (size_t i = 0; i < group.size(); ++i) frameCount[*group[i]]++;
  r.distinctFrames = frameCount.size();
  size_t mostCommon = 0;
  modalFrame(frameCount, &mostCommon);

  // positions that change between presses
  size_t run = 0;
  for (size_t pos = 0; pos < bestLen; ++pos) {
    bool changed = false;
    for (size_t g = 1; g < group.size() && !changed; ++g) changed = (*group[g])[pos] != (*group[0])[pos];
    if (changed) {
      ++r.changedPositions;
      ++run;
      if (run > r.longestChangedRun) r.longestChangedRun = run;
    } else {
      run = 0;
    }
  }
  r.changedFraction = bestLen ? (float)r.changedPositions / (float)bestLen : 0.0f;

  if (r.distinctFrames == 1) {
    r.verdict = Verdict::Fixed;
    if (r.minRepeats < 2) r.note += "Each press was seen only once; capture closer for more confidence.";
  } else if (group.size() >= 3 && mostCommon + 1 == group.size()) {
    r.verdict = Verdict::Fixed;
    r.note += "One press differed (capture error or toggle bit); the rest were identical.";
  } else if (r.minRepeats < 2) {
    // Real remotes repeat their frame while the button is held; random noise does not.
    // Without repeats a changing frame cannot be told apart from noise.
    r.verdict = Verdict::Inconclusive;
    r.note += "Frames did not repeat within a press. Hold the button about 1 s per press.";
  } else if (r.changedPositions <= p.toggleMaxChanged) {
    r.verdict = Verdict::ToggleOrCounter;
  } else if (r.distinctFrames == group.size()) {
    r.verdict = Verdict::Rolling;
  } else {
    r.verdict = Verdict::Inconclusive;
    r.note += "Some presses repeat and others differ a lot. Capture again.";
  }
  return r;
}

const char* verdictName(Verdict v) {
  switch (v) {
    case Verdict::Fixed: return "FIXED CODE";
    case Verdict::ToggleOrCounter: return "TOGGLE / COUNTER";
    case Verdict::Rolling: return "ROLLING CODE";
    default: return "INCONCLUSIVE";
  }
}

Risk verdictRisk(Verdict v) {
  switch (v) {
    case Verdict::Fixed: return Risk::High;
    case Verdict::ToggleOrCounter: return Risk::Medium;
    case Verdict::Rolling: return Risk::Low;
    default: return Risk::Unknown;
  }
}

const char* riskName(Risk r) {
  switch (r) {
    case Risk::High: return "HIGH";
    case Risk::Medium: return "MEDIUM";
    case Risk::Low: return "LOW";
    default: return "UNKNOWN";
  }
}

const char* verdictAdvice(Verdict v) {
  switch (v) {
    case Verdict::Fixed:
      return "Anyone who records one press can open it. Replace it with a rolling-code system.";
    case Verdict::ToggleOrCounter:
      return "Only a few bits change. Likely replayable: confirm with the replay test on your own receiver.";
    case Verdict::Rolling:
      return "Replaying a recorded press should fail. Remaining risk: jam-and-replay (RollJam).";
    default:
      return "Capture closer, check the frequency, and hold the button about 1 s per press.";
  }
}

}  // namespace auditcore
