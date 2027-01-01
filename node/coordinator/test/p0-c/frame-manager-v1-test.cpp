#include "frame-manager/frame-manager-v1.h"

#include <gtest/gtest.h>

#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>

#include "frame-manager.h"
#include "frame-storage.h"
#include "frame-storage/process-frame-storage.h"

namespace vision {
namespace {

class FakeFrameStorage final : public IFrameStorage {
 public:
  auto Allocate(std::uint64_t capture_bytes,
                std::uint64_t mask_bytes) -> std::optional<Frame> override {
    ++alloc_cnt_;
    last_capture_bytes_ = capture_bytes;
    last_mask_bytes_    = mask_bytes;
    if (should_fail_) {
      should_fail_ = false;
      return std::nullopt;
    }
    if (override_frame_.has_value()) {
      auto out = std::move(override_frame_);
      override_frame_.reset();
      return out;
    }
    ++seq_;
    const std::string suffix = std::to_string(seq_);
    return Frame{
        CaptureHandle{"shm://capture-" + suffix, capture_bytes},
        MaskHandle{"shm://mask-" + suffix, mask_bytes},
    };
  }

  auto Deallocate() -> void override { ++dealloc_cnt_; }

  auto SetFailNext(bool should_fail) -> void { should_fail_ = should_fail; }
  auto SetOverrideFrame(Frame frame) -> void { override_frame_ = std::move(frame); }

  auto AllocCount() const -> int { return alloc_cnt_; }
  auto DeallocCount() const -> int { return dealloc_cnt_; }
  auto LastCaptureBytes() const -> std::uint64_t { return last_capture_bytes_; }
  auto LastMaskBytes() const -> std::uint64_t { return last_mask_bytes_; }

 private:
  int                  alloc_cnt_{0};
  int                  dealloc_cnt_{0};
  int                  seq_{0};
  bool                 should_fail_{false};
  std::optional<Frame> override_frame_;
  std::uint64_t        last_capture_bytes_{0u};
  std::uint64_t        last_mask_bytes_{0u};
};

// test/p0-c/plan.md P0-C C1
TEST(FrameManagerV1Test,
     TypeAndInterfaceContract) {
  EXPECT_TRUE(std::is_abstract_v<IFrameManager>);
  EXPECT_TRUE(std::has_virtual_destructor_v<IFrameManager>);
  EXPECT_TRUE(std::is_abstract_v<IFrameStorage>);
  EXPECT_TRUE(std::has_virtual_destructor_v<IFrameStorage>);

  EXPECT_TRUE((std::is_base_of_v<IFrameManager, FrameManagerV1>));
  EXPECT_TRUE(std::is_final_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_default_constructible_v<FrameManagerV1>);
  EXPECT_TRUE((std::is_constructible_v<FrameManagerV1, std::shared_ptr<IFrameStorage>>));
  EXPECT_FALSE(std::is_copy_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_copy_assignable_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_move_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_move_assignable_v<FrameManagerV1>);

  EXPECT_TRUE((std::is_base_of_v<IFrameStorage, ProcessFrameStorage>));
  EXPECT_TRUE(std::is_final_v<ProcessFrameStorage>);
  EXPECT_TRUE(std::is_default_constructible_v<ProcessFrameStorage>);
  EXPECT_FALSE(std::is_copy_constructible_v<ProcessFrameStorage>);
  EXPECT_FALSE(std::is_copy_assignable_v<ProcessFrameStorage>);
  EXPECT_FALSE(std::is_move_constructible_v<ProcessFrameStorage>);
  EXPECT_FALSE(std::is_move_assignable_v<ProcessFrameStorage>);

  auto                           storage = std::make_shared<FakeFrameStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  EXPECT_NE(mgr, nullptr);
}

// test/p0-c/plan.md P0-C C2
TEST(FrameManagerV1Test,
     AcquiresFrameWhenAvailableAndRejectsSecondAcquire) {
  auto                           storage = std::make_shared<FakeFrameStorage>();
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
  auto                           storage = std::make_shared<FakeFrameStorage>();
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
  auto                           storage = std::make_shared<FakeFrameStorage>();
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
  auto                           storage  = std::make_shared<FakeFrameStorage>();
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

  auto storage = std::make_shared<FakeFrameStorage>();
  {
    std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>(storage);
    EXPECT_FALSE(mgr->Acquire().has_value());
    mgr->Release();
    mgr->Deinitialize();
    EXPECT_EQ(storage->DeallocCount(), 0);
    EXPECT_FALSE(mgr->Acquire().has_value());

    ASSERT_TRUE(mgr->Initialize(64u, 32u));
    mgr->Deinitialize();
    EXPECT_EQ(storage->DeallocCount(), 1);
    EXPECT_FALSE(mgr->Acquire().has_value());

    ASSERT_TRUE(mgr->Initialize(64u, 32u));
  }
  EXPECT_EQ(storage->DeallocCount(), 2);
}

// test/p0-c/plan.md P0-C C7
TEST(FrameManagerV1Test,
     RejectsZeroByteOrDuplicateInitializeWithNoStateChange) {
  auto                           storage = std::make_shared<FakeFrameStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);

