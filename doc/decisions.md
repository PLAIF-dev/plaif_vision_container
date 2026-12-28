# plaif_vision_container 사내 결정 정리 (증분 기준본)

`plaif_vision_container` 및 31라인 비전 파이프라인에 직접 영향을 주는 **사내 확정·합의 결정 전부**(조영훈·팀원 결정 + 이창준 본인 확정 결정 포함)를 원문 근거·결정 주체·상태와 함께 기록한다.
비전 컨테이너 외 31라인 분배기·PLC·Safety·HW 전반의 팀(타인) 결정은 [team-decisions.md](team-decisions.md), 미결 항목은 [open-items.md](open-items.md)를 참조한다.

## 증분 동기화 기준 (Sync Baseline)

- **최종 동기화 시각**: `2026-12-22 17:25 KST`
- **보안 규칙**: 내부 IP, 토큰, 시크릿, 연락처는 생략하고 `pj_hyundai_steam/config/network/*.yaml` 참조로 표기한다.
- **검증 소스 기준선**:
  - **Notion**: `[현대차 주름/31]` 허브 및 하위 문서(`분배기 소프트웨어 구성도`, `분배기 내부 인터페이스`, `알람 코드 리스트`, `제품, 분배기 간 인터페이스`, `네트워크 인터페이스`, `4. 주름 검출과 모델`, `3. MAN GUI 화면`), 회의록(`[261207]`, `[261214]`, `[261215]`, `26.12.21 주간회의`), 데일리 스크럼(`12/11`~`12/22`)
  - **Slack**: `#_pj_현대차_주름`, `#_pj_현대자동차_ai_스팀_31라인`, `#team_system`, `#_team_software_linux`, `#_scrum_양팔로봇_제품화` (`<= 2026-12-22 17:25 KST`)
  - **Jira (`ENG`)**: `ENG-2024`~`2027`, `ENG-2031`, `ENG-2033`, `ENG-2044`~`2046`, `ENG-2072`, `ENG-2074`, `ENG-2148`~`2149`, `ENG-2152`~`2154`, `ENG-2158`, `ENG-2169`~`2173`, `ENG-2430`, `ENG-2451`, `ENG-2456`, `ENG-2469`, `ENG-2496`, `ENG-2529`~`2534`, `ENG-2555`, `ENG-2560`, `ENG-2565`, `ENG-2572`, `ENG-2575`, `ENG-2583`
  - **GitHub (`PLAIF-dev`)**: `pj_hyundai_steam` (`main@666f706`, `feat/vision_container@c219871`), `plaif_vision_container` (`dev@9fbfbd3`), `plaif_steam_msgs` (`main@8ca3aeb`), `plaif_steam_core` (`main@808309d`), `plaif_steam_bringup` (`line_31@8ebfada`), `plaif_cuda` (`dev@a1b8ecf`), `sw_plaif_studio_be` (`develop` PR #293), `pj_wrinkle_demo` (`main@bf2ff6a`), `man_gui` (`main@1bbd552`)
  - **Gmail**: `cjlee@plaif.com` (`2026-11-01`~`12-22`) — 비전 컨테이너 고유 결정 없음(스팀 솔밸브 벤더 회신만 확인)

---

## 1. 프로젝트 범위 · 미들웨어 · R&R · 마일스톤

| 항목 | 결정 내용 | 결정 주체 / 상태 | 원문 근거 |
| --- | --- | --- | --- |
| 표준화 경계 | **카메라셀은 커스텀(표준화 X)**, 로봇셀 2대는 플라잎 표준 제품 적용(표준화 O; 표준 제품은 이미지 `moru`, 메시지 ROS). | 이주성 (`12/09`), 12/1 회의 / **확정** | Slack `#_pj_현대차_주름` (`12/09`), Notion `개발 전 검토사항` |
| 미들웨어 · OS · DDS | 분배기·비전은 **Ubuntu 24.04**, **ROS 2 Jazzy**, **Fast DDS 2.14.7-rc**, **`rmw_fastrtps >= 8.4.5`** 확정(`moru` 보류; `12/22` 컨트롤 매니저-ROS 혼선도 ROS 기준으로 통일). 분배기 SW·통합 GUI·툴은 공용 **Fast DDS machine-ID XML**을 공유한다. | 이주성·오소진·조영훈 (`12/08`~`12/22`) / **확정** | Slack `#_pj_현대차_주름` (`12/09`, `12/10`), `ENG-2152`, `ENG-2153`, Notion `네트워크 인터페이스`, `12/22 데일리 스크럼` |
| 라인 일반화 | 로봇 1대(32라인)·2대(31라인) 모두 동일 SW + 설정으로 대응한다. 로봇셀 수·구성은 하드코딩하지 않고 `config/common/cells.yaml`에서 읽는다. *(주의: `12/22` 4스테이션 3안 `R2-R1-B-Cam` 사내 확정·현대 검토 대기 → `cells.yaml` 변동 가능성 주시, `U11`)* | 조영훈, 12/1 회의 / **확정** | `ENG-2025`, `ENG-2152`, `pj_hyundai_steam` `config/common/cells.yaml`, Slack `#_pj_현대자동차_ai_스팀_31라인` (`12/22`) |
| 비전 에픽 정리 | 구 비전 에픽 `ENG-2149`는 취소하고 분배기(`ENG-2025`)·경로/모델(`ENG-2446`)로 통합 관리한다. | 조영훈 (`12/15`) / **확정** | `ENG-2149` (취소), `ENG-2025`, `ENG-2446` |
| R&R · 마일스톤 | 주름 모델 학습·보정 = **헌낭**(`12/27` 목표), 동적 경로 로직/Python 검증 = **최승준**(`12/27` 목표, `pj_wrinkle_demo`), C++ 포팅·컨테이너 실행/래퍼·경로 로직 = **이창준**(`ENG-2451` `12/28~01/08`, 컨테이너 완료 `01/08`), 통합 GUI = **황교식·최승준**(`01/08~10`). 통합 테스트 **`2027-01-11`**, 경로+I/O 혼합 테스트 `01/15+`(`ENG-2456`), 설 연휴 설치 목표(`2027-02-06~`). | 팀 공통 (`12/15`~`12/22`) / **확정** | `[261215] 회의록`, `12/21`·`12/22 데일리 스크럼`, `26.12.21 주간회의`, `ENG-2451`, `ENG-2456`, `ENG-2496` |

---

## 2. 컨테이너 · 프로세스 · 노드 · 디렉터리 아키텍처

- **단일 프로세스 원칙** (`조영훈` 확정 + `이창준` 진입점 확정 — `ENG-2025`, `ENG-2026`, `ENG-2046`, Notion `분배기 소프트웨어 구성도`):
  - 단일 프로세스 실행파일(`vision_container_node`, `app/main.cpp` 수동 컴포지션, `MultiThreadedExecutor` + `use_intra_process_comms(true)`)에 비전 노드 4개를 올려 **이미지 데이터가 프로세스 밖으로 나가지 않게** 구성하고, `main`에서 `plaif::logger::Configure("vision")` 및 버전·`PLAIF_STEAM_CONFIG_DIR` 기동 로그를 프로세스당 1회 출력한다.
- **패키지·레포 단위** (`조영훈` 위임 → `이창준` 확정 — `ENG-2025`, `ENG-2152`, `ENG-2046` `2026-12-22`):
  - `1 pkg = 1 repo` 원칙을 따르되 `1 node = 1 pkg`는 아니다(`plaif_steam_core` 1패키지에 3노드).
  - 영훈님 초기 표(`12/08~09`)는 `plaif_camera`·`plaif_segmentation`·`plaif_polishing` 3개 패키지로 적었으나 `ENG-2152`(`12/10`)에서 비전 쪽 구성을 담당자 재량에 위임했다. 이에 따라 `ENG-2046`(`12/22`)에서 **단일 레포·1패키지(`plaif_vision_container`)**로 확정하고 `pj_hyundai_steam` `feat/vision_container`(`2c5143d`)에 등록했다(`U6`: `polishing` 최종 명칭만 미결).
- **내부 ComposableNode 4종 구성** (`이창준` 확정 · 팀 문서 반영 대기 — `ENG-2046` `2026-12-22`, `12/22 데일리 스크럼`, `plaif_vision_container@9fbfbd3`):
  - `camera_node`(촬영), `segmentation_node`(주름 검출), `polishing_node`(가칭, 로봇셀별 경로 계산)에 최상위 제어 노드 **`coordinator_node`**를 둔 **4 ComposableNode** 구조로 확정했다(영훈님 `*_node` 네이밍 규칙 및 `node/<노드명>/` 폴더 1:1 통일).
  - `coordinator`는 `controller`(`IVisionController` / `VisionControllerV1`)와 프로세스 내부 **`shm` 데이터 교환 매니저(`frame-manager/`)**를 소유한다.
  - `12/22 데일리 스크럼` 기준 컨테이너·기본 I/O·외부 오류 코드 전달·내부 주요 동작 구조는 확정됐으며, **카메라·추론·폴리싱 간 세부 하위 규약은 추후 변경 가능**하다(`U3`, `U5`; Notion `분배기 소프트웨어 구성도`는 아직 3노드 표기).
- **로직·통신 분리 및 `node/<노드명>/` 1:1 격리** (`조영훈` 원칙 + `이창준` 상세 확정 — `ENG-2152`, `ENG-2046` `2026-12-22 17:17`·`21:16`, Notion `분배기 내부 인터페이스`):
  - 노드별 `node/<노드명>/`(`camera/`, `coordinator/`, `polishing/`, `segmentation/`) 아래에 ROS 비의존 C++17 로직(`core/`)과 ROS 2 통신 층(`ros2/`)을 분리한다(`moru` 전환 시 통신 층만 교체 가능).
  - `core/common/`을 제거한 상태에서 노드별 `core/`와 `ros2/`를 1:1로 대응시키고, 노드 내부 include 루트(`node/<노드명>/core`, `node/<노드명>/ros2`)만 열어 다른 노드 간 소스 공유와 `#include`를 CMake 수준에서 차단한다.
  - `ros2/`와 `core/`가 주고받는 인터페이스·DTO는 각 노드의 `node/<노드명>/core/interface/`에 정의한다(`IVisionEndpoint`, `IVisionController`, `ICameraClient`, `ISegmentationClient`, `IPolishingClient`). 내부 클라이언트 3종은 Action 전용 요소(`Feedback`/`Cancel`/`ActionCompletion`)를 두지 않고 비동기 콜백 Req/Resp(`RequestCapture`/`RequestSegmentation`/`RequestPolishing`, `ClientResponse<*Response>`)로 통일하며, `CaptureRequest`/`SegmentationRequest`에도 `seat_id`를 전달하고 `PolishingResponse`에 `routes`를 포함한다.
  - `core/`에는 패키지 이름 및 `PLAIF_STEAM_CONFIG_DIR` 매크로를 넣지 않으며 ROS 없이 단독 빌드·단위 테스트할 수 있어야 한다.
  - `ros2/`는 판단 로직 없이 ROS 2 노드 래퍼·엔드포인트·메시지 변환만 담당하고, 프로세스 진입점(`app/main.cpp`)이 로거 초기화·기동 로그·4노드 수동 등록 및 역순 소멸을 담당한다.
- **노드 조립 · 소유권 · 스레드 · 수명 규약** (`이창준` `ENG-2046` `2026-12-22`):
  - `VisionEndpointRos2`가 `IVisionController`를 소유하며, 소멸은 로직 먼저·통신 link 나중 순서를 따른다 *(참고: 영훈님 `ENG-2169`의 `link` 비의존 형제 소유 패턴과는 의도적 차이 유지)*.
  - `IVisionController`는 비차단 원자적 호출(`TryAcceptGoal`, `StartGoal`, `CancelGoal`)을 사용하며 `ActionResult`는 `kSucceeded`/`kCanceled`만 허용해 실패 시 `succeed` + 비-0 `error_code` 계약을 타입 수준에서 강제한다.
  - 콜백 그룹은 `Reentrant` 1개를 쓰고, 콜백은 값을 넘기고 바로 `return`한다(콜백 내 응답 대기 금지). ROS timer와 `lifecycle node`는 사용하지 않는다(장애 시 컨테이너 respawn). 명령 중복 수신 시 상태 변화 없음.

### `VisionEndpointRos2` 결정표 (`2026-12-27`~`12-28`, `이창준`)

| 항목 | 결정 | 근거 | 상태 |
| --- | --- | --- | --- |
| 생성자 · `CallbackGroup` · 소유권 | `VisionEndpointRos2(rclcpp::Node&, std::string, std::unique_ptr<IVisionController>)` — 영훈님 `plaif_steam_core` (`RemoteLinkRos2`) 패턴을 직적용해 현 3인자 생성자를 유지하고, 생성자에서 직접 `node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)`를 생성해 Action Server에 연결한다(`struct Impl` pImpl로 `rclcpp_action`·`plaif_steam_msgs`를 `PRIVATE_DEPS`에 캡슐화, `IVisionController` 단일 소유 `unique_ptr` 유지 — 표준 §14 예외). *(기존 `2026-12-27` 외부 `cb_group` 4인자 주입 결정 대체)* | [vision-endpoint-ros2.h](../node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.h), [vision-endpoint-ros2.cpp](../node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.cpp), `plaif_steam_core/ros2/remote_link_ros2.cpp:12-13`, `2026-12-28` 창준 확정 | 확정 |
| Action · DTO 매핑 · 에러코드(`U1`) | `"camera/request_route"` (`plaif_steam_msgs/action/RequestRoute`)에서 `SeatInfo` 5필드·`Stage(1/2/3)`·`RouteResult(err_code → error_code, routes)`를 그대로 변환·전달한다. 에러코드 상수는 `U1` 미확정이므로 정의·하드코딩하지 않는다. | `ENG-2031`, `RequestRoute.action`, [open-items.md](open-items.md) `U1`, `2026-12-27` 창준 요청 | 확정 (에러코드 목록 `U1` 미결) |
| 구현 경계 · 완료 계약 · 제약 | `VisionEndpointRos2`는 `IVisionController` 호출(`Initialize`/`Deinitialize`/`TryAcceptGoal`/`StartGoal`/`CancelGoal`)까지만 담당한다. `kSucceeded` → `succeed(res)`(`err_code != 0`이어도 `routes` 유지), `kCanceled` → `canceled(res)`, `abort()` 미사용. ROS timer·lifecycle node·`try`/`catch`·`.get()`·`plaif_logger` 미사용. | [vision-controller.h](../node/coordinator/core/interface/vision-controller.h), [vision-endpoint.h](../node/coordinator/core/interface/vision-endpoint.h), `2026-12-27` 창준 요청 | 확정 |
| `Start()` / `Stop()` · 소멸 순서 | Action Server(`"camera/request_route"`)는 영훈님 `RemoteLinkRos2` 패턴과 동일하게 생성자에서 즉시 생성한다. 1차 스켈레톤 단계에서는 콜백 3개를 최소 플레이스홀더(`REJECT`/빈 람다)로 두고 `Start()`/`Stop()`/`~VisionEndpointRos2()` 본문은 비워 두며, 이후 단계에서 `Stop()`/소멸자 정리(`ctrl_` 먼저 · `impl_` 나중)를 채운다. *(기존 `2026-12-27` `Start()` 지연 생성 결정 대체)* | `ENG-2046`, `plaif_steam_core/ros2/remote_link_ros2.cpp:12-13`, `2026-12-28` 창준 확정 | 확정 |
| 내부 동기화 · 취소 경합 구현 방식 | 뮤텍스·RAII 가드·대기 루프 기반 1차 구현은 복잡도로 롤백했으며, 더 단순한 내부 구조로 재설계한다. 재설계 시 고려할 ROS 2 Jazzy 제약: ① `rclcpp_action::Server`는 `handle_cancel_`이 `ACCEPT`를 `return`한 뒤에 `goal_handle->_cancel_goal()`을 호출하므로 `is_canceling()` 전 `canceled()` 호출 시 `RCLError` 발생, ② `Stop()` 시 `action_server` 리셋 전에 `ServerGoalHandle`이 해제돼야 클라이언트로 `CANCELED` 결과가 전달됨. | `rclcpp_action` Jazzy `server.hpp`·`server_goal_handle.hpp`, `2026-12-28` 창준 롤백 | 미결 (재설계 대기) |

---

## 3. 외부 ROS 2 인터페이스 (`camera/request_route`) · 알람 · GPU 장애 복구

원문: `ENG-2031`, `ENG-2170`, `ENG-2173`, `plaif_steam_msgs@8ca3aeb` (`action/RequestRoute.action`, `msg/CellRoute.msg`, `msg/SeatInfo.msg`), `plaif_steam_core@808309d`, `pj_hyundai_steam` `config/common/{alarm_codes,seat_spec_codes}.yaml`, `config/params/core_control.yaml`, `12/17 데일리 스크럼`.

- **Action**: `camera/request_route` (`plaif_steam_msgs/action/RequestRoute`) — Client = `control_node` (`CameraCell`), Server = `plaif_vision_container`.
- **메시지 구조**:
  - **Goal**: `SeatInfo seat` (`string seat_id`, `uint8 model`, `uint8 drive_type`, `uint8 side`, `uint8 material`) — 번호 매핑은 공용 `config/common/seat_spec_codes.yaml` 기준(기존 번호 변경 금지, 추가만 허용).
  - **Feedback**: `uint8 stage` (`1` 촬영 / `2` 주름 검출 / `3` 경로 계산) — 각 단계를 시작할 때 1회 발행(분배기 구간별 tact 로깅용).
  - **Result**: `uint8 error_code` (`0` 정상, 비-0은 컨테이너 정의; C++ 내부 DTO에서는 `err_code`로 매핑), `CellRoute[] routes` (`string cell` = `cells.yaml` 이름 `robot_1`/`robot_2`, `string route_json`).
- **동작 계약 (`조영훈` 확정, `plaif_steam_core@808309d` 코드 검증 완료)**:
  1. `goal` 수신 시 즉시 수락 여부를 응답하며, **처리 중에 온 `goal`은 거절**한다(`2602`).
  2. `routes`에는 **로봇셀마다 하나씩** 넣는다(`robot_1`, `robot_2`). 왼팔·오른팔 작업영역 분할은 컨테이너 내부 책임.
  3. **실패(`error_code != 0`)해도 생성된 경로**(예: 측면 티칭 경로)가 있으면 `routes`에 싣는다. 분배기는 `2604` NG를 기록하되 해당 경로를 보관해 로봇셀에 전달한다.
  4. **실패는 `succeed` + 비-0 `error_code`**로 끝낸다. `plaif_steam_core`가 `SUCCEEDED`와 `ABORTED`를 모두 `OnRouteResult`로 전달하므로 `abort` 사용 시에도 반드시 비-0 `error_code`를 채워야 한다(`0`이면 `2605` 발생; 컨테이너 `ActionResult`는 `kSucceeded`/`kCanceled`만 허용해 오판을 원천 차단).
  5. **`cancel` 요청을 수락**하고 작업을 중단해 `canceled`로 종료한다(이미 완료된 뒤라면 결과 반환 허용). `CameraCell`은 `vision.result_timeout_ms`(기본 `60000 ms`, `params/core_control.yaml` 런타임 리로드·다음 시트 적용) 초과 시 `async_cancel_goal`을 호출하며(`2603`), `canceled` 또는 `result` 응답이 와야 `DONE`으로 전이한다(무응답 별도 처리 없음).
  6. `error_code == 0`인데 일부 로봇셀 경로만 빠진 경우 카메라셀에서는 알람을 올리지 않고 해당 시트가 그 로봇셀에 도착했을 때 `2802`를 올린다.
  7. `RUNNING` 중 바이패스(`seat_left`)가 발생해도 완료된 경로가 있으면 분배기가 보관해 로봇셀에서 사용한다.
  8. 경로(`route_json`)는 파일로 저장하지 않고 Action result로만 전달하며, overlay 이미지는 result에 싣지 않고 **파일 쓰기 완료 후** Action 완료를 알린다.
- **분배기 알람 매핑 (`config/common/alarm_codes.yaml`)**:
  - `2601` 연결 없음(`action_server_is_ready()` false) / `2602` 요청 거절 / `2603` 시간 초과(취소됨) / `2604` `error_code != 0` *(현재 비-0 전부 `2604` 일괄 매핑, 세분화 `U1`)* / `2605` `error_code == 0`인데 `routes` 비어 있음.
  - 로봇셀 측 연관 알람: `2802` 경로 없음 / `2803` 셀 작업 불가(`route_json` JSON 파싱 실패 등 `StartJob` 거절).
- **GPU 장애 처리·복구 정책 (`이창준` 확정 — `12/17 데일리 스크럼`)**:
  - 단일 비전 프로세스 내 GPU 작업(카메라·세그멘테이션·폴리싱) 중 GPU 에러가 발생하면 ① 에러 메시지·코드를 반환하고, ② 필수 **측면 다림질(사각지대 티칭) 경로는 계속 출력**(`routes` 적재)한 뒤, ③ **비전 컨테이너 전체를 재기동(respawn)**하고 해당 시트는 통과시킨다(분배기는 `2604` NG + 측면 경로 전달).

---

## 4. 출력 경로 JSON (`DynamicPhase` / `WrinkleRouter`) 및 다림질 경로 정책

원문: `ENG-2024`, `ENG-2044`, `ENG-2045`, `ENG-2072`, `ENG-2430`, `ENG-2451`, `ENG-2496`, `ENG-2529`, `sw_plaif_studio_be` PR #293 (`2026-12-22` `develop` 머지), `pj_wrinkle_demo@bf2ff6a`, `[261215] 회의록`, Notion `제품, 분배기 간 인터페이스`·`개발 전 검토사항`.

- **`route_json` (`DynamicPhase` `phase` 형식) 계약 (`안효천`·`태영`·`조영훈` 확정)**:
  - `sw_plaif_studio_be` PR #293(`2026-12-22`)으로 `[DynamicPhase]` 블록과 `WrinkleRouter` TCP 플러그인이 `develop`에 구현·머지됐다(4바이트 big-endian 길이 + UTF-8 JSON BOM 없음, `MaxMessageBytes` 기본 **4 MiB = 4,194,304 바이트**, `route_json` 추정 수백 KB ~ 1 MB).
  - `phase` JSON은 `columns`만 사용한다(분배기 초안 4컬럼 = 왼팔 이동, 오른팔 이동, 왼팔 스팀 DIO, 오른팔 스팀 DIO).
  - 흐름 필드(`nextId`, `nextPhaseConditions`, `validation`, `blockErrorPhase`)·`library`/`template` 입력 시 거부. `result`는 무시.
  - 컬럼·블록 `id`는 필수·고유하며 레시피 블록과 비충돌해야 하고 예약 구분자 `::` 사용 금지.
  - 허용 `kind` 19종: `moveJ`, `moveP`, `moveL`, `stepL`, `moveW`, `moveJ_WholeBody`, `dhGripper`, `magneticGripper`, `dio`, `handGuiding`, `parameterWrite`, `timeWait`, `valueWait`, `syncWait`, `branchJump`, `flag`, `stop`, `messageBox`, `logWrite` (`socket`, `Modbus`, `AISA`, `Training`, `phaseStop`, `dynamicPhase` 등 거부).
  - 블렌딩은 같은 컬럼 연속 이동 블록의 `group-id`, 컬럼 간 동기화는 같은 `name`의 `syncWait`로 지정한다. 포즈는 직접 값 또는 `{ "poseId": "..." }` 참조이며 새 Parameter 생성은 불가하다.
- **다림질 방식 · 부위별 경로 생성 정책 (`팀 회의`·`최승준` 확정 — `[261215] 회의록`, `ENG-2451`)**:
  - **A안 확정**: `카메라셀 → 로봇셀 1 → 로봇셀 2`(두 로봇셀 반반 분담; J6 과꺾임 방지, 양팔 충돌 최소화).
  - **부위별 생성 방식**: 쿠션·등받이 정면 = **c안**(면 기반 저작 `seat-lane-author` + 툴 폭 고려 주름 마스크 기반 동적 경로) / 커브·볼스터 = **b안**(선 기반 저작, 구역당 점 2개) / 외곽·측면 사각지대 = **기존 CAD 기반 티칭** 경로 유지.
  - **초벌 다림질**: 기본은 초벌 없이 국소 동적 다림 위주이며, 품질 미확보 시 초벌을 적용할 수 있도록 구성한다.
- **동적 플래너 검증 기준 (`최승준` 잠정 확정 — `ENG-2430`, `ENG-2496`, `pj_wrinkle_demo@bf2ff6a` `12/20~21`)**:
  - SILS 34/34 셀 `<= 27s` 택트 통과(최대 `26.911s`, `300 mm/s`, 최소 2패스, 동일 면 주름 간 횡방향 연속 밀착 슬라이드). 플래닝 시간 `25.8~28.9s → 17.8~18.0s`(목표 `15s` 최적화 진행, rev4 툴 STL·테스트베드 `T_base` 재확인 대기).
  - 전 플랜에서 백킹 플레이트 시트 접촉 허용, 다리미가 눌린 상태로 대기 금지 + `sync_time` 페어링 하강, URDF→DH 충돌 보정 반영. `ENG-2451` C++ 포팅은 `12/28~01/08` 진행(`U4`).
- **유량제어 · 자동복구 경계 (`조영훈` 확정 — `ENG-2024`, `ENG-2044`, `ENG-2045`, Gmail `12/14` SMC 회신)**:
  - 스팀 기본 토글·Ratio 제어는 제품 담당이며 폴리싱 경로에 스팀 DIO 토글을 포함한다(SMC Korea `12/14` 회신으로 수증기용 비례 솔레노이드 밸브 불가 확인).
  - 자동복구 중 시트 경로 역순 복구(Staging까지)는 분배기, Ready/Home 복구는 제품 담당.

---

## 5. 카메라(Zivid) · 주름 검출 모델 · 전처리 · 이미지 파일 저장 정책

- **카메라 HW 및 취득 (`팀 공통`·`박재우`·`손영석` — `ENG-2148`, `ENG-2469`, Notion `4. 주름 검출과 모델`·`네트워크 인터페이스`, Slack `12/17`)**:
  - **Zivid 2+ LR110** (`2448×2048` RGB8 + normal + SNR, 촬영 ~3.4s), 분배기 PC **2.5GbE** 전용 직결.
  - 테스트베드 Zivid 장착·배선 완료(`ENG-2148` `12/21`, 전원·PC 확인 전); 실전 Zivid·키오스크는 1월 중순, Zivid 케이블은 `12/21` 주 입고 예정.
- **모델 서빙 · 전처리 · Mock 개발 기준**:
  - **PyTorch 직접 서빙 확정** (`이창준` 확정 — `12/17 데일리 스크럼`): ONNX 변환을 배제하고 아키텍처 무관 Torch 모델 직접 서빙 + 함수 객체 기반 전/후처리 구조를 채택한다. *(참고 `U7`: `12/15` 최승준 Slack에서는 12/27 전 ONNX 납품을 언급했으나 `12/17` 창준 Torch 직접 서빙 결정 후 `12/18` `wrinkle_1216_best.pt` 전달·`ENG-2565` 완료. 최종 가중치 포맷 `.pt`/ONNX 정렬 확인 필요)*
  - **16-bit normal/SNR 인코딩·정규화 필수 일치** (`최승준`·`헌낭` 확정 — `ENG-2583`, `ENG-2575` `12/18~20`): `code = round(snr * 32) + 1` 검증 완료; 배포 추론 전처리에서 `normal = (n + 1) / 2`, `SNR = clip(snr / 128)`이 학습과 반드시 일치해야 한다.
  - **Mock weight 선개발 기준** (`이창준`·`최승준` 확정 — `ENG-2565` 완료 `12/22`, `12/21 데일리 스크럼`, Slack `12/18`): `wrinkle_1216_best.pt`(837 MB) + I/O 텐서 스펙 기준으로 컨테이너를 선개발하며, 실촬영·실추론 없이 stage 로그 단위 테스트를 작성한다. 노출 보정은 상용 라이선스 대응으로 `CoTF → MSLTNet`(MIT, `ENG-2572`) 교체 검토 중.
- **이미지 파일 저장 및 보관 규칙 (`조영훈` 확정 + `U2` 확장자 충돌 확인 — `ENG-2026`, `ENG-2031`, `ENG-2033`, `ENG-2172`, Notion `분배기 내부 인터페이스`·`4. 주름 검출과 모델`, `man_gui@a7d8ad0`)**:
  - RGB·마스크·overlay 이미지는 컨테이너가 파일로 저장하고 **쓰기 완료 후** Action 완료를 응답한다(`control_node` 비경유, `gui_adapter`가 읽음; `plaif_steam_core@808309d` `GuiAdapterNode`는 현재 빈 스텁).
  - 파일 이름은 `seat_id`로 시작하며, 같은 `seat_id`가 다시 들어오면 덮어쓴다.
  - 보관 정책: GUI·디버깅용(`jpeg`/`jpg`) **180일** 보관 후 로그 정리 스크립트 삭제 / 추가 학습용 원본(`png`, 32L 기준 ~24 MB/seat) 보관 기한 없음(사람이 수집 후 수동 삭제).
  - **경로·확장자 불일치 (`U2`)**: `RequestRoute.action` §6-나(조영훈 제안)는 32라인과 같다고 표기하며 `/plaif/logs/YY.MM/yymmdd/pictures/{seat_id}_overlay.jpeg`를 제안했으나, 실제 32라인 운영(`4. 주름 검출과 모델`, `3. MAN GUI 화면` `12/17`, `man_gui`)은 **`.jpg`**(`/plaif/logs/YY.MM/YYMMDD/pictures/<seat_id>_{overlay,rgb,mask}.jpg`, overlay 90° CCW 회전) + `/plaif/logs/learning_image/{normal,snr,yml}/<seat_id>_*.png`를 사용한다. 31라인 최종 확장자·경로 합의가 필요하다.

---

## 6. 캘리브레이션 · 티칭 · 통합 GUI 연동 · 실행 환경(분배기 PC)

- **티칭 · 캘리브레이션 · 작업영역 파일 공유 (`조영훈`·`팀` 확정 — `ENG-2026`, `[261207]`, `[261214]`, Notion `분배기 소프트웨어 구성도`)**:
  - 로봇셀별 티칭·캘리브레이션 값과 로봇셀 1·2 작업영역(지정 구역 조합 선택)은 **파일로 공유**한다(통합 GUI가 쓰고 분배기·비전은 읽기만 함).
  - *(미결 제안 `U8`)* `T_base_cad` 적용 주체: 이창준 `12/03` Notion 인라인 댓글에서 각 로봇셀이 시뮬레이션 티칭 경로에 로컬 적용하는 안을 제안했으나, 공유 파일 기반 `polishing` 적용 전제와 미정렬 상태다.
- **통합 GUI 연동 및 공존 (`안효천`·`조영훈`·`황교식` 확정 — `[261214]`, Slack `12/16`·`12/18`·`12/21`, `26.12.21 주간회의`)**:
  - 통합 GUI(`man_gui` + `seat-workbench` 통합, 황교식+최승준, 목표 `01/08~10`) 서버는 **분배기 PC에서 별도 `systemd` 서비스**로 실행한다(Panel PC는 GUI + 기존 패널 앱).
  - 포함 기능: 신규 면 티칭 + 기존 경로 티칭, 분배기 연동 테스트(캡처·세그멘테이션·경로생성·로봇제어), 컨베이어↔카메라/로봇 캘리브레이션, 파라미터 수정·저장, 구역 조합 선택, 수동 모드(전체/생성/임의 경로 선택 및 분배기 경유 Zivid 제어) → 비전 컨테이너 수동·테스트 호출 경계 확정 필요(`U9`).
- **실행 환경 — 분배기 PC (`조영훈`·`손영석` 확정 — Slack `12/14`, Notion `네트워크 인터페이스`·`기술 컨셉 공유`)**:
  - 제품 PC(`i5-13400F`, SSD 256GB, 600W 등)와 동일 기반에 **RAM 32GB(16GB×2), HDD 2TB, RTX 5060 8GB** 구성(제품 PC는 GPU·추가 NIC 제거).
  - 네트워크 확장은 PCIe 4포트 LAN 카드(A안 슬롯 부족) 대신 **허브 B안** 확정(Zivid는 전용 2.5GbE 연결). 예비 PC에 분배기 SW 사전 설치. AI 컨트롤러 4대는 `2027-01-11` 입고 예정.

---

## 7. `pj_hyundai_steam` 빌드 · 의존성 · 설정 · 배포 · 브랜치 · 저장소 정책

원문: `ENG-2046`, `ENG-2152`, `ENG-2153`, `pj_hyundai_steam` (`main@666f706`, `feat/vision_container@c219871`) `README.md`·`pj_hyundai_steam.repos`·`tools/steam-build.sh`·`tools/steam-install-deps.sh`, `plaif_vision_container@6a1e944`.

- **통합 빌드 (안 A)** (`조영훈` 확정): 최상위 `pj_hyundai_steam`의 `.repos`(HTTPS URL; SSH PC는 `git insteadOf`)로 `src/<레포명>`에 받아 `colcon build`로 일괄 빌드·설치한다.
- **외부 사내 의존성 3종 확정** (`이창준` 확정 — `ENG-2046`, `plaif_vision_container@6a1e944`, `pj_hyundai_steam@feat/vision_container:c219871`):
  - 내부 사내 외부 의존성은 **`plaif_cuda` (`dev`, 0.4.0)**, **`plaif_logger` (`hyundai-wrinkle`)**, **`plaif_steam_msgs` (`main`)** 3종으로 정리한다.
  - 기존 초안의 별도 SDK 3종(`plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing`)은 GitHub 미생성 상태로 CMake·`package.xml`·`.repos`에서 제거했다.
  - *(잔여 정렬 `U10`)* `pj_hyundai_steam` `feat/vision_container`에 `tools/steam-install-deps.sh`(`ros-jazzy-rclcpp-components`·`libgtest-dev`·CUDA 체크) 및 `README.md` 의존성 표를 반영했다(`main` 머지, `plaif_steam_bringup` (`line_31`) launch 편입, `sw_cuda` vs `plaif_cuda` 네이밍 정리 잔여).
- **개발 PC vs 양산 PC 분리** (`조영훈` 확정):
  - **개발 PC**: `pj_hyundai_steam/install/`(isolated)만 사용하고 `source install/setup.bash` + `ros2 launch`로 실행한다. `PLAIF_STEAM_CONFIG_DIR` 미지정 시 자동으로 레포 `config/`(`../../config`)를 읽는다(`/etc` 미접촉).
  - **양산 PC**: `tools/steam-build.sh`(`steam-build`)만 사용(`colcon build` 직접 금지). `/opt/ros2/plaif/`(`--merge-install`, Release)에 설치하고 `-DPLAIF_STEAM_CONFIG_DIR=/etc/plaif/pj_hyundai_steam`을 전달하며 `systemd`(`plaif-steam.service`)로 기동한다. `config/`에는 기본값만 커밋한다.
- **기동·리로드 로그** (`조영훈` 확정): 모든 프로세스는 기동 시 읽은 설정 폴더(`PLAIF_STEAM_CONFIG_DIR`)와 **솔루션 버전**을 로그에 출력한다(런타임 리로드 시에도 로그). `plaif_vision_container`는 `app/main.cpp`(`vision_container_node`)에서 `plaif::logger::Configure("vision")` 후 1회 출력한다.
- **CMake · 라이브러리** (`조영훈`·`이창준` 확정): `cmake_minimum_required(VERSION 3.20)`, `CMAKE_INSTALL_PREFIX` 강제 및 `find_package(... PATHS /opt/...)` 하드코딩을 제거한다. 공용 헬퍼 `cmake/vision-container.cmake`와 노드별 `cmake/node/{camera,coordinator,polishing,segmentation}.cmake`로 구성하며, 각 노드의 `<node>-core`(`STATIC`, PIC, ROS 비의존 강제, `PLAIF_STEAM_CONFIG_DIR` 미주입)와 `<node>-ros2`(`STATIC`, PIC)를 단일 실행파일 `vision_container_node`(`lib/${PROJECT_NAME}`)에 정적 링크해 헤더 온리 `plaif_logger`의 단일 `GlobalSettings`를 보장한다(구현 전 스켈레톤은 `INTERFACE` 타깃 유지, `GTest`는 `BUILD_TESTING` 조건부, `-DPLAIF_VISION_BUILD_ROS2=OFF`로 ROS 없는 `core` 단독 빌드 지원).
- **launch · 브랜치 · 버전 · 저장소 보안**:
  - 패키지별 `launch/plaif_vision_container.launch.py`는 자기 컨테이너만 띄우고 전체 기동은 `plaif_steam_bringup`이 맡는다.
  - `main`은 항상 빌드·동작하는 테스트 통과 코드만 유지하며 작업 브랜치(`feat/`, `dev/`), 현장 패치(`release`), 태그 고정 `.repos`로 버전을 관리한다. 라인 차이는 git이 아니라 `/etc` 설정에 둔다.
  - *(보안 점검 `U12`)* `PLAIF-dev/plaif_vision_container`가 현재 `private: false`(공개) 상태이므로 형제 31라인 레포(`private: true`)와 동일하게 비공개 전환 여부를 확인한다.

---

## 8. 증분 검토 이력 (Incremental Audit Log)

- **`2026-12-22 17:25 KST`**: Notion·Slack·Jira·GitHub·Gmail 5개 소스 및 로컬 `pj_hyundai_steam` 전수 대조 완료.
  - **기존 기재 드리프트 수정**: (1) 삭제된 3개 SDK(`plaif_zivid`·`plaif_steam_segmentation`·`plaif_steam_polishing`) 표기 제거 → `plaif_cuda`·`plaif_logger`·`plaif_steam_msgs` 3종으로 정렬; (2) `coordinator` 미확정 → `ENG-2046` 4 ComposableNode + `core/common/` 제거·1:1 격리 + 비차단 `IVisionController` 반영; (3) 기동 로그에 솔루션 버전·리로드 로그 추가; (4) `overlay` `.jpeg` 제안 vs 32라인 실제 `.jpg` 충돌 명시.
  - **신규 증분 반영**: `12/17` Torch 직접 서빙·GPU 에러 시 측면 경로 유지+컨테이너 재기동 정책, `12/21` mock weight(`wrinkle_1216_best.pt`)·R&R, `ENG-2583`/`2575` 16-bit normal/SNR 정규화 계약, `sw_plaif_studio_be` PR #293 머지, `pj_wrinkle_demo` SILS 34/34 검증 기준, Zivid 2+ LR110 2.5GbE & 분배기 PC 사양(허브 B안), 통합 GUI 분배기 PC `systemd` 공존, `12/22` 4스테이션 3안 변동, `PLAIF-dev/plaif_vision_container` public 설정 경고.
- **`2026-12-22 21:16 KST`**: 디렉터리 레이아웃 및 include 루트 확정 반영.
  - **레이아웃·격리 갱신**: 최상위 `core/<node>/` + `ros2/<node>/` 배치를 노드별 `node/<node>/{core,ros2}`(`camera`, `coordinator`, `polishing`, `segmentation`)로 전환하고, 노드 내부 include 루트(`node/<node>/core`, `node/<node>/ros2`)만 열어 다른 노드 간 `#include`를 CMake 수준에서 차단하는 규칙을 `README.md`, `doc/ARCHITECTURE.md`, `doc/decisions.md`, `doc/open-items.md`에 반영.
- **`2026-12-22 21:25 KST`**: 노드별 CMake 모듈 및 `.so`(`SHARED`) 타깃 구조 확정 반영.
  - **CMake 분할**: 빈 템플릿 `cmake/vision-container-{core,ros2}.cmake`를 제거하고 공용 헬퍼 `cmake/vision-container.cmake` + 노드별 `cmake/node/{camera,coordinator,polishing,segmentation}.cmake`로 재구성(`plaif::<node>-core`·`plaif::<node>-ros2` 모두 `SHARED` `.so`, `lib/` 설치 + `$ORIGIN` RPATH, `PLAIF_VISION_BUILD_ROS2=OFF` ROS 비의존 빌드 지원).
- **`2026-12-22 21:55 KST`**: 영훈님 레포·Jira·Notion 대조 상충 항목(1·3·4·5·6) 정렬 반영.
  - **항목 1·4·5 (빌드·로거·진입점)**: `PLAIF_STEAM_CONFIG_DIR` 기본값을 `../../config`로 전환하고 `CMAKE_INSTALL_PREFIX` 강제·`PATHS /opt/...`·`<node>-core` 매크로 주입을 제거. `cmake_minimum_required(VERSION 3.20)`, `GTest` `BUILD_TESTING` 조건부, `package.xml`(`libspdlog-dev`, `libgtest-dev`) 및 `pj_hyundai_steam` (`feat/vision_container`) `tools/steam-install-deps.sh`·`README.md` 정렬. 자체 수동 컴포지션 실행파일 `app/main.cpp`(`vision_container_node`)를 추가해 `plaif::logger::Configure("vision")`·버전·설정 폴더 1회 로깅 + `MultiThreadedExecutor` 4노드 등록을 맡기고, `<node>-core`/`<node>-ros2`를 `STATIC`(PIC)으로 전환해 `plaif_logger` `GlobalSettings` ODR 충돌을 제거.
  - **항목 3·6 (`RequestRoute` 계약·내부 Req/Resp 전환)**: 문서의 ROS `RequestRoute.action` 결과 필드명 `error_code` 복구(C++ 내부 DTO `err_code`와 구분), `ActionResult`에서 `kAborted` 제거(`kSucceeded`/`kCanceled`만 유지), `PolishingResponse`에 `routes` 추가, `CaptureRequest`/`SegmentationRequest`에 `seat_id` 추가. 내부 클라이언트 3종(`ICameraClient`, `ISegmentationClient`, `IPolishingClient` 및 `*-ros2.h`)에서 Action 전용 요소(`action-completion.h`, `*Feedback`, `FeedbackCallback`, `Cancel()`)를 전부 삭제하고 비동기 콜백 Req/Resp(`RequestCapture`/`RequestSegmentation`/`RequestPolishing`, `ClientResponse<*Response>`)로 통일.
- **`2026-12-28 07:35 KST`**: `VisionEndpointRos2` 세션 결정표 반영(`§2`).
  - 생성자 `cb_group` 공유 주입 + `unique_ptr<IVisionController>` 유지, `Stop()`/`~VisionEndpointRos2()`의 `kStopping` → `Deinitialize()` → 잔여 `ServerGoalHandle` 해제 → `action_server` 리셋 순서, `IVisionController` 위임 경계 및 `U1` 에러코드 패스스루를 확정 기록하고, 롤백된 내부 동기화·취소 경합 구현 방식은 ROS 2 Jazzy 제약과 함께 미결(재설계 대기)로 남김.
- **`2026-12-28 12:10 KST`**: `VisionEndpointRos2` Action Server 콜백그룹 결정 갱신 및 1차 구현 범위 반영(`§2`).
  - 기존 `2026-12-27` 외부 `cb_group` 4인자 주입 및 `Start()` 지연 생성 결정을 대체하고, 영훈님 `plaif_steam_core` (`RemoteLinkRos2`) 패턴을 직적용해 현 3인자 생성자에서 `node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)` 및 `"camera/request_route"` Action Server를 즉시 생성(`pImpl` 캡슐화, `Start()`/`Stop()`/`~VisionEndpointRos2()` 비움, `cmake/node/coordinator.cmake` 등록)으로 확정.
