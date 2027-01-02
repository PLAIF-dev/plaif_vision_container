#include "vision-controller/vision-controller-v1.h"

#include <gtest/gtest.h>
#include <plaif_vision_storage/interface/block-storage.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "camera-client.h"
#include "frame-manager/frame-manager-v1.h"
#include "polishing-client.h"
#include "segmentation-client.h"

namespace vision {
namespace {

using plaif::storage::BlockHandle;
using plaif::storage::BlockId;
using plaif::storage::IBlockStorage;

class FakeBlockStorage final : public IBlockStorage {
 public:
  auto Allocate(std::uint64_t bytes) -> std::optional<BlockId> override {
    if (initialized_ || bytes == 0u) {
      return std::nullopt;
    }
    const auto id = static_cast<BlockId>(reservations_.size());
    reservations_.push_back(bytes);
    return id;
  }

  auto Initialize() -> bool override {
    if (initialized_) {
      return false;
    }
    ++gen_;
    slots_.clear();
    slots_.reserve(reservations_.size());
    for (std::size_t idx = 0u; idx < reservations_.size(); ++idx) {
      slots_.push_back(BlockHandle{"blk://fake:" + std::to_string(idx) + ":" + std::to_string(gen_), reservations_[idx]});
    }
    initialized_ = true;
    return true;
  }

  auto Deinitialize() -> void override {
    slots_.clear();
    reservations_.clear();
    initialized_ = false;
  }

  auto GetHandle(BlockId id) const -> std::optional<BlockHandle> override {
    if (!initialized_ || static_cast<std::size_t>(id) >= slots_.size()) {
      return std::nullopt;
    }
    return slots_[static_cast<std::size_t>(id)];
  }

 private:
  int                        gen_{0};
  bool                       initialized_{false};
  std::vector<std::uint64_t> reservations_;
  std::vector<BlockHandle>   slots_;
};

class FakeCameraClient final : public ICameraClient {
 public:
  explicit FakeCameraClient(std::shared_ptr<std::vector<std::string>> call_order = nullptr)
      : call_order_(std::move(call_order)) {}

  auto QueryPayloadSize(const CapturePayloadSizeRequest&,
                        std::int64_t timeout_ms) -> ClientResponse<CapturePayloadSizeResponse> override {
    ++size_query_cnt_;
    last_size_timeout_ms_ = timeout_ms;
    if (size_order_) {
      size_order_->push_back("camera_size");
    }
    return size_resp_;
  }

  auto RequestCapture(const CaptureRequest& req) -> ClientResponse<CaptureResponse> override {
    ++req_cnt_;
    last_req_ = req;
    if (call_order_) {
      call_order_->push_back("camera");
    }
    if (on_req_) {
      on_req_();
    }
    return next_resp_;
  }

  auto SetResponse(ClientResponse<CaptureResponse> resp) -> void { next_resp_ = std::move(resp); }
  auto SetSizeResponse(ClientResponse<CapturePayloadSizeResponse> resp) -> void { size_resp_ = std::move(resp); }
  auto SetSizeOrder(std::shared_ptr<std::vector<std::string>> order) -> void { size_order_ = std::move(order); }
  auto SetOnRequest(std::function<void()> cb) -> void { on_req_ = std::move(cb); }
  auto RequestCount() const -> int { return req_cnt_; }
  auto SizeQueryCount() const -> int { return size_query_cnt_; }
  auto LastSizeTimeoutMs() const -> const std::optional<std::int64_t>& { return last_size_timeout_ms_; }
  auto LastRequest() const -> const std::optional<CaptureRequest>& { return last_req_; }

 private:
  std::shared_ptr<std::vector<std::string>>  call_order_;
  std::shared_ptr<std::vector<std::string>>  size_order_;
  std::function<void()>                      on_req_;
  int                                        req_cnt_{0};
  int                                        size_query_cnt_{0};
  std::optional<std::int64_t>                last_size_timeout_ms_;
  ClientResponse<CapturePayloadSizeResponse> size_resp_{ResponseStatus::kOk, CapturePayloadSizeResponse{0u, 4096u}};
  ClientResponse<CaptureResponse>            next_resp_{ResponseStatus::kOk, CaptureResponse{0u}};
  std::optional<CaptureRequest>              last_req_;
};

class FakeSegmentationClient final : public ISegmentationClient {
 public:
  explicit FakeSegmentationClient(std::shared_ptr<std::vector<std::string>> call_order = nullptr)
      : call_order_(std::move(call_order)) {}

