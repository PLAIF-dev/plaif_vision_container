#include "frame-manager/frame-manager-v1.h"

#include <limits>
#include <new>
#include <utility>

namespace vision {

FrameManagerV1::FrameManagerV1() = default;

FrameManagerV1::~FrameManagerV1() = default;

auto FrameManagerV1::Initialize(std::uint64_t capture_bytes,
                                std::uint64_t mask_bytes) -> bool {
  if (capture_bytes == 0 || mask_bytes == 0) {
    return false;
  }
  constexpr auto kMaxAllocBytes = static_cast<std::uint64_t>(std::numeric_limits<std::ptrdiff_t>::max());
  if (capture_bytes > kMaxAllocBytes || mask_bytes > kMaxAllocBytes) {
    return false;
  }
  State expected = State::kUninitialized;
  if (!state_.compare_exchange_strong(expected, State::kInitializing, std::memory_order_acq_rel, std::memory_order_relaxed)) {
    return false;
  }
  std::unique_ptr<std::byte[]> cap(new (std::nothrow) std::byte[static_cast<std::size_t>(capture_bytes)]());
  if (!cap) {
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  std::unique_ptr<std::byte[]> mask(new (std::nothrow) std::byte[static_cast<std::size_t>(mask_bytes)]());
  if (!mask) {
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  capture_buf_ = std::move(cap);
  mask_buf_    = std::move(mask);
  frame_       = Frame{
      CaptureHandle{reinterpret_cast<std::uintptr_t>(&capture_buf_[0]), capture_bytes},
      MaskHandle{reinterpret_cast<std::uintptr_t>(&mask_buf_[0]), mask_bytes},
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
  capture_buf_.reset();
  mask_buf_.reset();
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
