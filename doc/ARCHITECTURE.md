# plaif_vision_container Architecture

- Public Inbound Entrypoint: [request-route-server.h](../include/plaif_vision_container/request-route-server.h) (`camera/request_route` ROS 2 Action Server, `CancelResponse::ACCEPT` with cooperative `RequestCancel()` and measurement-only `cancel_deadline_ms` SLA)
- Session & Alarm Contract: [vision-session.h](../include/plaif_vision_container/vision-session.h) (single-flight `enum class VisionSessionState`, `VisionAlarmCode` `0..10` mapped via `DescribeVisionAlarm` to `2611..2620`)
- Route Serialization & Validation: [waypoint-route-serializer.h](../src/core/domain/waypoint-route-serializer.h) (`WrinkleRouter v1` 4-column `phase` JSON: `leftMove`, `rightMove`, `leftSteam`, `rightSteam`, `syncWait`, Studio `m`/`rad`/`m_s` units, `4 MiB` limit, strict forbidden-field validator)
- Polishing Planner: [wrinkle-mask-polishing.h](../src/core/infra/wrinkle-mask-polishing.h) (deterministic CPU scanline/region planner per robot cell + preliminary sweep fallback + blind-spot GPU fault fallback)
- Artifact Writer: [disk-artifact-writer.h](../src/core/infra/disk-artifact-writer.h) (`libpng` `{seat_id}_raw.png` + `libjpeg` `{seat_id}_overlay.jpeg` under `plaif::logger::CurrentLogDirectory() / "pictures"`, atomic write, `seat_id` sanitization, `180`d retention pruning)
- Progress Contract: [i-stage-reporter.h](../include/plaif_vision_container/interface/i-stage-reporter.h) (`stage` `1` 촬영 -> `2` 주름 검출 -> `3` 경로 계산)
- Test Plans: [p0-a/plan.md](../test/p0-a/plan.md) (`A1`-`A9`), [p1-a/plan.md](../test/p1-a/plan.md) (`B1`-`B8`)
- Decisions: [decisions.md](decisions.md)
- Open Items: [open-items.md](open-items.md)
- `.repos` Snippet: [pj_hyundai_steam.vision.repos](pj_hyundai_steam.vision.repos)
- Logging: `vision-session-test` (`A5`), `request-route-action-test` (`A7`–`A9`), and `vision-contracts-test` (`B5`) configure `plaif::logger::Configure(...)` using an isolated temporary `PLAIF_LOG_DIR`.
