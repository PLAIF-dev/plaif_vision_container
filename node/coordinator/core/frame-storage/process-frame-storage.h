#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "frame-storage.h"

namespace vision {

class ProcessFrameStorage final : public IFrameStorage {
 public:
  ProcessFrameStorage();
  ~ProcessFrameStorage() override;

  ProcessFrameStorage(const ProcessFrameStorage&)                    = delete;
  auto operator=(const ProcessFrameStorage&) -> ProcessFrameStorage& = delete;
  ProcessFrameStorage(ProcessFrameStorage&&)                         = delete;
  auto operator=(ProcessFrameStorage&&) -> ProcessFrameStorage&      = delete;

  [[nodiscard]] auto        Allocate(std::uint64_t capture_bytes,
                                     std::uint64_t mask_bytes) -> std::optional<Frame> override;
  auto                      Deallocate() -> void override;
  [[nodiscard]] static auto DecodeAddress(const std::string& key) -> std::optional<std::uintptr_t>;

 private:
  std::unique_ptr<std::byte[]> capture_buf_;
  std::unique_ptr<std::byte[]> mask_buf_;
};

} // namespace vision
