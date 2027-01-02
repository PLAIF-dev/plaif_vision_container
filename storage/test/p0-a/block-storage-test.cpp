#include <gtest/gtest.h>
#include <plaif_vision_storage/block-storage-factory.h>
#include <plaif_vision_storage/storage-config.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <thread>
#include <vector>

#ifndef PLAIF_STORAGE_HELPER_BIN
#error "PLAIF_STORAGE_HELPER_BIN must be defined"
#endif

namespace {

using plaif::storage::BlockHandle;
using plaif::storage::BlockId;
using plaif::storage::BlockStatus;
using plaif::storage::BlockStorageFactory;
using plaif::storage::ConstByteSpan;
using plaif::storage::IBlockAccessor;
using plaif::storage::MutableByteSpan;
using plaif::storage::StorageConfig;

std::atomic<std::uint64_t> g_ns_seq{0u};

auto MakeUniqueChannel(const char* tag) -> std::string {
  static std::atomic<std::uint64_t> seq{0};
  const auto                        id = seq.fetch_add(1, std::memory_order_relaxed);
  return std::string("pvs_test_") + tag + "_" + std::to_string(static_cast<long>(::getpid())) + "_" + std::to_string(id);
}

auto FillPattern(std::vector<std::byte>& buf,
                 std::uint8_t            seed) -> void {
  const std::size_t size   = buf.size();
  const std::size_t stripe = std::min<std::size_t>(size, 4096U);
  for (std::size_t idx = 0; idx < stripe; ++idx) {
    buf[idx] = static_cast<std::byte>((idx * 131U + seed) & 0xFFU);
  }
  for (std::size_t offset = stripe; offset < size; offset += stripe) {
    const std::size_t copy_len = std::min(stripe, size - offset);
    std::memcpy(buf.data() + offset, buf.data(), copy_len);
  }
}

auto MakePattern(std::size_t  size,
                 std::uint8_t seed) -> std::vector<std::byte> {
  std::vector<std::byte> buf(size);
  FillPattern(buf, seed);
  return buf;
}

auto MakeConstSpan(const std::vector<std::byte>& buf) -> ConstByteSpan { return ConstByteSpan{buf.data(), static_cast<std::uint64_t>(buf.size())}; }

auto MakeMutableSpan(std::vector<std::byte>& buf) -> MutableByteSpan { return MutableByteSpan{buf.data(), static_cast<std::uint64_t>(buf.size())}; }

class BlockStorageTest : public ::testing::Test {
 protected:
  auto SetUp() -> void override {
    ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);

    domain_id_     = 200u + (static_cast<std::size_t>(::getpid()) % 30u);
    const auto seq = g_ns_seq.fetch_add(1u, std::memory_order_relaxed);
    ns_            = "/pvs_test_" + std::to_string(::getpid()) + "_" + std::to_string(seq);

    ctx_ = std::make_shared<rclcpp::Context>();
    rclcpp::InitOptions init_opts;
    init_opts.set_domain_id(domain_id_);
    ctx_->init(0, nullptr, init_opts);

    rclcpp::NodeOptions node_opts;
    node_opts.context(ctx_);
    server_node_ = std::make_shared<rclcpp::Node>("pvs_server_node", ns_, node_opts);
    client_node_ = std::make_shared<rclcpp::Node>("pvs_client_node", ns_, node_opts);

    rclcpp::ExecutorOptions exec_opts;
    exec_opts.context = ctx_;
    exec_             = std::make_shared<rclcpp::executors::MultiThreadedExecutor>(exec_opts, 4u);
    exec_->add_node(server_node_);
    exec_->add_node(client_node_);
    spin_thread_ = std::thread([this]() { exec_->spin(); });
  }

  auto TearDown() -> void override {
    if (exec_) {
      exec_->cancel();
    }
    if (ctx_ && ctx_->is_valid()) {
      ctx_->shutdown("test complete");
    }
    if (spin_thread_.joinable()) {
      spin_thread_.join();
    }
    exec_.reset();
    client_node_.reset();
    server_node_.reset();
    ctx_.reset();
  }

  std::size_t                                               domain_id_{0u};
  std::string                                               ns_;
  std::shared_ptr<rclcpp::Context>                          ctx_;
  std::shared_ptr<rclcpp::Node>                             server_node_;
  std::shared_ptr<rclcpp::Node>                             client_node_;
  std::shared_ptr<rclcpp::executors::MultiThreadedExecutor> exec_;
  std::thread                                               spin_thread_;
};

} // namespace

