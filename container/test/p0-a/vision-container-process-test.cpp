#include <fcntl.h>
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <composition_interfaces/srv/load_node.hpp>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <plaif_steam_msgs/action/request_route.hpp>
#include <plaif_vision_msgs/srv/request_capture.hpp>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rcl_interfaces/msg/parameter.hpp>
#include <rcl_interfaces/msg/parameter_type.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace vision::test {
namespace {

class ScopedTempDir final {
 public:
  explicit ScopedTempDir(const std::string& suffix)
      : path_(std::filesystem::temp_directory_path() / ("plaif_vc_test_" + std::to_string(::getpid()) + "_" + suffix)) {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    std::filesystem::create_directories(path_, ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&)                    = delete;
  auto operator=(const ScopedTempDir&) -> ScopedTempDir& = delete;
  ScopedTempDir(ScopedTempDir&&)                         = delete;
  auto operator=(ScopedTempDir&&) -> ScopedTempDir&      = delete;

  auto Path() const -> const std::filesystem::path& { return path_; }

 private:
  std::filesystem::path path_;
};

class ScopedChildProcess final {
 public:
  ScopedChildProcess() = default;

  ~ScopedChildProcess() { TerminateIfRunning(); }

  ScopedChildProcess(const ScopedChildProcess&)                    = delete;
  auto operator=(const ScopedChildProcess&) -> ScopedChildProcess& = delete;
  ScopedChildProcess(ScopedChildProcess&&)                         = delete;
  auto operator=(ScopedChildProcess&&) -> ScopedChildProcess&      = delete;

  auto Spawn(const std::string& bin_path,
             const std::string& log_dir,
             int                domain_id) -> bool {
    const pid_t pid = ::fork();
    if (pid < 0) {
      return false;
    }
    if (pid == 0) {
      ::setenv("PLAIF_LOG_DIR", log_dir.c_str(), 1);
      ::setenv("ROS_DOMAIN_ID", std::to_string(domain_id).c_str(), 1);
      ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);

      const int devnull = ::open("/dev/null", O_WRONLY);
      if (devnull >= 0) {
        ::dup2(devnull, STDOUT_FILENO);
        ::dup2(devnull, STDERR_FILENO);
        ::close(devnull);
      }

      char* argv[] = {const_cast<char*>(bin_path.c_str()), nullptr};
      ::execv(bin_path.c_str(), argv);
      ::_exit(127);
    }

    pid_ = pid;
    return true;
  }

  auto Pid() const -> pid_t { return pid_; }

