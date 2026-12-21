# plaif_vision_container

31-line vision container (`ENG-2046`) whose sole external inbound entrypoint is the ROS 2 Action Server `camera/request_route` (`plaif_steam_msgs/action/RequestRoute`) built on `plaif::vision-container-ros2` and `plaif::vision-container-core` (`sw_zivid_camera` -> `sw_segmentation` -> `WrinkleMaskPolishing` / `IPolishing` -> `WrinkleRouter v1` `phase` JSON + `libpng`/`libjpeg` artifacts).

## ROS 2 Action Interface (`camera/request_route`)

- **Goal (`plaif_steam_msgs/msg/SeatInfo seat`)**: Triggers a single-flight capture/segmentation/polishing run (`seat_id`, `model`, `drive_type`, `side`, `material`). Concurrent goals while busy or after a latched GPU fault are rejected (`GoalResponse::REJECT`).
- **Cancel (`CancelResponse::ACCEPT`)**: Cooperatively signals `VisionSession::RequestCancel()` across stages with configurable `cancel_deadline_ms` (default `5000` ms, cooperative measurement-only SLA — blocking SDK calls cannot be forcibly aborted without restart; `n2-d19`) and finishes `CANCELED` with `VisionAlarmCode::kCancelled` (`7`), unless a GPU fault occurred (fault latch always takes priority) or normal completion already finished.
- **Feedback (`uint8 stage`)**: Streamed at the start of each stage before execution:
  - `1` (`capture` / `촬영`): Zivid 2D/3D frame capture
  - `2` (`segmentation` / `주름 검출`): Wrinkle mask segmentation (`sw_segmentation`)
  - `3` (`polishing` / `경로 계산`): Waypoint & per-cell `WrinkleRouter v1` route computation (`IPolishing`, including blind-spot fallback on GPU fault)
- **Result (`uint8 error_code`, `plaif_steam_msgs/msg/CellRoute[] routes`)**: Returns `error_code = 0` on normal completion with one `CellRoute` per robot cell containing validated 4-column (`leftMove`, `rightMove`, `leftSteam`, `rightSteam`) `phase` JSON in Studio native `m`/`rad`/`m_s` units (max `4 MiB`). Empty-waypoint cells carry valid empty-blocks 4-column `phase` JSON (`ENG-2031`).
- **Artifacts**: Writes `{seat_id}_raw.png` and `{seat_id}_overlay.jpeg` under `plaif::logger::CurrentLogDirectory() / "pictures"` (or `artifact_dir`) with `seat_id` sanitization, atomic temp-rename, and `180`-day retention pruning (`ENG-2172`).

## Docs

- [Architecture](doc/ARCHITECTURE.md)
- [Decisions](doc/decisions.md)
- [Open Items](doc/open-items.md)
- [pj_hyundai_steam.repos Snippet](doc/pj_hyundai_steam.vision.repos)
