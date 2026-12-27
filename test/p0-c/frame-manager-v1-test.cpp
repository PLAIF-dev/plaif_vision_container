#include "frame-manager/frame-manager-v1.h"

#include <gtest/gtest.h>

#include <array>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>

#include "interface/frame-manager.h"

namespace vision {
namespace {

// test/p0-c/plan.md P0-C C1
TEST(FrameManagerV1Test,
     TypeAndInterfaceContract) {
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

  const auto first = mgr->Acquire();
  EXPECT_TRUE(first.has_value());

  const auto second = mgr->Acquire();
  EXPECT_FALSE(second.has_value());
}

// test/p0-c/plan.md P0-C C3
TEST(FrameManagerV1Test,
     ReusesFrameAfterRelease) {
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();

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
  static constexpr int           kRounds = 200;
  static constexpr int           kThreads = 2;
  std::shared_ptr<IFrameManager> mgr = std::make_shared<FrameManagerV1>();

  for (int round = 0; round < kRounds; ++round) {
    std::mutex                mtx;
    std::condition_variable   cv;
    int                       ready_cnt = 0;
    std::array<int, kThreads> acquired{0, 0};

    auto worker = [&](int idx) {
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

    std::thread thread_0(worker, 0);
    std::thread thread_1(worker, 1);
    thread_0.join();
    thread_1.join();

    const int acquired_cnt = acquired[0] + acquired[1];
    EXPECT_EQ(acquired_cnt, 1);
    mgr->Release();
  }
}

} // namespace
} // namespace vision
