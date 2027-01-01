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

- **단일 프로세스 원칙** (`조영훈` 확정 + `이창준` 확정 — `ENG-2025`, `ENG-2026`, `ENG-2046`, `2026-12-31`):
  - 단일 프로세스 표준 컴포지션 컨테이너(`rclcpp_components::component_container_mt`, [container/launch/plaif_vision_container.launch.py](../container/launch/plaif_vision_container.launch.py))에 비전 컴포넌트 노드 4개를 `use_intra_process_comms=true`로 올려 **이미지 데이터가 프로세스 밖으로 나가지 않게** 구성하고, 먼저 로드되는 `vision::ros2::CoordinatorNode` (`plaif_coordinator`)가 `plaif::logger::Configure("vision")` 및 버전·`PLAIF_STEAM_CONFIG_DIR`·`PLAIF_STEAM_DATA_DIR`·`cuda on/off` 기동 로그를 프로세스당 1회 출력한다(기동 실패 시 `LogError` + `ShutdownPlaifLogger()` + `std::_Exit(1)`로 즉시 종료해 `plaif_steam_bringup`/`systemd` respawn을 유도하며, 소멸 시 `endpoint_.reset()`·종료 로그 후 `flush()` + `spdlog::shutdown()` 호출로 `dlclose` UAF를 방지; 런타임 단독 `unload_node` 미지원, `U17`). *(기존 `2026-12-22` `app/main.cpp` `vision_container_node` 수동 컴포지션 결정 대체)*
- **패키지·레포 단위** (`조영훈` 위임 → `이창준` 확정 — `ENG-2025`, `ENG-2152`, `ENG-2046`, `2026-12-31 A1` · `U6`):
  - `1 repo = 6 packages` 구조로 `pj_hyundai_steam.repos` 변경 없이 단일 레포 안에 `msgs/`(`plaif_vision_msgs`), `container/`(`plaif_vision_container`), `node/coordinator/`(`plaif_coordinator`), `node/camera/`(`plaif_camera`), `node/segmentation/`(`plaif_segmentation`), `node/polishing/`(`plaif_polishing`) 6개 독립 ROS 2 패키지를 둔다(루트 `CMakeLists.txt`·`package.xml` 제거로 `colcon` 자동 탐색; `U6`: `polishing` 최종 명칭만 미결). *(기존 `2026-12-22` 단일 패키지 및 `2026-12-31` 5패키지 결정 대체)*
- **내부 ComposableNode 4종 구성** (`이창준` 확정 · 팀 문서 반영 대기 — `ENG-2046` `2026-12-22`, `12/22 데일리 스크럼`, `plaif_vision_container@9fbfbd3`):
  - `camera_node`(촬영), `segmentation_node`(주름 검출), `polishing_node`(가칭, 로봇셀별 경로 계산)에 최상위 제어 노드 **`coordinator_node`**를 둔 **4 ComposableNode** 구조로 확정했다(영훈님 `*_node` 네이밍 규칙 및 `node/<노드명>/` 폴더 1:1 통일).
  - `coordinator`는 `controller`(`IVisionController` / `VisionControllerV1`)와 프로세스 내부 **`shm` 데이터 교환 매니저(`frame-manager/`)**를 소유한다.
  - `12/22 데일리 스크럼` 기준 컨테이너·기본 I/O·외부 오류 코드 전달·내부 주요 동작 구조는 확정됐으며, **카메라·추론·폴리싱 간 세부 하위 규약은 추후 변경 가능**하다(`U3`, `U5`; Notion `분배기 소프트웨어 구성도`는 아직 3노드 표기).
- **로직·통신 분리 및 `node/<노드명>/` 1:1 격리** (`조영훈` 원칙 + `이창준` 상세 확정 — `ENG-2152`, `ENG-2046` `2026-12-22 17:17`·`21:16`, Notion `분배기 내부 인터페이스`):
  - 노드별 `node/<노드명>/`(`camera/`, `coordinator/`, `polishing/`, `segmentation/`) 아래에 ROS 비의존 C++17 로직(`core/`)과 ROS 2 통신 층(`ros2/`)을 분리한다(`moru` 전환 시 통신 층만 교체 가능).
  - `core/common/`을 제거한 상태에서 노드별 `core/`와 `ros2/`를 1:1로 대응시키고, 노드 내부 include 루트(`node/<노드명>/core`, `node/<노드명>/ros2`)만 열어 다른 노드 간 소스 공유와 `#include`를 CMake 수준에서 차단한다.
  - `ros2/`와 `core/`가 주고받는 인터페이스·DTO는 각 노드의 `node/<노드명>/core/`에 평탄 배치한다(`IVisionEndpoint`, `IVisionController`, `ICameraClient`, `ISegmentationClient`, `IPolishingClient` — `2026-12-31` 창준 확정, 표준 §1 `interface/` 하위 폴더 예외; 기존 `2026-12-22` `node/<노드명>/core/interface/` 배치 결정 대체). 내부 클라이언트 3종은 Action 전용 요소(`Feedback`/`Cancel`/`ActionCompletion`)를 두지 않고 동기 Req/Resp(`RequestCapture`/`RequestSegmentation`/`RequestPolishing` → `ClientResponse<*Response>`)로 통일하며, `CaptureRequest`/`SegmentationRequest`에도 `seat_id`를 전달하고 `PolishingResponse`에 `routes`를 포함한다.
  - `core/`에는 패키지 이름 및 `PLAIF_STEAM_CONFIG_DIR` 매크로를 넣지 않으며 ROS 없이 단독 빌드·단위 테스트할 수 있어야 한다.
  - `ros2/`는 판단 로직 없이 ROS 2 노드 래퍼·엔드포인트·메시지 변환만 담당하고, 표준 컴포지션 컨테이너(`component_container_mt`, [container/launch/plaif_vision_container.launch.py](../container/launch/plaif_vision_container.launch.py))가 4노드를 로드·역순 소멸하며, `CoordinatorNode`(`plaif_coordinator`)가 로거 초기화·기동/종료 로그 및 기동 실패 시 비정상 종료(`std::_Exit(1)`, respawn 연계)를 담당한다.
