#pragma once

#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/vision-container-export.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace plaif_vision_container {

struct ArtifactBundleView final {
  std::string seat_id;
  const std::uint8_t* rgb_data{nullptr};
  std::size_t rgb_bytes{0};
  const std::uint8_t* mask_data{nullptr};
  std::size_t mask_bytes{0};
  int width{0};
  int height{0};
  const std::vector<OverlayMark>* overlay_marks{nullptr};
};

class VISION_CONTAINER_EXPORT IArtifactWriter {
 public:
  virtual ~IArtifactWriter();

  virtual auto WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool = 0;
};

}
