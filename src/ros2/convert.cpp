#include "convert.h"

namespace plaif_vision_container {

auto ToSeatSpec(const plaif_steam_msgs::msg::SeatInfo& msg) -> SeatSpec {
  SeatSpec seat{};
  seat.seat_id = msg.seat_id;
  seat.model = msg.model;
  seat.drive_type = msg.drive_type;
  seat.side = msg.side;
  seat.material = msg.material;
  return seat;
}

auto ToSeatInfoMsg(const SeatSpec& seat) -> plaif_steam_msgs::msg::SeatInfo {
  plaif_steam_msgs::msg::SeatInfo msg{};
  msg.seat_id = seat.seat_id;
  msg.model = seat.model;
  msg.drive_type = seat.drive_type;
  msg.side = seat.side;
  msg.material = seat.material;
  return msg;
}

auto ToCellRouteMsg(const CellRoutePlan& route) -> plaif_steam_msgs::msg::CellRoute {
  plaif_steam_msgs::msg::CellRoute msg{};
  msg.cell = route.cell;
  msg.route_json = route.route_json;
  return msg;
}

auto ToFeedbackMsg(const VisionStageProgress& progress) -> plaif_steam_msgs::action::RequestRoute::Feedback {
  plaif_steam_msgs::action::RequestRoute::Feedback feedback{};
  feedback.stage = progress.stage_code;
  return feedback;
}

auto ToFeedbackMsg(VisionStage stage) -> plaif_steam_msgs::action::RequestRoute::Feedback {
  return ToFeedbackMsg(DescribeVisionStage(stage));
}

auto ToResultMsg(const VisionRequestOutcome& outcome) -> plaif_steam_msgs::action::RequestRoute::Result {
  plaif_steam_msgs::action::RequestRoute::Result result{};
  result.error_code = outcome.error_code;
  result.routes.reserve(outcome.routes.size());
  for (const auto& route : outcome.routes) {
    result.routes.push_back(ToCellRouteMsg(route));
  }
  return result;
}

}
