#pragma once

#include <array>

namespace vision::polishing {

struct Vec2d final {
  double x{0.0};
  double y{0.0};
};

struct Vec3d final {
  double x{0.0};
  double y{0.0};
  double z{0.0};
};

struct Pose6d final {
  std::array<double, 6> values{};
};

struct Joints6d final {
  std::array<double, 6> deg{};
};

struct Mat3d final {
  std::array<double, 9> row_major{};
};

struct Mat4d final {
  std::array<double, 16> row_major{};
};

struct Triangle3d final {
  Vec3d a{};
  Vec3d b{};
  Vec3d c{};
};

struct Box3d final {
  Vec3d min_m{};
  Vec3d max_m{};
};

struct Capsule final {
  Vec3d  a{};
  Vec3d  b{};
  double radius_m{0.0};
};

} // namespace vision::polishing
