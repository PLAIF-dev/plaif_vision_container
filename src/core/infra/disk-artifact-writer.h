#pragma once

#include <plaif_vision_container/interface/i-artifact-writer.h>

#include <string>

namespace plaif_vision_container {

class DiskArtifactWriter final : public IArtifactWriter {
 public:
  explicit DiskArtifactWriter(std::string output_dir = "",
                              int retention_days = 180);

  auto WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool override;

 private:
  auto CleanupExpiredArtifacts(const std::string& log_root_override) const -> void;

  std::string output_dir_;
  int retention_days_{180};
};

}
