#include "frame-manager/frame-manager-v1.h"

#include <gtest/gtest.h>
#include <plaif_vision_storage/interface/block-storage.h>

#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "frame-manager.h"

namespace vision {
namespace {

using plaif::storage::BlockHandle;
using plaif::storage::BlockId;
using plaif::storage::IBlockStorage;

class FakeBlockStorage final : public IBlockStorage {
 public:
  auto Allocate(std::uint64_t bytes) -> std::optional<BlockId> override {
    ++alloc_cnt_;
    if (fail_alloc_at_.has_value() && alloc_cnt_ == *fail_alloc_at_) {
      fail_alloc_at_.reset();
      return std::nullopt;
    }
    if (initialized_ || bytes == 0u) {
      return std::nullopt;
    }
    const BlockId id = (duplicate_id_ && !reservations_.empty()) ? BlockId{0u} : static_cast<BlockId>(reservations_.size());
    reservations_.push_back(bytes);
    return id;
  }

  auto Initialize() -> bool override {
    ++init_cnt_;
    if (fail_init_) {
      fail_init_ = false;
      return false;
    }
    if (initialized_) {
      return false;
    }
    ++gen_;
    slots_.clear();
    slots_.reserve(reservations_.size());
    for (std::size_t idx = 0u; idx < reservations_.size(); ++idx) {
      slots_.push_back(BlockHandle{"shm://slot-" + std::to_string(idx) + "-" + std::to_string(gen_), reservations_[idx]});
    }
    if (override_cap_.has_value() && !slots_.empty()) {
      slots_[0] = std::move(*override_cap_);
      override_cap_.reset();
    }
    if (override_mask_.has_value() && slots_.size() >= 2u) {
      slots_[1] = std::move(*override_mask_);
      override_mask_.reset();
    }
    initialized_ = true;
    return true;
  }

  auto Deinitialize() -> void override {
    ++deinit_cnt_;
    slots_.clear();
    reservations_.clear();
    duplicate_id_ = false;
    drop_handle_id_.reset();
    initialized_ = false;
  }

  auto GetHandle(BlockId id) const -> std::optional<BlockHandle> override {
    if (!initialized_ || static_cast<std::size_t>(id) >= slots_.size()) {
      return std::nullopt;
    }
    if (drop_handle_id_.has_value() && *drop_handle_id_ == id) {
      return std::nullopt;
    }
    return slots_[static_cast<std::size_t>(id)];
  }

  auto SetFailAllocateAt(int call_index) -> void { fail_alloc_at_ = call_index; }
  auto SetDuplicateId(bool duplicate) -> void { duplicate_id_ = duplicate; }
  auto SetFailInitialize(bool should_fail) -> void { fail_init_ = should_fail; }
  auto SetDropHandleId(BlockId id) -> void { drop_handle_id_ = id; }
  auto SetOverrideHandles(BlockHandle cap,
                          BlockHandle mask) -> void {
    override_cap_  = std::move(cap);
    override_mask_ = std::move(mask);
  }

  auto AllocCount() const -> int { return alloc_cnt_; }
  auto InitCount() const -> int { return init_cnt_; }
  auto DeinitCount() const -> int { return deinit_cnt_; }

