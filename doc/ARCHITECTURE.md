# plaif_vision_container Architecture

- Process Model: Single ROS 2 `ComposableNodeContainer` process (`plaif_vision_container`, `rclcpp_components/component_container_mt`) so images never leave the process (`ENG-2025`, `ENG-2026`).
- Composable Nodes: `plaif_camera`, `plaif_segmentation`, `plaif_polishing` (internal node-to-node interfaces TBD).
- Linked Dependencies (Option A, built via `pj_hyundai_steam.repos` + `colcon build`): `plaif_cuda`, `plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing`, `plaif_logger`, `plaif_steam_msgs`.
- External ROS 2 Interface: `camera/request_route` Action Server (`plaif_steam_msgs/action/RequestRoute`, `ENG-2031`).
- Launch Skeleton: [plaif_vision_container.launch.py](../launch/plaif_vision_container.launch.py)
- Principles & Build Policy: [decisions.md](decisions.md)
- Open Items: [open-items.md](open-items.md)
