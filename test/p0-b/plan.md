# P0-B Test Plan (`VisionControllerV1` Behavior — TDD 대기)

`VisionControllerV1` 구현(`node/coordinator/core/vision-controller/vision-controller-v1.cpp`) 착수 시 TDD Red→Green으로 전환할 행위 명세표다.
현재 `.cpp` 구현 전이므로 전체 항목 상태는 `차단`이며, 테스트 파일은 `VisionControllerV1` 구현 착수 시 1슬라이스씩 작성한다.

- **로거 초기화 명시 (§19)**: 작성 예정 `vision-controller-v1-test`는 로거 미초기화(순수 `coordinator-core` 단위 테스트, `PLAIF_VISION_BUILD_ROS2=OFF` 단독 실행 가능).
- **미결 제외**: Stage 1(Capture)/Stage 2(Segmentation) 실패 시 즉시 종료 vs 측면 티칭 경로 폴백(`RequestPolishing` 호출) 여부는 `U3` 미결이므로 본 표에 넣지 않고 확정 후 행을 추가한다.

| ID | 테스트 | Given/When/Then | 레벨 (U/I/H) | 근거 | 상태 (가능/차단) |
| --- | --- | --- | --- | --- | --- |
| B1 | `VisionControllerV1Test, AcceptsFirstGoalAndRejectsConcurrentGoal` | Given 초기화된 `VisionControllerV1`에 `goal_id = 1`이 진행 중 / When `TryAcceptGoal(2, seat)` 호출 / Then 첫 번째는 `true`, 처리 중 두 번째는 `false`를 반환한다 | U | `RequestRoute.action:2,22`, `ENG-2031` (`2602`) | 차단 |
| B2 | `VisionControllerV1Test, RunsThreeStagesInOrderAndReturnsCellRoutes` | Given 성공 응답하는 3개 Fake 클라이언트 / When `TryAcceptGoal(1, seat)` 후 `StartGoal` 호출 및 응답 순차 전달 / Then `Stage` 피드백 `1(kCapture) -> 2(kSegmentation) -> 3(kPolishing)` 순서로 각 1회 발행되고, `seat_id`가 3단계 모두 전달되며, `on_complete`가 `kSucceeded`·`err_code == 0`·`"robot_1"`/`"robot_2"` `routes`를 수신한다 | U | `RequestRoute.action:8,23-24`, `ENG-2031`, `ENG-2046` | 차단 |
| B3 | `VisionControllerV1Test, PreservesPartialRoutesWhenPolishingReturnsNonZeroErrorCode` | Given `PolishingResponse{err_code=7, routes=[robot_1, robot_2]}`를 반환하는 Fake / When 3단계 완료 / Then `on_complete`가 `ActionResult::kSucceeded`, `err_code == 7`, 그리고 2개 `routes`를 모두 유지해 반환한다 | U | `RequestRoute.action:6,25-26`, `camera_cell.cpp:152-174`, `ENG-2173`, `decisions.md:76-77` | 차단 |
| B4 | `VisionControllerV1Test, StopsAtStageBoundaryAndReportsCanceledOnCancelGoal` | Given `RequestCapture` 응답 대기 중 `CancelGoal(1)` 호출(`return true`) / When 지연된 `CaptureResponse` 도착 / Then `RequestSegmentation`과 `RequestPolishing`은 호출되지 않고 `on_complete`가 `ActionResult::kCanceled`로 종료한다 | U | `RequestRoute.action:28-29`, `ENG-2031`, 비동기 Req/Resp 결정 | 차단 |
| B5 | `VisionControllerV1Test, RejectsUnknownOrCompletedGoalCancelWithNoStateChange` | Given 유휴 상태 또는 이미 완료된 `goal_id = 1` / When `CancelGoal(1)` 또는 `CancelGoal(999)` 호출 / Then `false`를 반환하고 상태 변화 없음 | U | `RequestRoute.action:29`, `ENG-2046` | 차단 |
| B6 | `VisionControllerV1Test, AcceptsNextGoalAfterPreviousGoalCompletes` | Given `goal_id = 1`이 완료(`on_complete` 호출 완료) / When `TryAcceptGoal(2, next_seat)` 호출 / Then `true`를 반환한다 | U | `RequestRoute.action:22`, `ENG-2031` | 차단 |
