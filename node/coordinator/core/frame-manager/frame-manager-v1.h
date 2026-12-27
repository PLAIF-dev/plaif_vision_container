#pragma once

#include <atomic>
#include <cstdint>
#include <optional>

#include "interface/frame-manager.h"

namespace vision {

class FrameManagerV1 final : public IFrameManager {
 public:
  FrameManagerV1();
  ~FrameManagerV1() override;

  FrameManagerV1(const FrameManagerV1&) = delete;
  auto operator=(const FrameManagerV1&) -> FrameManagerV1& = delete;
  FrameManagerV1(FrameManagerV1&&) = delete;
  auto operator=(FrameManagerV1&&) -> FrameManagerV1& = delete;

  [[nodiscard]] auto Acquire() -> std::optional<Frame> override;
  auto               Release() -> void override;

 private:
  enum class State : std::uint8_t {
    kAvailable = 0,
    kAcquired = 1,
  };

  std::atomic<State> state_{State::kAvailable};
  static_assert(std::atomic<State>::is_always_lock_free);
};

} // namespace vision
