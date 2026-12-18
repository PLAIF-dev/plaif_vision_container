#include "infra/disk-artifact-writer.h"

#include <filesystem>
#include <fstream>
#include <utility>

namespace plaif_vision_container {

DiskArtifactWriter::DiskArtifactWriter(std::string output_dir)
    : output_dir_(std::move(output_dir)) {}

auto DiskArtifactWriter::WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool {
  if (output_dir_.empty() || bundle.seat_id.empty()) {
    return false;
  }
  std::error_code ec;
  const std::filesystem::path dir(output_dir_);
  std::filesystem::create_directories(dir, ec);
  if (ec) {
    return false;
  }
  if (bundle.rgb_data != nullptr && bundle.rgb_bytes > 0U) {
    std::ofstream rgb_out(dir / (bundle.seat_id + "_rgb.raw"), std::ios::binary);
    if (!rgb_out.is_open()) {
      return false;
    }
    rgb_out.write(reinterpret_cast<const char*>(bundle.rgb_data), static_cast<std::streamsize>(bundle.rgb_bytes));
    if (!rgb_out.good()) {
      return false;
    }
  }
  if (bundle.mask_data != nullptr && bundle.mask_bytes > 0U) {
    std::ofstream mask_out(dir / (bundle.seat_id + "_mask.raw"), std::ios::binary);
    if (!mask_out.is_open()) {
      return false;
    }
    mask_out.write(reinterpret_cast<const char*>(bundle.mask_data), static_cast<std::streamsize>(bundle.mask_bytes));
    if (!mask_out.good()) {
      return false;
    }
  }
  return true;
}

}