  auto QueryPayloadSize(const MaskPayloadSizeRequest&,
                        std::int64_t timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> override {
    ++size_query_cnt_;
    last_size_timeout_ms_ = timeout_ms;
    if (size_order_) {
      size_order_->push_back("segmentation_size");
    }
    return size_resp_;
  }

  auto RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> override {
    ++req_cnt_;
    last_req_ = req;
    if (call_order_) {
      call_order_->push_back("segmentation");
    }
    if (on_req_) {
      on_req_();
    }
    return next_resp_;
  }

  auto SetResponse(ClientResponse<SegmentationResponse> resp) -> void { next_resp_ = std::move(resp); }
  auto SetSizeResponse(ClientResponse<MaskPayloadSizeResponse> resp) -> void { size_resp_ = std::move(resp); }
  auto SetSizeOrder(std::shared_ptr<std::vector<std::string>> order) -> void { size_order_ = std::move(order); }
  auto SetOnRequest(std::function<void()> cb) -> void { on_req_ = std::move(cb); }
  auto RequestCount() const -> int { return req_cnt_; }
  auto SizeQueryCount() const -> int { return size_query_cnt_; }
  auto LastSizeTimeoutMs() const -> const std::optional<std::int64_t>& { return last_size_timeout_ms_; }
  auto LastRequest() const -> const std::optional<SegmentationRequest>& { return last_req_; }

 private:
  std::shared_ptr<std::vector<std::string>> call_order_;
  std::shared_ptr<std::vector<std::string>> size_order_;
  std::function<void()>                     on_req_;
  int                                       req_cnt_{0};
  int                                       size_query_cnt_{0};
  std::optional<std::int64_t>               last_size_timeout_ms_;
  ClientResponse<MaskPayloadSizeResponse>   size_resp_{ResponseStatus::kOk, MaskPayloadSizeResponse{0u, 1024u}};
  ClientResponse<SegmentationResponse>      next_resp_{ResponseStatus::kOk, SegmentationResponse{0u}};
  std::optional<SegmentationRequest>        last_req_;
};

class FakePolishingClient final : public IPolishingClient {
 public:
  explicit FakePolishingClient(std::shared_ptr<std::vector<std::string>> call_order = nullptr)
      : call_order_(std::move(call_order)) {}

  auto RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse> override {
    ++req_cnt_;
    last_req_ = req;
    if (call_order_) {
      call_order_->push_back("polishing");
    }
    if (on_req_) {
      on_req_();
    }
    return next_resp_;
  }

  auto SetResponse(ClientResponse<PolishingResponse> resp) -> void { next_resp_ = std::move(resp); }
  auto SetOnRequest(std::function<void()> cb) -> void { on_req_ = std::move(cb); }
  auto RequestCount() const -> int { return req_cnt_; }
  auto LastRequest() const -> const std::optional<PolishingRequest>& { return last_req_; }

 private:
  std::shared_ptr<std::vector<std::string>> call_order_;
  std::function<void()>                     on_req_;
  int                                       req_cnt_{0};
  ClientResponse<PolishingResponse>         next_resp_{
      ResponseStatus::kOk,
      PolishingResponse{
          0u,
          {
              CellRoute{"robot_1", R"({"columns":[{"id":"c1"}]})"},
              CellRoute{"robot_2", R"({"columns":[{"id":"c2"}]})"},
          },
      },
  };
  std::optional<PolishingRequest> last_req_;
};

// node/coordinator/test/p0-b/plan.md P0-B B1
TEST(VisionControllerV1Test,
     RunCameraStageWritesCaptureResponse) {
  auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
  auto               cam       = std::make_shared<FakeCameraClient>();
  auto               seg       = std::make_shared<FakeSegmentationClient>();
  auto               pol       = std::make_shared<FakePolishingClient>();
  VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);

  ClientResponse<CaptureResponse> resp;
  ctrl.RunCameraStage(CaptureRequest{"SEAT-B1", CaptureHandle{"cap-0", 64u}}, resp);
  EXPECT_EQ(cam->RequestCount(), 1);
  ASSERT_TRUE(cam->LastRequest().has_value());
  EXPECT_EQ(cam->LastRequest()->seat_id, "SEAT-B1");
  EXPECT_EQ(cam->LastRequest()->capture_handle.key, "cap-0");
  EXPECT_EQ(cam->LastRequest()->capture_handle.bytes, 64u);
  EXPECT_EQ(resp.status, ResponseStatus::kOk);
  ASSERT_TRUE(resp.resp.has_value());
  EXPECT_EQ(resp.resp->err_code, 0u);