- **노드 조립 · 소유권 · 스레드 · 수명 규약** (`이창준` `ENG-2046` `2026-12-22`):
  - `VisionEndpointRos2`가 `IVisionController`를 소유하며, 소멸은 로직 먼저·통신 link 나중 순서를 따른다 *(참고: 영훈님 `ENG-2169`의 `link` 비의존 형제 소유 패턴과는 의도적 차이 유지)*.
  - 목표 규약: `IVisionController`는 비차단 원자적 호출(`TryAcceptGoal`, `StartGoal`, `CancelGoal`)을 사용하며 `ActionResult`는 `kSucceeded`/`kCanceled`만 허용해 실패 시 `succeed` + 비-0 `error_code` 계약을 타입 수준에서 강제한다. 콜백 그룹은 `Reentrant` 1개를 쓰고, 콜백은 값을 넘기고 바로 `return`한다(콜백 내 응답 대기 금지). ROS timer와 `lifecycle node`는 사용하지 않는다(장애 시 컨테이너 respawn). 명령 중복 수신 시 상태 변화 없음.
  - **스텁 단계 임시 예외 (`2026-12-31 A3` · `2027-01-01` 창준 확정, `U16`·`U18`)**: 현재 동기 3단계 스텁 단계에서는 `VisionControllerV1::StartGoal()`이 `HandleAccepted` 콜백 안에서 `FrameManagerV1::Acquire()`로 `cap`/`mask` 핸들을 획득(부재·획득 실패 시 피드백/클라이언트/`Release()` 미호출, `err_code = 41` `vision_shm_error` fail-closed)하고 평탄한 1→2→3 순서로 `RunCameraStage(req, resp)` → `RunSegmentationStage(req, resp)` → `RunPolishingStage(req, resp)` 출력 인수(`ClientResponse<*Response>&`) 방식으로 동기 실행한 뒤 `on_complete` 호출 전(`C1`) `FrameReleaseGuard`로 `Release()`한다(단계당 `kRequestTimeoutMs = 30000 ms`, 최대 `90s`), `CancelGoal()`은 `false`를 `return`한다. `CoordinatorNode`는 클라이언트 3종이 공유하는 별도 `Reentrant` `client_cb_group_` 1개를 두고, 각 워커 엔드포인트(`CameraEndpointRos2`, `SegmentationEndpointRos2`, `PolishingEndpointRos2`)는 각자 `Reentrant` 콜백 그룹 1개를 소유한다. 추가된 동기화 프리미티브:
    - `VisionControllerV1Impl::mtx_`: `active_seat_`만 보호한다(`VisionEndpointRos2`의 단일 활성 goal 거절에 의존).
    - `CoordinatorNode::stopping_` (`std::atomic<bool>`), `CoordinatorNode::init_thread_` (`std::thread`): 1인자 프로덕션 생성자의 비동기 `endpoint_->Start()` 기동과 `~CoordinatorNode()`의 `join()`을 담당한다.
    - `CameraClientRos2`/`SegmentationClientRos2`/`PolishingClientRos2`는 뮤텍스·CV·종료 폴링 루프를 두지 않는다(`enable_shared_from_this` 미사용): 5개 메서드(`QueryPayloadSize` 2종, `Request*` 3종) 전부 단순 블로킹 `async_send_request` + `future.wait_for`를 수행한다(`~CoordinatorNode()`가 `init_thread_.join()`과 `endpoint_.reset()`을 끝낸 뒤 클라이언트를 소멸).
    - 실노드(`ENG-2678`~`2680`) 연동 전 비차단 `StartGoal`·단계 경계 `CancelGoal`·총 `60s` 미만 타임아웃 예산 복구가 필수다(`U18`).

### `VisionEndpointRos2` 결정표 (`2026-12-27`~`12-28`, `이창준`)

