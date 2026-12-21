# plaif_vision_container Decisions

영훈님 확정 원칙(`ENG-2025`, `ENG-2026`, `ENG-2031`, `ENG-2152`, `ENG-2153`, `RequestRoute.action`, 노션 `분배기 내부 인터페이스`·`분배기 소프트웨어 구성도`)과 의존성 구성만 기록한다. 컨테이너 내부 노드 간 인터페이스는 아직 미확정이며 본 문서에 가정하지 않는다.

## 1. 컨테이너·프로세스·노드 원칙 (`ENG-2025`, `ENG-2026`, 노션 `분배기 소프트웨어 구성도`)

- **프로세스 (1개)**: `plaif_vision_container` (`ComposableNodeContainer`, `rclcpp_components/component_container_mt`). 이미지 데이터는 프로세스 밖으로 나가지 않는다.
- **내부 Composable 노드 (3개)**: `plaif_camera`(촬영), `plaif_segmentation`(주름 검출), `plaif_polishing`(로봇셀별 경로 계산)을 한 프로세스에 올린다.
- **내부 노드 간 인터페이스**: **미확정** (추후 설계·확정).
- **로직·통신 분리**: ROS 비의존 C++17 로직(`core/`)과 ROS 2 통신층(`ros2/`)을 분리한다(`moru` 전환 시 통신층만 교체 가능).
- **라인 일반화**: 로봇셀 수와 구성은 코드에 하드코딩하지 않고 설정 파일(`config/common/cells.yaml` 등)에서 읽는다.

## 2. 외부 ROS 2 인터페이스 원칙 (`ENG-2031`, `plaif_steam_msgs/action/RequestRoute.action`)

- **Action**: `camera/request_route` (`plaif_steam_msgs/action/RequestRoute`) — 분배기(`control_node`)가 client, 비전 컨테이너가 server.
- **Goal**: `SeatInfo seat` (`seat_id`, `model`, `drive_type`, `side`, `material`).
- **Feedback**: `uint8 stage` (`1` 촬영 / `2` 주름 검출 / `3` 경로 계산) — 각 단계를 시작할 때 1회 발행.
- **Result**: `uint8 error_code` (`0` 정상, 그 외 비-0), `CellRoute[] routes` (`string cell`, `string route_json`, 로봇셀별 1:1).
- **동작 계약**:
  - 처리 중에 들어온 goal은 거절한다.
  - cancel 요청을 수락하고 작업을 중단해 `canceled`로 끝낸다(이미 끝난 뒤라면 결과 반환 허용).
  - 실패는 `succeed` + 비-0 `error_code`로 끝낸다(`abort` 사용 시에도 `error_code`는 반드시 비-0).
  - 실패해도 생성된 경로가 있으면 `routes`에 싣는다.
  - overlay 이미지는 result에 싣지 않고 파일로 저장해 `gui_adapter`가 읽는다.

## 3. `pj_hyundai_steam` 빌드·설치·설정·RPATH 정책 (`ENG-2152`, `ENG-2153`, `pj_hyundai_steam/README.md`)

- **통합 빌드 (안 A)**: 최상위 `pj_hyundai_steam`의 `.repos`로 `src/<레포명>`에 받아 `colcon build`로 일괄 빌드·설치한다. 하위 ROS 비의존 C++17 SDK 4종(`plaif_cuda`, `plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing`)과 `plaif_logger`, `plaif_steam_msgs`도 `/opt/plaif` 별도 사전 설치 대신 `.repos`에 포함해 함께 빌드·설치한다.
- **개발 vs 양산 설치 경로**:
  - 개발 PC: `pj_hyundai_steam/install/`(isolated)만 사용하고 `source install/setup.bash`로 실행한다. 설정은 솔루션 `config/`.
  - 양산 PC: `tools/steam-build.sh`로 `/opt/ros2/plaif/`(`--merge-install`, Release)에 설치하고 `-DPLAIF_STEAM_CONFIG_DIR=/etc/plaif/pj_hyundai_steam`을 전달한다.
- **기동 로그**: 모든 프로세스는 기동 시 읽은 설정 폴더(`PLAIF_STEAM_CONFIG_DIR`)를 로그에 출력한다.
- **CMake·RPATH**: `../../../lib` 수동 상대경로, `INSTALL_RPATH_USE_LINK_PATH`, `-Wl,--disable-new-dtags`(`DT_RPATH`)를 사용하지 않고, 설치 타겟에는 상대경로 `$ORIGIN`(`DT_RUNPATH`)만 사용한다.