  VisionControllerV1              disconnected(frame_mgr, nullptr, seg, pol);
  ClientResponse<CaptureResponse> unavail{ResponseStatus::kOk, CaptureResponse{0u}};
  disconnected.RunCameraStage(CaptureRequest{"SEAT-B1", CaptureHandle{}}, unavail);
  EXPECT_EQ(unavail.status, ResponseStatus::kUnavailable);
  EXPECT_FALSE(unavail.resp.has_value());
}

// node/coordinator/test/p0-b/plan.md P0-B B2
TEST(VisionControllerV1Test,
     RunSegmentationStageWritesSegmentationResponse) {
  auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
  auto               cam       = std::make_shared<FakeCameraClient>();
  auto               seg       = std::make_shared<FakeSegmentationClient>();
  auto               pol       = std::make_shared<FakePolishingClient>();
  VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);

  ClientResponse<SegmentationResponse> resp;
  ctrl.RunSegmentationStage(SegmentationRequest{"SEAT-B2", CaptureHandle{"cap-0", 64u}, MaskHandle{"mask-0", 32u}}, resp);
  EXPECT_EQ(seg->RequestCount(), 1);
  ASSERT_TRUE(seg->LastRequest().has_value());
  EXPECT_EQ(seg->LastRequest()->seat_id, "SEAT-B2");
  EXPECT_EQ(seg->LastRequest()->capture_handle.key, "cap-0");
  EXPECT_EQ(seg->LastRequest()->capture_handle.bytes, 64u);
  EXPECT_EQ(seg->LastRequest()->mask_handle.key, "mask-0");
  EXPECT_EQ(seg->LastRequest()->mask_handle.bytes, 32u);
  EXPECT_EQ(resp.status, ResponseStatus::kOk);
  ASSERT_TRUE(resp.resp.has_value());
  EXPECT_EQ(resp.resp->err_code, 0u);

  VisionControllerV1                   disconnected(frame_mgr, cam, nullptr, pol);
  ClientResponse<SegmentationResponse> unavail{ResponseStatus::kOk, SegmentationResponse{0u}};
  disconnected.RunSegmentationStage(SegmentationRequest{"SEAT-B2", CaptureHandle{}, MaskHandle{}}, unavail);
  EXPECT_EQ(unavail.status, ResponseStatus::kUnavailable);
  EXPECT_FALSE(unavail.resp.has_value());
}

// node/coordinator/test/p0-b/plan.md P0-B B3
TEST(VisionControllerV1Test,
     RunPolishingStageWritesPolishingResponse) {
  auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
  auto               cam       = std::make_shared<FakeCameraClient>();
  auto               seg       = std::make_shared<FakeSegmentationClient>();
  auto               pol       = std::make_shared<FakePolishingClient>();
  VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);

  const SeatInfo                    seat{"SEAT-B3", 2u, 1u, 2u, 3u};
  ClientResponse<PolishingResponse> resp;
  ctrl.RunPolishingStage(PolishingRequest{seat, CaptureHandle{"cap-0", 64u}, MaskHandle{"mask-0", 32u}}, resp);
  EXPECT_EQ(pol->RequestCount(), 1);
  ASSERT_TRUE(pol->LastRequest().has_value());
  EXPECT_EQ(pol->LastRequest()->seat.seat_id, "SEAT-B3");
  EXPECT_EQ(pol->LastRequest()->seat.model, 2u);
  EXPECT_EQ(pol->LastRequest()->seat.drive_type, 1u);
  EXPECT_EQ(pol->LastRequest()->seat.side, 2u);
  EXPECT_EQ(pol->LastRequest()->seat.material, 3u);
  EXPECT_EQ(pol->LastRequest()->capture_handle.key, "cap-0");
  EXPECT_EQ(pol->LastRequest()->capture_handle.bytes, 64u);
  EXPECT_EQ(pol->LastRequest()->mask_handle.key, "mask-0");
  EXPECT_EQ(pol->LastRequest()->mask_handle.bytes, 32u);
  EXPECT_EQ(resp.status, ResponseStatus::kOk);
  ASSERT_TRUE(resp.resp.has_value());
  EXPECT_EQ(resp.resp->err_code, 0u);
  ASSERT_EQ(resp.resp->routes.size(), 2u);
  EXPECT_EQ(resp.resp->routes[0].cell, "robot_1");
  EXPECT_EQ(resp.resp->routes[1].cell, "robot_2");

