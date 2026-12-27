#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "interface/camera-client.h"
#include "interface/dto/capture.h"
#include "interface/dto/cell-route.h"
#include "interface/dto/client-response.h"
#include "interface/dto/polishing.h"
#include "interface/dto/seat-info.h"
#include "interface/dto/segmentation.h"
#include "interface/polishing-client.h"
#include "interface/segmentation-client.h"
#include "interface/vision-controller.h"
#include "vision-controller/vision-controller-v1.h"

namespace vision {
namespace {

class FakeCameraClient final : public ICameraClient {
 public:
  explicit FakeCameraClient(ClientResponse<CaptureResponse> resp)
      : next_resp_(std::move(resp)) {}

  auto RequestCapture(const CaptureRequest& req,
                      ResponseCallback      on_resp) -> bool override {
    last_req_ = req;
    if (on_resp) {
      on_resp(next_resp_);
    }
    return true;
  }

  auto LastRequest() const -> const std::optional<CaptureRequest>& { return last_req_; }

 private:
  ClientResponse<CaptureResponse> next_resp_;
  std::optional<CaptureRequest>   last_req_;
};

class FakeSegmentationClient final : public ISegmentationClient {
 public:
  explicit FakeSegmentationClient(ClientResponse<SegmentationResponse> resp)
      : next_resp_(std::move(resp)) {}

  auto RequestSegmentation(const SegmentationRequest& req,
                           ResponseCallback           on_resp) -> bool override {
    last_req_ = req;
    if (on_resp) {
      on_resp(next_resp_);
    }
    return true;
  }

  auto LastRequest() const -> const std::optional<SegmentationRequest>& { return last_req_; }

 private:
  ClientResponse<SegmentationResponse> next_resp_;
  std::optional<SegmentationRequest>   last_req_;
};

class FakePolishingClient final : public IPolishingClient {
 public:
  explicit FakePolishingClient(ClientResponse<PolishingResponse> resp)
      : next_resp_(std::move(resp)) {}

  auto RequestPolishing(const PolishingRequest& req,
                        ResponseCallback        on_resp) -> bool override {
    last_req_ = req;
    if (on_resp) {
      on_resp(next_resp_);
    }
    return true;
  }

  auto LastRequest() const -> const std::optional<PolishingRequest>& { return last_req_; }