| 항목 | 결정 | 근거 | 상태 |
| --- | --- | --- | --- |
| 생성자 · `CallbackGroup` · 소유권 | `VisionEndpointRos2(rclcpp::Node&, std::string, std::unique_ptr<IVisionController>)` — 영훈님 `plaif_steam_core` (`RemoteLinkRos2`) 패턴을 직적용해 현 3인자 생성자를 유지하고, 생성자에서 직접 `node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)`를 생성해 Action Server에 연결한다(`std::shared_ptr<VisionEndpointRos2Impl> impl_` 단일 멤버 pImpl로 `rclcpp_action`·`plaif_steam_msgs`를 `PRIVATE_DEPS`에 캡슐화하고 `ctrl`은 `VisionEndpointRos2Impl` 내부에서 단일 소유(`unique_ptr`, 표준 §14 예외)하되 `~VisionEndpointRos2()`에서 확정 순서로 파괴, `D5`). **리스크 수용(`2026-12-31`, `2027-01-01` 재수용)**: Jazzy `librclcpp_action.so`의 수락 응답–등록 사이 `Reentrant` `GetResult` 경합(`UNKNOWN`/`error_code 0`/빈 `routes`, [concurrency-verification.md](../node/coordinator/test/p0-d/concurrency-verification.md) 무지연 `26/20,000`·50ms 지연 `20/20`)은 현재 동기 3단계 스텁 커밋(`2026-12-31 A3`)에서도 `Reentrant`를 유지하고 수용하며, `ENG-2678`~`2680` 실연동 및 비차단 `StartGoal` 복구 시 `MutuallyExclusive` 전환 여부를 재검토한다(`U14`). *(기존 `2026-12-27` 외부 `cb_group` 4인자 주입 결정 대체)* | [vision-endpoint-ros2.h](../node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.h), [vision-endpoint-ros2.cpp](../node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.cpp), `plaif_steam_core/ros2/remote_link_ros2.cpp:12-13`, [VisionEndpointRos2.tla](models/VisionEndpointRos2.tla) (`e48bb0e8`), [concurrency-verification.md](../node/coordinator/test/p0-d/concurrency-verification.md), `2026-12-28`·`2026-12-31`·`2027-01-01` 창준 확정 | 확정 (`U14` 리스크 수용·재검토 예정) |
| Action · DTO 매핑 · 에러코드(`U1`) | `"camera/request_route"` (`plaif_steam_msgs/action/RequestRoute`)에서 `SeatInfo` 5필드·`Stage(1/2/3)`·`RouteResult(err_code → error_code, routes)`를 그대로 변환·전달한다. `VisionEndpointRos2` 자체는 에러코드 상수를 정의·하드코딩하지 않고 패스스루한다. **연결된 3단계 스텁 매핑(`2026-12-31 A1–A4` · `2027-01-01` 정합화)**: `CoordinatorNode`가 `CameraClientRos2`/`SegmentationClientRos2`/`PolishingClientRos2`를 `VisionControllerV1`에 연결하며, 각 단계의 `kUnavailable`/전송 오류는 게시된 `pj_hyundai_steam/config/common/vision_error_codes.yaml`의 `10`(`vision_camera_unavailable`), `20`(`vision_seg_unavailable`), `30`(`vision_polish_unavailable`)을 반환하며, `StartGoal()`의 `frame_mgr_ == nullptr` 또는 `Acquire()` 실패는 `41`(`vision_shm_error`)을 반환한다 *(기존 `2026-12-31` 미연결 `nullptr×3` · `error_code = 43` `vision_not_initialized` 폴백 결정 대체; `U1`, `U13`, `U16`)*. | `ENG-2031`, `RequestRoute.action`, `pj_hyundai_steam/config/common/vision_error_codes.yaml`, [vision-controller-v1.cpp](../node/coordinator/core/vision-controller/vision-controller-v1.cpp), [open-items.md](open-items.md) `U1`·`U16`, `2026-12-27`·`2026-12-31`·`2027-01-01` 창준 확정 | 확정 (`U1` 부분 해결) |
| 구현 경계 · 완료 계약 · 제약 | `VisionEndpointRos2`는 `IVisionController` 호출(`Initialize`/`Deinitialize`/`TryAcceptGoal`/`StartGoal`/`CancelGoal`)까지만 담당한다. `kSucceeded` → `succeed(res)`(`err_code != 0`이어도 `routes` 유지), `kCanceled` → `canceled(res)`, `abort()` 미사용. ROS timer·lifecycle node·`try`/`catch`·`.get()` 미사용. `plaif_logger`로 생애주기(`Start`/`Stop`) 및 goal 수락·거절·실행·피드백·완료·취소 이벤트를 `mtx_` 밖에서 기록한다 *(기존 `2026-12-27` `plaif_logger 미사용` 결정 대체)*. | [vision-controller.h](../node/coordinator/core/vision-controller.h), [vision-endpoint.h](../node/coordinator/core/vision-endpoint.h), [vision-endpoint-ros2.cpp](../node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.cpp), `2026-12-27`·`2026-12-31` 창준 확정 | 확정 |
| `Start()` / `Stop()` · 소멸 순서 | Action Server(`"camera/request_route"`)는 생성자에서 생성해 소멸자까지 유지하며 정지 중 goal은 `REJECT`한다. `Start()`는 `kStopped`이고 `ctrl` 유효 시에만 `kStarting` 전이 후 락 밖에서 `ctrl->Initialize()`를 호출하고 중복·실패 시 `false`(상태 변화 없음)를 `return`한다(`Stop()` 후 재-`Start()` 허용). `Stop()`은 `kStarting`/`kStopping` 중 `sleep_for(1ms)` 대기 후 `kRunning → kStopping` 전이·`active_ctrl_calls_ == 0` 드레인·락 밖 `ctrl->Deinitialize()`·잔여 `ServerGoalHandle` 해제(`~ServerGoalHandle::try_canceling()`으로 `CANCELED` 발행)·`kStopped` 복귀를 수행한다(유휴 `Stop()`은 상태 변화 없음, `D3`). `~VisionEndpointRos2()`는 `Stop()` 후 `VisionEndpointRos2Impl::mtx_` 하에 `kDestroyed` 전이 및 move-out을 거쳐 `ctrl → goal → action_server → cb_group` 순으로 소멸자 반환 전 확정 파괴한다(`DestroyOrder`). **즉시 소멸·`SIGINT` 전달 범위(`2026-12-31`, `2027-01-01` 재수용)**: `~VisionEndpointRos2()`가 `action_server` 리셋 전 잔여 핸들을 해제해 `CANCELED`를 발행하는 동작은 **best-effort**로 규정한다(소멸 전 클라이언트가 `GetResult`를 등록한 경우 전달되며, 즉시 소멸 시 미수신은 분배기 `60s` 타임아웃으로 복구). 동기 `StartGoal` 수행·완료 중 `SIGINT`로 `CompleteGoal::succeed()`(`notify_goal_terminal_state`)가 `RCLError`/`SIGABRT`를 일으키는 경로(미응답 프로브 `30s` 후 `SIGABRT`, 정상 즉시 응답 스텁 `10/10` `0.17s` 종료)도 즉시 응답 스텁 단계에 한해 재수용하며, `ENG-2678`~`2680` 실연동 전 pre-shutdown `Stop()`·컨텍스트 종료 시 깨어나는 클라이언트 대기·무효 컨텍스트 발행 가드 수정이 필수다(`U15`). | `ENG-2046`, [VisionEndpointRos2.tla](models/VisionEndpointRos2.tla) (`e48bb0e8`), [VisionEndpointRos2.cfg](models/VisionEndpointRos2.cfg) (`383fbe49`, `5dc26a08` 기준 범위 주석 추가), `2026-12-28`·`2026-12-31`·`2027-01-01` 창준 확정 | 확정 (`U15` best-effort · 재검토 예정) |
| 내부 동기화 · 취소 경합 구현 방식 | `VisionEndpointRos2Impl` 단일 뮤텍스(`mtx_`)가 `state_`(`EndpointState` 5상태), `goal_`(`GoalState` 3상태 `kPending`/`kActive`/`kDone`, `std::optional<Goal>`), `next_goal_id_`(재기동 간 단조 증가 고유 ID), `active_ctrl_calls_`를 보호한다. `StartGoal`/`CancelGoal`은 `active_ctrl_calls_` 카운트 후 `mtx_` 밖에서 호출해 인라인 콜백 데드락을 원천 제거하고, `Stop()`은 `kStopping` 전이 후 `active_ctrl_calls_ == 0` 대기 → `ctrl_->Deinitialize()` → `goal_.reset()`으로 잔여 `ServerGoalHandle` 해제(`CANCELED` 발행)를 수행한다. `TryMarkCanceling()`/`kCanceling`은 제거(`_cancel_goal()` 직전 `kSucceeded` 경합 시 `SUCCEEDED` 보존 + `rclcpp_action` 내부 `RCLError` catch → `ERROR_REJECTED` 허용), `TakeResidualHandle()`은 `Deinitialize()` 반환 전 진행 중 콜백 완전 종료 계약(`C2` 확장)으로 대체한다. 피드백 취소 경합(`is_executing()` → `_cancel_goal()` → `publish_feedback()`, `T1-FEEDBACK-TOCTOU`)은 ROS 2 Jazzy `librcl_action.so` `rcl_action_publish_feedback` 역어셈블로 goal 상태 미검사(예외 없음) 및 분배기 `CameraCell` 로그 전용 영향을 확인해 C++ 미수정·`FbStrict = FALSE`로 수용한다. **형식 모델 범위 한계(`2026-12-31`)**: `VisionEndpointRos2.tla` (`e48bb0e8`)의 `GSrv`는 수락 응답과 등록을 단일 스텝으로 추상화하고 클라이언트 `GetResult` RPC를 모델링하지 않으므로, `NoLostResult`·`GoalTerminates`는 서버 측 핸들 종결만 증명하며 클라이언트 `GetResult` 전달은 모델 범위 밖이다(`U14`, `U15`). 컨트롤러 가정 계약 `C1`(콜백 전 busy 해제)·`C2`(`Deinitialize` 예약 해제 및 콜백 완료 보장)·`C3`(소멸자 스레드 조인)·`C4`(`StartGoal`↔`CancelGoal` 락 밖 호출 순서 안전). *(기존 2-뮤텍스·4상태 모델 `f518c62f` 기반 결정을 `2026-12-28 15:49` 단순화 및 `16:57` 1-뮤텍스 TLA+ 재검증으로 대체)* | [vision-endpoint-ros2.cpp](../node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.cpp), [VisionEndpointRos2.tla](models/VisionEndpointRos2.tla) (`e48bb0e8`), [VisionEndpointRos2.cfg](models/VisionEndpointRos2.cfg) (`383fbe49`), `rclcpp_action` Jazzy `server.hpp`·`server_goal_handle.hpp`·`librcl_action.so`, `2026-12-28`·`2026-12-31` 창준 확정 | 확정 |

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
  5. **`cancel` 요청을 수락**하고 작업을 중단해 `canceled`로 종료한다(이미 완료된 뒤라면 결과 반환 허용). `CameraCell`은 `vision.result_timeout_ms`(기본 `60000 ms`, `params/core_control.yaml` 런타임 리로드·다음 시트 적용) 초과 시 `async_cancel_goal`을 호출하며(`2603`), `canceled` 또는 `result` 응답이 와야 `DONE`으로 전이한다(무응답 별도 처리 없음). *(스텁 임시 예외 — `2026-12-31 A3` · `2027-01-01` 창준 확정: 현재 즉시 응답 스텁 단계에서는 `VisionControllerV1::CancelGoal()`이 `false`를 `return`하고 단계당 `30s`(최대 `90s`) 동기 대기한다. 실노드 `ENG-2678`~`2680` 연동 전 비차단 실행·단계 경계 취소·총 `60s` 미만 예산 복구 필수, `U16`·`U18`)*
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
- **`polishing` 제어기 자산(`controller_assets`) 번들 · 동적 주입 규약 (`이창준` 확정 — `2026-12-30`)**:
  - `config/` YAML에는 다른 설정·데이터 파일 경로 지정 키를 두지 않으며, `PLAIF_STEAM_DATA_DIR`(양산 기본 `/plaif/data`, `env PLAIF_STEAM_DATA_DIR` 오버라이드) 아래 고정 경로 `controller_assets/current -> releases/<bundle_id>` 불변 번들로 분리한다(로봇셀 `controller-manager` 네트워크 런타임 직접 조회 미사용).
  - 번들은 `pj_wrinkle_demo` 미사용 `meshes/visual/*.obj`를 제외한 실사용 자산(~6.5 MB: `arms/<model>/{model.yaml,arm.urdf,meshes/collision/*.stl,capsules.json,tasks/{movl,movj}.yaml,efts/<eft>.yaml,tools/<tool>.yaml}`, `bodies/<stand>/{body.yaml,body.urdf,meshes/*.stl}`) + `manifest.json`(`bundle_id`, `controller_manager_version`, `arms`/`bodies` 목록, `files_sha256`)으로 정규화한다. `src/core/wbm/CellGeometry.h`는 패키징 시 `capsules.json`(`arm_model`, `source_urdf_sha256`, `parts[].{frame,name,coarse,fine}`)으로 1회 변환해 C++ 런타임 헤더 정규식 파싱과 소스 트리 의존을 제거한다.
  - `node/polishing/core/controller-asset-provider.h`(예정 경로, `polishing` CMake 미편입 상태)의 `IControllerAssetProvider::Current()`가 불변 `std::shared_ptr<const ControllerAssetSnapshot>`(`bundle_id`, `arms`, `tools`, `efts`, `bodies`)만 주입해 `polishing/core`와 파일시스템·`controller-manager` 트리를 격리한다.
  - 배포/GUI는 새 불변 릴리즈 전개 후 임시 symlink → `mv -Tf`(`rename(2)`)로 `current`를 원자적 교체(직전 1~2개 릴리즈 보존)한다. 로더 어댑터(`BundleControllerAssetProvider`)는 기동 시 로드·버전 로그 출력, 매 시트 시작 시 `current`의 `canonical()` 경로만 비교해 변경 시에만 임시 스냅샷을 `files_sha256` 검증·거리장 빌드 후 원자적 교체한다(실패 시 이전 스냅샷 유지 + `ERROR` 로그; 초기 번들 누락·손상 시 `controller_asset_missing`).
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
- **외부 사내 의존성 3종 및 `-DWITHOUT_CUDA` 옵션 확정** (`이창준` 확정 — `ENG-2046`, `2026-12-31`, `plaif_vision_container`, `pj_hyundai_steam@feat/vision_container`):
  - 내부 사내 외부 의존성은 **`plaif_cuda` (`main`, 0.4.0, CUDA Toolkit `13.2.2` 정확 고정)**, **`plaif_logger` (`hyundai-wrinkle`)**, **`plaif_steam_msgs` (`main`)** 3종으로 정리한다.
  - `plaif_vision_container`는 CMake 옵션 **`-DWITHOUT_CUDA=OFF`(기본)**로 `plaif_cuda`를 필수 요구하며, CUDA 없는 개발 PC에서 빌드·구동·로깅 확인 시 **`colcon build --packages-ignore plaif_cuda --cmake-args -DWITHOUT_CUDA=ON`**으로 `plaif_cuda` 의존을 건너뛸 수 있다(`CoordinatorNode`(`plaif_coordinator`)는 `VisionControllerV1(FrameManagerV1, CameraClientRos2, SegmentationClientRos2, PolishingClientRos2)`을 `VisionEndpointRos2`에 연결해 구동하며, 현재 `VisionControllerV1::mtx_`는 `active_seat_`를 보호하고 각 단계 `kUnavailable`/전송 오류는 `10`/`20`/`30`을 반환해 `plaif_logger`로 기록한다, `U16`·`U18`).
  - 기존 초안의 별도 SDK 3종(`plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing`)은 GitHub 미생성 상태로 CMake·`package.xml`·`.repos`에서 제거했다.
  - *(잔여 정렬 `U10`)* `pj_hyundai_steam` `feat/vision_container`에 `tools/steam-install-deps.sh`(`ros-jazzy-rclcpp-components`·`libgtest-dev`·CUDA 체크) 및 `README.md` 의존성 표를 반영했다(`main` 머지, `plaif_steam_bringup` (`line_31`) launch 편입, `sw_cuda` vs `plaif_cuda` 네이밍 정리 잔여).
