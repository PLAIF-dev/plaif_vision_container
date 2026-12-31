#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "frame-manager.h"

namespace vision {

class FrameManagerV1 final : public IFrameManager {
 public:
  FrameManagerV1();
  ~FrameManagerV1() override;

  FrameManagerV1(const FrameManagerV1&)                    = delete;
  auto operator=(const FrameManagerV1&) -> FrameManagerV1& = delete;
  FrameManagerV1(FrameManagerV1&&)                         = delete;
  auto operator=(FrameManagerV1&&) -> FrameManagerV1&      = delete;

  [[nodiscard]] auto Initialize(std::uint64_t capture_bytes,
                                std::uint64_t mask_bytes) -> bool override;
  auto               Deinitialize() -> void override;
  [[nodiscard]] auto Acquire() -> std::optional<Frame> override;
  auto               Release() -> void override;

 private:
  enum class State : std::uint8_t {
    kUninitialized  = 0,
    kInitializing   = 1,
    kAvailable      = 2,
    kAcquired       = 3,
    kDeinitializing = 4,
  };

  std::atomic<State> state_{State::kUninitialized};
  static_assert(std::atomic<State>::is_always_lock_free);

  std::unique_ptr<std::byte[]> capture_buf_;
  std::unique_ptr<std::byte[]> mask_buf_;
  Frame                        frame_;
};

} // namespace vision