 private:
  ClientResponse<PolishingResponse> next_resp_;
  std::optional<PolishingRequest>   last_req_;
};

// test/p0-a/plan.md P0-A A1
TEST(RequestRouteContractTest,
     StageEnumMatchesRequestRouteSpec) {
  EXPECT_EQ(static_cast<std::uint8_t>(Stage::kCapture), 1u);
  EXPECT_EQ(static_cast<std::uint8_t>(Stage::kSegmentation), 2u);
  EXPECT_EQ(static_cast<std::uint8_t>(Stage::kPolishing), 3u);
}

// test/p0-a/plan.md P0-A A2
TEST(RequestRouteContractTest,
     ActionResultAndPolishingResponseMatchContract) {
  EXPECT_EQ(static_cast<std::uint8_t>(ActionResult::kSucceeded), 0u);
  EXPECT_EQ(static_cast<std::uint8_t>(ActionResult::kCanceled), 1u);

  const RouteResult default_res;
  EXPECT_EQ(default_res.res, ActionResult::kSucceeded);
  EXPECT_EQ(default_res.err_code, 0u);
  EXPECT_TRUE(default_res.routes.empty());

  const PolishingResponse partial_resp{
      7u,
      {
          CellRoute{"robot_1", R"({"columns":[]})"},
          CellRoute{"robot_2", R"({"columns":[]})"},
      },
  };
  EXPECT_EQ(partial_resp.err_code, 7u);
  ASSERT_EQ(partial_resp.routes.size(), 2u);
  EXPECT_EQ(partial_resp.routes[0].cell, "robot_1");
  EXPECT_EQ(partial_resp.routes[0].route_json, R"({"columns":[]})");
  EXPECT_EQ(partial_resp.routes[1].cell, "robot_2");
  EXPECT_EQ(partial_resp.routes[1].route_json, R"({"columns":[]})");
}

// test/p0-a/plan.md P0-A A3
TEST(RequestRouteContractTest,
     SeatInfoAndClientResponseDefaultsFailClosed) {
  const SeatInfo seat;
  EXPECT_TRUE(seat.seat_id.empty());
  EXPECT_EQ(seat.model, 0u);
  EXPECT_EQ(seat.drive_type, 0u);
  EXPECT_EQ(seat.side, 0u);
  EXPECT_EQ(seat.material, 0u);

  const ClientResponse<CaptureResponse> resp;
  EXPECT_EQ(resp.status, ResponseStatus::kTransportError);
  EXPECT_FALSE(resp.resp.has_value());
}

// test/p0-a/plan.md P0-A A4
TEST(ClientReqRespContractTest,
     CameraClientDispatchesSeatIdAndInvokesCallback) {
  auto                           fake = std::make_shared<FakeCameraClient>(ClientResponse<CaptureResponse>{ResponseStatus::kOk, CaptureResponse{0u, CaptureHandle{}}});
  std::shared_ptr<ICameraClient> client = fake;

  std::optional<ClientResponse<CaptureResponse>> received;
  const bool dispatched = client->RequestCapture(CaptureRequest{"SEAT000000001"}, [&received](ClientResponse<CaptureResponse> resp) { received = std::move(resp); });

  EXPECT_TRUE(dispatched);
  ASSERT_TRUE(fake->LastRequest().has_value());
  EXPECT_EQ(fake->LastRequest()->seat_id, "SEAT000000001");
  ASSERT_TRUE(received.has_value());
  EXPECT_EQ(received->status, ResponseStatus::kOk);
  ASSERT_TRUE(received->resp.has_value());
  EXPECT_EQ(received->resp->err_code, 0u);
}

// test/p0-a/plan.md P0-A A5
TEST(ClientReqRespContractTest,
     SegmentationClientDispatchesSeatIdAndCaptureHandle) {
  auto                                 fake = std::make_shared<FakeSegmentationClient>(ClientResponse<SegmentationResponse>{ResponseStatus::kOk, SegmentationResponse{0u, MaskHandle{}}});
  std::shared_ptr<ISegmentationClient> client = fake;

  std::optional<ClientResponse<SegmentationResponse>> received;
  const bool dispatched = client->RequestSegmentation(SegmentationRequest{"SEAT000000001", CaptureHandle{}}, [&received](ClientResponse<SegmentationResponse> resp) { received = std::move(resp); });

  EXPECT_TRUE(dispatched);
  ASSERT_TRUE(fake->LastRequest().has_value());
  EXPECT_EQ(fake->LastRequest()->seat_id, "SEAT000000001");
  ASSERT_TRUE(received.has_value());
  EXPECT_EQ(received->status, ResponseStatus::kOk);
  ASSERT_TRUE(received->resp.has_value());
  EXPECT_EQ(received->resp->err_code, 0u);
}

// test/p0-a/plan.md P0-A A6
TEST(ClientReqRespContractTest,
     PolishingClientDispatchesSeatInfoAndReturnsRoutes) {
  auto                              fake = std::make_shared<FakePolishingClient>(ClientResponse<PolishingResponse>{
      ResponseStatus::kOk,
      PolishingResponse{
          0u,
          {
              CellRoute{"robot_1", R"({"columns":[{"id":"c1"}]})"},
              CellRoute{"robot_2", R"({"columns":[{"id":"c2"}]})"},
          },
      },
  });
  std::shared_ptr<IPolishingClient> client = fake;

  const SeatInfo                                   seat{"SEAT000000001", 1u, 2u, 1u, 3u};
  std::optional<ClientResponse<PolishingResponse>> received;
  const bool dispatched = client->RequestPolishing(PolishingRequest{seat, CaptureHandle{}, MaskHandle{}}, [&received](ClientResponse<PolishingResponse> resp) { received = std::move(resp); });

  EXPECT_TRUE(dispatched);
  ASSERT_TRUE(fake->LastRequest().has_value());
  EXPECT_EQ(fake->LastRequest()->seat.seat_id, "SEAT000000001");
  EXPECT_EQ(fake->LastRequest()->seat.model, 1u);
  EXPECT_EQ(fake->LastRequest()->seat.drive_type, 2u);
  EXPECT_EQ(fake->LastRequest()->seat.side, 1u);
  EXPECT_EQ(fake->LastRequest()->seat.material, 3u);
  ASSERT_TRUE(received.has_value());
  EXPECT_EQ(received->status, ResponseStatus::kOk);
  ASSERT_TRUE(received->resp.has_value());
  EXPECT_EQ(received->resp->err_code, 0u);
  ASSERT_EQ(received->resp->routes.size(), 2u);
  EXPECT_EQ(received->resp->routes[0].cell, "robot_1");
  EXPECT_EQ(received->resp->routes[1].cell, "robot_2");
}

// test/p0-a/plan.md P0-A A7
TEST(ClientReqRespContractTest,
     ClientsReportUnavailableWithoutPayload) {
  std::shared_ptr<ICameraClient>       cam = std::make_shared<FakeCameraClient>(ClientResponse<CaptureResponse>{ResponseStatus::kUnavailable, std::nullopt});
  std::shared_ptr<ISegmentationClient> seg = std::make_shared<FakeSegmentationClient>(ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt});
  std::shared_ptr<IPolishingClient>    polish = std::make_shared<FakePolishingClient>(ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt});

