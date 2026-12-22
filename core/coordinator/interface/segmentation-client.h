#pragma once

#include <functional>

#include "coordinator/interface/dto/action-completion.h"
#include "coordinator/interface/dto/capture-result.h"
#include "coordinator/interface/dto/segmentation-result.h"

namespace vision {

struct SegmentationFeedback;

class ISegmentationClient {
 public:
  using FeedbackCallback = std::function<void(const SegmentationFeedback&)>;
  using CompletionCallback = std::function<void(ActionCompletion<SegmentationResult>)>;

  virtual ~ISegmentationClient() = default;

  virtual auto StartSegmentation(CaptureHandle      capture,
                                 FeedbackCallback   on_feedback,
                                 CompletionCallback on_complete) -> bool = 0;

  virtual auto Cancel() -> void = 0;
};

} // namespace vision
