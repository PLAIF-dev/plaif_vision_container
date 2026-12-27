#include "frame-manager/frame-manager-v1.h"

namespace vision {

FrameManagerV1::FrameManagerV1() = default;

FrameManagerV1::~FrameManagerV1() = default;

auto FrameManagerV1::Acquire() -> std::optional<Frame> {
  State expected = State::kAvailable;
  if (!state_.compare_exchange_strong(expected, State::kAcquired, std::memory_order_acquire, std::memory_order_relaxed)) {
    return std::nullopt;
  }
  return Frame{};
}

auto FrameManagerV1::Release() -> void {
  State expected = State::kAcquired;
  state_.compare_exchange_strong(expected, State::kAvailable, std::memory_order_release, std::memory_order_relaxed);
}

} // namespace vision
