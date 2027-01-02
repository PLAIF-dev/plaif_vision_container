#include "domain/slot-store.h"

#include <gtest/gtest.h>
#include <plaif_vision_storage/interface/block-storage.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace {

using plaif::storage::BlockHandle;
using plaif::storage::BlockId;
using plaif::storage::BlockStatus;
using plaif::storage::ConstByteSpan;
using plaif::storage::domain::SlotStore;

struct ParsedKey final {
  std::string   epoch;
  std::string   slot;
  std::uint64_t gen{0};
};

auto MakePattern(std::size_t  size,
                 std::uint8_t seed) -> std::vector<std::uint8_t> {
  std::vector<std::uint8_t> buf(size);
  const std::size_t         stripe = std::min<std::size_t>(size, 4096U);
  for (std::size_t idx = 0; idx < stripe; ++idx) {
    buf[idx] = static_cast<std::uint8_t>((idx * 131U + seed) & 0xFFU);
  }
  for (std::size_t offset = stripe; offset < size; offset += stripe) {
    const std::size_t copy_len = std::min(stripe, size - offset);
    std::memcpy(buf.data() + offset, buf.data(), copy_len);
  }
  return buf;
}

auto MakeConstSpan(const std::vector<std::uint8_t>& buf) -> ConstByteSpan {
  return ConstByteSpan{buf.empty() ? nullptr : reinterpret_cast<const std::byte*>(buf.data()), static_cast<std::uint64_t>(buf.size())};
}

auto HasBlkPrefix(const std::string& key) -> bool { return key.rfind("blk://", 0) == 0; }

auto ParseKey(const std::string& key) -> std::optional<ParsedKey> {
  constexpr const char* kPrefix     = "blk://";
  constexpr std::size_t kPrefixSize = 6;
  if (key.rfind(kPrefix, 0) != 0) {
    return std::nullopt;
  }
  const auto sep1 = key.find(':', kPrefixSize);
  if (sep1 == std::string::npos || sep1 == kPrefixSize) {
    return std::nullopt;
  }
  const auto sep2 = key.find(':', sep1 + 1);
  if (sep2 == std::string::npos || sep2 == sep1 + 1 || sep2 + 1 >= key.size()) {
    return std::nullopt;
  }
  const std::string gen_str = key.substr(sep2 + 1);
  if (gen_str.front() == '-') {
    return std::nullopt;
  }
  char* end_ptr      = nullptr;
  errno              = 0;
  const auto gen_val = std::strtoull(gen_str.c_str(), &end_ptr, 10);
  if (errno != 0 || end_ptr == nullptr || *end_ptr != '\0' || gen_val == 0) {
    return std::nullopt;
  }
  return ParsedKey{
      key.substr(kPrefixSize, sep1 - kPrefixSize),
      key.substr(sep1 + 1, sep2 - sep1 - 1),
      static_cast<std::uint64_t>(gen_val),
  };
}

} // namespace

// S1
TEST(SlotStoreTest,
     LifecycleReserveInitializeDeinitializeAndReinitialize) {
  SlotStore store(2, 256);

  EXPECT_EQ(store.Allocate(64), std::optional<BlockId>(0));
  EXPECT_EQ(store.Allocate(128), std::optional<BlockId>(1));
  EXPECT_EQ(store.GetHandle(0), std::nullopt);

  store.Deinitialize();
  EXPECT_EQ(store.GetHandle(0), std::nullopt);

  ASSERT_TRUE(store.Initialize());
  EXPECT_FALSE(store.Initialize());
  EXPECT_EQ(store.Allocate(32), std::nullopt);

  const auto handle0 = store.GetHandle(0);
  const auto handle1 = store.GetHandle(1);
  ASSERT_TRUE(handle0.has_value());
  ASSERT_TRUE(handle1.has_value());
  EXPECT_TRUE(HasBlkPrefix(handle0->key));
  EXPECT_TRUE(HasBlkPrefix(handle1->key));
  EXPECT_NE(handle0->key, handle1->key);
  EXPECT_EQ(handle0->bytes, 64U);
  EXPECT_EQ(handle1->bytes, 128U);
  EXPECT_EQ(store.GetHandle(2), std::nullopt);

  store.Deinitialize();
  EXPECT_EQ(store.GetHandle(0), std::nullopt);

  EXPECT_EQ(store.Allocate(256), std::optional<BlockId>(0));
  ASSERT_TRUE(store.Initialize());

  const auto new_handle0 = store.GetHandle(0);
  ASSERT_TRUE(new_handle0.has_value());
  EXPECT_TRUE(HasBlkPrefix(new_handle0->key));
  EXPECT_NE(new_handle0->key, handle0->key);
  EXPECT_EQ(new_handle0->bytes, 256U);

  const auto old_payload = MakePattern(64, 7);
  EXPECT_EQ(store.WriteSlot(*handle0, MakeConstSpan(old_payload)), BlockStatus::kNotFound);
}