  VisionControllerV1                disconnected(frame_mgr, cam, seg, nullptr);
  ClientResponse<PolishingResponse> unavail{ResponseStatus::kOk, PolishingResponse{0u, {CellRoute{"robot_1", "{}"}}}};
  disconnected.RunPolishingStage(PolishingRequest{seat, CaptureHandle{}, MaskHandle{}}, unavail);
  EXPECT_EQ(unavail.status, ResponseStatus::kUnavailable);
  EXPECT_FALSE(unavail.resp.has_value());
}

// node/coordinator/test/p0-b/plan.md P0-B B4
TEST(VisionControllerV1Test,
     StartGoalRunsThreeStagesInOrderAndReturnsCellRoutes) {
  auto               order     = std::make_shared<std::vector<std::string>>();
  auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
  auto               cam       = std::make_shared<FakeCameraClient>(order);
  auto               seg       = std::make_shared<FakeSegmentationClient>(order);
  auto               pol       = std::make_shared<FakePolishingClient>(order);
  VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
  ASSERT_TRUE(ctrl.Initialize());

  const auto init_frame = frame_mgr->Acquire();
  ASSERT_TRUE(init_frame.has_value());
  const CaptureHandle expected_cap  = init_frame->cap;
  const MaskHandle    expected_mask = init_frame->mask;
  EXPECT_FALSE(expected_cap.key.empty());
  EXPECT_FALSE(expected_mask.key.empty());
  EXPECT_NE(expected_cap.key, expected_mask.key);
  EXPECT_EQ(expected_cap.bytes, 4096u);
  EXPECT_EQ(expected_mask.bytes, 1024u);
  frame_mgr->Release();

  bool held_in_cam = false;
  bool held_in_seg = false;
  bool held_in_pol = false;
  cam->SetOnRequest([&frame_mgr, &held_in_cam]() { held_in_cam = !frame_mgr->Acquire().has_value(); });
  seg->SetOnRequest([&frame_mgr, &held_in_seg]() { held_in_seg = !frame_mgr->Acquire().has_value(); });
  pol->SetOnRequest([&frame_mgr, &held_in_pol]() { held_in_pol = !frame_mgr->Acquire().has_value(); });

  const SeatInfo             seat{"SEAT-B4", 2u, 1u, 2u, 3u};
  std::vector<Stage>         stages;
  std::optional<RouteResult> completed;
  bool                       released_before_complete = false;

  ASSERT_TRUE(ctrl.TryAcceptGoal(1u, seat));
  ctrl.StartGoal(
      1u,
      [&stages](Stage stage) { stages.push_back(stage); },
      [&completed, &frame_mgr, &released_before_complete](const RouteResult& res) {
        const auto check = frame_mgr->Acquire();
        if (check.has_value()) {
          released_before_complete = true;
          frame_mgr->Release();
        }
        completed = res;
      });

  const std::vector<std::string> expected_order{"camera", "segmentation", "polishing"};
  EXPECT_EQ(*order, expected_order);
  EXPECT_TRUE(held_in_cam);
  EXPECT_TRUE(held_in_seg);
  EXPECT_TRUE(held_in_pol);
  EXPECT_TRUE(released_before_complete);

  ASSERT_EQ(stages.size(), 3u);
  EXPECT_EQ(stages[0], Stage::kCapture);
  EXPECT_EQ(stages[1], Stage::kSegmentation);
  EXPECT_EQ(stages[2], Stage::kPolishing);

  EXPECT_EQ(cam->SizeQueryCount(), 1);
  EXPECT_EQ(seg->SizeQueryCount(), 1);
  ASSERT_TRUE(cam->LastSizeTimeoutMs().has_value());
  EXPECT_EQ(*cam->LastSizeTimeoutMs(), std::int64_t{5000});
  ASSERT_TRUE(seg->LastSizeTimeoutMs().has_value());
  EXPECT_EQ(*seg->LastSizeTimeoutMs(), std::int64_t{5000});
  ASSERT_TRUE(cam->LastRequest().has_value());
  EXPECT_EQ(cam->LastRequest()->seat_id, "SEAT-B4");
  EXPECT_EQ(cam->LastRequest()->capture_handle.key, expected_cap.key);
  EXPECT_EQ(cam->LastRequest()->capture_handle.bytes, 4096u);
  ASSERT_TRUE(seg->LastRequest().has_value());
  EXPECT_EQ(seg->LastRequest()->seat_id, "SEAT-B4");
  EXPECT_EQ(seg->LastRequest()->capture_handle.key, expected_cap.key);
  EXPECT_EQ(seg->LastRequest()->capture_handle.bytes, 4096u);
  EXPECT_EQ(seg->LastRequest()->mask_handle.key, expected_mask.key);
  EXPECT_EQ(seg->LastRequest()->mask_handle.bytes, 1024u);
  ASSERT_TRUE(pol->LastRequest().has_value());
  EXPECT_EQ(pol->LastRequest()->seat.seat_id, "SEAT-B4");
  EXPECT_EQ(pol->LastRequest()->capture_handle.key, expected_cap.key);
  EXPECT_EQ(pol->LastRequest()->capture_handle.bytes, 4096u);
  EXPECT_EQ(pol->LastRequest()->mask_handle.key, expected_mask.key);
  EXPECT_EQ(pol->LastRequest()->mask_handle.bytes, 1024u);

  ASSERT_TRUE(completed.has_value());
  EXPECT_EQ(completed->res, ActionResult::kSucceeded);
  EXPECT_EQ(completed->err_code, 0u);
  ASSERT_EQ(completed->routes.size(), 2u);
  EXPECT_EQ(completed->routes[0].cell, "robot_1");
  EXPECT_EQ(completed->routes[1].cell, "robot_2");
}

