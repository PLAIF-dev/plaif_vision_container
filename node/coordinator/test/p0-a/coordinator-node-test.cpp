#include "coordinator-node/coordinator-node.h"

#include <fcntl.h>
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sstream>
#include <string>
#include <thread>

namespace vision::ros2::test {
namespace {

class ScopedTempDir final {
 public:
  explicit ScopedTempDir(const std::string& suffix)
      : path_(std::filesystem::temp_directory_path() /
              ("plaif_coord_test_" + std::to_string(::getpid()) + "_" + suffix)) {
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

// node/coordinator/test/p0-a/plan.md P0-A A14
TEST(CoordinatorNodeStartupTest, ExitsWithCode1AndLogsFailureWhenStartFails) {
  ScopedTempDir log_dir("a14");

  const pid_t pid = ::fork();
  ASSERT_GE(pid, 0);

  if (pid == 0) {
    ::setenv("PLAIF_LOG_DIR", log_dir.Path().c_str(), 1);
    ::setenv("ROS_DOMAIN_ID", "195", 1);
    ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);

    const int devnull = ::open("/dev/null", O_WRONLY);
    if (devnull >= 0) {
      ::dup2(devnull, STDOUT_FILENO);
      ::dup2(devnull, STDERR_FILENO);
      ::close(devnull);
    }

    rclcpp::init(0, nullptr);
    CoordinatorNode node(rclcpp::NodeOptions(), nullptr);
    (void)node;
    ::_exit(0);
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4000);
  int        status   = 0;
  bool       exited   = false;
  while (std::chrono::steady_clock::now() < deadline) {
    const pid_t ret = ::waitpid(pid, &status, WNOHANG);
    if (ret == pid) {
      exited = true;
      break;
    }
    if (ret < 0) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  if (!exited) {
    ::kill(pid, SIGKILL);
    ::waitpid(pid, &status, 0);
  }

  ASSERT_TRUE(exited);
  ASSERT_TRUE(WIFEXITED(status));
  EXPECT_EQ(WEXITSTATUS(status), 1);

  const auto log_file = FindVisionLogFile(log_dir.Path());
  ASSERT_TRUE(log_file.has_value());
  const std::string content = ReadAllText(*log_file);
  EXPECT_NE(content.find("Vision Container 시작 실패 : action server 시작 실패"), std::string::npos);
}

} // namespace
} // namespace vision::ros2::test