- **개발 PC vs 양산 PC 분리** (`조영훈` 확정):
  - **개발 PC**: `pj_hyundai_steam/install/`(isolated)만 사용하고 `source install/setup.bash` + `ros2 launch`로 실행한다. `PLAIF_STEAM_CONFIG_DIR` 미지정 시 자동으로 레포 `config/`(`container/` 기준 `../../../config`, `node/<노드>/` 기준 `../../../../config`; `PLAIF_STEAM_DATA_DIR`도 동일 깊이 `data/`)를 읽는다(`/etc` 미접촉).
  - **양산 PC**: `tools/steam-build.sh`(`steam-build`)만 사용(`colcon build` 직접 금지). `/opt/ros2/plaif/`(`--merge-install`, Release)에 설치하고 `-DPLAIF_STEAM_CONFIG_DIR=/etc/plaif/pj_hyundai_steam`을 전달하며 `systemd`(`plaif-steam.service`)로 기동한다. `config/`에는 기본값만 커밋한다.
- **기동·리로드 로그** (`조영훈` 확정): 모든 프로세스는 기동 시 읽은 설정 폴더(`PLAIF_STEAM_CONFIG_DIR`)와 **솔루션 버전**을 로그에 출력한다(런타임 리로드 시에도 로그). `plaif_coordinator`의 `CoordinatorNode`에서 `plaif::logger::Configure("vision")` 후 1회 출력한다.
- **CMake · 라이브러리** (`조영훈`·`이창준` 확정 — `2026-12-31` A1–A4): `cmake_minimum_required(VERSION 3.20)`, `CMAKE_INSTALL_PREFIX` 강제 및 `find_package(... PATHS /opt/...)` 하드코딩을 제거한다. 공통 `cmake/*.cmake`와 루트 `CMakeLists.txt`·`package.xml`을 제거하고 6개 패키지(`plaif_vision_msgs`, `plaif_vision_container`, `plaif_coordinator`, `plaif_camera`, `plaif_segmentation`, `plaif_polishing`; `msgs/`는 `rosidl_generate_interfaces` 전용)가 각자 자립형 `CMakeLists.txt`·`package.xml`에서 자기 실제 의존성만 `find_package`한다. 각 노드는 `<node>-core`(ROS 비의존, PIC, `PLAIF_STEAM_CONFIG_DIR` 미주입; `coordinator-core`는 `STATIC`, 나머지 3종은 구현 전 `INTERFACE`)와 `<node>-ros2`(`SHARED` 컴포넌트, `rclcpp_components_register_node(..., EXECUTOR MultiThreadedExecutor, NO_UNDEFINED_SYMBOLS)`; `class_loader` 팩토리 등록 및 테스트 링크를 위해 기본 심볼 가시성 유지 — 표준 §17 예외, `2026-12-31` 창준 확정)로 구성한다. `WITHOUT_CUDA=OFF`(기본)일 때 GPU 워커 2종(`plaif_segmentation`, `plaif_polishing`)만 `plaif_cuda 0.4.0`을 요구하며(`plaif_camera`/Zivid는 `plaif_cuda` 미사용) `plaif_coordinator`는 기동 로그 매크로에만 사용한다. `GTest`는 `BUILD_TESTING` 조건부, `-DPLAIF_VISION_BUILD_ROS2=OFF`로 ROS 없는 `core` 단독 빌드를 지원한다.
- **launch · 브랜치 · 버전 · 저장소 보안**:
  - 패키지별 `container/launch/plaif_vision_container.launch.py`는 자기 컨테이너만 띄우고 전체 기동은 `plaif_steam_bringup`이 맡는다.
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
- **`2026-12-28 14:54 KST`**: `VisionEndpointRos2` TLA+ 형식 검증(`f518c62f`/`8e59cd66`) 승인 및 동기화·취소·소멸 계약 확정(`§2`).
  - 3상태 반례 T1(`NoRclError`) 해소용 `GoalState` 4상태(`kCanceling`, `D1`), `~ServerGoalHandle` 폴백(`D2`), `Stop()` `1ms` 대기·재-`Start()` 허용(`D3`), `HandleCancel` 규칙(`D4`), `shared_ptr<Impl>` + `ctrl → handles → action_server → cb_group` 확정 소멸 순서(`D5`), 컨트롤러 계약 `C1`~`C3`(`D6`) 및 `P0-D` 재현 테스트 슬라이스를 확정 반영.
