#include "frame-manager/frame-manager-v1.h"

namespace vision {

FrameManagerV1::FrameManagerV1() = default;

FrameManagerV1::~FrameManagerV1() = default;

auto FrameManagerV1::Initialize(std::uint64_t capture_bytes,
                                std::uint64_t mask_bytes) -> bool {
  if (capture_bytes == 0 || mask_bytes == 0) {
    return false;
  }
  if (capture_bytes > capture_buf_.max_size() || mask_bytes > mask_buf_.max_size()) {
    return false;
  }
  State expected = State::kUninitialized;
  if (!state_.compare_exchange_strong(expected, State::kInitializing, std::memory_order_acq_rel, std::memory_order_relaxed)) {
    return false;
  }
  try {
    std::vector<std::byte> cap(static_cast<std::size_t>(capture_bytes));
    std::vector<std::byte> mask(static_cast<std::size_t>(mask_bytes));
    capture_buf_.swap(cap);
    mask_buf_.swap(mask);
  } catch (...) {
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  frame_ = Frame{
      CaptureHandle{reinterpret_cast<std::uintptr_t>(capture_buf_.data()), capture_bytes},
      MaskHandle{reinterpret_cast<std::uintptr_t>(mask_buf_.data()), mask_bytes},
  };
  state_.store(State::kAvailable, std::memory_order_release);
  return true;
}

auto FrameManagerV1::Deinitialize() -> void {
  State expected = State::kAvailable;
  if (!state_.compare_exchange_strong(expected, State::kDeinitializing, std::memory_order_acq_rel, std::memory_order_relaxed)) {
    return;
  }
  frame_ = Frame{};
  std::vector<std::byte>().swap(capture_buf_);
  std::vector<std::byte>().swap(mask_buf_);
  state_.store(State::kUninitialized, std::memory_order_release);
}

auto FrameManagerV1::Acquire() -> std::optional<Frame> {
  State expected = State::kAvailable;
  if (!state_.compare_exchange_strong(expected, State::kAcquired, std::memory_order_acquire, std::memory_order_relaxed)) {
    return std::nullopt;
  }
  return frame_;
}

auto FrameManagerV1::Release() -> void {
  State expected = State::kAcquired;
  state_.compare_exchange_strong(expected, State::kAvailable, std::memory_order_release, std::memory_order_relaxed);
}

} // namespace vision
