#pragma once

#include <cstdint>
#include <optional>

namespace vision {

enum class ResponseStatus : std::uint8_t {
  kOk = 0,
  kUnavailable = 1,
  kTransportError = 2,
};

template <typename Payload>
struct ClientResponse final {
  ResponseStatus         status{ResponseStatus::kTransportError};
  std::optional<Payload> resp;
};

} // namespace vision