- **`2026-12-28 15:49 KST`**: `VisionEndpointRos2` 내부 동기화 단순화 확정(`§2`).
  - `Goal::mtx_`·`TryMarkCanceling()`(`kCanceling`)·`TakeResidualHandle()`을 제거하고 `VisionEndpointRos2Impl` 단일 뮤텍스(`mtx_`) + `GoalState` 3상태(`kPending`/`kActive`/`kDone`) + `active_ctrl_calls_` 드레인 구조로 단순화(`C2`에 `Deinitialize()` 반환 전 콜백 완료 보장, `C4`에 `StartGoal`↔`CancelGoal` 락 밖 순서 계약 추가).
- **`2026-12-28 16:57 KST`**: 1-뮤텍스·3상태 `VisionEndpointRos2` TLA+ 형식 재검증(`e48bb0e8`/`5dc26a08`) 및 `FbStrict = FALSE` 정책 확정 반영(`§2`).
  - `VisionEndpointRos2.tla`를 단일 뮤텍스(`mtx_`)·3상태 `GoalState`·`active_ctrl_calls_` 드레인·`C1`~`C4` 기준으로 1:1 재작성. 엄격 정책(`FbStrict = TRUE`)에서 검출된 `T1-FEEDBACK-TOCTOU`(`is_executing()` → `_cancel_goal()` → `publish_feedback()`)는 ROS 2 Jazzy `librcl_action.so` `rcl_action_publish_feedback` 역어셈블로 goal 상태 미검사(예외 없음) 및 `CameraCell` 로그 전용 영향을 확인해 C++ 미수정·`FbStrict = FALSE`로 확정(상위 ROS 2 배포판 전환 시 재검토 리스크 기록). TLC 기본 게이트(안전+활성 `724,354` 상태, 깊이 `52`, `2m16s`), 풀바운드 안전(`14,655,061` 상태, 깊이 `63`), 재기동 활성(`722,411` 상태), 도달 위트니스 `29/29`, 변이 테스트 `20/22` 통과.