// node/coordinator/test/p0-b/plan.md P0-B B5
TEST(VisionControllerV1Test,
     StartGoalPreservesPartialRoutesWhenPolishingReturnsNonZeroErrorCode) {
  auto frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
  auto cam       = std::make_shared<FakeCameraClient>();
  auto seg       = std::make_shared<FakeSegmentationClient>();
  auto pol       = std::make_shared<FakePolishingClient>();
  pol->SetResponse(ClientResponse<PolishingResponse>{
      ResponseStatus::kOk,
      PolishingResponse{
          7u,
          {
              CellRoute{"robot_1", R"({"columns":[{"id":"r1"}]})"},
              CellRoute{"robot_2", R"({"columns":[{"id":"r2"}]})"},
          },
      },
  });

  VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
  ASSERT_TRUE(ctrl.Initialize());

  std::optional<RouteResult> completed;
  bool                       released_before_complete = false;
  ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B5", 1u, 2u, 1u, 2u}));
  ctrl.StartGoal(1u, nullptr, [&completed, &frame_mgr, &released_before_complete](const RouteResult& res) {
    const auto check = frame_mgr->Acquire();
    if (check.has_value()) {
      released_before_complete = true;
      frame_mgr->Release();
    }
    completed = res;
  });

  EXPECT_TRUE(released_before_complete);
  ASSERT_TRUE(pol->LastRequest().has_value());
  EXPECT_FALSE(pol->LastRequest()->capture_handle.key.empty());
  EXPECT_EQ(pol->LastRequest()->capture_handle.bytes, 4096u);
  EXPECT_FALSE(pol->LastRequest()->mask_handle.key.empty());
  EXPECT_EQ(pol->LastRequest()->mask_handle.bytes, 1024u);
  ASSERT_TRUE(completed.has_value());
  EXPECT_EQ(completed->res, ActionResult::kSucceeded);
  EXPECT_EQ(completed->err_code, 7u);
  ASSERT_EQ(completed->routes.size(), 2u);
  EXPECT_EQ(completed->routes[0].cell, "robot_1");
  EXPECT_EQ(completed->routes[1].cell, "robot_2");
}

