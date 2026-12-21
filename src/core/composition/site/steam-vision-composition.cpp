#include <plaif_logger/logger.h>
#include <plaif_vision_container/steam-vision-composition.h>
#include <sw_segmentation/wrinkle-segmenter-factory.h>
#include <sw_zivid_camera/zivid-camera-factory.h>

#include <utility>

#include "infra/disk-artifact-writer.h"
#include "infra/dynamic-wrinkle-polishing.h"
#include "infra/logging-stub-artifact-writer.h"
#include "infra/logging-stub-polishing.h"
#include "infra/steam-config-loader.h"

namespace plaif_vision_container {

auto LoadRobotCellsFromConfigDir(const std::string& config_dir,
                                 const std::vector<std::string>& fallback_cells) -> std::vector<std::string> {
  return ReadRobotCellNames(config_dir, fallback_cells);
}

auto BuildDynamicPolishing(const std::vector<std::string>& cell_names) -> std::shared_ptr<IPolishing> { return std::make_shared<DynamicWrinklePolishing>(cell_names); }

auto BuildDiskArtifactWriter(const std::string& output_dir,
                             int retention_days) -> std::shared_ptr<IArtifactWriter> {
  return std::make_shared<DiskArtifactWriter>(output_dir, retention_days);
}

auto BuildSteamVisionSession(const SteamVisionConfig& cfg) -> std::shared_ptr<VisionSession> {
  if (cfg.use_logging_stubs) {
    return BuildStubSteamVisionSession(cfg);
  }
  const auto cells = ReadRobotCellNames(cfg.config_dir, cfg.cell_names);
  VisionSessionCfg session_cfg = cfg.session;
  session_cfg.cell_names = cells;
  auto camera = sw_zivid_camera::CreateZividCamera(cfg.camera);
  sw_segmentation::SegPipelineModelCfg model_cfg{};
  model_cfg.runtime_root = cfg.model_runtime_root;
  model_cfg.model_family = cfg.model_family;
  model_cfg.model_task = cfg.model_task;
  model_cfg.model_bundle = cfg.model_bundle;
  auto segmenter = sw_segmentation::CreateWrinkleSegmenter(model_cfg);
  auto polisher = BuildDynamicPolishing(cells);
  auto writer = BuildDiskArtifactWriter(cfg.artifact_dir);
  return BuildVisionSessionWithDeps(session_cfg, std::move(camera), std::move(segmenter), std::move(polisher), std::move(writer));
}

auto BuildStubSteamVisionSession(const SteamVisionConfig& cfg) -> std::shared_ptr<VisionSession> {
  const auto cells = ReadRobotCellNames(cfg.config_dir, cfg.cell_names);
  VisionSessionCfg session_cfg = cfg.session;
  session_cfg.cell_names = cells;
  sw_zivid_camera::ZividCameraCfg cam_cfg = cfg.camera;
  cam_cfg.expected_width = session_cfg.frame_width;
  cam_cfg.expected_height = session_cfg.frame_height;
  if (cam_cfg.default_settings_yml.empty()) {
    cam_cfg.default_settings_yml = session_cfg.settings_yml_path;
  }

  auto camera = sw_zivid_camera::CreateLoggingStubZividCamera(cam_cfg);
  const auto cam_err = camera->Connect();
  if (cam_err != sw_zivid_camera::ZividCamErr::kOk) {
    LogError("stub vision camera connect failed err={}", static_cast<int>(cam_err));
  }

  auto segmenter = sw_segmentation::CreateLoggingStubWrinkleSegmenter();
  const auto seg_st = segmenter->Initialize();
  if (seg_st.err != sw_segmentation::SegErr::kOk) {
    LogError("stub vision segmenter initialize failed err={} detail={}", static_cast<int>(seg_st.err), seg_st.detail);
  }

  auto polisher = std::make_shared<LoggingStubPolishing>(cells);
  auto writer = std::make_shared<LoggingStubArtifactWriter>(cfg.artifact_dir);
  LogInfo("built logging-stub vision session frame={}x{} robot_cells={}", session_cfg.frame_width, session_cfg.frame_height, cells.size());
  return BuildVisionSessionWithDeps(session_cfg, std::move(camera), std::move(segmenter), std::move(polisher), std::move(writer));
}

auto BuildVisionSessionWithDeps(const VisionSessionCfg& cfg,
                                std::shared_ptr<sw_zivid_camera::IZividCamera> camera,
                                std::shared_ptr<sw_segmentation::IWrinkleSegmenter> segmenter,
                                std::shared_ptr<IPolishing> polisher,
                                std::shared_ptr<IArtifactWriter> artifact_writer) -> std::shared_ptr<VisionSession> {
  return std::make_shared<VisionSession>(cfg, std::move(camera), std::move(segmenter), std::move(polisher), std::move(artifact_writer));
}

}