- **`2026-12-30 23:56 KST`**: `polishing` 제어기 정적 자산(`controller_assets`) 번들·동적 주입 규약 확정 반영(`§4`).
  - `config/` 0-경로 키 원칙 유지, `/plaif/data/controller_assets/current -> releases/<bundle_id>` 불변 번들 + `manifest.json`(sha256) + `capsules.json`(`CellGeometry.h` 대체), `IControllerAssetProvider` 인터페이스 역전 및 `rename(2)` 원자적 스왑 + 시트 경계 핫리로드(실패 시 이전 스냅샷 유지 + `ERROR` 로그)를 확정 기록.
- **`2026-12-31 12:00 KST`**: CUDA Toolkit `13.2.2` 정확 고정, `-DWITHOUT_CUDA` 옵션, `VisionEndpointRos2` `plaif_logger` 로깅 및 `app/main.cpp` 임시 스텁 액션서버 구동 확정 반영(`§2`, `§7`).
  - `plaif_cuda`의 CUDA Toolkit 요구 버전을 `version.json` 기준 `13.2.2` 정확 일치(`!= FATAL_ERROR`)로 고정.
  - `plaif_vision_container`에 `WITHOUT_CUDA`(기본 `OFF` = `plaif_cuda` 필수) 추가: `ON` 시 `plaif_cuda` 탐색을 생략해 `--packages-ignore plaif_cuda --cmake-args -DWITHOUT_CUDA=ON`으로 CUDA 없이 빌드·구동 가능.
  - 기존 `2026-12-27` `VisionEndpointRos2` `plaif_logger 미사용` 결정을 대체해 락 밖 `plaif_logger` 이벤트 로깅을 추가하고, `app/main.cpp`에 `VisionEndpointRos2` + 임시 `StubVisionController`(`mtx_`·`pending_`, `error_code = 43` `vision_not_initialized`, 제거 조건 `U16`)를 연결해 `P0-A` `A13`으로 검증.
- **`2026-12-31 12:50 KST`**: 커밋 게이트(`vc-sem`·`vc-arch`) 반영 및 결정표·문서 정합화(`§2`, `§4`, `§7`).
  - `node/<노드명>/core/` 평탄 배치 확정(표준 §1 `interface/` 하위 폴더 예외, 기존 `2026-12-22` 배치 결정 대체) 및 `doc/ARCHITECTURE.md`·`doc/open-items.md` 동기화.
  - `VisionEndpointRos2` `Reentrant` 콜백 그룹 유지 + Jazzy `GetResult` 등록 경합 날짜 포함 리스크 수용(`U14`, `vision-endpoint-ros2.cpp` 프로덕션 `TODO` 제거), 즉시 소멸 `CANCELED` 전달 best-effort 명시(`U15`), `next_goal_id_` 동기화 표 반영, `VisionEndpointRos2.cfg`(`383fbe49`) 모델 범위 한계 주석 추가, `app/main.cpp` `ResolveDataDir` 자유 함수 인라인 및 `P0-D` `D16`(`stop_no_drain`) 테스트 추가.
- **`2026-12-31 13:45 KST`**: `app/main.cpp` `StubVisionController` 제거 및 `VisionControllerV1` 직연결 반영(`§2`, `§7`).
  - `app/main.cpp`에서 임시 `StubVisionController`를 삭제하고 `VisionControllerV1(std::make_shared<FrameManagerV1>(), nullptr, nullptr, nullptr)`를 `VisionEndpointRos2`에 직접 주입.
  - `VisionControllerV1`([vision-controller-v1.h](../node/coordinator/core/vision-controller/vision-controller-v1.h), [vision-controller-v1.cpp](../node/coordinator/core/vision-controller/vision-controller-v1.cpp))의 빈 본문 UB를 제거하고 `mtx_`·`enum class State`(`kUninitialized`/`kIdle`/`kReserved`) 기반 최소 구현(`Initialize()` `true`, `TryAcceptGoal()` 단일 예약, `StartGoal()` `C1` 해제 후 `error_code = 43` `vision_not_initialized` 인라인 반환 + `plaif_logger` 경고 로깅, `Deinitialize()` `FrameManagerV1::Deinitialize()` 연동·상태 변화 없음 보장, `CancelGoal()` `false`)을 반영하고 `P0-A` `A13`·`U16`을 동기화.
- **`2026-12-31` (A1–A4)**: 단일 루트 패키지 + 수동 컴포지션(`app/main.cpp`)을 **단일 레포 5패키지 + 표준 `rclcpp_components::component_container_mt` 컴포지션**으로 전환(`§2`, `§7`, `doc/ARCHITECTURE.md`, `doc/open-items.md` `U6`·`U16`).
  - 패키지 분할(A1): `container/`(`plaif_vision_container`), `node/coordinator/`(`plaif_coordinator`), `node/camera/`(`plaif_camera`), `node/segmentation/`(`plaif_segmentation`), `node/polishing/`(`plaif_polishing`) — `.repos` 변경 없음, `node/polishing/core/*` WIP 보존.
  - 호스트 전환(A2): `app/main.cpp` 제거, `CoordinatorNode`에 `plaif::logger::Configure("vision")`·기동/종료 로그 및 `flush()`+`spdlog::shutdown()`(`dlclose` UAF 방지) 이관, `P0-A` A9·A10·A13을 `component_container_mt` + `/ComponentManager/_container/load_node` 검증으로 갱신.
  - 자립형 CMake(A3): 루트 `CMakeLists.txt`·`package.xml`·`cmake/` 제거, 각 패키지 직접 `find_package` (`WITHOUT_CUDA=OFF` 시 `plaif_segmentation`·`plaif_polishing` 2종만 `plaif_cuda 0.4.0` 요구; `plaif_camera`/Zivid는 `plaif_cuda` 미사용).
  - 범위(A4): 4개 최소 `ComposableNode` 등록, `launch`·`test` 이관(`container/test/`, `node/coordinator/test/`), `colcon build`·`-DWITHOUT_CUDA=ON`·ROS 비의존 코어 빌드·`ros2 launch` 스모크 검증.
  - **`main` 병합 게이트 보완(`2026-12-31`)**: `ShutdownPlaifLogger()`를 `CoordinatorNode` private 메서드로 이동(`vc-arch` `UNAPPROVED_FREE_FUNCTION` 해소), `CoordinatorNode` 2인자 DI 생성자 오버로드 및 기동 실패 시 `LogError`+`ShutdownPlaifLogger()`+`std::_Exit(1)` 전환 + `P0-A` `A14` 테스트 추가(`vc-sem` `STARTUP-FAILURE-NO-EXIT` 해소), 런타임 단독 `unload_node` 미지원(`U17`), `rclcpp_components` `.so` 기본 심볼 가시성 §17 예외 및 본 문서 구 `app/main.cpp`/`../../config` 표기 정정(`1153c7b` `polishing/core` 초안 헤더는 `dev` 유지·`main` 제외).
