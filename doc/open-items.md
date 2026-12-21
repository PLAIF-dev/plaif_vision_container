# Open Items

- `U1` (Mapped in code, pending YAML registration with Younghoon): Keep `RequestRoute.action` `uint8` `error_code` (`0`..`7`, adding `kCanceled = 7`) and map via `alarm-code-map.{h,cpp}` (`n1-d01.u1_alarm_mapping`, `n1-d03.u1_proposed_yaml_codes`) without modifying `plaif_steam_msgs`:
  - `kOk (0)` -> `0` (`ok`)
  - `kBusyRejected (1)` -> `2602` (`vision_rejected`, existing in `alarm_codes.yaml`)
  - `kCaptureFailed (2)` -> `2604` (`vision_error`, proposed detail `2611` `vision_capture_failed`)
  - `kSegmentationFailed (3)` -> `2604` (`vision_error`, proposed detail `2612` `vision_segmentation_failed`)
  - `kGpuFaultFallback (4)` -> `2604` (`vision_error`, proposed detail `2613` `vision_gpu_fault_fallback`)
  - `kPolishingFailed (5)` -> `2604` (`vision_error`, proposed detail `2614` `vision_polishing_failed`)
  - `kArtifactWriteFailed (6)` -> `2604` (`vision_error`, proposed detail `2615` `vision_artifact_write_failed`)
  - `kCanceled (7)` -> `2603` (`vision_timeout`, existing in `alarm_codes.yaml`)
  - Note: Vision subrange `600-699` / `2600-2699` detail codes (`2611-2615`) await Younghoon's addition to `pj_hyundai_steam/config/common/alarm_codes.yaml`.
- `U2` (Implemented, confirm `gui_adapter` consumer path per `ENG-2172`): `DiskArtifactWriter` writes atomically (`tmp -> rename`) to `<CurrentLogDirectory()>/pictures/{seat_id}_overlay.jpeg` (180d retention auto-pruned on first write / date change) and `{seat_id}_raw.png` (never auto-deleted), rejecting unsafe/traversal `seat_id` (`n1-d01.u2_artifact_format`, `n1-d02.overlay_extension`, `n1-d03.u2_retention_trigger`).
- `U3` (Implemented, confirm with product team `ENG-2179` / `ENG-2072`): `WaypointRouteSerializer` emits `nlohmann::ordered_json` WrinkleRouter v1 top-level 4-column phase JSON (`schema_version`, `seat_id`, `cell`, `mode`, `units: {"linear":"m","angular":"rad"}`, `leftMove`, `rightMove`, `leftSteam`, `rightSteam` with `syncWait`), enforces `4 MiB` max payload and schema validation via `ValidateWrinkleRouteJson`, and emits one entry per robot cell (`n1-d01.route_json_schema`, `n1-d01.empty_cell_policy`, `n1-d02.json_schema_structure`).
- `U4` (Implemented baseline planner behind `IPolishing`, replaceable by `12/28` `SimpleFlow` per `ENG-2451`): `DynamicWrinklePolishing` extracts local wrinkle clusters via OpenCV connected components, partitions across robot cells and L/R arms with steam on/off strokes, and falls back to blind-spot coverage on empty mask or GPU fault (`n1-d01.u4_polishing_planner`, `n1-d03.u4_empty_mask_behavior`).
