#include "frame-manager/frame-manager-v1.h"

#include <utility>

namespace vision {

FrameManagerV1::FrameManagerV1(std::shared_ptr<IFrameStorage> storage)
    : storage_(std::move(storage)) {}

FrameManagerV1::~FrameManagerV1() { Deinitialize(); }

auto FrameManagerV1::Initialize(std::uint64_t capture_bytes,
                                std::uint64_t mask_bytes) -> bool {
  if (!storage_ || capture_bytes == 0u || mask_bytes == 0u) {
    return false;
  }
  State expected = State::kUninitialized;
  if (!state_.compare_exchange_strong(expected, State::kInitializing, std::memory_order_acq_rel, std::memory_order_relaxed)) {
    return false;
  }
  auto allocated = storage_->Allocate(capture_bytes, mask_bytes);
  if (!allocated.has_value()) {
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  if (allocated->capture.key.empty() || allocated->mask.key.empty() || allocated->capture.key == allocated->mask.key || allocated->capture.bytes != capture_bytes || allocated->mask.bytes != mask_bytes) {
    storage_->Deallocate();
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  frame_ = std::move(*allocated);
  state_.store(State::kAvailable, std::memory_order_release);
  return true;
}

auto FrameManagerV1::Deinitialize() -> void {
  State expected = State::kAvailable;
  if (!state_.compare_exchange_strong(expected, State::kDeinitializing, std::memory_order_acq_rel, std::memory_order_relaxed)) {
    return;
  }
  frame_ = Frame{};
  if (storage_) {
    storage_->Deallocate();
  }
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