 private:
  int                        alloc_cnt_{0};
  int                        init_cnt_{0};
  int                        deinit_cnt_{0};
  int                        gen_{0};
  bool                       initialized_{false};
  bool                       duplicate_id_{false};
  bool                       fail_init_{false};
  std::optional<int>         fail_alloc_at_;
  std::optional<BlockId>     drop_handle_id_;
  std::optional<BlockHandle> override_cap_;
  std::optional<BlockHandle> override_mask_;
  std::vector<std::uint64_t> reservations_;
  std::vector<BlockHandle>   slots_;
};

// test/p0-c/plan.md P0-C C1
TEST(FrameManagerV1Test,
     TypeAndInterfaceContract) {
  EXPECT_TRUE(std::is_abstract_v<IFrameManager>);
  EXPECT_TRUE(std::has_virtual_destructor_v<IFrameManager>);
  EXPECT_TRUE(std::is_abstract_v<IBlockStorage>);
  EXPECT_TRUE(std::has_virtual_destructor_v<IBlockStorage>);

  EXPECT_TRUE((std::is_base_of_v<IFrameManager, FrameManagerV1>));
  EXPECT_TRUE(std::is_final_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_default_constructible_v<FrameManagerV1>);
  EXPECT_TRUE((std::is_constructible_v<FrameManagerV1, std::shared_ptr<IBlockStorage>>));
  EXPECT_FALSE(std::is_copy_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_copy_assignable_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_move_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_move_assignable_v<FrameManagerV1>);

  auto                           storage = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  EXPECT_NE(mgr, nullptr);
}

// test/p0-c/plan.md P0-C C2
TEST(FrameManagerV1Test,
     AcquiresFrameWhenAvailableAndRejectsSecondAcquire) {
  auto                           storage = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto first = mgr->Acquire();
  EXPECT_TRUE(first.has_value());

  const auto second = mgr->Acquire();
  EXPECT_FALSE(second.has_value());
}

// test/p0-c/plan.md P0-C C3
TEST(FrameManagerV1Test,
     ReusesFrameAfterRelease) {
  auto                           storage = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto first = mgr->Acquire();
  ASSERT_TRUE(first.has_value());

  mgr->Release();

  const auto reused = mgr->Acquire();
  EXPECT_TRUE(reused.has_value());

  const auto rejected = mgr->Acquire();
  EXPECT_FALSE(rejected.has_value());
}

// test/p0-c/plan.md P0-C C4
TEST(FrameManagerV1Test,
     ReleaseWhenIdleCausesNoStateChange) {
  auto                           storage = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  mgr->Release();
  mgr->Release();

  const auto first = mgr->Acquire();
  EXPECT_TRUE(first.has_value());
  const auto first_rejected = mgr->Acquire();
  EXPECT_FALSE(first_rejected.has_value());

  mgr->Release();
  mgr->Release();

  const auto second = mgr->Acquire();
  EXPECT_TRUE(second.has_value());
  const auto second_rejected = mgr->Acquire();
  EXPECT_FALSE(second_rejected.has_value());
}

// test/p0-c/plan.md P0-C C5
TEST(FrameManagerV1Test,
     ConcurrentAcquireGrantsOnlyOneOwner) {
  static constexpr int           kRounds  = 200;
  static constexpr std::size_t   kThreads = 2u;
  auto                           storage  = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr      = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  for (int round = 0; round < kRounds; ++round) {
    std::mutex                mtx;
    std::condition_variable   cv;
    std::size_t               ready_cnt = 0u;
    std::array<int, kThreads> acquired{0, 0};

    auto worker = [&](std::size_t idx) {
      {
        std::unique_lock<std::mutex> lock(mtx);
        ++ready_cnt;
        if (ready_cnt == kThreads) {
          cv.notify_all();
        } else {
          cv.wait(lock, [&ready_cnt] { return ready_cnt == kThreads; });
        }
      }
      acquired[idx] = mgr->Acquire().has_value() ? 1 : 0;
    };

    std::thread thread_0(worker, std::size_t{0u});
    std::thread thread_1(worker, std::size_t{1u});
    thread_0.join();
    thread_1.join();

    const int acquired_cnt = acquired[0] + acquired[1];
    EXPECT_EQ(acquired_cnt, 1);
    mgr->Release();
  }
}

// test/p0-c/plan.md P0-C C6
TEST(FrameManagerV1Test,
     RejectsAcquireBeforeInitializeAndAfterDeinitialize) {
  {
    std::shared_ptr<IFrameManager> null_mgr = std::make_shared<FrameManagerV1>(nullptr);
    EXPECT_FALSE(null_mgr->Initialize(64u, 32u));
    EXPECT_FALSE(null_mgr->Acquire().has_value());
    null_mgr->Deinitialize();
    EXPECT_FALSE(null_mgr->Acquire().has_value());
  }

  auto storage = std::make_shared<FakeBlockStorage>();
  {
    std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>(storage);
    EXPECT_FALSE(mgr->Acquire().has_value());
    mgr->Release();
    mgr->Deinitialize();
    EXPECT_EQ(storage->DeinitCount(), 0);
    EXPECT_FALSE(mgr->Acquire().has_value());

    ASSERT_TRUE(mgr->Initialize(64u, 32u));
    mgr->Deinitialize();
    EXPECT_EQ(storage->DeinitCount(), 1);
    EXPECT_FALSE(mgr->Acquire().has_value());

    ASSERT_TRUE(mgr->Initialize(64u, 32u));
  }
  EXPECT_EQ(storage->DeinitCount(), 2);
}

// test/p0-c/plan.md P0-C C7
TEST(FrameManagerV1Test,
     RejectsZeroByteOrDuplicateInitializeWithNoStateChange) {
  auto                           storage = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);

