#include "infra/logging-stub-artifact-writer.h"

#include <plaif_logger/logger.h>

#include <filesystem>
#include <utility>

#include "infra/disk-artifact-writer.h"

namespace plaif_vision_container {

LoggingStubArtifactWriter::LoggingStubArtifactWriter(std::string output_dir)
    : output_dir_(std::move(output_dir)) {}

auto LoggingStubArtifactWriter::WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool {
  if (!IsSafeSeatId(bundle.seat_id) || bundle.rgb_data == nullptr || bundle.mask_data == nullptr || bundle.width <= 0 || bundle.height <= 0) {
    LogError("artifact stub invalid bundle seat_id={} size={}x{}", bundle.seat_id, bundle.width, bundle.height);
    return false;
  }
  const std::filesystem::path base_dir = output_dir_.empty() ? (plaif::logger::CurrentLogDirectory() / "pictures") : std::filesystem::path(output_dir_);
  const std::filesystem::path overlay_path = base_dir / (bundle.seat_id + "_overlay.jpeg");
  const std::filesystem::path raw_path = base_dir / (bundle.seat_id + "_raw.png");
  const std::size_t marks_cnt = bundle.overlay_marks != nullptr ? bundle.overlay_marks->size() : 0U;
  LogInfo("artifact stub output input(seat_id={}, size={}x{}, rgb_bytes={}, mask_bytes={}, overlay_marks={}) -> planned_files(overlay={}, raw={})", bundle.seat_id, bundle.width, bundle.height,
          bundle.rgb_bytes, bundle.mask_bytes, marks_cnt, overlay_path.string(), raw_path.string());
  return true;
}

}
