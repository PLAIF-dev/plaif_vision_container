#include "frame-storage/process-frame-storage.h"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <system_error>
#include <utility>

namespace vision {

namespace {

constexpr const char* kProcKeyPrefix    = "proc://0x";
constexpr std::size_t kProcKeyPrefixLen = 9u;

auto FormatKey(std::uintptr_t addr) -> std::string {
  if (addr == 0u) {
    return {};
  }
  std::array<char, 32> buf{};
  const auto           res = std::to_chars(buf.data(), buf.data() + buf.size(), addr, 16);
  if (res.ec != std::errc{}) {
    return {};
  }
  std::string key(kProcKeyPrefix, kProcKeyPrefixLen);
  key.append(buf.data(), res.ptr);
  return key;
}

} // namespace

ProcessFrameStorage::ProcessFrameStorage() = default;

ProcessFrameStorage::~ProcessFrameStorage() = default;

auto ProcessFrameStorage::Allocate(std::uint64_t capture_bytes,
                                   std::uint64_t mask_bytes) -> std::optional<Frame> {
  if (capture_buf_ || mask_buf_) {
    return std::nullopt;
  }
  if (capture_bytes == 0u || mask_bytes == 0u) {
    return std::nullopt;
  }
  constexpr auto kMaxAllocBytes = static_cast<std::uint64_t>(std::numeric_limits<std::ptrdiff_t>::max());
  if (capture_bytes > kMaxAllocBytes || mask_bytes > kMaxAllocBytes) {
    return std::nullopt;
  }
  std::unique_ptr<std::byte[]> cap(new (std::nothrow) std::byte[static_cast<std::size_t>(capture_bytes)]());
  if (!cap) {
    return std::nullopt;
  }
  std::unique_ptr<std::byte[]> mask(new (std::nothrow) std::byte[static_cast<std::size_t>(mask_bytes)]());
  if (!mask) {
    return std::nullopt;
  }
  std::string cap_key  = FormatKey(reinterpret_cast<std::uintptr_t>(&cap[0]));
  std::string mask_key = FormatKey(reinterpret_cast<std::uintptr_t>(&mask[0]));
  if (cap_key.empty() || mask_key.empty()) {
    return std::nullopt;
  }
  capture_buf_ = std::move(cap);
  mask_buf_    = std::move(mask);
  return Frame{
      CaptureHandle{std::move(cap_key), capture_bytes},
      MaskHandle{std::move(mask_key), mask_bytes},
  };
}

auto ProcessFrameStorage::Deallocate() -> void {
  capture_buf_.reset();
  mask_buf_.reset();
}

auto ProcessFrameStorage::DecodeAddress(const std::string& key) -> std::optional<std::uintptr_t> {
  if (key.size() <= kProcKeyPrefixLen) {
    return std::nullopt;
  }
  if (key.compare(0u, kProcKeyPrefixLen, kProcKeyPrefix) != 0) {
    return std::nullopt;
  }
  const char*    begin = key.data() + kProcKeyPrefixLen;
  const char*    end   = key.data() + key.size();
  std::uintptr_t addr  = 0u;
  const auto     res   = std::from_chars(begin, end, addr, 16);
  if (res.ec != std::errc{} || res.ptr != end || addr == 0u) {
    return std::nullopt;
  }
  return addr;
}

} // namespace vision
