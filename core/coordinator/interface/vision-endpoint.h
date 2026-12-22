#pragma once

namespace vision {

class IVisionEndpoint {
 public:
  virtual ~IVisionEndpoint() = default;

  virtual auto Start() -> bool = 0;
  virtual auto Stop() -> void = 0;
};

}
