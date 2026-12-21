#include "infra/disk-artifact-writer.h"

#include <jpeglib.h>
#include <plaif_logger/logger.h>
#include <png.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <utility>
#include <vector>

namespace plaif_vision_container {

namespace {

struct ScopedFile final {
  std::FILE* fp{nullptr};

  explicit ScopedFile(std::FILE* handle) noexcept
      : fp(handle) {}
  ~ScopedFile() {
    if (fp != nullptr) {
      std::fclose(fp);
      fp = nullptr;
    }
  }

  auto Close() noexcept -> bool {
    if (fp == nullptr) {
      return true;
    }
    const int rc = std::fclose(fp);
    fp = nullptr;
    return rc == 0;
  }

  ScopedFile(const ScopedFile&) = delete;
  auto operator=(const ScopedFile&) -> ScopedFile& = delete;
  ScopedFile(ScopedFile&&) = delete;
  auto operator=(ScopedFile&&) -> ScopedFile& = delete;
};

struct JpegErrorMgr final {
  jpeg_error_mgr pub{};
  std::jmp_buf setjmp_buf{};
};

auto OnJpegErrorExit(j_common_ptr cinfo) -> void {
  auto* mgr = reinterpret_cast<JpegErrorMgr*>(cinfo->err);
  std::longjmp(mgr->setjmp_buf, 1);
}

auto SanitizeSeatId(const std::string& raw) -> std::string {
  if (raw.empty() || raw == "." || raw == "..") {
    return "";
  }
  std::string out;
  out.reserve(raw.size());
  for (unsigned char ch : raw) {
    if (std::isalnum(ch) || ch == '_' || ch == '-' || ch == '.') {
      out.push_back(static_cast<char>(ch));
    } else {
      out.push_back('_');
    }
  }
  if (out == "." || out == ".." || out.find("..") != std::string::npos) {
    return "";
  }
  return out;
}

auto IsMonthFolder(const std::string& name) noexcept -> bool {
  return name.size() == 5U && name[2] == '.' && std::isdigit(static_cast<unsigned char>(name[0])) && std::isdigit(static_cast<unsigned char>(name[1])) &&
         std::isdigit(static_cast<unsigned char>(name[3])) && std::isdigit(static_cast<unsigned char>(name[4]));
}

auto IsDayFolder(const std::string& name) noexcept -> bool { return name.size() == 6U && name.find_first_not_of("0123456789") == std::string::npos; }

auto DayFolderName(std::time_t moment) -> std::string {
  std::tm local{};
  localtime_r(&moment, &local);
  char buf[32]{};
  std::snprintf(buf, sizeof(buf), "%02d%02d%02d", (local.tm_year + 1900) % 100, local.tm_mon + 1, local.tm_mday);
  return std::string(buf);
}

auto EndsWith(const std::string& value,
              const char* suffix) -> bool {
  const std::string s(suffix);
  return value.size() >= s.size() && value.compare(value.size() - s.size(), s.size(), s) == 0;
}

auto WritePngWithRows(std::FILE* fp,
                      png_bytep* row_ptrs,
                      int width,
                      int height) -> bool {
  png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  if (png_ptr == nullptr) {
    return false;
  }
  png_infop info_ptr = png_create_info_struct(png_ptr);
  if (info_ptr == nullptr) {
    png_destroy_write_struct(&png_ptr, nullptr);
    return false;
  }
  if (setjmp(png_jmpbuf(png_ptr)) != 0) {
    png_destroy_write_struct(&png_ptr, &info_ptr);
    return false;
  }

  png_init_io(png_ptr, fp);
  png_set_IHDR(png_ptr, info_ptr, static_cast<png_uint_32>(width), static_cast<png_uint_32>(height), 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info(png_ptr, info_ptr);
  png_write_image(png_ptr, row_ptrs);
  png_write_end(png_ptr, info_ptr);
  png_destroy_write_struct(&png_ptr, &info_ptr);
  return std::fflush(fp) == 0;
}

auto WritePngRgbAtomic(const std::filesystem::path& final_path,
                       const std::uint8_t* rgb_data,
                       int width,
                       int height) -> bool {
  const std::size_t row_bytes = static_cast<std::size_t>(width) * 3U;
  std::vector<png_bytep> row_ptrs(static_cast<std::size_t>(height), nullptr);
  for (int y = 0; y < height; ++y) {
    row_ptrs[static_cast<std::size_t>(y)] = const_cast<png_bytep>(rgb_data + static_cast<std::size_t>(y) * row_bytes);
  }

  const std::filesystem::path tmp_path = final_path.string() + ".tmp";
  std::error_code ec;
  ScopedFile file(std::fopen(tmp_path.c_str(), "wb"));
  if (file.fp == nullptr) {
    return false;
  }

  const bool wrote_ok = WritePngWithRows(file.fp, row_ptrs.data(), width, height);
  const bool closed_ok = file.Close();
  if (!wrote_ok || !closed_ok) {
    std::filesystem::remove(tmp_path, ec);
    return false;
  }

  std::filesystem::rename(tmp_path, final_path, ec);
  if (ec) {
    std::filesystem::remove(tmp_path, ec);
    return false;
  }
  return true;
}

auto RenderOverlayRgb(const ArtifactBundleView& bundle) -> std::vector<std::uint8_t> {
  const std::size_t px_cnt = static_cast<std::size_t>(bundle.width) * static_cast<std::size_t>(bundle.height);
  const std::size_t rgb_bytes = px_cnt * 3U;
  std::vector<std::uint8_t> out(rgb_bytes, 0U);
  std::copy_n(bundle.rgb_data, rgb_bytes, out.data());

  if (bundle.mask_data != nullptr && bundle.mask_bytes >= px_cnt) {
    for (std::size_t i = 0; i < px_cnt; ++i) {
      if (bundle.mask_data[i] != 0U) {
        const std::size_t base = i * 3U;
        out[base] = static_cast<std::uint8_t>((static_cast<unsigned int>(out[base]) + 255U) / 2U);
        out[base + 1U] = static_cast<std::uint8_t>(out[base + 1U] / 2U);
        out[base + 2U] = static_cast<std::uint8_t>(out[base + 2U] / 2U);
      }
    }
  }

  if (bundle.overlay_marks != nullptr) {
    for (const auto& mark : *bundle.overlay_marks) {
      const std::uint8_t mr = mark.wrinkled ? 0U : 255U;
      const std::uint8_t mg = mark.wrinkled ? 255U : 200U;
      const std::uint8_t mb = 0U;
      for (int dv = -2; dv <= 2; ++dv) {
        const int v = mark.v_px + dv;
        const int u = mark.u_px;
        if (v >= 0 && v < bundle.height && u >= 0 && u < bundle.width) {
          const std::size_t base = (static_cast<std::size_t>(v) * static_cast<std::size_t>(bundle.width) + static_cast<std::size_t>(u)) * 3U;
          out[base] = mr;
          out[base + 1U] = mg;
          out[base + 2U] = mb;
        }
      }
      for (int du = -2; du <= 2; ++du) {
        const int u = mark.u_px + du;
        const int v = mark.v_px;
        if (v >= 0 && v < bundle.height && u >= 0 && u < bundle.width) {
          const std::size_t base = (static_cast<std::size_t>(v) * static_cast<std::size_t>(bundle.width) + static_cast<std::size_t>(u)) * 3U;
          out[base] = mr;
          out[base + 1U] = mg;
          out[base + 2U] = mb;
        }
      }
    }
  }

  return out;
}

auto WriteJpegToFile(std::FILE* fp,
                     const std::uint8_t* rgb_data,
                     int width,
                     int height,
                     int quality) -> bool {
  jpeg_compress_struct cinfo{};
  JpegErrorMgr jerr{};
  cinfo.err = jpeg_std_error(&jerr.pub);
  jerr.pub.error_exit = OnJpegErrorExit;
  if (setjmp(jerr.setjmp_buf) != 0) {
    jpeg_destroy_compress(&cinfo);
    return false;
  }

  jpeg_create_compress(&cinfo);
  jpeg_stdio_dest(&cinfo, fp);
  cinfo.image_width = static_cast<JDIMENSION>(width);
  cinfo.image_height = static_cast<JDIMENSION>(height);
  cinfo.input_components = 3;
  cinfo.in_color_space = JCS_RGB;
  jpeg_set_defaults(&cinfo);
  jpeg_set_quality(&cinfo, quality, TRUE);
  jpeg_start_compress(&cinfo, TRUE);

  const std::size_t row_bytes = static_cast<std::size_t>(width) * 3U;
  while (cinfo.next_scanline < cinfo.image_height) {
    const auto* row = rgb_data + static_cast<std::size_t>(cinfo.next_scanline) * row_bytes;
    JSAMPROW row_ptr = const_cast<JSAMPROW>(row);
    jpeg_write_scanlines(&cinfo, &row_ptr, 1);
  }

  jpeg_finish_compress(&cinfo);
  jpeg_destroy_compress(&cinfo);
  return std::fflush(fp) == 0;
}

auto WriteJpegRgbAtomic(const std::filesystem::path& final_path,
                        const std::uint8_t* rgb_data,
                        int width,
                        int height,
                        int quality) -> bool {
  const std::filesystem::path tmp_path = final_path.string() + ".tmp";
  std::error_code ec;
  ScopedFile file(std::fopen(tmp_path.c_str(), "wb"));
  if (file.fp == nullptr) {
    return false;
  }

  const bool wrote_ok = WriteJpegToFile(file.fp, rgb_data, width, height, quality);
  const bool closed_ok = file.Close();
  if (!wrote_ok || !closed_ok) {
    std::filesystem::remove(tmp_path, ec);
    return false;
  }

  std::filesystem::rename(tmp_path, final_path, ec);
  if (ec) {
    std::filesystem::remove(tmp_path, ec);
    return false;
  }
  return true;
}

auto IsArtifactFileName(const std::string& fname) -> bool { return EndsWith(fname, "_overlay.jpeg") || EndsWith(fname, "_raw.png"); }

auto PruneFlatArtifactsByMtime(const std::filesystem::path& dir,
                               int retention_days) -> void {
  if (retention_days <= 0) {
    return;
  }
  const int safe_days = std::min(retention_days, 3650);
  std::error_code ec;
  const auto cutoff_fs = std::filesystem::file_time_type::clock::now() - std::chrono::hours(static_cast<std::int64_t>(safe_days) * 24);
  std::filesystem::directory_iterator it(dir, ec);
  const std::filesystem::directory_iterator end;
  while (!ec && it != end) {
    std::error_code entry_ec;
    if (it->is_regular_file(entry_ec) && !entry_ec) {
      const std::string fname = it->path().filename().string();
      if (IsArtifactFileName(fname)) {
        const auto mtime = it->last_write_time(entry_ec);
        if (!entry_ec && mtime < cutoff_fs) {
          std::filesystem::remove(it->path(), entry_ec);
        }
      }
    }
    it.increment(ec);
  }
}

auto PruneExpiredPicturesDir(const std::filesystem::path& root_dir,
                             int retention_days) -> void {
  if (retention_days <= 0) {
    return;
  }
  const std::time_t cutoff_time = std::time(nullptr) - static_cast<std::time_t>(retention_days) * 24 * 60 * 60;
  const std::string cutoff_day = DayFolderName(cutoff_time);
  std::error_code ec;
  if (!std::filesystem::exists(root_dir, ec) || ec) {
    return;
  }

  std::filesystem::directory_iterator month_it(root_dir, ec);
  const std::filesystem::directory_iterator end;
  while (!ec && month_it != end) {
    std::error_code m_ec;
    const bool is_month_dir = month_it->is_directory(m_ec) && !m_ec && IsMonthFolder(month_it->path().filename().string());
    if (is_month_dir) {
      std::error_code day_ec;
      std::filesystem::directory_iterator day_it(month_it->path(), day_ec);
      while (!day_ec && day_it != end) {
        std::error_code d_ec;
        const std::string day_name = day_it->path().filename().string();
        if (day_it->is_directory(d_ec) && !d_ec && IsDayFolder(day_name) && day_name < cutoff_day) {
          const std::filesystem::path pics_dir = day_it->path() / "pictures";
          std::error_code pic_ec;
          if (std::filesystem::exists(pics_dir, pic_ec) && !pic_ec) {
            std::filesystem::directory_iterator pic_it(pics_dir, pic_ec);
            while (!pic_ec && pic_it != end) {
              std::error_code f_ec;
              if (pic_it->is_regular_file(f_ec) && !f_ec && IsArtifactFileName(pic_it->path().filename().string())) {
                std::filesystem::remove(pic_it->path(), f_ec);
              }
              pic_it.increment(pic_ec);
            }
            std::error_code rm_ec;
            std::filesystem::remove(pics_dir, rm_ec);
          }
          std::error_code rm_day_ec;
          std::filesystem::remove(day_it->path(), rm_day_ec);
        }
        day_it.increment(day_ec);
      }
      std::error_code rm_month_ec;
      std::filesystem::remove(month_it->path(), rm_month_ec);
    }
    month_it.increment(ec);
  }
}

}

DiskArtifactWriter::DiskArtifactWriter(std::string output_dir,
                                       int retention_days)
    : output_dir_(std::move(output_dir)),
      retention_days_(retention_days) {}

auto DiskArtifactWriter::WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool {
  const std::string safe_seat = SanitizeSeatId(bundle.seat_id);
  if (safe_seat.empty() || bundle.width <= 0 || bundle.height <= 0 || bundle.rgb_data == nullptr) {
    return false;
  }
  const std::size_t expected_rgb_bytes = static_cast<std::size_t>(bundle.width) * static_cast<std::size_t>(bundle.height) * 3U;
  if (bundle.rgb_bytes < expected_rgb_bytes) {
    return false;
  }

  const bool using_log_dir = output_dir_.empty();
  const std::filesystem::path dir = using_log_dir ? (plaif::logger::CurrentLogDirectory() / "pictures") : std::filesystem::path(output_dir_);
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  if (ec) {
    return false;
  }

  const std::filesystem::path raw_path = dir / (safe_seat + "_raw.png");
  if (!WritePngRgbAtomic(raw_path, bundle.rgb_data, bundle.width, bundle.height)) {
    return false;
  }

  const auto overlay_rgb = RenderOverlayRgb(bundle);
  const std::filesystem::path overlay_path = dir / (safe_seat + "_overlay.jpeg");
  if (!WriteJpegRgbAtomic(overlay_path, overlay_rgb.data(), bundle.width, bundle.height, 90)) {
    return false;
  }

  if (using_log_dir) {
    const auto log_root = dir.parent_path().parent_path().parent_path();
    CleanupExpiredArtifacts(log_root.string());
  } else {
    CleanupExpiredArtifacts(output_dir_);
    PruneFlatArtifactsByMtime(dir, retention_days_);
  }

  LogInfo("saved seat artifacts seat_id={} raw={} overlay={}", safe_seat, raw_path.string(), overlay_path.string());
  return true;
}

auto DiskArtifactWriter::CleanupExpiredArtifacts(const std::string& log_root_override) const -> void {
  if (log_root_override.empty() || retention_days_ <= 0) {
    return;
  }
  PruneExpiredPicturesDir(std::filesystem::path(log_root_override), retention_days_);
}

}
