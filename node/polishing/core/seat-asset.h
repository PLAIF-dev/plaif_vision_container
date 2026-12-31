#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "geometry.h"

namespace vision::polishing {

struct SurfaceFace final {
  std::string               name;
  std::uint32_t             rows{0};
  std::uint32_t             cols{0};
  std::vector<double>       u_grid_m;
  std::vector<double>       v_grid_m;
  std::vector<Vec3d>        points_cad_m;
  std::vector<Vec3d>        normals_cad;
  std::vector<std::uint8_t> valid_mask;
};

struct SurfaceLine final {
  std::string         name;
  std::vector<Vec3d>  points_cad_m;
  std::vector<Vec3d>  normals_cad;
  std::vector<double> arc_m;
  bool                is_taught{false};
};

struct DistanceField final {
  std::array<std::uint32_t, 3> dims{};
  Vec3d                        origin_cad_m{};
  double                       voxel_m{0.0};
  std::vector<float>           sdf_m;
  std::string                  sha256;
};

struct KeepoutPrism final {
  std::string        name;
  std::vector<Vec2d> polygon_cad_m;
  double             z_min_m{0.0};
  double             z_max_m{0.0};
  double             margin_m{0.0};
};

struct PartStop final {
  std::string part_name;
  double      s_start_m{0.0};
  double      s_end_m{0.0};
  std::string reason;
};

struct SeatAssetSnapshot final {
  std::string                seat_type;
  std::string                side;
  std::vector<SurfaceFace>   faces;
  std::vector<SurfaceLine>   lines;
  DistanceField              clearance{};
  std::vector<KeepoutPrism>  keepouts;
  std::vector<PartStop>      stops;
  std::optional<std::string> source_sha256;
};

} // namespace vision::polishing
