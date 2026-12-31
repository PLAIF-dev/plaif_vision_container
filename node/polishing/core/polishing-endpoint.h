#pragma once

namespace vision::polishing {

class IPolishingEndpoint {
 public:
  virtual ~IPolishingEndpoint() = default;

  [[nodiscard]] virtual auto Start() -> bool = 0;
  virtual auto               Stop() -> void  = 0;
};

} // namespace vision::polishing
