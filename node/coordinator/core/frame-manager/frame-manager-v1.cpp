#include "frame-manager/frame-manager-v1.h"

#include <utility>

namespace vision {

FrameManagerV1::FrameManagerV1(std::shared_ptr<plaif::storage::IBlockStorage> storage)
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
  const auto cap_id = storage_->Allocate(capture_bytes);
  if (!cap_id.has_value()) {
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  const auto mask_id = storage_->Allocate(mask_bytes);
  if (!mask_id.has_value() || *mask_id == *cap_id) {
    storage_->Deinitialize();
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  if (!storage_->Initialize()) {
    storage_->Deinitialize();
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  auto cap_handle  = storage_->GetHandle(*cap_id);
  auto mask_handle = storage_->GetHandle(*mask_id);
  if (!cap_handle.has_value() || !mask_handle.has_value() || cap_handle->key.empty() || mask_handle->key.empty() || cap_handle->key == mask_handle->key || cap_handle->bytes != capture_bytes ||
      mask_handle->bytes != mask_bytes) {
    storage_->Deinitialize();
    state_.store(State::kUninitialized, std::memory_order_release);
    return false;
  }
  frame_ = Frame{
      CaptureHandle{std::move(cap_handle->key), cap_handle->bytes},
      MaskHandle{std::move(mask_handle->key), mask_handle->bytes},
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
  if (storage_) {
    storage_->Deinitialize();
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