// S5
TEST_F(BlockStorageTest,
       LifecycleAndSingleProcessWriteReadRoundTrip) {
  const StorageConfig cfg{MakeUniqueChannel("s5"), 2, 1024ULL * 1024ULL};
  auto                client_cb_group = client_node_->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  auto                storage         = BlockStorageFactory::CreateStorage(*server_node_, cfg);
  auto                accessor        = BlockStorageFactory::CreateAccessor(*client_node_, cfg, client_cb_group);
  ASSERT_NE(storage, nullptr);
  ASSERT_NE(accessor, nullptr);

  ASSERT_EQ(storage->Allocate(4096), std::optional<BlockId>(0));
  ASSERT_EQ(storage->Allocate(8192), std::optional<BlockId>(1));
  ASSERT_TRUE(storage->Initialize());

  const auto handle0 = storage->GetHandle(0);
  const auto handle1 = storage->GetHandle(1);
  ASSERT_TRUE(handle0.has_value());
  ASSERT_TRUE(handle1.has_value());
  EXPECT_EQ(handle0->bytes, 4096U);
  EXPECT_EQ(handle1->bytes, 8192U);

  const auto             src0 = MakePattern(4096, 17);
  std::vector<std::byte> dst0(4096);
  EXPECT_EQ(accessor->Write(*handle0, MakeConstSpan(src0), 3000), BlockStatus::kOk);
  EXPECT_EQ(accessor->Read(*handle0, MakeMutableSpan(dst0), 3000), BlockStatus::kOk);
  EXPECT_EQ(dst0, src0);

  const auto             src1 = MakePattern(8192, 53);
  std::vector<std::byte> dst1(8192);
  EXPECT_EQ(accessor->Write(*handle1, MakeConstSpan(src1), 3000), BlockStatus::kOk);
  EXPECT_EQ(accessor->Read(*handle1, MakeMutableSpan(dst1), 3000), BlockStatus::kOk);
  EXPECT_EQ(dst1, src1);

  storage->Deinitialize();
}

// S6
TEST_F(BlockStorageTest,
       ValidatesArgumentsSizesStaleHandlesAndStoppedStorage) {
  const StorageConfig cfg{MakeUniqueChannel("s6"), 2, 64ULL * 1024ULL};
  auto                storage  = BlockStorageFactory::CreateStorage(*server_node_, cfg);
  auto                accessor = BlockStorageFactory::CreateAccessor(*client_node_, cfg);
  ASSERT_NE(storage, nullptr);
  ASSERT_NE(accessor, nullptr);

  const auto             src = MakePattern(1024, 19);
  std::vector<std::byte> dst(1024);

  const BlockHandle uninit_handle{"blk://1:0:1", 1024};
  EXPECT_EQ(accessor->Write(uninit_handle, MakeConstSpan(src), 150), BlockStatus::kUnavailable);
  EXPECT_EQ(accessor->Read(uninit_handle, MakeMutableSpan(dst), 150), BlockStatus::kUnavailable);

  ASSERT_EQ(storage->Allocate(1024), std::optional<BlockId>(0));
  ASSERT_TRUE(storage->Initialize());
  const auto handle0 = storage->GetHandle(0);
  ASSERT_TRUE(handle0.has_value());

  EXPECT_EQ(accessor->Write(*handle0, MakeConstSpan(src), 3000), BlockStatus::kOk);

  EXPECT_EQ(accessor->Write(*handle0, MakeConstSpan(src), 0), BlockStatus::kInvalidArg);
  EXPECT_EQ(accessor->Write(*handle0, MakeConstSpan(src), -1), BlockStatus::kInvalidArg);
  EXPECT_EQ(accessor->Read(*handle0, MakeMutableSpan(dst), 0), BlockStatus::kInvalidArg);
  EXPECT_EQ(accessor->Read(*handle0, MakeMutableSpan(dst), -1), BlockStatus::kInvalidArg);

  EXPECT_EQ(accessor->Write(*handle0, ConstByteSpan{nullptr, 1024}, 3000), BlockStatus::kInvalidArg);
  EXPECT_EQ(accessor->Read(*handle0, MutableByteSpan{nullptr, 1024}, 3000), BlockStatus::kInvalidArg);
  EXPECT_EQ(accessor->Write(BlockHandle{handle0->key, 0}, ConstByteSpan{src.data(), 0}, 3000), BlockStatus::kInvalidArg);
  EXPECT_EQ(accessor->Read(BlockHandle{handle0->key, 0}, MutableByteSpan{dst.data(), 0}, 3000), BlockStatus::kInvalidArg);

  const auto             short_src = MakePattern(512, 7);
  std::vector<std::byte> short_dst(512);
  EXPECT_EQ(accessor->Write(*handle0, MakeConstSpan(short_src), 3000), BlockStatus::kSizeMismatch);
  EXPECT_EQ(accessor->Read(*handle0, MakeMutableSpan(short_dst), 3000), BlockStatus::kSizeMismatch);

  const BlockHandle bad_handle{"bad_key", 1024};
  EXPECT_EQ(accessor->Write(bad_handle, MakeConstSpan(src), 2000), BlockStatus::kNotFound);
  EXPECT_EQ(accessor->Read(bad_handle, MakeMutableSpan(dst), 2000), BlockStatus::kNotFound);

  storage->Deinitialize();
  EXPECT_EQ(accessor->Write(*handle0, MakeConstSpan(src), 150), BlockStatus::kUnavailable);
  EXPECT_EQ(accessor->Read(*handle0, MakeMutableSpan(dst), 150), BlockStatus::kUnavailable);

  const std::array<StorageConfig, 6> invalid_cfgs{
      StorageConfig{"", 4, 4096},
      StorageConfig{"x", 0, 4096},
      StorageConfig{"x", 4, 0},
      StorageConfig{"1bad/name", 4, 4096},
      StorageConfig{"bad name", 4, 4096},
      StorageConfig{"trailing/", 4, 4096},
  };
  for (const auto& bad_cfg : invalid_cfgs) {
    auto bad_storage  = BlockStorageFactory::CreateStorage(*server_node_, bad_cfg);
    auto bad_accessor = BlockStorageFactory::CreateAccessor(*client_node_, bad_cfg);
    ASSERT_NE(bad_storage, nullptr);
    ASSERT_NE(bad_accessor, nullptr);
    EXPECT_FALSE(bad_storage->Initialize());
    EXPECT_EQ(bad_accessor->Write(*handle0, MakeConstSpan(src), 150), BlockStatus::kUnavailable);
    EXPECT_EQ(bad_accessor->Read(*handle0, MakeMutableSpan(dst), 150), BlockStatus::kUnavailable);
  }
}

