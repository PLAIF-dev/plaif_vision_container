#pragma once

#include <plaif_vision_container/vision-session.h>

#include <plaif_steam_msgs/action/request_route.hpp>
#include <plaif_steam_msgs/msg/cell_route.hpp>
#include <plaif_steam_msgs/msg/seat_info.hpp>

namespace plaif_vision_container {

auto ToSeatSpec(const plaif_steam_msgs::msg::SeatInfo& msg) -> SeatSpec;

auto ToSeatInfoMsg(const SeatSpec& seat) -> plaif_steam_msgs::msg::SeatInfo;

auto ToCellRouteMsg(const CellRoutePlan& route) -> plaif_steam_msgs::msg::CellRoute;

auto ToFeedbackMsg(const VisionStageProgress& progress) -> plaif_steam_msgs::action::RequestRoute::Feedback;

auto ToFeedbackMsg(VisionStage stage) -> plaif_steam_msgs::action::RequestRoute::Feedback;

auto ToResultMsg(const VisionRequestOutcome& outcome) -> plaif_steam_msgs::action::RequestRoute::Result;

}