// node/coordinator/test/p0-b/plan.md P0-B B6
TEST(VisionControllerV1Test,
     StartGoalStopsEarlyOnCameraOrSegmentationFailureAndCancelReturnsFalse) {
  {
    auto frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto cam       = std::make_shared<FakeCameraClient>();
    auto seg       = std::make_shared<FakeSegmentationClient>();
    auto pol       = std::make_shared<FakePolishingClient>();
    cam->SetResponse(ClientResponse<CaptureResponse>{ResponseStatus::kOk, CaptureResponse{11u}});

    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    ASSERT_TRUE(ctrl.Initialize());
    EXPECT_FALSE(ctrl.CancelGoal(1u));

    std::optional<RouteResult> completed;
    bool                       released_before_complete = false;
    ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B6-CAM", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(1u, nullptr, [&completed, &frame_mgr, &released_before_complete](const RouteResult& res) {
      const auto check = frame_mgr->Acquire();
      if (check.has_value()) {
        released_before_complete = true;
        frame_mgr->Release();
      }
      completed = res;
    });

    EXPECT_TRUE(released_before_complete);
    ASSERT_TRUE(cam->LastRequest().has_value());
    EXPECT_FALSE(cam->LastRequest()->capture_handle.key.empty());
    EXPECT_EQ(cam->LastRequest()->capture_handle.bytes, 4096u);
    EXPECT_EQ(seg->RequestCount(), 0);
    EXPECT_EQ(pol->RequestCount(), 0);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 11u);
  }

  {
    auto frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto cam       = std::make_shared<FakeCameraClient>();
    auto seg       = std::make_shared<FakeSegmentationClient>();
    auto pol       = std::make_shared<FakePolishingClient>();
    seg->SetResponse(ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt});

    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    ASSERT_TRUE(ctrl.Initialize());

    std::optional<RouteResult> completed;
    bool                       released_before_complete = false;
    ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B6-SEG", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(1u, nullptr, [&completed, &frame_mgr, &released_before_complete](const RouteResult& res) {
      const auto check = frame_mgr->Acquire();
      if (check.has_value()) {
        released_before_complete = true;
        frame_mgr->Release();
      }
      completed = res;
    });

    EXPECT_TRUE(released_before_complete);
    EXPECT_EQ(cam->RequestCount(), 1);
    EXPECT_EQ(seg->RequestCount(), 1);
    ASSERT_TRUE(seg->LastRequest().has_value());
    EXPECT_FALSE(seg->LastRequest()->capture_handle.key.empty());
    EXPECT_EQ(seg->LastRequest()->capture_handle.bytes, 4096u);
    EXPECT_FALSE(seg->LastRequest()->mask_handle.key.empty());
    EXPECT_EQ(seg->LastRequest()->mask_handle.bytes, 1024u);
    EXPECT_EQ(pol->RequestCount(), 0);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 20u);
  }

  {
    auto frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto cam       = std::make_shared<FakeCameraClient>();
    auto seg       = std::make_shared<FakeSegmentationClient>();
    auto pol       = std::make_shared<FakePolishingClient>();
    pol->SetResponse(ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt});

    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    ASSERT_TRUE(ctrl.Initialize());

    std::optional<RouteResult> completed;
    bool                       released_before_complete = false;
    ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B6-POL", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(1u, nullptr, [&completed, &frame_mgr, &released_before_complete](const RouteResult& res) {
      const auto check = frame_mgr->Acquire();
      if (check.has_value()) {
        released_before_complete = true;
        frame_mgr->Release();
      }
      completed = res;
    });

    EXPECT_TRUE(released_before_complete);
    EXPECT_EQ(cam->RequestCount(), 1);
    EXPECT_EQ(seg->RequestCount(), 1);
    EXPECT_EQ(pol->RequestCount(), 1);
    ASSERT_TRUE(pol->LastRequest().has_value());
    EXPECT_FALSE(pol->LastRequest()->capture_handle.key.empty());
    EXPECT_EQ(pol->LastRequest()->capture_handle.bytes, 4096u);
    EXPECT_FALSE(pol->LastRequest()->mask_handle.key.empty());
    EXPECT_EQ(pol->LastRequest()->mask_handle.bytes, 1024u);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 30u);
  }
}

// node/coordinator/test/p0-b/plan.md P0-B B7
TEST(VisionControllerV1Test,
     InitializeQueriesPayloadSizesInitializesFrameManagerAndDeinitializes) {
  auto size_order = std::make_shared<std::vector<std::string>>();
  auto frame_mgr  = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
  auto cam        = std::make_shared<FakeCameraClient>();
  auto seg        = std::make_shared<FakeSegmentationClient>();
  auto pol        = std::make_shared<FakePolishingClient>();
  cam->SetSizeOrder(size_order);
  seg->SetSizeOrder(size_order);

  VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
  ASSERT_TRUE(ctrl.Initialize());

  const std::vector<std::string> expected_size_order{"camera_size", "segmentation_size"};
  EXPECT_EQ(*size_order, expected_size_order);
  EXPECT_EQ(cam->SizeQueryCount(), 1);
  EXPECT_EQ(seg->SizeQueryCount(), 1);
  ASSERT_TRUE(cam->LastSizeTimeoutMs().has_value());
  EXPECT_EQ(*cam->LastSizeTimeoutMs(), std::int64_t{5000});
  ASSERT_TRUE(seg->LastSizeTimeoutMs().has_value());
  EXPECT_EQ(*seg->LastSizeTimeoutMs(), std::int64_t{5000});

  const auto first_frame = frame_mgr->Acquire();
  ASSERT_TRUE(first_frame.has_value());
  EXPECT_FALSE(first_frame->cap.key.empty());
  EXPECT_EQ(first_frame->cap.bytes, 4096u);
  EXPECT_FALSE(first_frame->mask.key.empty());
  EXPECT_EQ(first_frame->mask.bytes, 1024u);
  frame_mgr->Release();

  ctrl.Deinitialize();
  EXPECT_FALSE(frame_mgr->Acquire().has_value());

  ctrl.Deinitialize();
  EXPECT_FALSE(frame_mgr->Acquire().has_value());

  ASSERT_TRUE(ctrl.Initialize());
  EXPECT_EQ(cam->SizeQueryCount(), 2);
  EXPECT_EQ(seg->SizeQueryCount(), 2);
  const auto reinit_frame = frame_mgr->Acquire();
  ASSERT_TRUE(reinit_frame.has_value());
  EXPECT_EQ(reinit_frame->cap.bytes, 4096u);
  EXPECT_EQ(reinit_frame->mask.bytes, 1024u);
  frame_mgr->Release();
}

