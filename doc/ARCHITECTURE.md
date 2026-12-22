# plaif_vision_container Architecture

- **Process Model**: Single ROS 2 `ComposableNodeContainer` process (`plaif_vision_container`, `rclcpp_components/component_container_mt`) so images never leave the process (`ENG-2025`, `ENG-2026`).
- **Composable Nodes (4 nodes, `ENG-2046` 2026-12-22)**: `plaif_vision_coordinator` (`CoordinatorComponent`: owns `IVisionController` + `shm` `frame-manager/`), `plaif_camera` (`CameraComponent`), `plaif_segmentation` (`SegmentationComponent`), `plaif_polishing` (`PolishingComponent`, tentative name). Sub-node internal contracts remain mutable (`U3`, `U5`, `U6`).
- **Directory & Isolation Policy**: ROS-free C++17 `core/<node>/` paired 1:1 with `ros2/<node>/` (`core/common/` removed; no cross-node `#include`s). Boundary interfaces and DTOs live under `core/<node>/interface/`. No `app/` directory (component plugin `.so` loaded by `component_container_mt`).
- **Company External Dependencies (`ENG-2046`, `6a1e944`, `pj_hyundai_steam@c219871`)**: Built via `pj_hyundai_steam.repos` + `colcon build` — `plaif_cuda` (`dev`), `plaif_logger` (`hyundai-wrinkle`), `plaif_steam_msgs` (`main`). (Earlier `plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing` SDK entries were dropped.)
- **External ROS 2 Interface**: `camera/request_route` Action Server (`plaif_steam_msgs/action/RequestRoute`, `ENG-2031`).
- **Launch Configuration**: [plaif_vision_container.launch.py](../launch/plaif_vision_container.launch.py)
- **Vision Container Decisions (All — Incremental)**: [decisions.md](decisions.md)
- **31-Line Team Decisions (Other Members)**: [team-decisions.md](team-decisions.md)
- **Open Items**: [open-items.md](open-items.md)
