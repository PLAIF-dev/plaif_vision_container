#pragma once

#include <plaif_vision_container/interface/i-artifact-writer.h>

#include <string>

namespace plaif_vision_container {

class LoggingStubArtifactWriter final : public IArtifactWriter {
 public:
  explicit LoggingStubArtifactWriter(std::string output_dir);
  ~LoggingStubArtifactWriter() override = default;

  auto WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool override;

 private:
  std::string output_dir_;
};

}