- **`2026-12-31` (내부 `.srv` 패키지 및 3단계 Req/Resp 파이프라인 연결 A1–A4)**: `plaif_steam_msgs`는 분배기 프로세스 간 공용 계약 전용이므로, 컨테이너 내부 메시지는 단일 레포 내 6번째 패키지 `msgs/`(`plaif_vision_msgs`)로 분리(A1, `.repos` 변경 없음). 서비스명은 `vision/camera/{query_payload_size,capture}`, `vision/segmentation/{query_payload_size,segment}`, `vision/polishing/plan`으로 현재 코어 DTO와 1:1 매핑(A2). `CoordinatorNode` 1번 로드를 유지하고 `VisionControllerV1`은 내부 상태머신·취소·`QueryPayloadSize`/`FrameManagerV1` 초기화를 제거해 `RunCameraStage`/`RunSegmentationStage`/`RunPolishingStage` 동기 Req/Resp 3종과 `StartGoal` 순차 호출만 남긴다(A3, `2026-12-31` 창준 단순화 확정). `CameraClientRos2`/`SegmentationClientRos2`/`PolishingClientRos2` + `CameraEndpointRos2`/`SegmentationEndpointRos2`/`PolishingEndpointRos2` + `VisionControllerV1` 3단계 순차 호출 및 `P0-B`(`B1`–`B6`)·`P0-A`(`A13`) 엔드투엔드 로깅 검증을 유지한다(`Stub` 접두어 미사용, A4). 내부 클라이언트 3종(`ICameraClient`/`ISegmentationClient`/`IPolishingClient` 및 `*-client-ros2`)도 콜백 대신 동기 Req/Resp 반환(`ClientResponse<*Response>`)으로 전환하고 `VisionControllerV1`의 `StageWaitState`/`RunStageSync`를 제거했다.
- **`2027-01-01` (`main` 커밋·푸시 게이트 정합화 — 창준 확정)**: `A13`을 클라이언트 피드백 수신(등록 전 드롭 `24/1,063`) 대신 서버 로그 `feedback 발행 : goal_id 1, stage 1 -> 2 -> 3` 순서 확인 + `SIGINT` 전 `goal 완료` 로그 대기로 안정화했다. 동기 스텁 단계에 맞춰 §2(`5→6패키지`, 비차단·단일 `Reentrant`·콜백 대기 금지 임시 예외 및 `VisionControllerV1::mtx_`/클라이언트 `Impl::mtx_`/`PayloadSizeWaitState`·`MaskPayloadSizeWaitState` CV/`client_cb_group_`·워커 `Reentrant` 동기화 기록, `43 → 10/20/30`), §3(`cancel` 임시 예외), §7(`5→6패키지`, `43 → 10/20/30`)과 `open-items.md`(`U1`, `U6`, `U14`, `U15`, `U16`, `U17`, `U18` 신설)·`ARCHITECTURE.md`(`FrameManagerV1` 미보유 명시)를 정합화했다. 실노드(`ENG-2678`~`2680`) 연동 전 `U15(b)` 종료 드레인/가드와 `U18` 비차단 `StartGoal`·단계 경계 취소·`60s` 미만 타임아웃 예산 복구가 필수다.
- **`2027-01-01` (`VisionControllerV1::Run*Stage` 스테이지별 `on_complete` 콜백 추가 — 창준 확정)**: `StartGoal`의 `on_complete`는 전체 완료 전용으로 두고 `public` `RunCameraStage`/`RunSegmentationStage`/`RunPolishingStage`를 `(const <Req>&, <Stage>CompleteCallback on_complete) -> void`(`ClientResponse<*Response>` 값 전달, `nullptr` 허용) 시그니처로 변경했다. `On*StageComplete` 헬퍼 분리 초안은 파이프라인 가독성 저하로 롤백하고(`attempt-1.patch`), `StartGoal`에서 평탄한 1→2→3 순차 호출이 한눈에 보이도록 유지한다(`I*Client`·`*-client-ros2` 동기 계약과 외부 `on_feedback` 단계 시작 1회 발행은 유지, `P0-B` `B1`–`B3` 갱신). *(2027-01-01 출력 인수 `resp&` 전환 항목으로 대체)*
- **`2027-01-01` (`FrameManagerV1` 저장소 무관 리팩터링 — `IFrameStorage` DI · `FrameHandle{key, bytes}`, 창준 확정)**: `FrameManagerV1`이 관리 버퍼의 저장소 종류(인프로세스/SHM/`moru`)를 알지 못하도록 `IFrameStorage`(`Allocate(capture_bytes, mask_bytes) -> std::optional<Frame>`, `Deallocate()`) DI 생성자로 분리하고 기존 `std::unique_ptr<std::byte[]>` 할당·해제는 `ProcessFrameStorage`(`proc://0x<hex>` 키 + `DecodeAddress`)로 추출해 `CoordinatorNode`에서 주입한다(`IFrameManager` 시그니처 유지). `CaptureHandle`/`MaskHandle`/`plaif_vision_msgs/msg/FrameHandle.msg`의 `addr` 필드를 `key`(`std::string` / `string`)로 교체해 기본값 `{"", 0}` fail-closed 계약을 적용하고, 3종 ROS 2 클라이언트·3종 워커 엔드포인트 로그 및 `P0-A`·`P0-B`·`P0-C`(`C1`–`C11`) 테스트를 동기화했다(`U13`).
- **`2027-01-01` (`VisionControllerV1::Initialize` 동기 `QueryPayloadSize` → `FrameManagerV1::Initialize` 연결 및 `CoordinatorNode` 비동기 기동 스레드 — 창준 확정)**:
  - `QueryPayloadSize` 대상은 기존 `U13` 계약대로 `ICameraClient`·`ISegmentationClient` 2개 클라이언트로 유지하고(`IPolishingClient` 및 `IFrameManager::Initialize(capture_bytes, mask_bytes)` 2인자 유지), `VisionControllerV1::Initialize()`가 각 `timeout_ms = 5000` 동기 조회 성공(`kOk`, `err_code == 0`, `bytes > 0`) 후 `frame_mgr_->Initialize(capture_bytes, mask_bytes)`를 호출하며 실패 시 `false`를 `return`(상태 변화 없음)한다. `VisionControllerV1::Deinitialize()`는 `frame_mgr_->Deinitialize()`를 호출한다(`StartGoal`의 `Acquire`/`Release` 핸들 전달은 다음 슬라이스로 분리). *(2027-01-01 StartGoal 핸들 연동 항목으로 대체)*
  - 동기화·스레드 레이아웃: `CoordinatorNode`는 `std::atomic<bool> stopping_{false}`와 소유 스레드 `std::thread init_thread_`를 둔다. 1인자 프로덕션 생성자는 `VisionEndpointRos2`(`kStopped`, 기동 중 goal 거절)와 클라이언트만 생성하고 즉시 `return`하며, `init_thread_`가 `RunStartupInit()`에서 `endpoint_->Start()`(기동 실패·비종료 시 `LogError` + `ShutdownPlaifLogger()` + `std::_Exit(1)`, `endpoint_`/클라이언트 reset은 수행하지 않아 소멸자 경합 제거) 및 기동 로그를 실행한다. 2인자 DI 생성자(`P0-A A14`)는 기존 동기 경로를 유지하며, `~CoordinatorNode()`는 최우선으로 `stopping_=true` 및 `init_thread_.join()` 후 리소스를 해제한다. `CameraClientRos2Impl::context_`·`SegmentationClientRos2Impl::context_`는 `QueryPayloadSize` 대기 중 `50 ms` 폴링 슬라이스로 `!context_->is_valid()`를 감지해 `SIGINT` 시 즉시 `kUnavailable`을 반환한다(`P0-B` `B4`/`B6`–`B8`, `P0-A` `A13`).
