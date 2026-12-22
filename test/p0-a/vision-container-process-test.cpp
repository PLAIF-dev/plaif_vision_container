#include <fcntl.h>
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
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
      : path_(std::filesystem::temp_directory_path() /
              ("plaif_vc_test_" + std::to_string(::getpid()) + "_" + suffix)) {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    std::filesystem::create_directories(path_, ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  auto operator=(const ScopedTempDir&) -> ScopedTempDir& = delete;
  ScopedTempDir(ScopedTempDir&&) = delete;
  auto operator=(ScopedTempDir&&) -> ScopedTempDir& = delete;

  auto Path() const -> const std::filesystem::path& { return path_; }

 private:
  std::filesystem::path path_;
};

class ScopedChildProcess final {
 public:
  ScopedChildProcess() = default;

  ~ScopedChildProcess() { TerminateIfRunning(); }

  ScopedChildProcess(const ScopedChildProcess&) = delete;
  auto operator=(const ScopedChildProcess&) -> ScopedChildProcess& = delete;
  ScopedChildProcess(ScopedChildProcess&&) = delete;
  auto operator=(ScopedChildProcess&&) -> ScopedChildProcess& = delete;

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

  auto StopWithSigint(int timeout_ms) -> std::optional<int> {
    if (pid_ <= 0) {
      return std::nullopt;
    }

    ::kill(pid_, SIGINT);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    int        status = 0;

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

// test/p0-a/plan.md P0-A A9
TEST(VisionContainerProcessTest, LogsVersionAndConfigDirOnceAndExitsCleanlyOnSigint) {
  ScopedTempDir      log_dir("a9");
  ScopedChildProcess proc;
  ASSERT_TRUE(proc.Spawn(PLAIF_VISION_CONTAINER_BIN, log_dir.Path().string(), 198));

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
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

// test/p0-a/plan.md P0-A A10
TEST(VisionContainerProcessTest, RegistersAllFourVisionNodesInSingleProcess) {
  constexpr int      kDomainId = 199;
  ScopedTempDir      log_dir("a10");
  ScopedChildProcess proc;
  ASSERT_TRUE(proc.Spawn(PLAIF_VISION_CONTAINER_BIN, log_dir.Path().string(), kDomainId));

  ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
  auto                ctx = std::make_shared<rclcpp::Context>();
  rclcpp::InitOptions init_opts;
  init_opts.set_domain_id(static_cast<std::size_t>(kDomainId));
  ctx->init(0, nullptr, init_opts);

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

}
}
