# plaif_vision_container

31-line vision container (`ENG-2046`) whose sole external inbound entrypoint is the ROS 2 Action Server `camera/request_route` (`plaif_steam_msgs/action/RequestRoute`) built on `plaif::vision-container-ros2` and `plaif::vision-container-core` (`sw_zivid_camera` -> `sw_segmentation` -> `IPolishing` waypoints).

## ROS 2 Action Interface (`camera/request_route`)

- **Goal (`plaif_steam_msgs/msg/SeatInfo seat`)**: Triggers a single-flight capture/segmentation/polishing run (`seat_id`, `model`, `drive_type`, `side`, `material`). Concurrent goals while busy or after a latched GPU fault are rejected (`GoalResponse::REJECT`); cancel requests are rejected (`CancelResponse::REJECT`).
- **Feedback (`uint8 stage`)**: Streamed at the start of each stage before the stage executes:
  - `1` (`capture` / `촬영`): Zivid 2D/3D frame capture
  - `2` (`segmentation` / `주름 검출`): Wrinkle mask segmentation (`sw_segmentation`)
  - `3` (`polishing` / `경로 계산`): Waypoint & per-cell route computation (`IPolishing`, including blind-spot fallback on GPU fault)
- **Result (`uint8 error_code`, `plaif_steam_msgs/msg/CellRoute[] routes`)**: Returns `error_code = 0` on normal completion with serialized per-cell `route_json` (omitting cells with empty waypoints).

## Docs

- [Architecture](doc/ARCHITECTURE.md)
- [Open Items](doc/open-items.md)
- [pj_hyundai_steam.repos Snippet](doc/pj_hyundai_steam.vision.repos)