  auto StopWithSigint(int timeout_ms) -> std::optional<int> {
    if (pid_ <= 0) {
      return std::nullopt;
    }

    ::kill(pid_, SIGINT);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    int        status   = 0;

    while (std::chrono::steady_clock::now() < deadline) {
      const pid_t ret = ::waitpid(pid_, &status, WNOHANG);
      if (ret == pid_) {
        pid_ = -1;
        if (WIFEXITED(status)) {
          return WEXITSTATUS(status);
        }
        return -1;
      }
      if (ret < 0) {
        pid_ = -1;
        return std::nullopt;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    TerminateIfRunning();
    return std::nullopt;
  }

 private:
  auto TerminateIfRunning() -> void {
    if (pid_ <= 0) {
      return;
    }
    ::kill(pid_, SIGKILL);
    int status = 0;
    ::waitpid(pid_, &status, 0);
    pid_ = -1;
  }

  pid_t pid_{-1};
};

struct ComponentSpec final {
  const char* package_name;
  const char* plugin_name;
  const char* node_name;
};

auto LoadFourVisionComponents(const std::shared_ptr<rclcpp::Context>& ctx) -> void {
  using LoadNode = composition_interfaces::srv::LoadNode;

  rclcpp::NodeOptions node_opts;
  node_opts.context(ctx);
  auto loader_node = std::make_shared<rclcpp::Node>("vision_test_loader", node_opts);
  auto client      = loader_node->create_client<LoadNode>("/ComponentManager/_container/load_node");

  rclcpp::ExecutorOptions exec_opts;
  exec_opts.context = ctx;
  rclcpp::executors::SingleThreadedExecutor exec(exec_opts);
  exec.add_node(loader_node);
  std::thread spin_thread([&exec]() { exec.spin(); });

  struct LoaderGuard final {
    rclcpp::executors::SingleThreadedExecutor& exec;
    std::thread&                               spin_thread;
    rclcpp::Client<LoadNode>::SharedPtr&       client;
    std::shared_ptr<rclcpp::Node>&             loader_node;
    ~LoaderGuard() {
      exec.cancel();
      if (spin_thread.joinable()) {
        spin_thread.join();
      }
      client.reset();
      loader_node.reset();
    }
  } guard{exec, spin_thread, client, loader_node};

  ASSERT_TRUE(client->wait_for_service(std::chrono::seconds(5)));

  constexpr ComponentSpec kSpecs[] = {
      {"plaif_vision_coordinator", "vision::ros2::CoordinatorNode", "coordinator_node"},
      {"plaif_vision_camera", "vision::ros2::CameraNode", "camera_node"},
      {"plaif_vision_segmentation", "vision::ros2::SegmentationNode", "segmentation_node"},
      {"plaif_vision_polishing", "vision::ros2::PolishingNode", "polishing_node"},
  };

  for (const auto& spec : kSpecs) {
    auto req          = std::make_shared<LoadNode::Request>();
    req->package_name = spec.package_name;
    req->plugin_name  = spec.plugin_name;
    req->node_name    = spec.node_name;

    rcl_interfaces::msg::Parameter intra_param;
    intra_param.name             = "use_intra_process_comms";
    intra_param.value.type       = rcl_interfaces::msg::ParameterType::PARAMETER_BOOL;
    intra_param.value.bool_value = true;
    req->extra_arguments.push_back(intra_param);

    auto fut = client->async_send_request(req);
    ASSERT_EQ(fut.wait_for(std::chrono::seconds(5)), std::future_status::ready) << "timeout loading " << spec.package_name << "/" << spec.plugin_name;
    const auto resp = fut.get();
    ASSERT_NE(resp, nullptr);
    ASSERT_TRUE(resp->success) << "failed loading " << spec.package_name << "/" << spec.plugin_name << ": " << resp->error_message;
  }
}

auto FindVisionLogFile(const std::filesystem::path& root) -> std::optional<std::filesystem::path> {
  std::error_code ec;
  if (!std::filesystem::exists(root, ec)) {
    return std::nullopt;
  }
  for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec)) {
    if (entry.is_regular_file(ec) && entry.path().filename() == "vision.log") {
      return entry.path();
    }
  }
  return std::nullopt;
}

auto ReadAllText(const std::filesystem::path& file_path) -> std::string {
  std::ifstream ifs(file_path);
  if (!ifs.is_open()) {
    return {};
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return oss.str();
}

auto CountOccurrences(const std::string& haystack,
                      const std::string& needle) -> std::size_t {
  std::size_t cnt = 0;
  std::size_t pos = 0;
  while ((pos = haystack.find(needle, pos)) != std::string::npos) {
    ++cnt;
    pos += needle.size();
  }
  return cnt;
}

// container/test/p0-a/plan.md P0-A A9
TEST(VisionContainerProcessTest,
     LogsVersionAndConfigDirOnceAndExitsCleanlyOnSigint) {
  constexpr int      kDomainId = 198;
  ScopedTempDir      log_dir("a9");
  ScopedChildProcess proc;
  ASSERT_TRUE(proc.Spawn(PLAIF_COMPONENT_CONTAINER_BIN, log_dir.Path().string(), kDomainId));

  ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
  auto                ctx = std::make_shared<rclcpp::Context>();
  rclcpp::InitOptions init_opts;
  init_opts.set_domain_id(static_cast<std::size_t>(kDomainId));
  ctx->init(0, nullptr, init_opts);
  LoadFourVisionComponents(ctx);
  ctx->shutdown("load complete");

  const auto                           deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
  std::optional<std::filesystem::path> log_file;
  std::string                          content;

  while (std::chrono::steady_clock::now() < deadline) {
    log_file = FindVisionLogFile(log_dir.Path());
    if (log_file.has_value()) {
      content = ReadAllText(*log_file);
      if (content.find("Vision Container 시작") != std::string::npos) {
        break;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }

  ASSERT_TRUE(log_file.has_value());
  const std::optional<int> exit_code = proc.StopWithSigint(4000);
  ASSERT_TRUE(exit_code.has_value());
  EXPECT_EQ(*exit_code, 0);

  content = ReadAllText(*log_file);
  EXPECT_EQ(CountOccurrences(content, "Vision Container 시작"), 1u);
  EXPECT_NE(content.find("version 0.1.0"), std::string::npos);
  EXPECT_NE(content.find(std::string("config ") + PLAIF_VISION_EXPECTED_CONFIG_DIR), std::string::npos);
  EXPECT_EQ(CountOccurrences(content, "Vision Container 종료"), 1u);
}

// container/test/p0-a/plan.md P0-A A10
TEST(VisionContainerProcessTest,
     RegistersAllFourVisionNodesInSingleProcess) {
  constexpr int      kDomainId = 199;
  ScopedTempDir      log_dir("a10");
  ScopedChildProcess proc;
  ASSERT_TRUE(proc.Spawn(PLAIF_COMPONENT_CONTAINER_BIN, log_dir.Path().string(), kDomainId));

  ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
  auto                ctx = std::make_shared<rclcpp::Context>();
  rclcpp::InitOptions init_opts;
  init_opts.set_domain_id(static_cast<std::size_t>(kDomainId));
  ctx->init(0, nullptr, init_opts);
  LoadFourVisionComponents(ctx);

  rclcpp::NodeOptions node_opts;
  node_opts.context(ctx);
  auto observer = std::make_shared<rclcpp::Node>("vision_test_observer", node_opts);

  const std::set<std::string> expected_nodes{
      "/camera_node",
      "/coordinator_node",
      "/polishing_node",
      "/segmentation_node",
  };
  std::set<std::string> discovered;

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(5000);
  while (std::chrono::steady_clock::now() < deadline) {
    discovered.clear();
    const std::vector<std::string> names = observer->get_node_names();
    discovered.insert(names.begin(), names.end());

    bool all_found = true;
    for (const auto& expected : expected_nodes) {
      if (discovered.find(expected) == discovered.end()) {
        all_found = false;
        break;
      }
    }
    if (all_found) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }

  for (const auto& expected : expected_nodes) {
    EXPECT_NE(discovered.find(expected), discovered.end()) << "missing node: " << expected;
  }

  observer.reset();
  ctx->shutdown("test complete");

  const std::optional<int> exit_code = proc.StopWithSigint(4000);
  ASSERT_TRUE(exit_code.has_value());
  EXPECT_EQ(*exit_code, 0);
}

// container/test/p0-a/plan.md P0-A A13
TEST(VisionContainerProcessTest,
     ServesRequestRouteActionAndLogsViaPlaifLogger) {
  using RequestRouteAction     = plaif_steam_msgs::action::RequestRoute;
  constexpr int      kDomainId = 197;
  ScopedTempDir      log_dir("a13");
  ScopedChildProcess proc;
  ASSERT_TRUE(proc.Spawn(PLAIF_COMPONENT_CONTAINER_BIN, log_dir.Path().string(), kDomainId));

  ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
  auto                ctx = std::make_shared<rclcpp::Context>();
  rclcpp::InitOptions init_opts;
  init_opts.set_domain_id(static_cast<std::size_t>(kDomainId));
  ctx->init(0, nullptr, init_opts);
  LoadFourVisionComponents(ctx);

  rclcpp::NodeOptions node_opts;
  node_opts.context(ctx);
  auto client_node = std::make_shared<rclcpp::Node>("vision_test_action_client", node_opts);
  auto client      = rclcpp_action::create_client<RequestRouteAction>(client_node, "camera/request_route");

  rclcpp::ExecutorOptions exec_opts;
  exec_opts.context = ctx;
  rclcpp::executors::SingleThreadedExecutor exec(exec_opts);
  exec.add_node(client_node);
  std::thread spin_thread([&exec]() { exec.spin(); });

  struct ClientGuard final {
    rclcpp::executors::SingleThreadedExecutor&            exec;
    std::thread&                                          spin_thread;
    rclcpp_action::Client<RequestRouteAction>::SharedPtr& client;
    std::shared_ptr<rclcpp::Node>&                        client_node;
    std::shared_ptr<rclcpp::Context>&                     ctx;
    ~ClientGuard() {
      exec.cancel();
      if (spin_thread.joinable()) {
        spin_thread.join();
      }
      client.reset();
      client_node.reset();
      ctx->shutdown("test complete");
    }
  } guard{exec, spin_thread, client, client_node, ctx};

  bool       started        = false;
  const auto start_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
  while (std::chrono::steady_clock::now() < start_deadline) {
    const auto live_log = FindVisionLogFile(log_dir.Path());
    if (live_log.has_value() && ReadAllText(*live_log).find("Vision Container 시작") != std::string::npos) {
      started = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  ASSERT_TRUE(started);

  bool       server_ready   = false;
  const auto ready_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < ready_deadline) {
    if (client->action_server_is_ready()) {
      server_ready = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  ASSERT_TRUE(server_ready);

  RequestRouteAction::Goal goal;
  goal.seat.seat_id    = "SEAT-P0A-A13";
  goal.seat.model      = 2u;
  goal.seat.drive_type = 1u;
  goal.seat.side       = 1u;
  goal.seat.material   = 3u;

  auto gh_fut = client->async_send_goal(goal);
  ASSERT_EQ(gh_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto goal_handle = gh_fut.get();
  ASSERT_NE(goal_handle, nullptr);

  auto res_fut = client->async_get_result(goal_handle);
  ASSERT_EQ(res_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto wrapped = res_fut.get();
  EXPECT_EQ(wrapped.code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(wrapped.result, nullptr);
  EXPECT_EQ(wrapped.result->error_code, 0u);
  ASSERT_EQ(wrapped.result->routes.size(), 2u);
  EXPECT_EQ(wrapped.result->routes[0].cell, "robot_1");
  EXPECT_EQ(wrapped.result->routes[1].cell, "robot_2");

  const std::string goal_done_line = "goal 완료 : goal_id 1, error_code 0, routes 2";
  bool              goal_logged    = false;
  const auto        log_deadline   = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
  while (std::chrono::steady_clock::now() < log_deadline) {
    const auto live_log = FindVisionLogFile(log_dir.Path());
    if (live_log.has_value() && ReadAllText(*live_log).find(goal_done_line) != std::string::npos) {
      goal_logged = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  ASSERT_TRUE(goal_logged);

  const pid_t container_pid = proc.Pid();
  ASSERT_GT(container_pid, 0);

  const std::optional<int> exit_code = proc.StopWithSigint(4000);
  ASSERT_TRUE(exit_code.has_value());
  EXPECT_EQ(*exit_code, 0);

  const auto log_file = FindVisionLogFile(log_dir.Path());
  ASSERT_TRUE(log_file.has_value());
  const std::string content       = ReadAllText(*log_file);
  const std::string expected_cuda = PLAIF_VISION_WITHOUT_CUDA ? "cuda off" : "cuda on";
  EXPECT_NE(content.find(expected_cuda), std::string::npos);
  EXPECT_NE(content.find("camera payload size 요청 수신 : bytes 4096"), std::string::npos);
  EXPECT_NE(content.find("segmentation payload size 요청 수신 : bytes 1024"), std::string::npos);
  EXPECT_NE(content.find("VisionControllerV1 초기화 완료 : capture_bytes 4096, mask_bytes 1024"), std::string::npos);
  EXPECT_NE(content.find("action server 시작 : camera/request_route"), std::string::npos);
  EXPECT_NE(content.find("goal 수락 : goal_id 1, seat_id SEAT-P0A-A13"), std::string::npos);
  const auto fb1 = content.find("feedback 발행 : goal_id 1, stage 1");
  const auto fb2 = content.find("feedback 발행 : goal_id 1, stage 2");
  const auto fb3 = content.find("feedback 발행 : goal_id 1, stage 3");
  EXPECT_NE(fb1, std::string::npos);
  EXPECT_NE(fb2, std::string::npos);
  EXPECT_NE(fb3, std::string::npos);
  EXPECT_LT(fb1, fb2);
  EXPECT_LT(fb2, fb3);
  const std::string cam_prefix = "camera 촬영 요청 수신 : seat_id SEAT-P0A-A13, capture_key ";
  const std::string cam_suffix = ", capture_bytes 4096";
  const auto        cam_pos    = content.find(cam_prefix);
  ASSERT_NE(cam_pos, std::string::npos);
  const auto cam_key_start = cam_pos + cam_prefix.size();
  const auto cam_key_end   = content.find(cam_suffix, cam_key_start);
  ASSERT_NE(cam_key_end, std::string::npos);
  const std::string cap_key = content.substr(cam_key_start, cam_key_end - cam_key_start);

  const std::string seg_prefix = "segmentation 검출 요청 수신 : seat_id SEAT-P0A-A13, capture_key " + cap_key + ", capture_bytes 4096, mask_key ";
  const std::string seg_suffix = ", mask_bytes 1024";
  const auto        seg_pos    = content.find(seg_prefix);
  ASSERT_NE(seg_pos, std::string::npos);
  const auto mask_key_start = seg_pos + seg_prefix.size();
  const auto mask_key_end   = content.find(seg_suffix, mask_key_start);
  ASSERT_NE(mask_key_end, std::string::npos);
  const std::string mask_key = content.substr(mask_key_start, mask_key_end - mask_key_start);

  auto parse_canonical_u64 = [](const std::string& token) -> std::optional<std::uint64_t> {
    if (token.empty()) {
      return std::nullopt;
    }
    if (token.size() > 1u && token.front() == '0') {
      return std::nullopt;
    }
    if (token.find_first_not_of("0123456789") != std::string::npos) {
      return std::nullopt;
    }
    char* end_ptr  = nullptr;
    errno          = 0;
    const auto val = std::strtoull(token.c_str(), &end_ptr, 10);
    if (errno != 0 || end_ptr == nullptr || *end_ptr != '\0') {
      return std::nullopt;
    }
    return static_cast<std::uint64_t>(val);
  };
  const auto has_canonical_blk_key = [&parse_canonical_u64, container_pid](const std::string& key) -> bool {
    const std::string k_prefix = "blk://";
    if (key.compare(0u, k_prefix.size(), k_prefix) != 0) {
      return false;
    }
    const auto sep1 = key.find(':', k_prefix.size());
    if (sep1 == std::string::npos) {
      return false;
    }
    const auto sep2 = key.find(':', sep1 + 1u);
    if (sep2 == std::string::npos || key.find(':', sep2 + 1u) != std::string::npos) {
      return false;
    }
    const auto storage_id = parse_canonical_u64(key.substr(k_prefix.size(), sep1 - k_prefix.size()));
    const auto slot       = parse_canonical_u64(key.substr(sep1 + 1u, sep2 - sep1 - 1u));
    const auto gen        = parse_canonical_u64(key.substr(sep2 + 1u));
    if (!storage_id.has_value() || !slot.has_value() || !gen.has_value()) {
      return false;
    }
    if (*gen < 1ULL || (*storage_id & 0xFFFFFFFFULL) < 1ULL) {
      return false;
    }
    return (*storage_id >> 32U) == static_cast<std::uint64_t>(static_cast<std::uint32_t>(container_pid));
  };
  EXPECT_TRUE(has_canonical_blk_key(cap_key)) << "cap_key=" << cap_key << " container_pid=" << container_pid;
  EXPECT_TRUE(has_canonical_blk_key(mask_key)) << "mask_key=" << mask_key << " container_pid=" << container_pid;
  EXPECT_NE(cap_key, mask_key);

  const auto pol_pos = content.find("polishing 경로 요청 수신 : seat_id SEAT-P0A-A13");
  ASSERT_NE(pol_pos, std::string::npos);
  const auto pol_line_end = content.find('\n', pol_pos);
  const auto pol_line     = content.substr(pol_pos, pol_line_end == std::string::npos ? std::string::npos : pol_line_end - pol_pos);
  EXPECT_NE(pol_line.find("capture_key " + cap_key + ", capture_bytes 4096"), std::string::npos);
  EXPECT_NE(pol_line.find("mask_key " + mask_key + ", mask_bytes 1024"), std::string::npos);
  EXPECT_NE(content.find(goal_done_line), std::string::npos);
  EXPECT_NE(content.find("action server 중지 완료 : camera/request_route"), std::string::npos);
}

// container/test/p0-a/plan.md P0-A A15
TEST(VisionContainerProcessTest,
     WorkerServicesRejectInvalidFrameHandlesWithShmError) {
  using RequestCaptureSrv      = plaif_vision_msgs::srv::RequestCapture;
  using RequestSegmentationSrv = plaif_vision_msgs::srv::RequestSegmentation;
  using RequestPolishingSrv    = plaif_vision_msgs::srv::RequestPolishing;

  constexpr int      kDomainId = 196;
  ScopedTempDir      log_dir("a15");
  ScopedChildProcess proc;
  ASSERT_TRUE(proc.Spawn(PLAIF_COMPONENT_CONTAINER_BIN, log_dir.Path().string(), kDomainId));

  ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
  auto                ctx = std::make_shared<rclcpp::Context>();
  rclcpp::InitOptions init_opts;
  init_opts.set_domain_id(static_cast<std::size_t>(kDomainId));
  ctx->init(0, nullptr, init_opts);
  LoadFourVisionComponents(ctx);

  rclcpp::NodeOptions node_opts;
  node_opts.context(ctx);
  auto observer   = std::make_shared<rclcpp::Node>("vision_test_worker_client", node_opts);
  auto cap_client = observer->create_client<RequestCaptureSrv>("vision/camera/capture");
  auto seg_client = observer->create_client<RequestSegmentationSrv>("vision/segmentation/segment");
  auto pol_client = observer->create_client<RequestPolishingSrv>("vision/polishing/plan");

  rclcpp::ExecutorOptions exec_opts;
  exec_opts.context = ctx;
  rclcpp::executors::SingleThreadedExecutor exec(exec_opts);
  exec.add_node(observer);
  std::thread spin_thread([&exec]() { exec.spin(); });

  struct ClientGuard final {
    rclcpp::executors::SingleThreadedExecutor&         exec;
    std::thread&                                       spin_thread;
    rclcpp::Client<RequestCaptureSrv>::SharedPtr&      cap_client;
    rclcpp::Client<RequestSegmentationSrv>::SharedPtr& seg_client;
    rclcpp::Client<RequestPolishingSrv>::SharedPtr&    pol_client;
    std::shared_ptr<rclcpp::Node>&                     observer;
    std::shared_ptr<rclcpp::Context>&                  ctx;
    ~ClientGuard() {
      exec.cancel();
      if (spin_thread.joinable()) {
        spin_thread.join();
      }
      cap_client.reset();
      seg_client.reset();
      pol_client.reset();
      observer.reset();
      ctx->shutdown("test complete");
    }
  } guard{exec, spin_thread, cap_client, seg_client, pol_client, observer, ctx};

  bool       started        = false;
  const auto start_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
  while (std::chrono::steady_clock::now() < start_deadline) {
    const auto live_log = FindVisionLogFile(log_dir.Path());
    if (live_log.has_value() && ReadAllText(*live_log).find("Vision Container 시작") != std::string::npos) {
      started = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  ASSERT_TRUE(started);

  ASSERT_TRUE(cap_client->wait_for_service(std::chrono::seconds(5)));
  ASSERT_TRUE(seg_client->wait_for_service(std::chrono::seconds(5)));
  ASSERT_TRUE(pol_client->wait_for_service(std::chrono::seconds(5)));

  const pid_t container_pid = proc.Pid();
  ASSERT_GT(container_pid, 0);
  const std::string foreign_storage_id = std::to_string(((static_cast<std::uint64_t>(static_cast<std::uint32_t>(container_pid)) + 1ULL) << 32U) | 1ULL);

  auto cap_req                  = std::make_shared<RequestCaptureSrv::Request>();
  cap_req->seat_id              = "SEAT-P0A-A15";
  cap_req->capture_handle.key   = "blk://" + foreign_storage_id + ":0:1";
  cap_req->capture_handle.bytes = 4096u;
  auto cap_fut                  = cap_client->async_send_request(cap_req);
  ASSERT_EQ(cap_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto cap_resp = cap_fut.get();
  ASSERT_NE(cap_resp, nullptr);
  EXPECT_EQ(cap_resp->error_code, 41u);

  auto seg_req                  = std::make_shared<RequestSegmentationSrv::Request>();
  seg_req->seat_id              = "SEAT-P0A-A15";
  seg_req->capture_handle.key   = "";
  seg_req->capture_handle.bytes = 4096u;
  seg_req->mask_handle.key      = "blk://bad:0:1";
  seg_req->mask_handle.bytes    = 1024u;
  auto seg_fut                  = seg_client->async_send_request(seg_req);
  ASSERT_EQ(seg_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto seg_resp = seg_fut.get();
  ASSERT_NE(seg_resp, nullptr);
  EXPECT_EQ(seg_resp->error_code, 41u);

  auto pol_req                  = std::make_shared<RequestPolishingSrv::Request>();
  pol_req->seat.seat_id         = "SEAT-P0A-A15";
  pol_req->capture_handle.key   = "blk://" + foreign_storage_id + ":0:1";
  pol_req->capture_handle.bytes = 4096u;
  pol_req->mask_handle.key      = "blk://" + foreign_storage_id + ":1:1";
  pol_req->mask_handle.bytes    = 1024u;
  auto pol_fut                  = pol_client->async_send_request(pol_req);
  ASSERT_EQ(pol_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto pol_resp = pol_fut.get();
  ASSERT_NE(pol_resp, nullptr);
  EXPECT_EQ(pol_resp->error_code, 41u);
  EXPECT_TRUE(pol_resp->routes.empty());

  using RequestRoute = plaif_steam_msgs::action::RequestRoute;
  auto action_client = rclcpp_action::create_client<RequestRoute>(observer, "camera/request_route");
  ASSERT_TRUE(action_client->wait_for_action_server(std::chrono::seconds(5)));
  RequestRoute::Goal goal;
  goal.seat.seat_id = "SEAT-P0A-A15-KEY";
  auto goal_fut     = action_client->async_send_goal(goal);
  ASSERT_EQ(goal_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto goal_handle = goal_fut.get();
  ASSERT_NE(goal_handle, nullptr);
  auto res_fut = action_client->async_get_result(goal_handle);
  ASSERT_EQ(res_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(res_fut.get().code, rclcpp_action::ResultCode::SUCCEEDED);

  std::string       cap_key;
  const std::string cam_prefix   = "camera 촬영 요청 수신 : seat_id SEAT-P0A-A15-KEY, capture_key ";
  const std::string cam_suffix   = ", capture_bytes 4096";
  const auto        key_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
  while (std::chrono::steady_clock::now() < key_deadline) {
    const auto live_log = FindVisionLogFile(log_dir.Path());
    if (live_log.has_value()) {
      const std::string text    = ReadAllText(*live_log);
      const auto        cam_pos = text.find(cam_prefix);
      if (cam_pos != std::string::npos) {
        const auto key_start = cam_pos + cam_prefix.size();
        const auto key_end   = text.find(cam_suffix, key_start);
        if (key_end != std::string::npos) {
          cap_key = text.substr(key_start, key_end - key_start);
          break;
        }
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  ASSERT_FALSE(cap_key.empty());

  auto cap_mismatch_req                  = std::make_shared<RequestCaptureSrv::Request>();
  cap_mismatch_req->seat_id              = "SEAT-P0A-A15-SIZE";
  cap_mismatch_req->capture_handle.key   = cap_key;
  cap_mismatch_req->capture_handle.bytes = 2048u;
  auto cap_mismatch_fut                  = cap_client->async_send_request(cap_mismatch_req);
  ASSERT_EQ(cap_mismatch_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto cap_mismatch_resp = cap_mismatch_fut.get();
  ASSERT_NE(cap_mismatch_resp, nullptr);
  EXPECT_EQ(cap_mismatch_resp->error_code, 41u);

  auto seg_dup_req                  = std::make_shared<RequestSegmentationSrv::Request>();
  seg_dup_req->seat_id              = "SEAT-P0A-A15-DUP";
  seg_dup_req->capture_handle.key   = cap_key;
  seg_dup_req->capture_handle.bytes = 4096u;
  seg_dup_req->mask_handle.key      = cap_key;
  seg_dup_req->mask_handle.bytes    = 4096u;
  auto seg_dup_fut                  = seg_client->async_send_request(seg_dup_req);
  ASSERT_EQ(seg_dup_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto seg_dup_resp = seg_dup_fut.get();
  ASSERT_NE(seg_dup_resp, nullptr);
  EXPECT_EQ(seg_dup_resp->error_code, 41u);

  auto pol_dup_req                  = std::make_shared<RequestPolishingSrv::Request>();
  pol_dup_req->seat.seat_id         = "SEAT-P0A-A15-DUP";
  pol_dup_req->capture_handle.key   = cap_key;
  pol_dup_req->capture_handle.bytes = 4096u;
  pol_dup_req->mask_handle.key      = cap_key;
  pol_dup_req->mask_handle.bytes    = 4096u;
  auto pol_dup_fut                  = pol_client->async_send_request(pol_dup_req);
  ASSERT_EQ(pol_dup_fut.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto pol_dup_resp = pol_dup_fut.get();
  ASSERT_NE(pol_dup_resp, nullptr);
  EXPECT_EQ(pol_dup_resp->error_code, 41u);
  EXPECT_TRUE(pol_dup_resp->routes.empty());

  action_client.reset();

  const std::optional<int> exit_code = proc.StopWithSigint(4000);
  ASSERT_TRUE(exit_code.has_value());
  EXPECT_EQ(*exit_code, 0);

  const auto log_file = FindVisionLogFile(log_dir.Path());
  ASSERT_TRUE(log_file.has_value());
  const std::string content = ReadAllText(*log_file);
  EXPECT_NE(content.find("Vision Container 시작"), std::string::npos);
  EXPECT_NE(content.find("camera 촬영 프레임 쓰기 실패"), std::string::npos);
  EXPECT_NE(content.find("segmentation 프레임 접근 실패"), std::string::npos);
  EXPECT_NE(content.find("polishing 프레임 접근 실패"), std::string::npos);
  EXPECT_NE(content.find("segmentation 프레임 키 중복"), std::string::npos);
  EXPECT_NE(content.find("polishing 프레임 키 중복"), std::string::npos);
  EXPECT_NE(content.find("Vision Container 종료"), std::string::npos);
}

} // namespace
} // namespace vision::test
