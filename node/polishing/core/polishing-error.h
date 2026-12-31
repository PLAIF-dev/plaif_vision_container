#pragma once

#include <cstdint>
#include <string>

namespace vision::polishing {

enum class PolishingError : std::uint8_t {
  kNone            = 0,
  kUnavailable     = 30,
  kConfigError     = 31,
  kSeatNotReady    = 32,
  kInvalidMask     = 33,
  kPlanFailed      = 34,
  kSerializeFailed = 35,
};

enum class PolishingErrorReason : std::uint8_t {
  kNone                    = 0,
  kNotInitialized          = 1,
  kConfigLoadFailed        = 2,
  kTBaseCadMissing         = 3,
  kTBaseCadCellMismatch    = 4,
  kCameraCalibLoadFailed   = 5,
  kClearanceSha256Mismatch = 6,
  kToolMeshSha256Mismatch  = 7,
  kControllerAssetMissing  = 8,
  kKeepoutsLoadFailed      = 9,
  kCommonPositionMissing   = 10,
  kSeatCodeUnmapped        = 11,
  kSurfacesNotFound        = 12,
  kMaskSizeMismatch        = 13,
  kMaskFormatInvalid       = 14,
  kPlanningException       = 15,
  kJsonSerializeFailed     = 16,
  kRouteExceedsMaxBytes    = 17,
  kCanceled                = 18,
};

struct PolishingStatus final {
  PolishingError       code{PolishingError::kNone};
  PolishingErrorReason reason{PolishingErrorReason::kNone};
  std::string          detail;
};

} // namespace vision::polishing