// node/coordinator/test/p0-b/plan.md P0-B B8
TEST(VisionControllerV1Test,
     InitializeFailsClosedWithoutInitializingFrameManagerOnFailure) {
  {
    auto               cam = std::make_shared<FakeCameraClient>();
    auto               seg = std::make_shared<FakeSegmentationClient>();
    auto               pol = std::make_shared<FakePolishingClient>();
    VisionControllerV1 ctrl(nullptr, cam, seg, pol);
    EXPECT_FALSE(ctrl.Initialize());
    EXPECT_EQ(cam->SizeQueryCount(), 0);
    EXPECT_EQ(seg->SizeQueryCount(), 0);
  }

  {
    auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto               seg       = std::make_shared<FakeSegmentationClient>();
    auto               pol       = std::make_shared<FakePolishingClient>();
    VisionControllerV1 ctrl(frame_mgr, nullptr, seg, pol);
    EXPECT_FALSE(ctrl.Initialize());
    EXPECT_EQ(seg->SizeQueryCount(), 0);
    EXPECT_FALSE(frame_mgr->Acquire().has_value());
  }

  {
    auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto               cam       = std::make_shared<FakeCameraClient>();
    auto               pol       = std::make_shared<FakePolishingClient>();
    VisionControllerV1 ctrl(frame_mgr, cam, nullptr, pol);
    EXPECT_FALSE(ctrl.Initialize());
    EXPECT_EQ(cam->SizeQueryCount(), 0);
    EXPECT_FALSE(frame_mgr->Acquire().has_value());
  }

  const ClientResponse<CapturePayloadSizeResponse> cam_failures[] = {
      ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt},
      ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt},
      ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kOk, CapturePayloadSizeResponse{11u, 4096u}},
      ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kOk, CapturePayloadSizeResponse{0u, 0u}},
  };
  for (const auto& failure : cam_failures) {
    auto frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto cam       = std::make_shared<FakeCameraClient>();
    auto seg       = std::make_shared<FakeSegmentationClient>();
    auto pol       = std::make_shared<FakePolishingClient>();
    cam->SetSizeResponse(failure);

    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    EXPECT_FALSE(ctrl.Initialize());
    EXPECT_EQ(cam->SizeQueryCount(), 1);
    EXPECT_EQ(seg->SizeQueryCount(), 0);
    EXPECT_FALSE(frame_mgr->Acquire().has_value());
  }

  const ClientResponse<MaskPayloadSizeResponse> seg_failures[] = {
      ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt},
      ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt},
      ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kOk, MaskPayloadSizeResponse{21u, 1024u}},
      ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kOk, MaskPayloadSizeResponse{0u, 0u}},
  };
  for (const auto& failure : seg_failures) {
    auto frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto cam       = std::make_shared<FakeCameraClient>();
    auto seg       = std::make_shared<FakeSegmentationClient>();
    auto pol       = std::make_shared<FakePolishingClient>();
    seg->SetSizeResponse(failure);

    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    EXPECT_FALSE(ctrl.Initialize());
    EXPECT_EQ(cam->SizeQueryCount(), 1);
    EXPECT_EQ(seg->SizeQueryCount(), 1);
    EXPECT_FALSE(frame_mgr->Acquire().has_value());
  }

  {
    auto               frame_mgr = std::make_shared<FrameManagerV1>(nullptr);
    auto               cam       = std::make_shared<FakeCameraClient>();
    auto               seg       = std::make_shared<FakeSegmentationClient>();
    auto               pol       = std::make_shared<FakePolishingClient>();
    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    EXPECT_FALSE(ctrl.Initialize());
    EXPECT_EQ(cam->SizeQueryCount(), 1);
    EXPECT_EQ(seg->SizeQueryCount(), 1);
    EXPECT_FALSE(frame_mgr->Acquire().has_value());
  }

  {
    auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto               cam       = std::make_shared<FakeCameraClient>();
    auto               seg       = std::make_shared<FakeSegmentationClient>();
    auto               pol       = std::make_shared<FakePolishingClient>();
    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    ASSERT_TRUE(ctrl.Initialize());
    EXPECT_FALSE(ctrl.Initialize());

    const auto existing = frame_mgr->Acquire();
    ASSERT_TRUE(existing.has_value());
    EXPECT_EQ(existing->cap.bytes, 4096u);
    EXPECT_EQ(existing->mask.bytes, 1024u);
    frame_mgr->Release();
  }
}

