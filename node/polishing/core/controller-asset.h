#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "geometry.h"
#include "polishing-request.h"

namespace vision::polishing {

struct DhRow final {
  double a_m{0.0};
  double alpha_rad{0.0};
  double d_m{0.0};
  double theta_offset_rad{0.0};
};

struct MotionLimits final {
  std::array<double, 6> joint_min_deg{};
  std::array<double, 6> joint_max_deg{};
  std::array<double, 6> joint_vel_deg_s{};
  std::array<double, 6> joint_acc_deg_s2{};
  double                tcp_vel_mms{0.0};
  double                tcp_acc_mms2{0.0};
};

struct ArmCapsules final {
  std::vector<std::vector<Capsule>> link_capsules;
};

struct PointChunk final {
  std::size_t        link_idx{0};
  std::vector<Vec3d> points_m;
  Box3d              bounds_m{};
};

struct OwnCollisionPart final {
  std::string             name;
  std::vector<Capsule>    capsules;
  std::vector<Triangle3d> triangles;
};

struct ArmAsset final {
  ArmSide                       side{ArmSide::kLeft};
  std::string                   model;
  std::string                   tool_name;
  Mat4d                         base_to_world{};
  Mat4d                         world_to_base{};
  Mat4d                         flange_to_tcp{};
  Mat4d                         tcp_to_flange{};
  std::array<DhRow, 6>          dh{};
  MotionLimits                  limits{};
  ArmCapsules                   arm_capsules{};
  std::vector<PointChunk>       tool_chunks;
  std::vector<OwnCollisionPart> own_parts;
  std::string                   tool_mesh_sha256;
};

struct CellControllerAsset final {
  std::string                   cell;
  std::vector<ArmAsset>         arms;
  std::vector<OwnCollisionPart> stand_parts;
  Mat4d                         t_base_cad{};
  Mat4d                         t_cad_base{};
};

struct ControllerAssetSnapshot final {
  std::vector<CellControllerAsset> cells;
};

} // namespace vision::polishing