- **`2027-01-01` (`VisionControllerV1` pImpl 전환 — 창준 확정)**: 인프라에서 참조·호출하는 `VisionControllerV1`의 내부 멤버(`frame_mgr_`, `cam_client_`, `seg_client_`, `pol_client_`, `mtx_`, `active_seat_`) 및 `<mutex>` 의존성을 공개 헤더에서 은닉하기 위해 레포 기존 7개 클래스 패턴과 동일하게 `struct VisionControllerV1Impl;` + `std::shared_ptr<VisionControllerV1Impl> impl_;` pImpl로 전환했다(`~VisionControllerV1() override;` 아웃오브라인 정의, 공개 시그니처 유지).
- **`2027-01-01` (`node/coordinator/ros2/client` 단순 블로킹 동기화 — 창준 확정)**: 동기 클라/서버 관점으로 단순화하기 위해 `CameraClientRos2`·`SegmentationClientRos2`·`PolishingClientRos2`에서 `Impl::mtx_`, `PayloadSizeWaitState`/`MaskPayloadSizeWaitState`(`mtx`/`cv`/`done`), `enable_shared_from_this`, `50 ms` `context_` 종료 폴링 `while` 루프를 전부 제거하고 5개 메서드(`QueryPayloadSize` 2종, `Request*` 3종)를 `async_send_request` + `future.wait_for` + `future.get()` 단일 패턴으로 통일했다(`~CoordinatorNode()`가 `init_thread_.join()`·`endpoint_.reset()` 완료 후 클라이언트를 파괴하며, 기존 `2027-01-01` 클라이언트 `mtx_`/`WaitState`/`50 ms` 폴링 항목 대체).
- **`2027-01-01` (`VisionControllerV1::Run*Stage` 출력 인수 `resp&` 전환 — 창준 확정)**: 동기 스텁 단계에서 `[&*_resp]` 람다 래핑과 `std::function` 오버헤드를 없애기 위해 `CameraCompleteCallback`/`SegmentationCompleteCallback`/`PolishingCompleteCallback` 별칭 및 `<functional>` include를 제거하고, `RunCameraStage`/`RunSegmentationStage`/`RunPolishingStage`를 `(const <Req>& req, ClientResponse<*Response>& resp) -> void` 출력 인수 시그니처로 단순화했다. 미연결(`!impl_->*_client_`) 경로에서도 `resp`를 `{ResponseStatus::kUnavailable, std::nullopt}`로 무조건 덮어써 stale 값을 방지하며, `StartGoal` 평탄한 1→2→3 순차 호출·`LogInfo`·`P0-B` `B1`–`B3` 테스트 명세(`Run*StageWrites*Response`)를 동기화했다.
- **`2027-01-01` (`VisionControllerV1::StartGoal` `FrameManagerV1` `Acquire`/`Release` 핸들 연동 — 창준 확정)**:

  | 항목 | 결정 | 근거 | 상태 |
  | --- | --- | --- | --- |
  | `frame_mgr_` 부재 또는 `Acquire()` 실패 시 반환 `err_code` | 둘 다 `41`(`vision_shm_error`, `ActionResult::kSucceeded`, 빈 `routes`)으로 일원화하고 `on_feedback`·단계 클라이언트 3종·`Release()`를 모두 미호출해 외부 점유 상태를 보존한다 | [vision-controller-v1.cpp](../node/coordinator/core/vision-controller/vision-controller-v1.cpp), `config/common/vision_error_codes.yaml:134`, `U1`·`U13`·`U16` | 확정 |
  | 3단계 핸들 전달 및 `Release()` 시점 | Stage 1(`CaptureRequest`)에 `frame->cap`, Stage 2(`SegmentationRequest`)·Stage 3(`PolishingRequest`)에 `frame->cap`·`frame->mask`를 전달하고, 스코프 RAII `FrameReleaseGuard`로 정상·조기 실패 전 경로에서 `on_complete` 호출 전(`C1`)에 `Release()`한다 | [vision-controller-v1.cpp](../node/coordinator/core/vision-controller/vision-controller-v1.cpp), `P0-B` `B4`–`B6`·`B9`, `P0-A` `A13` | 확정 |
  | 미커밋 WIP `Frame::capture` → `Frame::cap` 테스트 정합화 | 현재 작업 트리 위에 이어서 진행하고 테스트에 남은 `->capture.` 25줄(`p0-c/frame-manager-v1-test.cpp` 20줄, `p0-b/vision-controller-v1-test.cpp` 5줄)을 `->cap.`으로 함께 정합화한다 | [frame-manager.h](../node/coordinator/core/frame-manager.h), `P0-C` `C7`·`C10`, `P0-B` `B4`·`B7`·`B8` | 확정 |