  std::optional<ClientResponse<CaptureResponse>>      cam_resp;
  std::optional<ClientResponse<SegmentationResponse>> seg_resp;
  std::optional<ClientResponse<PolishingResponse>>    polish_resp;

  EXPECT_TRUE(cam->RequestCapture(CaptureRequest{"SEAT000000002"}, [&cam_resp](ClientResponse<CaptureResponse> resp) { cam_resp = std::move(resp); }));
  EXPECT_TRUE(seg->RequestSegmentation(SegmentationRequest{"SEAT000000002", CaptureHandle{}}, [&seg_resp](ClientResponse<SegmentationResponse> resp) { seg_resp = std::move(resp); }));
  EXPECT_TRUE(polish->RequestPolishing(PolishingRequest{SeatInfo{"SEAT000000002", 0u, 0u, 0u, 0u}, CaptureHandle{}, MaskHandle{}},
                                       [&polish_resp](ClientResponse<PolishingResponse> resp) { polish_resp = std::move(resp); }));

  ASSERT_TRUE(cam_resp.has_value());
  EXPECT_EQ(cam_resp->status, ResponseStatus::kUnavailable);
  EXPECT_FALSE(cam_resp->resp.has_value());

  ASSERT_TRUE(seg_resp.has_value());
  EXPECT_EQ(seg_resp->status, ResponseStatus::kUnavailable);
  EXPECT_FALSE(seg_resp->resp.has_value());

  ASSERT_TRUE(polish_resp.has_value());
  EXPECT_EQ(polish_resp->status, ResponseStatus::kUnavailable);
  EXPECT_FALSE(polish_resp->resp.has_value());
}

// test/p0-a/plan.md P0-A A8
TEST(CoordinatorHeaderContractTest,
     VisionControllerV1TypeAndDiContract) {
  EXPECT_TRUE((std::is_base_of_v<IVisionController, VisionControllerV1>));
  EXPECT_TRUE(std::is_final_v<VisionControllerV1>);
  EXPECT_FALSE(std::is_copy_constructible_v<VisionControllerV1>);
  EXPECT_FALSE(std::is_copy_assignable_v<VisionControllerV1>);
  EXPECT_FALSE(std::is_move_constructible_v<VisionControllerV1>);
  EXPECT_FALSE(std::is_move_assignable_v<VisionControllerV1>);
  EXPECT_TRUE((std::is_constructible_v<VisionControllerV1, std::shared_ptr<ICameraClient>, std::shared_ptr<ISegmentationClient>, std::shared_ptr<IPolishingClient>>));
}