// S7
TEST_F(BlockStorageTest,
       IsolatesChannelsByStorageConfigName) {
  const StorageConfig cfg_a{MakeUniqueChannel("s7_a"), 1, 64ULL * 1024ULL};
  const StorageConfig cfg_b{MakeUniqueChannel("s7_b"), 1, 64ULL * 1024ULL};
  auto                server_cb_group = server_node_->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  auto                storage_a       = BlockStorageFactory::CreateStorage(*server_node_, cfg_a, server_cb_group);
  auto                storage_b       = BlockStorageFactory::CreateStorage(*server_node_, cfg_b);
  auto                acc_a           = BlockStorageFactory::CreateAccessor(*client_node_, cfg_a);
  auto                acc_b           = BlockStorageFactory::CreateAccessor(*client_node_, cfg_b);
  ASSERT_NE(storage_a, nullptr);
  ASSERT_NE(storage_b, nullptr);
  ASSERT_NE(acc_a, nullptr);
  ASSERT_NE(acc_b, nullptr);

  ASSERT_EQ(storage_a->Allocate(1024), std::optional<BlockId>(0));
  ASSERT_EQ(storage_b->Allocate(1024), std::optional<BlockId>(0));
  ASSERT_TRUE(storage_a->Initialize());
  ASSERT_TRUE(storage_b->Initialize());

  const auto handle_a = storage_a->GetHandle(0);
  const auto handle_b = storage_b->GetHandle(0);
  ASSERT_TRUE(handle_a.has_value());
  ASSERT_TRUE(handle_b.has_value());

  const auto             src_a = MakePattern(1024, 21);
  const auto             src_b = MakePattern(1024, 42);
  std::vector<std::byte> dst(1024);

  EXPECT_EQ(acc_a->Write(*handle_a, MakeConstSpan(src_a), 3000), BlockStatus::kOk);
  EXPECT_EQ(acc_b->Write(*handle_b, MakeConstSpan(src_b), 3000), BlockStatus::kOk);
  EXPECT_EQ(acc_b->Read(*handle_a, MakeMutableSpan(dst), 3000), BlockStatus::kNotFound);
  EXPECT_EQ(acc_b->Read(*handle_b, MakeMutableSpan(dst), 3000), BlockStatus::kOk);
  EXPECT_EQ(dst, src_b);

  storage_a->Deinitialize();
  storage_b->Deinitialize();
}

