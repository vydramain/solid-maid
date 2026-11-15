// Solidmaid — a rolling window of frame times, for the debug overlay and the
// autopilot's [perf] line. Pure arithmetic: no PDK, no clock, no game state.
#pragma once

#include <algorithm>
#include <array>

namespace solidmaid {

class sm_frame_window {
public:
  static constexpr int CAPACITY = 600;

  // The next `frames` add() calls are dropped: an area's first frames pay for
  // loading, not for playing.
  void skip(int frames) { skip_ = frames; }
  void reset() {
    count_ = 0;
    next_ = 0;
    skip_ = 0;
  }
  void add(float ms) {
    if (skip_ > 0) {
      --skip_;
      return;
    }
    samples_[next_] = ms;
    next_ = (next_ + 1) % CAPACITY;
    if (count_ < CAPACITY)
      ++count_;
  }
  int count() const { return count_; }

  // Nearest rank: the sample at 1-based rank ceil(0.99 * n) when sorted.
  float p99() const {
    if (count_ == 0)
      return 0.0f;
    std::array<float, CAPACITY> sorted = samples_;
    const int rank = (99 * count_ + 98) / 100;
    std::nth_element(sorted.begin(), sorted.begin() + (rank - 1),
                     sorted.begin() + count_);
    return sorted[rank - 1];
  }
  // Share of samples strictly above `limit_ms`, 0..1.
  float over_share(float limit_ms) const {
    if (count_ == 0)
      return 0.0f;
    int over = 0;
    for (int i = 0; i < count_; ++i)
      over += samples_[i] > limit_ms;
    return static_cast<float>(over) / static_cast<float>(count_);
  }

private:
  std::array<float, CAPACITY> samples_{};
  int count_ = 0;
  int next_ = 0;
  int skip_ = 0;
};

} // namespace solidmaid