// S2
TEST(SlotStoreTest,
     RejectsInvalidConfigSizesAndCapacityOverflow) {
  SlotStore zero_slots(0, 64);
  EXPECT_EQ(zero_slots.Allocate(16), std::nullopt);
  EXPECT_FALSE(zero_slots.Initialize());

  SlotStore zero_bytes(2, 0);
  EXPECT_EQ(zero_bytes.Allocate(1), std::nullopt);
  EXPECT_FALSE(zero_bytes.Initialize());

  SlotStore store(2, 64);
  EXPECT_EQ(store.Allocate(0), std::nullopt);
  EXPECT_EQ(store.Allocate(65), std::nullopt);
  EXPECT_EQ(store.Allocate(64), std::optional<BlockId>(0));
  EXPECT_EQ(store.Allocate(32), std::optional<BlockId>(1));
  EXPECT_EQ(store.Allocate(16), std::nullopt);
}

// S3
TEST(SlotStoreTest,
     WriteReadRoundTripAndStatusValidation) {
  SlotStore store(2, 128);
  ASSERT_EQ(store.Allocate(64), std::optional<BlockId>(0));

  const auto                payload = MakePattern(64, 17);
  std::vector<std::uint8_t> read_buf;
  const BlockHandle         uninit_handle{"blk://1:0:1", 64};
  EXPECT_EQ(store.WriteSlot(uninit_handle, MakeConstSpan(payload)), BlockStatus::kUnavailable);
  EXPECT_EQ(store.ReadSlot(uninit_handle, read_buf), BlockStatus::kUnavailable);

  ASSERT_TRUE(store.Initialize());
  const auto handle0 = store.GetHandle(0);
  ASSERT_TRUE(handle0.has_value());

  EXPECT_EQ(store.WriteSlot(*handle0, MakeConstSpan(payload)), BlockStatus::kOk);
  EXPECT_EQ(store.ReadSlot(*handle0, read_buf), BlockStatus::kOk);
  EXPECT_EQ(read_buf, payload);

  const auto oversize_buf = MakePattern(129, 3);
  EXPECT_EQ(store.WriteSlot(BlockHandle{"", 64}, MakeConstSpan(payload)), BlockStatus::kInvalidArg);
  EXPECT_EQ(store.ReadSlot(BlockHandle{"", 64}, read_buf), BlockStatus::kInvalidArg);
  EXPECT_EQ(store.WriteSlot(BlockHandle{handle0->key, 0}, MakeConstSpan(payload)), BlockStatus::kInvalidArg);
  EXPECT_EQ(store.ReadSlot(BlockHandle{handle0->key, 0}, read_buf), BlockStatus::kInvalidArg);
  EXPECT_EQ(store.WriteSlot(*handle0, ConstByteSpan{nullptr, 64}), BlockStatus::kInvalidArg);
  EXPECT_EQ(store.WriteSlot(BlockHandle{handle0->key, 129}, MakeConstSpan(oversize_buf)), BlockStatus::kInvalidArg);
  EXPECT_EQ(store.ReadSlot(BlockHandle{handle0->key, 129}, read_buf), BlockStatus::kInvalidArg);

  const auto short_buf = MakePattern(32, 5);
  const auto long_buf  = MakePattern(96, 9);
  EXPECT_EQ(store.WriteSlot(*handle0, MakeConstSpan(short_buf)), BlockStatus::kSizeMismatch);
  EXPECT_EQ(store.WriteSlot(*handle0, MakeConstSpan(long_buf)), BlockStatus::kSizeMismatch);

  const std::array<const char*, 5> bad_keys{
      "bad",
      "blk://0:0:1",
      "blk://1:00:1",
      "blk://1:0:0",
      "blk://999:0:1x",
  };
  for (const char* bad_key : bad_keys) {
    const BlockHandle bad_handle{bad_key, 64};
    EXPECT_EQ(store.WriteSlot(bad_handle, MakeConstSpan(payload)), BlockStatus::kNotFound) << bad_key;
    EXPECT_EQ(store.ReadSlot(bad_handle, read_buf), BlockStatus::kNotFound) << bad_key;
  }

  const auto parsed = ParseKey(handle0->key);
  ASSERT_TRUE(parsed.has_value());
  const BlockHandle out_of_range{"blk://" + parsed->epoch + ":99:" + std::to_string(parsed->gen), 64};
  const BlockHandle wrong_gen{
      "blk://" + parsed->epoch + ":" + parsed->slot + ":" + std::to_string(parsed->gen + 1),
      64,
  };
  EXPECT_EQ(store.WriteSlot(out_of_range, MakeConstSpan(payload)), BlockStatus::kNotFound);
  EXPECT_EQ(store.ReadSlot(out_of_range, read_buf), BlockStatus::kNotFound);
  EXPECT_EQ(store.WriteSlot(wrong_gen, MakeConstSpan(payload)), BlockStatus::kNotFound);
  EXPECT_EQ(store.ReadSlot(wrong_gen, read_buf), BlockStatus::kNotFound);
}

