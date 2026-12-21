# plaif_vision_container

31-line vision container (`ENG-2046`) whose sole external inbound entrypoint is the ROS 2 Action Server `camera/request_route` (`plaif_steam_msgs/action/RequestRoute`) built on `plaif::vision-container-ros2` and `plaif::vision-container-core` (`sw_zivid_camera` -> `sw_segmentation` -> `IPolishing` waypoints).

## ROS 2 Action Interface (`camera/request_route`)

- **Goal (`plaif_steam_msgs/msg/SeatInfo seat`)**: Triggers a single-flight capture/segmentation/polishing run (`seat_id`, `model`, `drive_type`, `side`, `material`). Concurrent goals while busy or after a latched fault are rejected (`GoalResponse::REJECT`).
- **Cancel**: Cooperative cancel requests are accepted (`CancelResponse::ACCEPT`) with a configurable `cancel_deadline_ms` (default `1000` ms). Completing cancel within the deadline resolves `CANCELED` (`VisionAlarmCode::kCanceled`) and returns to `Idle`; missing the deadline resolves `CANCELED` once and latches `FaultLatched` fail-closed.
- **Feedback (`uint8 stage`)**: Streamed at the start of each stage before execution (`1` `capture`, `2` `segmentation`, `3` `polishing`).
- **Result (`uint8 error_code`, `plaif_steam_msgs/msg/CellRoute[] routes`)**: Returns `error_code = 0` on normal completion with one WrinkleRouter v1 top-level 4-column phase JSON entry per robot cell (`units: m/rad`, `leftMove`, `rightMove`, `leftSteam`, `rightSteam`, `syncWait`, validated <= 4 MiB).
- **Artifacts**: `DiskArtifactWriter` writes atomically (`tmp -> rename`) to `<CurrentLogDirectory()>/pictures/{seat_id}_overlay.jpeg` (180d retention auto-prune) and `{seat_id}_raw.png` (never auto-deleted), rejecting unsafe `seat_id` values.

## Docs

- [Architecture](doc/ARCHITECTURE.md)
- [Decision Log](doc/decisions.md)
- [Open Items](doc/open-items.md)
- [pj_hyundai_steam.repos Snippet](doc/pj_hyundai_steam.vision.repos)
