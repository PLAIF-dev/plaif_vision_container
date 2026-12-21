#include "infra/disk-artifact-writer.h"

#include <plaif_logger/logger.h>
#include <unistd.h>

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <system_error>
#include <utility>
#include <vector>

namespace plaif_vision_container {

namespace {

inline constexpr const char* kOverlaySuffix = "_overlay.jpeg";
inline constexpr const char* kRawSuffix = "_raw.png";
inline constexpr std::size_t kOverlaySuffixLen = 13U;
inline constexpr int kJpegQuality = 90;

auto IsMonthFolder(const std::string& name) noexcept -> bool {
  return name.size() == 5U && name[2] == '.' && std::isdigit(static_cast<unsigned char>(name[0])) && std::isdigit(static_cast<unsigned char>(name[1])) &&
         std::isdigit(static_cast<unsigned char>(name[3])) && std::isdigit(static_cast<unsigned char>(name[4]));
}

auto IsDayFolder(const std::string& name) noexcept -> bool {
  if (name.size() != 6U) {
    return false;
  }
  for (const char ch : name) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) {
      return false;
    }
  }
  return true;
}

auto FormatDayFolder(std::time_t now_sec) -> std::string {
  std::tm local{};
  localtime_r(&now_sec, &local);
  char buf[32]{};
  std::snprintf(buf, sizeof(buf), "%02d%02d%02d", (local.tm_year + 1900) % 100, local.tm_mon + 1, local.tm_mday);
  return std::string(buf);
}

auto EndsWith(const std::string& text,
              const char* suffix,
              std::size_t suffix_len) noexcept -> bool {
  return text.size() >= suffix_len && text.compare(text.size() - suffix_len, suffix_len, suffix) == 0;
}

auto WriteFileAtomically(const std::filesystem::path& target_path,
                         const std::vector<std::uint8_t>& bytes) -> bool {
  const std::filesystem::path tmp_path = target_path.string() + ".tmp." + std::to_string(static_cast<long>(::getpid()));
  {
    std::ofstream ofs(tmp_path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
      return false;
    }
    ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ofs.flush();
    if (!ofs.good()) {
      std::error_code rm_ec;
      std::filesystem::remove(tmp_path, rm_ec);
      return false;
    }
  }
  std::error_code rename_ec;
  std::filesystem::rename(tmp_path, target_path, rename_ec);
  if (rename_ec) {
    std::error_code rm_ec;
    std::filesystem::remove(tmp_path, rm_ec);
    return false;
  }
  return true;
}

auto BuildBgrImage(const ArtifactBundleView& bundle) -> cv::Mat {
  cv::Mat rgb(bundle.height, bundle.width, CV_8UC3, const_cast<std::uint8_t*>(bundle.rgb_data));
  cv::Mat bgr;
  cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
  return bgr;
}

auto BuildOverlayImage(const cv::Mat& raw_bgr,
                       const ArtifactBundleView& bundle) -> cv::Mat {
  cv::Mat overlay = raw_bgr.clone();
  const std::size_t px_cnt = static_cast<std::size_t>(bundle.width) * static_cast<std::size_t>(bundle.height);
  if (bundle.mask_data != nullptr && bundle.mask_bytes >= px_cnt) {
    for (int y = 0; y < bundle.height; ++y) {
      auto* row = overlay.ptr<cv::Vec3b>(y);
      const std::size_t row_off = static_cast<std::size_t>(y) * static_cast<std::size_t>(bundle.width);
      for (int x = 0; x < bundle.width; ++x) {
        if (bundle.mask_data[row_off + static_cast<std::size_t>(x)] != 0U) {
          row[x][0] = static_cast<std::uint8_t>(row[x][0] / 2U);
          row[x][1] = static_cast<std::uint8_t>(row[x][1] / 2U);
          row[x][2] = static_cast<std::uint8_t>(std::min(255, static_cast<int>(row[x][2]) / 2 + 127));
        }
      }
    }
  }
  if (bundle.overlay_marks != nullptr) {
    const int radius = std::max(2, std::min(bundle.width, bundle.height) / 100);
    for (const auto& mark : *bundle.overlay_marks) {
      if (mark.u_px < 0 || mark.v_px < 0 || mark.u_px >= bundle.width || mark.v_px >= bundle.height) {
        continue;
      }
      const cv::Scalar color = mark.wrinkled ? cv::Scalar(0, 255, 255) : cv::Scalar(0, 255, 0);
      cv::circle(overlay, cv::Point(mark.u_px, mark.v_px), radius, color, 2);
    }
  }
  return overlay;
}

}

auto IsSafeSeatId(const std::string& seat_id) noexcept -> bool {
  if (seat_id.empty() || seat_id == "." || seat_id == "..") {
    return false;
  }
  if (seat_id.find("..") != std::string::npos) {
    return false;
  }
  for (const unsigned char ch : seat_id) {
    if (ch == '/' || ch == '\\' || ch <= 0x1FU || ch == 0x7FU) {
      return false;
    }
    if (!(std::isalnum(ch) || ch == '_' || ch == '-' || ch == '.')) {
      return false;
    }
  }
  return true;
}