// test/p0-a/plan.md P0-A A11
TEST(ClientReqRespContractTest,
     ClientResponseStatusAndThreeNodePayloadsMatchContract) {
  EXPECT_TRUE((std::is_same_v<std::underlying_type_t<ResponseStatus>, std::uint8_t>));
  EXPECT_EQ(static_cast<std::uint8_t>(ResponseStatus::kOk), 0u);
  EXPECT_EQ(static_cast<std::uint8_t>(ResponseStatus::kUnavailable), 1u);
  EXPECT_EQ(static_cast<std::uint8_t>(ResponseStatus::kTransportError), 2u);
  EXPECT_FALSE((std::is_convertible_v<ResponseStatus, std::uint8_t>));
  EXPECT_FALSE((std::is_convertible_v<ResponseStatus, int>));

  const ClientResponse<CaptureResponse>      cam_default;
  const ClientResponse<SegmentationResponse> seg_default;
  const ClientResponse<PolishingResponse>    polish_default;
  EXPECT_EQ(cam_default.status, ResponseStatus::kTransportError);
  EXPECT_FALSE(cam_default.resp.has_value());
  EXPECT_EQ(seg_default.status, ResponseStatus::kTransportError);
  EXPECT_FALSE(seg_default.resp.has_value());
  EXPECT_EQ(polish_default.status, ResponseStatus::kTransportError);
  EXPECT_FALSE(polish_default.resp.has_value());

  EXPECT_TRUE((std::is_convertible_v<CaptureResponse, std::optional<CaptureResponse>>));
  EXPECT_TRUE((std::is_convertible_v<SegmentationResponse, std::optional<SegmentationResponse>>));
  EXPECT_TRUE((std::is_convertible_v<PolishingResponse, std::optional<PolishingResponse>>));
  EXPECT_TRUE((std::is_convertible_v<std::nullopt_t, std::optional<CaptureResponse>>));
  EXPECT_TRUE((std::is_convertible_v<std::nullopt_t, std::optional<SegmentationResponse>>));
  EXPECT_TRUE((std::is_convertible_v<std::nullopt_t, std::optional<PolishingResponse>>));

  EXPECT_TRUE((std::is_same_v<ICameraClient::ResponseCallback, std::function<void(ClientResponse<CaptureResponse>)>>));
  EXPECT_TRUE((std::is_same_v<ISegmentationClient::ResponseCallback, std::function<void(ClientResponse<SegmentationResponse>)>>));
  EXPECT_TRUE((std::is_same_v<IPolishingClient::ResponseCallback, std::function<void(ClientResponse<PolishingResponse>)>>));

  EXPECT_FALSE((std::is_convertible_v<ClientResponse<CaptureResponse>, ClientResponse<SegmentationResponse>>));
  EXPECT_FALSE((std::is_convertible_v<ClientResponse<CaptureResponse>, ClientResponse<PolishingResponse>>));
  EXPECT_FALSE((std::is_convertible_v<ClientResponse<SegmentationResponse>, ClientResponse<CaptureResponse>>));
  EXPECT_FALSE((std::is_convertible_v<ClientResponse<SegmentationResponse>, ClientResponse<PolishingResponse>>));
  EXPECT_FALSE((std::is_convertible_v<ClientResponse<PolishingResponse>, ClientResponse<CaptureResponse>>));
  EXPECT_FALSE((std::is_convertible_v<ClientResponse<PolishingResponse>, ClientResponse<SegmentationResponse>>));

  EXPECT_FALSE((std::is_constructible_v<ClientResponse<SegmentationResponse>, ClientResponse<CaptureResponse>>));
  EXPECT_FALSE((std::is_constructible_v<ClientResponse<PolishingResponse>, ClientResponse<CaptureResponse>>));
  EXPECT_FALSE((std::is_constructible_v<ClientResponse<CaptureResponse>, ClientResponse<SegmentationResponse>>));
  EXPECT_FALSE((std::is_constructible_v<ClientResponse<PolishingResponse>, ClientResponse<SegmentationResponse>>));
  EXPECT_FALSE((std::is_constructible_v<ClientResponse<CaptureResponse>, ClientResponse<PolishingResponse>>));
  EXPECT_FALSE((std::is_constructible_v<ClientResponse<SegmentationResponse>, ClientResponse<PolishingResponse>>));
}
} // namespace
} // namespace vision