// node/coordinator/test/p0-b/plan.md P0-B B9
TEST(VisionControllerV1Test,
     StartGoalFailsClosedWhenFrameAcquireFails) {
  {
    auto                       cam = std::make_shared<FakeCameraClient>();
    auto                       seg = std::make_shared<FakeSegmentationClient>();
    auto                       pol = std::make_shared<FakePolishingClient>();
    VisionControllerV1         ctrl(nullptr, cam, seg, pol);
    std::vector<Stage>         stages;
    std::optional<RouteResult> completed;

    ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B9-NULL", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(1u, [&stages](Stage stage) { stages.push_back(stage); }, [&completed](const RouteResult& res) { completed = res; });

    EXPECT_TRUE(stages.empty());
    EXPECT_EQ(cam->RequestCount(), 0);
    EXPECT_EQ(seg->RequestCount(), 0);
    EXPECT_EQ(pol->RequestCount(), 0);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 41u);
    EXPECT_TRUE(completed->routes.empty());
  }

  {
    auto                       frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto                       cam       = std::make_shared<FakeCameraClient>();
    auto                       seg       = std::make_shared<FakeSegmentationClient>();
    auto                       pol       = std::make_shared<FakePolishingClient>();
    VisionControllerV1         ctrl(frame_mgr, cam, seg, pol);
    std::vector<Stage>         stages;
    std::optional<RouteResult> completed;

    ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B9-UNINIT", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(1u, [&stages](Stage stage) { stages.push_back(stage); }, [&completed](const RouteResult& res) { completed = res; });

    EXPECT_TRUE(stages.empty());
    EXPECT_EQ(cam->RequestCount(), 0);
    EXPECT_EQ(seg->RequestCount(), 0);
    EXPECT_EQ(pol->RequestCount(), 0);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 41u);
    EXPECT_TRUE(completed->routes.empty());
  }

  {
    auto               frame_mgr = std::make_shared<FrameManagerV1>(std::make_shared<FakeBlockStorage>());
    auto               cam       = std::make_shared<FakeCameraClient>();
    auto               seg       = std::make_shared<FakeSegmentationClient>();
    auto               pol       = std::make_shared<FakePolishingClient>();
    VisionControllerV1 ctrl(frame_mgr, cam, seg, pol);
    ASSERT_TRUE(ctrl.Initialize());

    const auto held = frame_mgr->Acquire();
    ASSERT_TRUE(held.has_value());

    std::vector<Stage>         stages;
    std::optional<RouteResult> completed;
    ASSERT_TRUE(ctrl.TryAcceptGoal(1u, SeatInfo{"SEAT-B9-BUSY", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(1u, [&stages](Stage stage) { stages.push_back(stage); }, [&completed](const RouteResult& res) { completed = res; });

    EXPECT_TRUE(stages.empty());
    EXPECT_EQ(cam->RequestCount(), 0);
    EXPECT_EQ(seg->RequestCount(), 0);
    EXPECT_EQ(pol->RequestCount(), 0);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 41u);
    EXPECT_TRUE(completed->routes.empty());
    EXPECT_FALSE(frame_mgr->Acquire().has_value());

    frame_mgr->Release();

    completed.reset();
    ASSERT_TRUE(ctrl.TryAcceptGoal(2u, SeatInfo{"SEAT-B9-RETRY", 1u, 1u, 1u, 1u}));
    ctrl.StartGoal(2u, [&stages](Stage stage) { stages.push_back(stage); }, [&completed](const RouteResult& res) { completed = res; });

    ASSERT_EQ(stages.size(), 3u);
    EXPECT_EQ(cam->RequestCount(), 1);
    EXPECT_EQ(seg->RequestCount(), 1);
    EXPECT_EQ(pol->RequestCount(), 1);
    ASSERT_TRUE(completed.has_value());
    EXPECT_EQ(completed->res, ActionResult::kSucceeded);
    EXPECT_EQ(completed->err_code, 0u);
    ASSERT_EQ(completed->routes.size(), 2u);
  }
}

} // namespace
} // namespace vision
