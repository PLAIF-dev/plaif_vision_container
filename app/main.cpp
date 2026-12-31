#include <plaif_logger/logger.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "vision-controller.h"
#include "vision-endpoint/vision-endpoint-ros2.h"

namespace {

constexpr std::uint8_t kErrVisionNotInitialized = 43u;

struct PendingGoal final {
  vision::GoalId   id{0};
  vision::SeatInfo seat;
};

class StubVisionController final : public vision::IVisionController {
 public:
  StubVisionController()           = default;
  ~StubVisionController() override = default;

  StubVisionController(const StubVisionController&)                    = delete;
  auto operator=(const StubVisionController&) -> StubVisionController& = delete;
  StubVisionController(StubVisionController&&)                         = delete;
  auto operator=(StubVisionController&&) -> StubVisionController&      = delete;

  auto Initialize() -> bool override {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      pending_.reset();
    }
    LogInfo("임시 스텁 컨트롤러 초기화 완료 (파이프라인 미구현)");
    return true;
  }

  auto Deinitialize() -> void override {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      pending_.reset();
    }
    LogInfo("임시 스텁 컨트롤러 종료");
  }

  auto TryAcceptGoal(vision::GoalId          goal_id,
                     const vision::SeatInfo& seat) -> bool override {
    std::lock_guard<std::mutex> lock(mtx_);
    if (pending_.has_value()) {
      return false;
    }
    pending_ = PendingGoal{goal_id, seat};
    return true;
  }

  auto StartGoal(vision::GoalId goal_id,
                 FeedbackCallback,
                 CompletionCallback on_complete) -> void override {
    vision::SeatInfo seat;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (pending_.has_value() && pending_->id == goal_id) {
        seat = pending_->seat;
        pending_.reset();
      }
    }
    LogWarning("임시 스텁 컨트롤러 요청 처리 : goal_id {}, seat_id {} (파이프라인 미구현, error_code {})",
               goal_id,
               seat.seat_id,
               static_cast<unsigned>(kErrVisionNotInitialized));
    if (on_complete) {
      vision::RouteResult res;
      res.res      = vision::ActionResult::kSucceeded;
      res.err_code = kErrVisionNotInitialized;
      on_complete(res);
    }
  }

  auto CancelGoal(vision::GoalId) -> bool override { return false; }

 private:
  std::mutex                 mtx_;
  std::optional<PendingGoal> pending_;
};

} // namespace

int main(int    argc,
         char** argv) {
  rclcpp::init(argc, argv);
  plaif::logger::Configure("vision");

  std::shared_ptr<rclcpp::Node>                     cam_node;
  std::shared_ptr<rclcpp::Node>                     seg_node;
  std::shared_ptr<rclcpp::Node>                     polish_node;
  std::shared_ptr<rclcpp::Node>                     coord_node;
  std::unique_ptr<vision::ros2::VisionEndpointRos2> endpoint;

  try {
    rclcpp::NodeOptions opts;
    opts.use_intra_process_comms(true);

    cam_node    = std::make_shared<rclcpp::Node>("camera_node", opts);
    seg_node    = std::make_shared<rclcpp::Node>("segmentation_node", opts);
    polish_node = std::make_shared<rclcpp::Node>("polishing_node", opts);
    coord_node  = std::make_shared<rclcpp::Node>("coordinator_node", opts);

    endpoint = std::make_unique<vision::ros2::VisionEndpointRos2>(
        *coord_node,
        PLAIF_STEAM_CONFIG_DIR,
        std::make_unique<StubVisionController>());
  } catch (const std::exception& e) {
    LogError("Vision Container 시작 실패 : {}", e.what());
    endpoint.reset();
    coord_node.reset();
    polish_node.reset();
    seg_node.reset();
    cam_node.reset();
    rclcpp::shutdown();
    return 1;
  }

  if (!endpoint->Start()) {
    LogError("Vision Container 시작 실패 : action server 시작 실패");
    endpoint.reset();
    coord_node.reset();
    polish_node.reset();
    seg_node.reset();
    cam_node.reset();
    rclcpp::shutdown();
    return 1;
  }

  std::string data_dir = PLAIF_STEAM_DATA_DIR;
  if (const char* env_dir = std::getenv("PLAIF_STEAM_DATA_DIR");
      env_dir != nullptr && env_dir[0] != '\0') {
    data_dir = env_dir;
  }
  constexpr const char* kCudaMode = PLAIF_VISION_WITHOUT_CUDA ? "off" : "on";
  LogInfo("Vision Container 시작 : version {}, config {}, data {}, cuda {}",
          PLAIF_VISION_VERSION,
          PLAIF_STEAM_CONFIG_DIR,
          data_dir,
          kCudaMode);

  rclcpp::executors::MultiThreadedExecutor exec;
  exec.add_node(cam_node);
  exec.add_node(seg_node);
  exec.add_node(polish_node);
  exec.add_node(coord_node);
  exec.spin();

  LogInfo("Vision Container 종료");
  endpoint.reset();
  coord_node.reset();
  polish_node.reset();
  seg_node.reset();
  cam_node.reset();
  rclcpp::shutdown();
  return 0;
}
