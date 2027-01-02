#include <plaif_vision_storage/block-storage-factory.h>
#include <plaif_vision_storage/storage-config.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <thread>
#include <vector>

namespace {

auto ParseUint64(const char*    raw,
                 std::uint64_t& out) -> bool {
  if (raw == nullptr || raw[0] == '\0' || raw[0] == '-') {
    return false;
  }
  char* end_ptr  = nullptr;
  errno          = 0;
  const auto val = std::strtoull(raw, &end_ptr, 10);
  if (errno != 0 || end_ptr == nullptr || *end_ptr != '\0') {
    return false;
  }
  out = static_cast<std::uint64_t>(val);
  return true;
}

auto FillHelperPattern(std::vector<std::byte>& buf) -> void {
  for (std::size_t idx = 0; idx < buf.size(); ++idx) {
    buf[idx] = static_cast<std::byte>((idx * 131U + 17U) & 0xFFU);
  }
}

} // namespace

auto main(int   argc,
          char* argv[]) -> int {
  if (argc != 6) {
    return 1;
  }

  std::uint64_t     domain_id = 0;
  const std::string ns        = argv[2];
  const std::string channel   = argv[3];
  const std::string key       = argv[4];
  std::uint64_t     bytes     = 0;
  if (!ParseUint64(argv[1], domain_id) || domain_id > 232U || ns.empty() || channel.empty() || key.empty() || !ParseUint64(argv[5], bytes) || bytes == 0) {
    return 2;
  }

  ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);

  auto                ctx = std::make_shared<rclcpp::Context>();
  rclcpp::InitOptions init_opts;
  init_opts.set_domain_id(static_cast<std::size_t>(domain_id));
  ctx->init(0, nullptr, init_opts);

  rclcpp::NodeOptions node_opts;
  node_opts.context(ctx);
  auto node = std::make_shared<rclcpp::Node>("pvs_helper_node", ns, node_opts);

  rclcpp::ExecutorOptions exec_opts;
  exec_opts.context = ctx;
  auto exec         = std::make_shared<rclcpp::executors::MultiThreadedExecutor>(exec_opts, 2u);
  exec->add_node(node);
  std::thread spin_thread([exec]() { exec->spin(); });

  int exit_code = 0;
  {
    const plaif::storage::StorageConfig cfg{channel, 1, bytes};
    const plaif::storage::BlockHandle   handle{key, bytes};
    const auto                          accessor = plaif::storage::BlockStorageFactory::CreateAccessor(*node, cfg);
    if (!accessor) {
      exit_code = 3;
    } else {
      std::vector<std::byte> src(static_cast<std::size_t>(bytes));
      FillHelperPattern(src);

      const auto write_st = accessor->Write(handle, plaif::storage::ConstByteSpan{src.data(), bytes}, 5000);
      if (write_st != plaif::storage::BlockStatus::kOk) {
        exit_code = 3;
      } else {
        std::vector<std::byte> dst(static_cast<std::size_t>(bytes));
        const auto             read_st = accessor->Read(handle, plaif::storage::MutableByteSpan{dst.data(), bytes}, 5000);
        if (read_st != plaif::storage::BlockStatus::kOk) {
          exit_code = 4;
        } else if (std::memcmp(src.data(), dst.data(), src.size()) != 0) {
          exit_code = 5;
        }
      }
    }
  }

  exec->cancel();
  if (ctx->is_valid()) {
    ctx->shutdown("helper complete");
  }
  if (spin_thread.joinable()) {
    spin_thread.join();
  }
  exec.reset();
  node.reset();
  ctx.reset();
  return exit_code;
}
