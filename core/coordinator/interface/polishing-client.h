#pragma once

#include <functional>

#include "coordinator/interface/dto/action-completion.h"
#include "coordinator/interface/dto/capture-result.h"
#include "coordinator/interface/dto/polishing-result.h"
#include "coordinator/interface/dto/seat-info.h"
#include "coordinator/interface/dto/segmentation-result.h"

namespace vision {

struct PolishingFeedback;

class IPolishingClient {
 public:
  using FeedbackCallback = std::function<void(const PolishingFeedback&)>;
  using CompletionCallback = std::function<void(ActionCompletion<PolishingResult>)>;

  virtual ~IPolishingClient() = default;

  virtual auto StarttPolishing(SeatInfo           seat,
                               CaptureHandle      capture,
                               MaskHandle         mask,
                               FeedbackCallback   on_feedback,
                               CompletionCallback on_complete) -> bool = 0;

  virtual auto Cancel() -> void = 0;
};

} // namespace vision