// S8
TEST_F(BlockStorageTest,
       DeinitializeAndReinitializeInvalidatesOldHandles) {
  const StorageConfig cfg{MakeUniqueChannel("s8"), 1, 64ULL * 1024ULL};
  auto                storage  = BlockStorageFactory::CreateStorage(*server_node_, cfg);
  auto                accessor = BlockStorageFactory::CreateAccessor(*client_node_, cfg);
  ASSERT_NE(storage, nullptr);
  ASSERT_NE(accessor, nullptr);

  ASSERT_EQ(storage->Allocate(1024), std::optional<BlockId>(0));
  ASSERT_TRUE(storage->Initialize());

  const auto handle1 = storage->GetHandle(0);
  ASSERT_TRUE(handle1.has_value());

  const auto             src1 = MakePattern(1024, 31);
  const auto             src2 = MakePattern(1024, 67);
  std::vector<std::byte> dst(1024);

  EXPECT_EQ(accessor->Write(*handle1, MakeConstSpan(src1), 3000), BlockStatus::kOk);
  EXPECT_EQ(accessor->Read(*handle1, MakeMutableSpan(dst), 3000), BlockStatus::kOk);
  EXPECT_EQ(dst, src1);

  storage->Deinitialize();
  ASSERT_EQ(storage->Allocate(1024), std::optional<BlockId>(0));
  ASSERT_TRUE(storage->Initialize());

  const auto handle2 = storage->GetHandle(0);
  ASSERT_TRUE(handle2.has_value());
  EXPECT_NE(handle2->key, handle1->key);

  EXPECT_EQ(accessor->Read(*handle1, MakeMutableSpan(dst), 3000), BlockStatus::kNotFound);
  EXPECT_EQ(accessor->Write(*handle2, MakeConstSpan(src2), 3000), BlockStatus::kOk);
  EXPECT_EQ(accessor->Read(*handle2, MakeMutableSpan(dst), 3000), BlockStatus::kOk);
  EXPECT_EQ(dst, src2);

  storage->Deinitialize();
}

// S9
TEST_F(BlockStorageTest,
       TransfersMultiMegabytePayloadAndSurvivesConcurrentAccess) {
  constexpr std::uint64_t kPayloadBytes = 4ULL * 1024ULL * 1024ULL;
  constexpr std::uint32_t kIterations   = 10;

  const StorageConfig cfg{MakeUniqueChannel("s9"), 2, kPayloadBytes};
  auto                storage     = BlockStorageFactory::CreateStorage(*server_node_, cfg);
  auto                accessor    = BlockStorageFactory::CreateAccessor(*client_node_, cfg);
  auto                worker_acc0 = BlockStorageFactory::CreateAccessor(*client_node_, cfg);
  auto                worker_acc1 = BlockStorageFactory::CreateAccessor(*client_node_, cfg);
  ASSERT_NE(storage, nullptr);
  ASSERT_NE(accessor, nullptr);
  ASSERT_NE(worker_acc0, nullptr);
  ASSERT_NE(worker_acc1, nullptr);

  ASSERT_EQ(storage->Allocate(kPayloadBytes), std::optional<BlockId>(0));
  ASSERT_EQ(storage->Allocate(kPayloadBytes), std::optional<BlockId>(1));
  ASSERT_TRUE(storage->Initialize());

  const auto handle0 = storage->GetHandle(0);
  const auto handle1 = storage->GetHandle(1);
  ASSERT_TRUE(handle0.has_value());
  ASSERT_TRUE(handle1.has_value());

  const auto             init_src0 = MakePattern(static_cast<std::size_t>(kPayloadBytes), 11);
  const auto             init_src1 = MakePattern(static_cast<std::size_t>(kPayloadBytes), 23);
  std::vector<std::byte> dst(static_cast<std::size_t>(kPayloadBytes));

  ASSERT_EQ(accessor->Write(*handle0, MakeConstSpan(init_src0), 5000), BlockStatus::kOk);
  ASSERT_EQ(accessor->Read(*handle0, MakeMutableSpan(dst), 5000), BlockStatus::kOk);
  EXPECT_EQ(dst, init_src0);
  ASSERT_EQ(accessor->Write(*handle1, MakeConstSpan(init_src1), 5000), BlockStatus::kOk);

  std::array<std::uint8_t, 2> last_seeds{11, 23};
  std::array<std::size_t, 2>  ok_cnts{0, 0};
  std::array<std::size_t, 2>  mismatch_cnts{0, 0};
  std::array<std::size_t, 2>  unexpected_cnts{0, 0};

  auto worker_fn = [&](std::size_t idx, IBlockAccessor& th_accessor, const BlockHandle& handle, std::uint8_t base_seed) -> void {
    std::vector<std::byte> th_src(static_cast<std::size_t>(kPayloadBytes));
    std::vector<std::byte> th_dst(static_cast<std::size_t>(kPayloadBytes));

    for (std::uint32_t iter = 0; iter < kIterations; ++iter) {
      const auto seed = static_cast<std::uint8_t>((base_seed + iter) & 0xFFU);
      FillPattern(th_src, seed);

      const auto write_st = th_accessor.Write(handle, MakeConstSpan(th_src), 5000);
      if (write_st == BlockStatus::kOk) {
        last_seeds[idx] = seed;
        ++ok_cnts[idx];
      } else if (write_st != BlockStatus::kBusy) {
        ++unexpected_cnts[idx];
      }

      const auto read_st = th_accessor.Read(handle, MakeMutableSpan(th_dst), 5000);
      if (read_st == BlockStatus::kOk) {
        if (write_st == BlockStatus::kOk && th_dst != th_src) {
          ++mismatch_cnts[idx];
        }
      } else if (read_st != BlockStatus::kBusy) {
        ++unexpected_cnts[idx];
      }
    }
  };

  std::thread th0(worker_fn, std::size_t{0}, std::ref(*worker_acc0), std::cref(*handle0), std::uint8_t{100});
  std::thread th1(worker_fn, std::size_t{1}, std::ref(*worker_acc1), std::cref(*handle1), std::uint8_t{160});
  th0.join();
  th1.join();

  EXPECT_EQ(unexpected_cnts[0], 0U);
  EXPECT_EQ(unexpected_cnts[1], 0U);
  EXPECT_EQ(mismatch_cnts[0], 0U);
  EXPECT_EQ(mismatch_cnts[1], 0U);
  EXPECT_GT(ok_cnts[0], 0U);
  EXPECT_GT(ok_cnts[1], 0U);

  ASSERT_EQ(accessor->Read(*handle0, MakeMutableSpan(dst), 5000), BlockStatus::kOk);
  EXPECT_EQ(dst, MakePattern(static_cast<std::size_t>(kPayloadBytes), last_seeds[0]));
  ASSERT_EQ(accessor->Read(*handle1, MakeMutableSpan(dst), 5000), BlockStatus::kOk);
  EXPECT_EQ(dst, MakePattern(static_cast<std::size_t>(kPayloadBytes), last_seeds[1]));

  storage->Deinitialize();
}

