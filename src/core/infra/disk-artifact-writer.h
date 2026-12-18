#pragma once

#include <plaif_vision_container/interface/i-artifact-writer.h>

#include <string>

namespace plaif_vision_container {

class DiskArtifactWriter final : public IArtifactWriter {
 public:
  explicit DiskArtifactWriter(std::string output_dir);
  ~DiskArtifactWriter() override = default;

  auto WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool override;

 private:
  std::string output_dir_;
};

}
