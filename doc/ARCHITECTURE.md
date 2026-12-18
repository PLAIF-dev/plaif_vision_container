# plaif_vision_container Architecture

- Public Inbound Entrypoint: [request-route-server.h](../include/plaif_vision_container/request-route-server.h) (`camera/request_route` ROS 2 Action Server)
- Progress Contract: [i-stage-reporter.h](../include/plaif_vision_container/interface/i-stage-reporter.h) (`stage` `1` 촬영 -> `2` 주름 검출 -> `3` 경로 계산)
- P0-A Test Plan: [plan.md](../test/p0-a/plan.md)
- Open Items: [open-items.md](open-items.md)
- `.repos` Snippet: [pj_hyundai_steam.vision.repos](pj_hyundai_steam.vision.repos)
- Logging: `vision-session-test` (`A5`) and `request-route-action-test` (`A7`–`A9`) configure `plaif::logger::Configure(...)` using an isolated temporary `PLAIF_LOG_DIR`.
