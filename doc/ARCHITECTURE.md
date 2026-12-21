# plaif_vision_container Architecture

- Public Inbound Entrypoint: [request-route-server.h](../include/plaif_vision_container/request-route-server.h) (`camera/request_route` ROS 2 Action Server, cooperative cancel + 1000 ms watchdog)
- Progress Contract: [i-stage-reporter.h](../include/plaif_vision_container/interface/i-stage-reporter.h) (`stage` `1` 촬영 -> `2` 주름 검출 -> `3` 경로 계산)
- Route Schema Validator: [route-schema.h](../include/plaif_vision_container/route-schema.h) (WrinkleRouter v1 4-column phase JSON, `m`/`rad`, 4 MiB limit)
- Alarm Code Map: [alarm-code-map.h](../include/plaif_vision_container/alarm-code-map.h) (`VisionAlarmCode` `0..7` -> `26xx` control / detail keys)
- Artifact Policy: [artifact-policy.h](../include/plaif_vision_container/artifact-policy.h) (`IsSafeSeatId`, `PruneExpiredOverlayJpegs`)
- Dynamic Polishing Planner: `src/core/infra/dynamic-wrinkle-polishing.{h,cpp}` (OpenCV cluster planner + blind-spot fallback)
- Test Plans: [p0-a/plan.md](../test/p0-a/plan.md), [p1-a/plan.md](../test/p1-a/plan.md)
- Decision Log: [decisions.md](decisions.md)
- Open Items: [open-items.md](open-items.md)
- `.repos` Snippet: [pj_hyundai_steam.vision.repos](pj_hyundai_steam.vision.repos)
