#pragma once

#include <cstdint>
#include <optional>

namespace vision {

enum class ClientActionStatus : std::uint8_t {
  kSucceeded,
  kCanceled,
  kAborted,
  kRejected,
  kUnavailable,
  kTransportError,
};

template <typename Result>
struct ActionCompletion final {
  ClientActionStatus    status{ClientActionStatus::kTransportError};
  std::optional<Result> result;
};

}
