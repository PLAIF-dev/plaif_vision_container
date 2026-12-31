#pragma once

#include <functional>
#include <vector>

namespace vision::polishing {

class IPlanExecutor {
 public:
  using PlanTask    = std::function<void()>;
  using CancelCheck = std::function<bool()>;

  virtual ~IPlanExecutor() = default;

  [[nodiscard]] virtual auto RunBatch(const std::vector<PlanTask>& tasks,
                                      const CancelCheck&           is_canceled) -> bool = 0;
};

} // namespace vision::polishing