  EXPECT_FALSE(mgr->Initialize(0u, 32u));
  EXPECT_FALSE(mgr->Initialize(64u, 0u));
  EXPECT_FALSE(mgr->Initialize(0u, 0u));
  EXPECT_EQ(storage->AllocCount(), 0);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetFailNext(true);
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->AllocCount(), 1);
  EXPECT_EQ(storage->DeallocCount(), 0);
  EXPECT_FALSE(mgr->Acquire().has_value());

  storage->SetOverrideFrame(Frame{CaptureHandle{"", 64u}, MaskHandle{"shm://mask-bad", 32u}});
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeallocCount(), 1);

  storage->SetOverrideFrame(Frame{CaptureHandle{"shm://same", 64u}, MaskHandle{"shm://same", 32u}});
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeallocCount(), 2);

  storage->SetOverrideFrame(Frame{CaptureHandle{"shm://cap-bad", 32u}, MaskHandle{"shm://mask-bad", 32u}});
  EXPECT_FALSE(mgr->Initialize(64u, 32u));
  EXPECT_EQ(storage->DeallocCount(), 3);

  ASSERT_TRUE(mgr->Initialize(64u, 32u));
  const int alloc_after_init = storage->AllocCount();
  EXPECT_FALSE(mgr->Initialize(128u, 64u));
  EXPECT_EQ(storage->AllocCount(), alloc_after_init);

  const auto frame = mgr->Acquire();
  ASSERT_TRUE(frame.has_value());
  EXPECT_EQ(frame->capture.bytes, 64u);
  EXPECT_EQ(frame->mask.bytes, 32u);

  EXPECT_FALSE(mgr->Initialize(128u, 64u));
  EXPECT_EQ(storage->AllocCount(), alloc_after_init);
  EXPECT_FALSE(mgr->Acquire().has_value());

  mgr->Release();
  const auto after_dup = mgr->Acquire();
  ASSERT_TRUE(after_dup.has_value());
  EXPECT_EQ(after_dup->capture.key, frame->capture.key);
  EXPECT_EQ(after_dup->capture.bytes, 64u);
  EXPECT_EQ(after_dup->mask.key, frame->mask.key);
  EXPECT_EQ(after_dup->mask.bytes, 32u);
}

// test/p0-c/plan.md P0-C C8
TEST(FrameManagerV1Test,
     PassesThroughOpaqueStorageHandlesAndReusesAcrossRelease) {
  auto                           storage = std::make_shared<FakeFrameStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto frame_1 = mgr->Acquire();
  ASSERT_TRUE(frame_1.has_value());
  EXPECT_EQ(frame_1->capture.key, "shm://capture-1");
  EXPECT_EQ(frame_1->capture.bytes, 64u);
  EXPECT_EQ(frame_1->mask.key, "shm://mask-1");
  EXPECT_EQ(frame_1->mask.bytes, 32u);

  mgr->Release();

  const auto frame_2 = mgr->Acquire();
  ASSERT_TRUE(frame_2.has_value());
  EXPECT_EQ(frame_2->capture.key, "shm://capture-1");
  EXPECT_EQ(frame_2->capture.bytes, 64u);
  EXPECT_EQ(frame_2->mask.key, "shm://mask-1");
  EXPECT_EQ(frame_2->mask.bytes, 32u);

  mgr->Release();
  mgr->Deinitialize();
  EXPECT_EQ(storage->DeallocCount(), 1);
}

// test/p0-c/plan.md P0-C C9
TEST(FrameManagerV1Test,
     DeinitializeWhileAcquiredKeepsOwnershipUntilReleased) {
  auto                           storage = std::make_shared<FakeFrameStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto first = mgr->Acquire();
  ASSERT_TRUE(first.has_value());

  mgr->Deinitialize();
  EXPECT_EQ(storage->DeallocCount(), 0);
  EXPECT_FALSE(mgr->Acquire().has_value());
  EXPECT_FALSE(mgr->Initialize(128u, 64u));

  mgr->Release();
  const auto still_initialized = mgr->Acquire();
  ASSERT_TRUE(still_initialized.has_value());
  EXPECT_EQ(still_initialized->capture.key, first->capture.key);
  EXPECT_EQ(still_initialized->capture.bytes, 64u);
  EXPECT_EQ(still_initialized->mask.key, first->mask.key);
  EXPECT_EQ(still_initialized->mask.bytes, 32u);

  mgr->Release();
  mgr->Deinitialize();
  EXPECT_EQ(storage->DeallocCount(), 1);
  EXPECT_FALSE(mgr->Acquire().has_value());

  ASSERT_TRUE(mgr->Initialize(128u, 64u));
  const auto resized = mgr->Acquire();
  ASSERT_TRUE(resized.has_value());
  EXPECT_NE(resized->capture.key, first->capture.key);
  EXPECT_EQ(resized->capture.bytes, 128u);
  EXPECT_NE(resized->mask.key, first->mask.key);
  EXPECT_EQ(resized->mask.bytes, 64u);
}