// S4
TEST(SlotStoreTest,
     ConcurrentAccessSerializesWithoutCorruption) {
  constexpr std::uint64_t kSlotBytes = 4ULL * 1024ULL * 1024ULL;
  constexpr std::size_t   kThreadCnt = 4;
  constexpr std::uint32_t kIters     = 20;

  SlotStore store(2, kSlotBytes);
  ASSERT_EQ(store.Allocate(kSlotBytes), std::optional<BlockId>(0));
  ASSERT_EQ(store.Allocate(kSlotBytes), std::optional<BlockId>(1));
  ASSERT_TRUE(store.Initialize());

  const auto handle0 = store.GetHandle(0);
  const auto handle1 = store.GetHandle(1);
  ASSERT_TRUE(handle0.has_value());
  ASSERT_TRUE(handle1.has_value());

  const std::array<std::vector<std::uint8_t>, kThreadCnt> patterns{
      MakePattern(static_cast<std::size_t>(kSlotBytes), 0x11),
      MakePattern(static_cast<std::size_t>(kSlotBytes), 0x37),
      MakePattern(static_cast<std::size_t>(kSlotBytes), 0x5D),
      MakePattern(static_cast<std::size_t>(kSlotBytes), 0x7F),
  };

  {
    std::array<BlockStatus, 2> slot_res{BlockStatus::kInternal, BlockStatus::kInternal};
    auto                       write_distinct = [&](std::size_t idx, const BlockHandle& handle) -> void { slot_res[idx] = store.WriteSlot(handle, MakeConstSpan(patterns[idx])); };

    std::thread th0(write_distinct, std::size_t{0}, std::cref(*handle0));
    std::thread th1(write_distinct, std::size_t{1}, std::cref(*handle1));
    th0.join();
    th1.join();

    EXPECT_EQ(slot_res[0], BlockStatus::kOk);
    EXPECT_EQ(slot_res[1], BlockStatus::kOk);

    std::vector<std::uint8_t> read_buf;
    ASSERT_EQ(store.ReadSlot(*handle0, read_buf), BlockStatus::kOk);
    EXPECT_EQ(read_buf, patterns[0]);
    ASSERT_EQ(store.ReadSlot(*handle1, read_buf), BlockStatus::kOk);
    EXPECT_EQ(read_buf, patterns[1]);
  }

  std::array<std::size_t, kThreadCnt> non_ok_cnts{};
  std::vector<std::thread>            workers;
  workers.reserve(kThreadCnt);
  for (std::size_t tid = 0; tid < kThreadCnt; ++tid) {
    workers.emplace_back([&, tid]() -> void {
      for (std::uint32_t iter = 0; iter < kIters; ++iter) {
        if (store.WriteSlot(*handle0, MakeConstSpan(patterns[tid])) != BlockStatus::kOk) {
          ++non_ok_cnts[tid];
        }
      }
    });
  }
  for (auto& worker : workers) {
    worker.join();
  }

  for (std::size_t tid = 0; tid < kThreadCnt; ++tid) {
    EXPECT_EQ(non_ok_cnts[tid], 0U);
  }

  std::vector<std::uint8_t> final_buf;
  ASSERT_EQ(store.ReadSlot(*handle0, final_buf), BlockStatus::kOk);
  ASSERT_EQ(final_buf.size(), static_cast<std::size_t>(kSlotBytes));
  bool matches_pattern = false;
  for (const auto& pattern : patterns) {
    if (final_buf == pattern) {
      matches_pattern = true;
      break;
    }
  }
  EXPECT_TRUE(matches_pattern);
}
