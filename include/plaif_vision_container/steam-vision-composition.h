#pragma once

#include <plaif_vision_container/interface/i-artifact-writer.h>
#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/vision-container-export.h>
#include <plaif_vision_container/vision-session.h>
#include <sw_segmentation/interface/i-wrinkle-segmenter.h>
#include <sw_zivid_camera/interface/i-zivid-camera.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace plaif_vision_container {

struct SteamVisionConfig final {
  VisionSessionCfg session{};
  sw_zivid_camera::ZividCameraCfg camera{};
  std::string config_dir;
  bool use_logging_stubs{true};
  std::string model_runtime_root;
  std::string model_family;
  std::string model_task;
  std::string model_bundle;
  std::string artifact_dir;
  std::vector<std::string> cell_names{"robot_1", "robot_2"};
  std::int64_t goal_accept_settle_ms{10};
  std::int64_t feedback_settle_ms{10};
  bool shutdown_on_gpu_fault{true};
  std::int64_t cancel_deadline_ms{1000};
};

VISION_CONTAINER_EXPORT auto LoadRobotCellsFromConfigDir(const std::string& config_dir,
                                                         const std::vector<std::string>& fallback_cells) -> std::vector<std::string>;

VISION_CONTAINER_EXPORT auto BuildSteamVisionSession(const SteamVisionConfig& cfg) -> std::shared_ptr<VisionSession>;

VISION_CONTAINER_EXPORT auto BuildStubSteamVisionSession(const SteamVisionConfig& cfg) -> std::shared_ptr<VisionSession>;

VISION_CONTAINER_EXPORT auto BuildDynamicPolishing(const std::vector<std::string>& cell_names) -> std::shared_ptr<IPolishing>;

VISION_CONTAINER_EXPORT auto BuildDiskArtifactWriter(const std::string& output_dir,
                                                     int retention_days = 180) -> std::shared_ptr<IArtifactWriter>;

VISION_CONTAINER_EXPORT auto BuildVisionSessionWithDeps(const VisionSessionCfg& cfg,
                                                        std::shared_ptr<sw_zivid_camera::IZividCamera> camera,
                                                        std::shared_ptr<sw_segmentation::IWrinkleSegmenter> segmenter,
                                                        std::shared_ptr<IPolishing> polisher,
                                                        std::shared_ptr<IArtifactWriter> artifact_writer) -> std::shared_ptr<VisionSession>;

}