  EXPECT_FALSE(mgr->Initialize(0u, 32u));
  EXPECT_FALSE(mgr->Initialize(64u, 0u));
  EXPECT_FALSE(mgr->Initialize(0u, 0u));
  EXPECT_EQ(storage->AllocCount(), 0);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetFailAllocateAt(1);
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->AllocCount(), 1);
  EXPECT_EQ(storage->DeinitCount(), 0);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetFailAllocateAt(3);
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->AllocCount(), 3);
  EXPECT_EQ(storage->DeinitCount(), 1);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetDuplicateId(true);
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeinitCount(), 2);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetFailInitialize(true);
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeinitCount(), 3);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetDropHandleId(1u);
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeinitCount(), 4);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetOverrideHandles(BlockHandle{"", 64u}, BlockHandle{"shm://mask-bad", 32u});
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeinitCount(), 5);

  storage->SetOverrideHandles(BlockHandle{"shm://same", 64u}, BlockHandle{"shm://same", 32u});
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeinitCount(), 6);

  storage->SetOverrideHandles(BlockHandle{"shm://cap-bad", 32u}, BlockHandle{"shm://mask-bad", 32u});
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeinitCount(), 7);

  ASSERT_TRUE(mgr->Initialize(64u, 32u));
  const int alloc_after_init = storage->AllocCount();
  EXPECT_FALSE(mgr->Initialize(128u, 64u));
  EXPECT_EQ(storage->AllocCount(), alloc_after_init);

  const auto frame = mgr->Acquire();
  ASSERT_TRUE(frame.has_value());
  EXPECT_EQ(frame->cap.bytes, 64u);
  EXPECT_EQ(frame->mask.bytes, 32u);

  EXPECT_FALSE(mgr->Initialize(128u, 64u));
  EXPECT_EQ(storage->AllocCount(), alloc_after_init);
  EXPECT_FALSE(mgr->Acquire().has_value());

  mgr->Release();
  const auto after_dup = mgr->Acquire();
  ASSERT_TRUE(after_dup.has_value());
  EXPECT_EQ(after_dup->cap.key, frame->cap.key);
  EXPECT_EQ(after_dup->cap.bytes, 64u);
  EXPECT_EQ(after_dup->mask.key, frame->mask.key);
  EXPECT_EQ(after_dup->mask.bytes, 32u);
}

// test/p0-c/plan.md P0-C C8
TEST(FrameManagerV1Test,
     PassesThroughOpaqueStorageHandlesAndReusesAcrossRelease) {
  auto storage = std::make_shared<FakeBlockStorage>();
  storage->SetOverrideHandles(BlockHandle{"shm://capture-1", 64u}, BlockHandle{"shm://mask-1", 32u});
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto frame_1 = mgr->Acquire();
  ASSERT_TRUE(frame_1.has_value());
  EXPECT_EQ(frame_1->cap.key, "shm://capture-1");
  EXPECT_EQ(frame_1->cap.bytes, 64u);
  EXPECT_EQ(frame_1->mask.key, "shm://mask-1");
  EXPECT_EQ(frame_1->mask.bytes, 32u);

  mgr->Release();

  const auto frame_2 = mgr->Acquire();
  ASSERT_TRUE(frame_2.has_value());
  EXPECT_EQ(frame_2->cap.key, "shm://capture-1");
  EXPECT_EQ(frame_2->cap.bytes, 64u);
  EXPECT_EQ(frame_2->mask.key, "shm://mask-1");
  EXPECT_EQ(frame_2->mask.bytes, 32u);

  mgr->Release();
  mgr->Deinitialize();
  EXPECT_EQ(storage->DeinitCount(), 1);
}

// test/p0-c/plan.md P0-C C9
TEST(FrameManagerV1Test,
     DeinitializeWhileAcquiredKeepsOwnershipUntilReleased) {
  auto                           storage = std::make_shared<FakeBlockStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto first = mgr->Acquire();
  ASSERT_TRUE(first.has_value());

  mgr->Deinitialize();
  EXPECT_EQ(storage->DeinitCount(), 0);
  EXPECT_FALSE(mgr->Acquire().has_value());
  EXPECT_FALSE(mgr->Initialize(128u, 64u));

  mgr->Release();
  const auto still_initialized = mgr->Acquire();
  ASSERT_TRUE(still_initialized.has_value());
  EXPECT_EQ(still_initialized->cap.key, first->cap.key);
  EXPECT_EQ(still_initialized->cap.bytes, 64u);
  EXPECT_EQ(still_initialized->mask.key, first->mask.key);
  EXPECT_EQ(still_initialized->mask.bytes, 32u);

  mgr->Release();
  mgr->Deinitialize();
  EXPECT_EQ(storage->DeinitCount(), 1);
  EXPECT_FALSE(mgr->Acquire().has_value());

  ASSERT_TRUE(mgr->Initialize(128u, 64u));
  const auto resized = mgr->Acquire();
  ASSERT_TRUE(resized.has_value());
  EXPECT_NE(resized->cap.key, first->cap.key);
  EXPECT_EQ(resized->cap.bytes, 128u);
  EXPECT_NE(resized->mask.key, first->mask.key);
  EXPECT_EQ(resized->mask.bytes, 64u);
}

} // namespace
} // namespace vision
