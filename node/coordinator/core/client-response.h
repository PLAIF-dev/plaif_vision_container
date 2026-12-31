#pragma once

#include <cstdint>
#include <optional>

namespace vision {

enum class ResponseStatus : std::uint8_t {
  kOk             = 0,
  kUnavailable    = 1,
  kTransportError = 2,
};

/*
 * coordinator와 다른 세부 로직이 담긴 노드들의 통신 규약.
 * 그 세 노드 전부 service call 방식이어서 이 구조를 사용한다.
 */
template <typename Payload>
struct ClientResponse final {
  ResponseStatus         status{ResponseStatus::kTransportError};
  std::optional<Payload> resp;
};

} // namespace vision
