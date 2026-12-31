#include "frame-manager/frame-manager-v1.h"

#include <gtest/gtest.h>

#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>

#include "frame-manager.h"

namespace vision {
namespace {

// test/p0-c/plan.md P0-C C1
TEST(FrameManagerV1Test,
     TypeAndInterfaceContract) {
  EXPECT_TRUE(std::is_abstract_v<IFrameManager>);
  EXPECT_TRUE(std::has_virtual_destructor_v<IFrameManager>);

  EXPECT_TRUE((std::is_base_of_v<IFrameManager, FrameManagerV1>));
  EXPECT_TRUE(std::is_final_v<FrameManagerV1>);
  EXPECT_TRUE(std::is_default_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_copy_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_copy_assignable_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_move_constructible_v<FrameManagerV1>);
  EXPECT_FALSE(std::is_move_assignable_v<FrameManagerV1>);

  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();
  EXPECT_NE(mgr, nullptr);
}

// test/p0-c/plan.md P0-C C2
TEST(FrameManagerV1Test,
     AcquiresFrameWhenAvailableAndRejectsSecondAcquire) {
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto first = mgr->Acquire();
  EXPECT_TRUE(first.has_value());

  const auto second = mgr->Acquire();
  EXPECT_FALSE(second.has_value());
}

// test/p0-c/plan.md P0-C C3
TEST(FrameManagerV1Test,
     ReusesFrameAfterRelease) {
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();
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
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();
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
  std::shared_ptr<IFrameManager> mgr      = std::make_shared<FrameManagerV1>();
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
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();

  EXPECT_FALSE(mgr->Acquire().has_value());
  mgr->Release();
  mgr->Deinitialize();
  EXPECT_FALSE(mgr->Acquire().has_value());

  ASSERT_TRUE(mgr->Initialize(64u, 32u));
  mgr->Deinitialize();
  EXPECT_FALSE(mgr->Acquire().has_value());
}

// test/p0-c/plan.md P0-C C7
TEST(FrameManagerV1Test,
     RejectsZeroByteOrDuplicateInitializeWithNoStateChange) {
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();

  EXPECT_FALSE(mgr->Initialize(0u, 32u));
  EXPECT_FALSE(mgr->Initialize(64u, 0u));
  EXPECT_FALSE(mgr->Initialize(0u, 0u));
  EXPECT_FALSE(mgr->Acquire().has_value());

  ASSERT_TRUE(mgr->Initialize(64u, 32u));
  EXPECT_FALSE(mgr->Initialize(128u, 64u));

  const auto frame = mgr->Acquire();
  ASSERT_TRUE(frame.has_value());
  EXPECT_EQ(frame->capture.bytes, 64u);
  EXPECT_EQ(frame->mask.bytes, 32u);

  EXPECT_FALSE(mgr->Initialize(128u, 64u));
  EXPECT_FALSE(mgr->Acquire().has_value());

  mgr->Release();
  const auto after_dup = mgr->Acquire();
  ASSERT_TRUE(after_dup.has_value());
  EXPECT_EQ(after_dup->capture.addr, frame->capture.addr);
  EXPECT_EQ(after_dup->capture.bytes, 64u);
  EXPECT_EQ(after_dup->mask.addr, frame->mask.addr);
  EXPECT_EQ(after_dup->mask.bytes, 32u);
}

// test/p0-c/plan.md P0-C C8
TEST(FrameManagerV1Test,
     ExposesValidReusableRawByteBuffersMatchingRequestedSizes) {
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto frame_1 = mgr->Acquire();
  ASSERT_TRUE(frame_1.has_value());
  ASSERT_NE(frame_1->capture.addr, 0u);
  ASSERT_EQ(frame_1->capture.bytes, 64u);
  ASSERT_NE(frame_1->mask.addr, 0u);
  ASSERT_EQ(frame_1->mask.bytes, 32u);

  const bool capture_before_mask = (frame_1->capture.addr <= frame_1->mask.addr) && (frame_1->mask.addr - frame_1->capture.addr >= frame_1->capture.bytes);
  const bool mask_before_capture = (frame_1->mask.addr <= frame_1->capture.addr) && (frame_1->capture.addr - frame_1->mask.addr >= frame_1->mask.bytes);
  EXPECT_TRUE(capture_before_mask || mask_before_capture);

  auto* capture_buf = reinterpret_cast<std::byte*>(frame_1->capture.addr);
  auto* mask_buf    = reinterpret_cast<std::byte*>(frame_1->mask.addr);
  capture_buf[0]    = std::byte{0x5A};
  capture_buf[63]   = std::byte{0xA5};
  mask_buf[0]       = std::byte{0x5A};
  mask_buf[31]      = std::byte{0xA5};

  mgr->Release();

  const auto frame_2 = mgr->Acquire();
  ASSERT_TRUE(frame_2.has_value());
  EXPECT_EQ(frame_2->capture.addr, frame_1->capture.addr);
  EXPECT_EQ(frame_2->capture.bytes, frame_1->capture.bytes);
  EXPECT_EQ(frame_2->mask.addr, frame_1->mask.addr);
  EXPECT_EQ(frame_2->mask.bytes, frame_1->mask.bytes);

  ASSERT_NE(frame_2->capture.addr, 0u);
  ASSERT_EQ(frame_2->capture.bytes, 64u);
  ASSERT_NE(frame_2->mask.addr, 0u);
  ASSERT_EQ(frame_2->mask.bytes, 32u);

  const auto* reused_capture_buf = reinterpret_cast<const std::byte*>(frame_2->capture.addr);
  const auto* reused_mask_buf    = reinterpret_cast<const std::byte*>(frame_2->mask.addr);
  EXPECT_EQ(reused_capture_buf[0], std::byte{0x5A});
  EXPECT_EQ(reused_capture_buf[63], std::byte{0xA5});
  EXPECT_EQ(reused_mask_buf[0], std::byte{0x5A});
  EXPECT_EQ(reused_mask_buf[31], std::byte{0xA5});
}

// test/p0-c/plan.md P0-C C9
TEST(FrameManagerV1Test,
     DeinitializeWhileAcquiredKeepsOwnershipUntilReleased) {
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();
  ASSERT_TRUE(mgr->Initialize(64u, 32u));

  const auto first = mgr->Acquire();
  ASSERT_TRUE(first.has_value());

  mgr->Deinitialize();
  EXPECT_FALSE(mgr->Acquire().has_value());
  EXPECT_FALSE(mgr->Initialize(128u, 64u));

  mgr->Release();
  const auto still_initialized = mgr->Acquire();
  ASSERT_TRUE(still_initialized.has_value());
  EXPECT_EQ(still_initialized->capture.addr, first->capture.addr);
  EXPECT_EQ(still_initialized->capture.bytes, 64u);
  EXPECT_EQ(still_initialized->mask.addr, first->mask.addr);
  EXPECT_EQ(still_initialized->mask.bytes, 32u);

  mgr->Release();
  mgr->Deinitialize();
  EXPECT_FALSE(mgr->Acquire().has_value());

  ASSERT_TRUE(mgr->Initialize(128u, 64u));
  const auto resized = mgr->Acquire();
  ASSERT_TRUE(resized.has_value());
  EXPECT_EQ(resized->capture.bytes, 128u);
  EXPECT_EQ(resized->mask.bytes, 64u);
}

} // namespace
} // namespace vision