// S10
TEST_F(BlockStorageTest,
       MultiProcessSharedMemoryWriteAndReadAcrossProcesses) {
  constexpr std::uint64_t kPayloadBytes = 1024ULL * 1024ULL;

  const StorageConfig cfg{MakeUniqueChannel("s10"), 1, kPayloadBytes};
  auto                storage = BlockStorageFactory::CreateStorage(*server_node_, cfg);
  ASSERT_NE(storage, nullptr);
  ASSERT_EQ(storage->Allocate(kPayloadBytes), std::optional<BlockId>(0));
  ASSERT_TRUE(storage->Initialize());

  const auto handle = storage->GetHandle(0);
  ASSERT_TRUE(handle.has_value());

  std::string helper_bin    = PLAIF_STORAGE_HELPER_BIN;
  std::string domain_id_str = std::to_string(domain_id_);
  std::string ns_str        = ns_;
  std::string channel       = cfg.name;
  std::string key           = handle->key;
  std::string bytes_str     = std::to_string(handle->bytes);

  std::vector<char*> argv{
      helper_bin.data(),
      domain_id_str.data(),
      ns_str.data(),
      channel.data(),
      key.data(),
      bytes_str.data(),
      nullptr,
  };

  const pid_t pid = ::fork();
  ASSERT_GE(pid, 0);
  if (pid == 0) {
    ::execv(helper_bin.c_str(), argv.data());
    ::_exit(127);
  }

  int   status   = 0;
  pid_t wait_res = -1;
  do {
    wait_res = ::waitpid(pid, &status, 0);
  } while (wait_res == -1 && errno == EINTR);
  ASSERT_EQ(wait_res, pid);
  ASSERT_TRUE(WIFEXITED(status));
  ASSERT_EQ(WEXITSTATUS(status), 0);

  auto accessor = BlockStorageFactory::CreateAccessor(*client_node_, cfg);
  ASSERT_NE(accessor, nullptr);
  std::vector<std::byte> dst(static_cast<std::size_t>(handle->bytes));
  ASSERT_EQ(accessor->Read(*handle, MakeMutableSpan(dst), 5000), BlockStatus::kOk);
  EXPECT_EQ(dst, MakePattern(static_cast<std::size_t>(handle->bytes), 17));

  storage->Deinitialize();
}