auto PruneExpiredOverlayJpegs(const std::filesystem::path& log_root,
                              std::time_t now_sec,
                              int retention_days) -> std::size_t {
  if (retention_days <= 0 || log_root.empty()) {
    return 0U;
  }
  const std::time_t cutoff_sec = now_sec - static_cast<std::time_t>(retention_days) * 24 * 60 * 60;
  const std::string cutoff = FormatDayFolder(cutoff_sec);
  std::size_t removed_cnt = 0U;

  std::error_code ec;
  if (!std::filesystem::exists(log_root, ec) || ec) {
    return 0U;
  }
  const std::filesystem::directory_iterator end_it;
  for (std::filesystem::directory_iterator month_it(log_root, ec); !ec && month_it != end_it; month_it.increment(ec)) {
    std::error_code entry_ec;
    if (!month_it->is_directory(entry_ec) || entry_ec) {
      continue;
    }
    const std::string month_name = month_it->path().filename().string();
    if (!IsMonthFolder(month_name)) {
      continue;
    }
    std::error_code day_ec;
    for (std::filesystem::directory_iterator day_it(month_it->path(), day_ec); !day_ec && day_it != end_it; day_it.increment(day_ec)) {
      std::error_code dir_ec;
      if (!day_it->is_directory(dir_ec) || dir_ec) {
        continue;
      }
      const std::string day_name = day_it->path().filename().string();
      if (!IsDayFolder(day_name) || day_name >= cutoff) {
        continue;
      }
      const std::filesystem::path pic_dir = day_it->path() / "pictures";
      std::error_code pic_ec;
      if (!std::filesystem::exists(pic_dir, pic_ec) || pic_ec || !std::filesystem::is_directory(pic_dir, pic_ec) || pic_ec) {
        continue;
      }
      std::error_code file_ec;
      for (std::filesystem::directory_iterator file_it(pic_dir, file_ec); !file_ec && file_it != end_it; file_it.increment(file_ec)) {
        std::error_code reg_ec;
        if (!file_it->is_regular_file(reg_ec) || reg_ec) {
          continue;
        }
        const std::string fname = file_it->path().filename().string();
        if (EndsWith(fname, kOverlaySuffix, kOverlaySuffixLen)) {
          std::error_code rm_ec;
          if (std::filesystem::remove(file_it->path(), rm_ec) && !rm_ec) {
            ++removed_cnt;
          }
        }
      }
      std::error_code rmdir_ec;
      std::filesystem::remove(pic_dir, rmdir_ec);
    }
  }
  return removed_cnt;
}

DiskArtifactWriter::DiskArtifactWriter(std::string output_dir,
                                       int retention_days)
    : output_dir_(std::move(output_dir)),
      retention_days_(retention_days) {}

auto DiskArtifactWriter::WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool {
  if (!IsSafeSeatId(bundle.seat_id)) {
    LogError("artifact writer rejected unsafe seat_id={}", bundle.seat_id);
    return false;
  }
  if (bundle.rgb_data == nullptr || bundle.width <= 0 || bundle.height <= 0) {
    LogError("artifact writer invalid bundle seat_id={} dims={}x{}", bundle.seat_id, bundle.width, bundle.height);
    return false;
  }
  const std::size_t expected_rgb_bytes = static_cast<std::size_t>(bundle.width) * static_cast<std::size_t>(bundle.height) * 3U;
  if (bundle.rgb_bytes < expected_rgb_bytes) {
    LogError("artifact writer rgb buffer too small seat_id={} got={} need={}", bundle.seat_id, bundle.rgb_bytes, expected_rgb_bytes);
    return false;
  }

  const bool use_logger_dir = output_dir_.empty();
  const std::filesystem::path target_dir = use_logger_dir ? (plaif::logger::CurrentLogDirectory() / "pictures") : std::filesystem::path(output_dir_);

  std::error_code ec;
  std::filesystem::create_directories(target_dir, ec);
  if (ec) {
    LogError("artifact writer create_directories failed dir={} err={}", target_dir.string(), ec.message());
    return false;
  }

  const std::time_t now_sec = std::time(nullptr);
  const std::string today = FormatDayFolder(now_sec);
  if (last_pruned_day_ != today) {
    last_pruned_day_ = today;
    const std::filesystem::path log_root = use_logger_dir ? target_dir.parent_path().parent_path().parent_path() : target_dir;
    const std::size_t pruned = PruneExpiredOverlayJpegs(log_root, now_sec, retention_days_);
    if (pruned > 0U) {
      LogInfo("artifact writer pruned expired overlay jpegs count={} root={} retention_days={}", pruned, log_root.string(), retention_days_);
    }
  }

  const cv::Mat raw_bgr = BuildBgrImage(bundle);
  const cv::Mat overlay_bgr = BuildOverlayImage(raw_bgr, bundle);

  std::vector<std::uint8_t> jpeg_bytes;
  if (!cv::imencode(".jpeg", overlay_bgr, jpeg_bytes, {cv::IMWRITE_JPEG_QUALITY, kJpegQuality})) {
    LogError("artifact writer jpeg encode failed seat_id={}", bundle.seat_id);
    return false;
  }
  std::vector<std::uint8_t> png_bytes;
  if (!cv::imencode(".png", raw_bgr, png_bytes)) {
    LogError("artifact writer png encode failed seat_id={}", bundle.seat_id);
    return false;
  }

  const std::filesystem::path overlay_path = target_dir / (bundle.seat_id + kOverlaySuffix);
  const std::filesystem::path raw_path = target_dir / (bundle.seat_id + kRawSuffix);
  if (!WriteFileAtomically(overlay_path, jpeg_bytes)) {
    LogError("artifact writer overlay write failed path={}", overlay_path.string());
    return false;
  }
  if (!WriteFileAtomically(raw_path, png_bytes)) {
    LogError("artifact writer raw write failed path={}", raw_path.string());
    return false;
  }
  LogInfo("artifact writer saved seat_id={} overlay={} ({}B) raw={} ({}B)", bundle.seat_id, overlay_path.string(), jpeg_bytes.size(), raw_path.string(), png_bytes.size());
  return true;
}

}
