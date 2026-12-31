#pragma once

namespace vision {

class IVisionEndpoint {
 public:
  virtual ~IVisionEndpoint() = default;

  [[nodiscard]] virtual auto Start() -> bool = 0;
  virtual auto               Stop() -> void  = 0;
};

} // namespace vision