// test/p0-c/plan.md P0-C C10
TEST(ProcessFrameStorageTest,
     AllocatesValidReusableIntraProcessBuffersMatchingRequestedSizes) {
  auto                           storage = std::make_shared<ProcessFrameStorage>();
  std::shared_ptr<IFrameManager> mgr     = std::make_shared<FrameManagerV1>(storage);
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto frame_1 = mgr->Acquire();
  ASSERT_TRUE(frame_1.has_value());
  EXPECT_FALSE(frame_1->capture.key.empty());
  EXPECT_FALSE(frame_1->mask.key.empty());
  EXPECT_NE(frame_1->capture.key, frame_1->mask.key);
  EXPECT_EQ(frame_1->capture.bytes, 64u);
  EXPECT_EQ(frame_1->mask.bytes, 32u);

  const auto cap_addr_1  = ProcessFrameStorage::DecodeAddress(frame_1->capture.key);
  const auto mask_addr_1 = ProcessFrameStorage::DecodeAddress(frame_1->mask.key);
  ASSERT_TRUE(cap_addr_1.has_value());
  ASSERT_TRUE(mask_addr_1.has_value());

  const bool capture_before_mask = (*cap_addr_1 <= *mask_addr_1) && (*mask_addr_1 - *cap_addr_1 >= frame_1->capture.bytes);
  const bool mask_before_capture = (*mask_addr_1 <= *cap_addr_1) && (*cap_addr_1 - *mask_addr_1 >= frame_1->mask.bytes);
  EXPECT_TRUE(capture_before_mask || mask_before_capture);

  auto* capture_buf = reinterpret_cast<std::byte*>(*cap_addr_1);
  auto* mask_buf    = reinterpret_cast<std::byte*>(*mask_addr_1);
  capture_buf[0]    = std::byte{0x5A};
  capture_buf[63]   = std::byte{0xA5};
  mask_buf[0]       = std::byte{0x5A};
  mask_buf[31]      = std::byte{0xA5};

  mgr->Release();

  const auto frame_2 = mgr->Acquire();
  ASSERT_TRUE(frame_2.has_value());
  EXPECT_EQ(frame_2->capture.key, frame_1->capture.key);
  EXPECT_EQ(frame_2->capture.bytes, frame_1->capture.bytes);
  EXPECT_EQ(frame_2->mask.key, frame_1->mask.key);
  EXPECT_EQ(frame_2->mask.bytes, frame_1->mask.bytes);

  const auto* reused_capture_buf = reinterpret_cast<const std::byte*>(*cap_addr_1);
  const auto* reused_mask_buf    = reinterpret_cast<const std::byte*>(*mask_addr_1);
  EXPECT_EQ(reused_capture_buf[0], std::byte{0x5A});
  EXPECT_EQ(reused_capture_buf[63], std::byte{0xA5});
  EXPECT_EQ(reused_mask_buf[0], std::byte{0x5A});
  EXPECT_EQ(reused_mask_buf[31], std::byte{0xA5});

  mgr->Release();
  mgr->Deinitialize();
  ASSERT_TRUE(mgr->Initialize(128u, 64u));

  const auto resized = mgr->Acquire();
  ASSERT_TRUE(resized.has_value());
  EXPECT_EQ(resized->capture.bytes, 128u);
  EXPECT_EQ(resized->mask.bytes, 64u);
  EXPECT_TRUE(ProcessFrameStorage::DecodeAddress(resized->capture.key).has_value());
  EXPECT_TRUE(ProcessFrameStorage::DecodeAddress(resized->mask.key).has_value());
}

// test/p0-c/plan.md P0-C C11
TEST(ProcessFrameStorageTest,
     RejectsInvalidSizesDuplicateAllocateAndInvalidKeys) {
  ProcessFrameStorage storage;
  const auto          overflow_bytes = static_cast<std::uint64_t>(std::numeric_limits<std::ptrdiff_t>::max()) + 1u;

  EXPECT_FALSE(storage.Allocate(0u, 32u).has_value());
  EXPECT_FALSE(storage.Allocate(64u, 0u).has_value());
  EXPECT_FALSE(storage.Allocate(0u, 0u).has_value());
  EXPECT_FALSE(storage.Allocate(overflow_bytes, 32u).has_value());
  EXPECT_FALSE(storage.Allocate(64u, overflow_bytes).has_value());

  storage.Deallocate();

  const auto allocated = storage.Allocate(64u, 32u);
  ASSERT_TRUE(allocated.has_value());
  EXPECT_FALSE(storage.Allocate(128u, 64u).has_value());

  EXPECT_FALSE(ProcessFrameStorage::DecodeAddress("").has_value());
  EXPECT_FALSE(ProcessFrameStorage::DecodeAddress("shm:///cap").has_value());
  EXPECT_FALSE(ProcessFrameStorage::DecodeAddress("proc://0x").has_value());
  EXPECT_FALSE(ProcessFrameStorage::DecodeAddress("proc://0x0").has_value());
  EXPECT_FALSE(ProcessFrameStorage::DecodeAddress("proc://0xzz").has_value());
  EXPECT_FALSE(ProcessFrameStorage::DecodeAddress("proc://0x123g").has_value());
}

} // namespace
} // namespace vision
