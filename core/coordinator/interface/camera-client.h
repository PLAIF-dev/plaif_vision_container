#pragma once

#include <functional>

#include "coordinator/interface/dto/action-completion.h"
#include "coordinator/interface/dto/capture-result.h"

namespace vision {

struct CaptureFeedback;

class ICameraClient {
 public:
  using FeedbackCallback = std::function<void(const CaptureFeedback&)>;
  using CompletionCallback = std::function<void(ActionCompletion<CaptureResult>)>;

  virtual ~ICameraClient() = default;

  virtual auto StartCapture(FeedbackCallback   on_feedback,
                            CompletionCallback on_complete) -> bool = 0;

  virtual auto Cancel() -> void = 0;
};

} // namespace vision
