# 31라인 프로젝트 영훈님 및 팀(타인) 확정 결정 정리

- **작성 기준일**: 2026-12-22 (최종 원문 대조: `2026-12-22 17:25 KST`)
- **기록 범위**: **이창준(본인)의 결정을 제외**하고, **조영훈(System)** 및 **다른 팀원**(이주성, 오소진, 안효천, 태영, 최승준, 손영석, 박재우, 배인철 등)이 확정·합의한 31라인 프로젝트 전반 결정을 원문 근거와 함께 기록한다.
- **제외 기준**: 이창준(본인)의 결정·초안(`ENG-2046`, `12/17` Torch 직접 서빙·GPU 복구 정책 등)은 본 문서에서 제외했다. **비전 컨테이너 관련 사내 결정 전체(본인+팀원 포함)**는 [decisions.md](decisions.md)를 참조한다.
- **참고**: 내부 IP 주소는 보안 규칙상 생략하고 `pj_hyundai_steam/config/network/*.yaml` 참조로 표기한다.

---

## 1. 프로젝트 범위 · 표준 제품 정책 · 미들웨어

| 항목 | 결정 내용 | 결정 주체 / 시점 | 원문 근거 |
| --- | --- | --- | --- |
| 설치 대상·규모·일정 | 현대차 시트 3공장 31라인 / 작업분배기(커스텀) 1대 + 스팀용 양팔로봇 표준 제품 2세트 / **2027-01-11 통합 테스트 예정**, 2027년 설 연휴 설치 목표(공사 약 5일, 예상 `2027-02-06~`). AI 컨트롤러 미확보로 영훈님 선설치 후 후속 담당자 설치 진행. | 팀 공통 (`2026-12-16`~`12-22`) | Notion `[현대차 주름/31] 메인 페이지`, `12/22 데일리 스크럼`, `ENG-2151` |
| 인력·샘플 분배 | 디플로이팀 준원님이 제품화 업무 참여·지원 예정(컨셉 자료·레이아웃 메일 공유 후 일정 확정). 재질별 샘플은 택배 수령 후 울산·본사 분배 예정. | 팀 공통 (`2026-12-22`) | Notion `12/22 데일리 스크럼` |
| 표준화 범위 | **카메라셀은 커스텀(표준화 X), 로봇셀 2대는 플라잎 표준 제품 적용(표준화 O)**. 출시될 표준 제품의 임의 커스텀은 지양한다. (표준 제품은 이미지 스트리밍에 `moru`, 그 외 메시지 통신에 ROS 사용) | 이주성 (`2026-12-09`), 12/1 회의 | Slack `#_pj_현대차_주름` (`2026-12-09`), Notion `[현대차 주름] 개발 전 검토사항` |
| 분배기 미들웨어 | 분배기 구현 기술은 현장 상황에 맞춰 선택(이주성) → **안정화·양산 최우선으로 기존 32라인과 동일한 ROS 2 확정** (`moru` 보류). 컨트롤 매니저와 ROS 관련 혼선도 정리해 **ROS 기준으로 통일**. | 이주성 (`2026-12-09`), 오소진 (`2026-12-10`), `12/22` 스크럼 | Slack `#_pj_현대차_주름` (`2026-12-09`, `2026-12-10`), Notion `[현대차주름/31] ROS2, Moru 비교`, `12/22 데일리 스크럼` |
| OS · ROS 2 · DDS 버전 | **Ubuntu 24.04 (Noble)**, **ROS 2 Jazzy**, **Fast DDS 2.14.7-rc**, **`rmw_fastrtps` >= 8.4.5** (8.4.4 이하 executor 멈춤 결함 회피). | 조영훈 (`2026-12-08`, `2026-12-16`) | `ENG-2152`, `ENG-2153`, `pj_hyundai_steam` `tools/steam-install-deps.sh` (`origin/main` `666f706`) |
| 32라인 확대 전개·일반화 | 로봇 1대(32라인)·2대(31라인) 모두 **동일 SW + 설정/파라미터 변경**으로 적용 가능해야 한다. 로봇셀·RFID·카메라 개수와 구성은 코드에 하드코딩하지 않고 설정 파일(`config/common/cells.yaml` 등)에서 읽는다. | 조영훈, 12/1 회의 (`2026-12-01`~`12-08`) | `ENG-2025`, `ENG-2152`, Notion `개발 전 검토사항`, `분배기 소프트웨어 구성도` |
| 32라인 레포 분리 | 32라인 기존 레포는 32라인 양산용으로 유지하고, 31라인용 레포(`pj_hyundai_steam`, `plaif_steam_*`)를 새로 만든다(확대 전개 전 브랜치 혼용 실수 방지). | 조영훈 (`2026-12-08`) | `ENG-2152` |

---

## 2. 분배기 SW 아키텍처 · 프로세스·노드 구성 (조영훈)

### 2-1. 프로세스 · 패키지 · 노드 단위 (2026-12-19 현행)

| 패키지 | 실행 파일 / 노드 | 프로세스·역할 | 원문 근거 |
| --- | --- | --- | --- |
| `plaif_steam_plc_adapter` | `plc_adapter_node` | PLC Modbus TCP Slave, 신호 해석, RFID 판독 요청, **모든 셀** `JobPolicy` 작업 대상 판별(12/19 개정), `STATE` 작성. 시트 추적 안 함. | `ENG-2030`, `ENG-2156`, `ENG-2173`, `plaif_steam_plc_adapter` `a52ff7b` |
| `plaif_steam_rfid_reader` | `rfid_reader_node` | 요청 시에만(`rfid/read_seat_info`) 태그 204 byte 판독. I/F 모듈별 병렬, 동일 모듈 직렬. 연결 상태 토픽 없음. | `ENG-2157`, Notion `분배기 소프트웨어 구성도` |
| `plaif_steam_core` | `control_node` | `Control` + `CameraCell` + `RobotCell × N`을 **1개 프로세스 내 객체(함수 호출)**로 통합(12/16 개정). 시트 추적, 경로 보관, 셀 작업 지시, 판정 이벤트 발행. | `ENG-2158`, `ENG-2169`, `ENG-2170`, `ENG-2171`, `plaif_steam_core` `808309d` |
| `plaif_steam_core` | `gui_adapter_node` | 별도 프로세스. `control_node`의 `GuiReport`를 Panel PC 형식으로 변환·송신, overlay 이미지 파일 읽기, Panel PC 명령 전달. 장애 시 시트 흐름 비차단. | `ENG-2033`, `ENG-2158`, `ENG-2172` |
| `plaif_steam_core` | `production_record_node` | 별도 프로세스. `production_event` 수신 → `alarm.log` 및 `production_record.csv` 단독 기록, 최종 판정 확정. 장애 시 시트 흐름 비차단. | `ENG-2033`, `ENG-2158`, `ENG-2173` |
| `plaif_steam_msgs` | (노드 없음) | 패키지 간 공통 `msg`, `srv`, `action` 정의 전용. 상태·모드 값은 상수로 정의. | `ENG-2027`, `ENG-2154`, `plaif_steam_msgs` `8ca3aeb` |
| `plaif_camera`, `plaif_segmentation`, `plaif_polishing` | `plaif_vision_container` (composable 노드 3개) | **1개 프로세스(`plaif_vision_container`)** 안에 composable 노드 3개를 올려 이미지 데이터가 프로세스 밖으로 나가지 않게 구성. 촬영·주름 검출·로봇셀별 경로 계산·이미지 파일 저장 담당. | `ENG-2025`, `ENG-2026`, Notion `분배기 소프트웨어 구성도` |
| `plaif_steam_bringup` | (전체 launch, `line_31` 브랜치) | 전체 프로세스 기동, `robot_cell_count`, 노드별 respawn 담당. `systemd` 서비스(`plaif-steam.service`)가 이 launch를 실행. | `ENG-2152`, `ENG-2153`, `ENG-2160` |

- **통합 관리 GUI 분리**: 분배기 에픽(`ENG-2025`) 범위에서 제외하며 별도 repo·디렉터리로 빌드·배포 관리 (`ENG-2152`).
- **패키지·레포·노드 단위 및 네이밍** (`ENG-2025`, `ENG-2026`, `ENG-2152`, `ENG-2158`, `plaif_steam_core/README.md`):
  - **`1 pkg = 1 repo`** (`plaif_steam_` 접두어). 단, **`1 node = 1 pkg`는 아니다** (`plaif_steam_core` 1개 패키지에 노드 3개, `plaif_steam_msgs`는 노드 0개).
  - **비전 컨테이너 패키지 단위 위임**: 영훈님 최초 구상(`12/08~09`, `ENG-2025`, `ENG-2026`, Notion `분배기 소프트웨어 구성도` 표)은 `plaif_camera`·`plaif_segmentation`·`plaif_polishing`을 패키지 3개로 표기하고 `plaif_vision_container`를 프로세스(컨테이너) 이름으로 상정했다. 이후 `12/10` (`ENG-2152`)에서 "비전 컨테이너와 카메라·세그멘테이션·폴리싱은 담당자가 넣을 때 추가한다"며 비전 패키지 분할을 담당자 재량에 위임했고, `12/16~19` 확정 계약(`ENG-2031`, `plaif_steam_core`)은 외부 `camera/request_route` Action 경계와 단일 프로세스 원칙만 고정한다.
  - ROS 노드 이름 = 실행 파일 이름(`*_node`, 앞의 `plaif_steam_` 생략: `rfid_reader_node`, `plc_adapter_node`, `control_node`, `gui_adapter_node`, `production_record_node`, 2026-12-17 확정).

### 2-2. 로직·통신 분리 및 공통 런타임 규칙 (조영훈)

- **로직·통신 분리 및 디렉터리·빌드 규칙** (`ENG-2025`, `ENG-2152`, `ENG-2158`, `ENG-2169`, Notion `분배기 내부 인터페이스` `빌드와 설정 구조`, `plaif_steam_*` 3개 레포):
  - 레포 내부를 `core/`(ROS 비의존 C++ 로직)와 `ros2/`(통신 층)로 분리한다. 향후 `moru` 등 미들웨어 교체 시 통신 층(`RemoteLinkRos2`)만 교체한다.
  - **`core/` 모듈 격리**: `core/` 하위 폴더끼리는 서로 `#include` 하지 않고, 같이 쓰는 것은 `common/`에만 둔다(`ENG-2152`, Notion `분배기 내부 인터페이스`). 단, 실제 영훈님 3개 레포(`plaif_steam_core`, `plaif_steam_plc_adapter`, `plaif_steam_rfid_reader`) 구현에서는 `core/common/` 폴더 대신 `core/` 루트 직하에 공용 헤더(`types.hpp`, `remote_link.hpp`)를 두고 `core/` 전체를 `STATIC` 라이브러리로 빌드한다.
  - **패키지명 배제 및 단독 테스트**: C++ 로직(`core/`)에는 패키지 이름을 넣지 않으며, 빌드 스크립트에 `core/`만 ROS 없이 빌드하고 단위 테스트를 돌리는 단계를 둔다.
  - **`app/` vs `ros2/` 역할 분리**: 실행파일 기반 패키지에서 `main()`은 `ros2/`가 아니라 `app/`에 둔다(`rclcpp::init` → `plaif::logger::Configure` → Node 생성 → `spin` → `shutdown`). `ros2/`에는 비즈니스 판단 없이 ① 노드 조립 래퍼(`*_node`), ② ROS 2 엔드포인트 어댑터(`*_link_ros2` — `Service`/`Publisher`/`Subscription`/`Action`/`CallbackGroup`), ③ 메시지↔DTO 변환(`convert`) 3종만 평면 배치한다(`ros2/common/` 같은 하위 폴더 미사용).
  - **ComposableNode 컨테이너 예외**: `plaif_vision_container`는 `rclcpp_components/component_container_mt`에 플러그인 `.so`를 로드하는 방식이라 별도 `app/`이 불필요하며, 컴포넌트 `.so`와 `core` `.so`를 같은 `lib/`에 설치하면 `$ORIGIN` RPATH로 해석된다(실행파일은 `lib/<pkg>/`에 설치돼 `$ORIGIN` 단독으로 `lib/`의 `.so`를 찾지 못함).
- **31라인 노드 조립 표준** (`ENG-2169`, 2026-12-17):
  - `main`은 노드 객체만 생성 후 `spin`. 노드는 `RemoteLinkRos2`와 로직 객체 생성·소멸만 담당하고 설정을 직접 읽지 않으며 폴더 경로만 넘긴다.
  - 들어오는 요청은 로직이 생성자에서 `IRemoteLink` 콜백으로 등록(link는 로직을 모름). 설정은 사용하는 객체가 자기 파일을 직접 읽는다(생 포인터 대여 금지). 소멸자는 로직 먼저, link 나중.
- **스레드·콜백·QoS·상태 동기화 규칙** (`ENG-2156`, `ENG-2158`, `ENG-2169`, `ENG-2171`, Notion `분배기 내부 인터페이스`):
  - ROS timer 미사용(고정 스레드로 주기 관리). `control_node` 스레드는 `Control` 1 + `ProductLink` 로봇셀당 2(Modbus, TCP) + `executor` 1 고정(시트당 스레드 생성 없음; `CameraCell`·`RobotCell` 스레드 없음). `plc_adapter`는 PLC 폴링 스레드 1(`10 ms`) + 지그 상승 시 시트별 스레드 1(service 응답 대기 후 종료) + `executor` 1.
  - 콜백 그룹은 `Reentrant` 1개. 콜백은 값을 넘기고 바로 `return`(콜백 내 응답 대기 금지). 발행은 값을 만든 스레드가 수행.
  - 주기 토픽(`plc_report` 100 ms, `GuiReport` 500 ms, 값 변경 시 즉시 발행 병행)은 `best_effort`; 이벤트 토픽(`production_event`)은 `reliable` depth 10; 유실 불가 요청은 `service`. 메시지에 시각을 싣지 않으며 수신 측에서 오래된 값 검사를 하지 않는다.
  - 상태는 변경 즉시 + 주기 발행으로 동기화하고, 명령은 중복 수신 시에도 1회만 실행(상태 변화 없음). `lifecycle node` 미사용(장애 시 해당 노드만 respawn).
- **셀 상태(`CellState`) 및 노드별 세부 동작 규칙** (`ENG-2026`, `ENG-2030`, `ENG-2169`, `ENG-2170`, `ENG-2171`, `plaif_steam_core`/`plc_adapter`/`rfid_reader` `README.md`, Notion `분배기 소프트웨어 구성도`·`분배기 내부 인터페이스`):
  - `NONE(0)` / `READY(1)` / `RUNNING(2)` / `DONE(3)` / `ERROR(4)`, `MODE`: `MANUAL(0)` / `AUTO(1)`.
  - `CameraCell`은 기동 시 `READY`이며 `NONE`·`ERROR`로 전이하지 않는다. `RUNNING` 중 `seat_left`(바이패스)가 오면 `Release`를 예약해 `DONE` 직후 `READY`로 전이하며, 완료된 경로가 있으면 보관해 로봇셀에서 사용한다.
  - `control_node` 재기동 시 메모리의 시트·경로는 파일로 보존하지 않고 초기화된다(12/16~19 `ENG-2158`·`ENG-2173`; 경로 유실 시 `2802` NG 처리).
  - `RobotCell`·`ProductLink`: Modbus·TCP 단절 시 `1초`마다 재연결(실패는 최초 1회만 로그). 단절 시 `READY`는 `NONE`+`MANUAL`+`HOME=false`로 내리고 작업 중(`RUNNING`)은 유지한다. 작업 중 제품 `ERROR`(비상정지, `RECIPE_STATE` 4/5, 작업 중 `RECIPE_STATE != 1`) 시 진행 중 작업을 폐기하고 `2811`(`ironing_failed`) 발행(이후 뒤늦은 `reportResult`는 `resultCode=3`, 작업 없을 때 `getPhase`는 `resultCode=1`). `DONE` 중 제품 오류 발생 시 `DONE`을 유지하고 시트 이탈 뒤 `ERROR` 전이. 분배기는 제품 리셋 명령을 보내지 않으며(현장 수동 리셋·홈 복귀 시 `READY`), 분배 몫이 없는 로봇셀 결과는 `SUCCESS`로 본다. 로봇셀 1대 고장 시 통합 GUI 분배 파라미터를 바꾸면 카메라셀부터 적용된다(이미 촬영된 시트는 기존 경로 유지).
  - `plc_adapter`: `plc_report`가 `500 ms` 이상 미수신 시 해당 셀 `STATE=NONE` 기록(구현 예정). 기동 후 최초 PLC 연결 시 올라와 있는 지그는 새 도착으로 보지 않고, 재연결 시 이전 기억값과 다를 때만 새 도착 처리. 응답 대기 중 지그 하강 시 해당 시트 작업 폐기 후 다음 시트 즉시 시작. 프로세스 종료 시 응답 대기 중인 시트 완료 후 종료. 소스 고정 PLC 신호는 `jig_up`, `buffer_stopper_up`, `state`, `mode`, `home` 5종뿐이며 나머지 매핑은 `plc_register_map.yaml`로만 관리.
  - `rfid_reader`: 리더기 `TNLR-Q80-H1147` 3대 + I/F 모듈 `TBEN-S2-2RFID-4DXP`(2채널) 2대 기준. 실패 알람코드 `2501` 미연결 / `2502` 커맨드 타임아웃 / `2503` 모듈 에러 / `2504` 프래그먼트 타임아웃 / `2505` 길이 불일치 / `2506` 파싱 실패 / `2507` 태그 없음(재시도 없음) / `2508` 미정의 리더기 번호 / `2509` 응답 없음(`plc_adapter`) / `2599` UNKNOWN. 설정(`rfid.yaml`, `rfid_reader.yaml`, `rfid_tag_layout.yaml`, `rfid_tag_code_map.yaml`)은 요청 시 변경 감지 리로드(`alarm_codes.yaml`은 재시작).
- **로그·기록 소유권 및 기록 규칙** (`ENG-2173`, `2026-12-19`, `plaif_steam_core/README.md`):
  - `alarm.log`와 `production_record.csv`는 `production_record_node`만 단독 기록한다(`plaif_logger`가 멀티프로세스 동일 파일 쓰기를 보장하지 않음). `operation.log`는 31라인에서 미사용.
  - CSV 파일이 기준이며 기동·날짜 변경 시 당일 파일을 다시 읽어 이어 적고, 셀 구성 변경으로 헤더가 달라지면 기존 파일을 `.old`로 백업 후 새로 시작한다. `seat_id`가 비어 있으면(RFID 실패 등) 합치지 않고 매번 새 줄에 적고, 셀이 비어 있는 알람(PLC 단절·Safety)은 `alarm.log`에만 남긴다. 같은 시트의 같은 셀 중복 판정은 로그만 남기고 최초 값을 유지한다. `cells.yaml` 마지막 셀 칸이 채워지면 최종 판정이 확정되며, `final_code`는 해당 판정 대역에서 가장 앞 셀의 번호를 사용한다.

---

## 3. 솔루션 레포 · 빌드 · 설치 · 설정 · 브랜치 정책 (조영훈)

원문: `ENG-2152`, `ENG-2153`, `pj_hyundai_steam` `origin/main` (`666f706`) `README.md`, `pj_hyundai_steam.repos`, `tools/steam-build.sh`, `tools/steam-install-deps.sh`.

- **최상위 솔루션 레포 (`pj_hyundai_steam`)**:
  - 패키지 코드는 두지 않고 `pj_hyundai_steam.repos`(HTTPS URL; SSH PC는 `git insteadOf` 사용), `config/`, `tools/`만 커밋한다. `src/`, `build/`, `install/`, `log/`는 커밋하지 않는다.
  - `origin/main` 기본 6개 레포: `plaif_logger` (`hyundai-wrinkle`), `plaif_steam_bringup` (`line_31`), `plaif_steam_core`/`msgs`/`plc_adapter`/`rfid_reader` (`main`). 비전 컨테이너·카메라·세그멘테이션·폴리싱 레포는 담당자가 넣을 때 `.repos`에 추가한다.
  - `plaif_logger`는 `/usr/local`에 따로 설치하지 않고 `.repos`로 받아 솔루션과 함께 빌드한다 (`ENG-2153`).
- **개발 PC vs 양산 PC 분리**:

| 구분 | 개발 · 테스트 PC | 양산 PC |
| --- | --- | --- |
| 빌드 명령 | `pj_hyundai_steam/`에서 `colcon build` | `tools/steam-build.sh` (`steam-build`)만 사용 (`colcon build` 직접 실행 금지) |
| 빌드·설치 경로 | `build/`, `install/` (isolated) | `build-release/`, `/opt/ros2/plaif/` (`--merge-install`, `Release`) |
| 설정 디렉터리 | 레포 `config/` 직접 읽기 (`/etc` 미접촉) | `/etc/plaif/pj_hyundai_steam/` (`-DPLAIF_STEAM_CONFIG_DIR=/etc/plaif/pj_hyundai_steam`) |
| 실행 방식 | `source install/setup.bash` 후 `ros2 launch` | `systemd` (`plaif-steam.service`) |

- **설정 관리 규칙**:
  - `config/` 하위 분류: `common/`(공용: `cells.yaml`, `alarm_codes.yaml`, `safety_code_bits.yaml`, `seat_spec_codes.yaml`), `network/`(주소·배선), `params/`(주기·timeout), `policy/`(`job_policy.yaml`), `register_map/`, `rfid/`, `mock/`.
  - `config/`에는 기본값만 커밋한다(양산/SILS 튜닝값 커밋 금지). 양산 배포(`steam-build`) 시 `sudo`를 쓰지 않으며(`/opt/ros2/plaif`·`/etc/plaif/pj_hyundai_steam` 사전 권한 설정), `/etc/plaif/pj_hyundai_steam/`에 **없는 파일만** 복사하고 기존 파일은 건드리지 않는다(차이만 안내).
  - 설정 경로와 솔루션 이름은 한 군데에서만 정의한다. 패키지별 테스트 config는 각 레포 안에서 별도 관리하고, 통합 테스트·프로세스 간 연동용 mock config는 `config/mock/`에 둔다(구조 확정 후 첫 배포 뒤 `.gitignore` 추가 예정).
  - **기동 로그**: 모든 프로세스는 기동 시 읽은 설정 폴더(`PLAIF_STEAM_CONFIG_DIR`)와 **솔루션 버전**을 로그에 출력한다(런타임 리로드 시에도 로그).
  - 런타임 리로드 정책: `rfid_reader` 설정(`rfid.yaml` 등), `plc_adapter`의 `job_policy.yaml`, `control_node`의 `params/core_control.yaml`(주기는 1초 내, `vision.result_timeout_ms`는 다음 시트부터; `product` 묶음은 재시작)은 실행 중 변경 반영(잘못된 파일이면 이전 값 유지 + ERROR 로그).
  - mock(`mock_tben` 등)은 양산 PC에도 함께 설치하며, 프로세스는 mock 여부를 모르고 `config/network/` 주소로만 연결한다.
- **launch·브랜치·버전 규칙**:
  - 패키지별 `launch/<패키지명>.launch.py`는 자기 프로세스만 띄운다. 별도 `*_bringup` 패키지는 만들지 않는다(예외: `plaif_steam_bringup` 1개).
  - 브랜치: `main`(항상 빌드·동작하는 코드만; 테스트 없이 병합/push 금지), 작업 브랜치 `feat/`·`dev/`, `release`(현장 패치용). 원격 push 시 local branch를 전부 함께 push하지 않도록 주의한다.
  - 버전: 현장 배포 시 각 패키지에 태그를 달고, 태그를 고정한 `.repos`를 커밋해 솔루션 레포에 태그를 단다. 라인(31/32) 차이는 git이 아니라 `/etc` 설정에 둔다. `tools/` 스크립트는 통합 테스트 전까지 미사용.

---

## 4. 비전 컨테이너 외부 인터페이스 · 이미지 파일 · 알람 계약 (조영훈)

원문: `ENG-2026`, `ENG-2031`, `ENG-2033`, `ENG-2170`, `ENG-2172`, `ENG-2173`, `plaif_steam_msgs` (`8ca3aeb`) `action/RequestRoute.action`·`msg/CellRoute.msg`·`msg/SeatInfo.msg`, Notion `분배기 내부 인터페이스`·`알람 코드 리스트`.

### 4-1. `camera/request_route` Action 계약 (`RequestRoute.action`)

- **통신 주체**: Client = 분배기 `control_node` (`CameraCell`), Server = 비전 컨테이너 (`plaif_vision_container`).
- **메시지 구조**:
  - `goal`: `SeatInfo seat` (`string seat_id`, `uint8 model`, `uint8 drive_type`, `uint8 side`, `uint8 material`)
  - `feedback`: `uint8 stage` (`1` 촬영 / `2` 주름 검출 / `3` 경로 계산) — 각 단계 시작 시 1회 발행(분배기 구간별 tact 로깅용).
  - `result`: `uint8 error_code` (`0` 정상, 그 외 비-0 값은 컨테이너 담당자가 정의), `CellRoute[] routes` (`string cell` = `cells.yaml` 이름 `robot_1`/`robot_2`, `string route_json` = 해당 로봇셀 경로 JSON 문자열).
- **컨테이너 준수 사항 (2026-12-18~19 개정 현행)**:
  1. `goal` 수신 시 즉시 수락 여부를 응답하며, **처리 중에 온 `goal`은 거절**한다.
  2. `routes`에는 **로봇셀마다 하나씩** 넣는다(`robot_1`, `robot_2`). 왼팔·오른팔 작업영역 분할은 컨테이너 내부 책임.
  3. **실패(`error_code != 0`)해도 생성된 경로**(예: 측면 티칭 경로)가 있으면 `routes`에 싣는다. 분배기는 해당 경로를 보관해 로봇셀에 전달하되 최종 판정은 NG(`2604`)로 기록한다.
  4. **실패는 `succeed` + 비-0 `error_code`**로 끝낸다(`abort` 사용 시에도 반드시 비-0 `error_code` 설정; `0`이면 분배기가 "정상인데 경로 없음" `2605`로 판단).
  5. **`cancel` 요청을 수락**하고 작업을 중단해 `canceled`로 종료한다(이미 완료된 뒤라면 결과 반환 허용). `CameraCell`은 `60초`(설정값 `vision.result_timeout_ms`, 런타임 리로드 가능) 초과 시 `cancel`을 요청하며, 컨테이너의 답(`canceled` 또는 `result`)이 와야 `DONE`으로 전이하고 다음 시트를 받는다. 컨테이너가 끝내 답하지 않는 경우는 분배기에서 별도 처리하지 않는다.
  6. `route_json`은 제품 `DynamicPhase`의 `phase` 형식(`columns`, `blocks`) JSON이어야 한다(경로당 수백 KB ~ 1 MB 추정). 분배기는 내용을 보지 않으나 JSON 파싱 불가 시 `RobotCell`이 `StartJob`을 거절(`2803`)한다. 경로는 파일로 저장하지 않고 Action result로만 전달한다.
  7. `error_code == 0`인데 한 로봇셀 경로만 빠진 경우 카메라셀에서는 알람을 올리지 않고 해당 시트가 그 로봇셀에 도착했을 때 `2802`를 올린다.
  8. overlay 이미지는 `result`에 싣지 않고 파일로 저장한다.

### 4-2. 이미지 파일 저장 · 데이터 전달 · 알람 체계

- **컨테이너 저장 파일 규칙** (`ENG-2026`, `ENG-2031`, `ENG-2033`, `ENG-2172`, Notion `분배기 내부 인터페이스`):
  - RGB·마스크·overlay 이미지는 컨테이너가 파일로 저장하며 **쓰기 완료 후** Action 완료를 알린다. `control_node`는 이미지와 경로를 모른다.
  - 파일 이름은 `seat_id`로 시작하며, 같은 `seat_id`가 다시 들어오면 덮어쓴다.
  - 보관 정책: `jpeg`(GUI·디버깅용, `gui_adapter`가 읽음) **180일** 보관 후 로그 정리 스크립트 삭제 / `png`(추가 학습용 원본) 보관 기한 없음(사람이 수집 후 수동 삭제).
  - 영훈님 제안 overlay 경로(`RequestRoute.action` §6-나): `/plaif/logs/YY.MM/yymmdd/pictures/{seat_id}_overlay.jpeg`("32라인처럼" 표기, 컨테이너 담당자와 최종 합의 대상). *(검토 결과: 실제 32라인 운영(`4. 주름 검출과 모델`, `3. MAN GUI 화면` `12/17`, `man_gui@a7d8ad0`)은 `.jpg`(`/plaif/logs/YY.MM/YYMMDD/pictures/<seat_id>_{overlay,rgb,mask}.jpg`, overlay 90° CCW 회전) + `/plaif/logs/learning_image/{normal,snr,yml}/<seat_id>_*.png`를 사용하며, `plaif_steam_core@808309d` `GuiAdapterNode`는 아직 빈 스텁 상태라 `.jpg`/`.jpeg` 확정 필요)*
- **티칭·캘리브레이션·작업영역 전달** (`ENG-2026`, `[261207]`·`[261214]` 회의록, Notion `분배기 소프트웨어 구성도`):
  - 로봇셀별 티칭·캘리브레이션 값은 **파일로 공유**한다(통합 GUI가 쓰고 분배기는 읽기만 함).
  - 로봇셀별 작업영역은 통합 관리 GUI가 파라미터 파일로 관리(지정 구역 조합 선택 방식)하고 `plaif_polishing`이 읽는다.
- **분배기 알람 코드 & 최종 판정** (`ENG-2170`, `ENG-2173`, Notion `알람 코드 리스트`):
  - 4자리 코드(`config/common/alarm_codes.yaml` 기준): `0` SUCCESS / `1000번대` ERROR(수동 조치, NG) / `2000번대` NG(라인 지속) / `3000번대` PASS. 하위 3자리: `0~499` 로봇, `500~599` RFID, `600~699` 카메라·비전, `700~799` PLC, `800~899` 분배기 판단.
  - 비전 관련 분배기 알람: `2601` 연결 없음 / `2602` 요청 거절 / `2603` 시간 초과(취소됨) / `2604` `error_code` 비-0 / `2605` `error_code` 0인데 경로 비어 있음.
  - 최종 판정 규칙(`ENG-2173`): 셀 결과 중 하나라도 1000·2000번대면 `NG`, 아니고 하나라도 3000번대면 `PASS`, 전부 `0`이면 `SUCCESS` (예외 없음). 작업 대상 아님(`3801`~`3803`)은 12/19부터 모든 셀에서 `plc_adapter`가 판별하므로 `2802`는 "작업 대상인데 경로 없음" 단일 의미.

---

## 5. 제품(AI 컨트롤러) · `WrinkleRouter` TCP · `DynamicPhase` 계약 (안효천 · 태영 · 조영훈)

원문: `ENG-2018`, `ENG-2021`, `ENG-2024`, `ENG-2044`, `ENG-2045`, `ENG-2072`, `ENG-2171`, `ENG-2179`, `ENG-2529`, `ENG-2530`~`2534`, `ENG-2555`, `ENG-2560`, `sw_plaif_studio_be` PR #293 (`2026-12-22` `develop` 머지), Notion `[현대차 주름] 제품, 분배기 간 인터페이스` 및 첨부 `wrinkle-router-tcp-protocol.html`.

- **제품 런타임 동적 블록 추가** (**안효천** `ENG-2072` 2026-12-17, **태영** `ENG-2529`·`sw_plaif_studio_be` PR #293 2026-12-22 `develop` 머지):
  - Plaif Studio 백엔드에 2개 블록을 추가한다: ① `[Socket]`(TCP로 JSON 수신), ② `[DynamicPhase]`(미리 비워 둔 일반 단계를 런타임 `phase` JSON으로 채워 실행; 단계 흐름 설정은 티칭, 내부 블록만 동적 채움). PR #293으로 `WrinkleRouter` TCP 플러그인(`GET_PHASE` `parameterIds` 포함), `DynamicPhaseFilled` SignalR, `GET /api/dynamic-phases/{recipeId}`(`ENG-2560`), DB/파일 로깅(`ENG-2555`)까지 `develop`에 구현·머지 완료.
- **분배기 ↔ 제품 통신 역할·시점** (**조영훈** `ENG-2018`, `ENG-2021`, `ENG-2171`, `ENG-2179`, Notion `개발 전 검토사항`):
  - **Modbus TCP**: 분배기 = Master, 제품 = Slave(포트 `502`, unit id `1`). Polling 10 ms, HEARTBEAT 1초 주기 / 5초 단절, 응답 timeout 1초.
  - **TCP/IP**: 분배기 = Server(포트 `6000` 공통, 로봇셀별 IP 대역으로 구분 — `config/network/product.yaml`), 제품 = Client.
  - **정상 시퀀스**: `JOB_START=1`(Modbus) → 제품 `getPhase` 요청(TCP) → 분배기 `jobId`(= `seat_id`) + `phase` 응답(TCP) 후 `JOB_START=0` → 제품 실행 후 `reportResult`(TCP) → `HOME=1`(Modbus) 시 `DONE`. (경로 수신 후 동작 시작은 별도 Modbus 트리거 — `2026-12-02` 조영훈 Notion `개발 전 검토사항` 댓글)
  - `BUTTONS`는 레지스터 1개에 bit로 올리고(제품 측 제안), `FT`·`STEAM`은 레지스터를 나눈다 (`ENG-2179`, `ENG-2211` 시스템 파라미터 노출 연동).
- **`WrinkleRouter TCP 프로토콜 v1` 구현 규약 & `phase` JSON 규칙** (**Application 팀(태영·효천)** `wrinkle-router-tcp-protocol.html`, `ENG-2529`, `sw_plaif_studio_be` PR #293):
  - **프레임**: 4바이트 `uint32` big-endian 길이(본문 바이트 수) + UTF-8 JSON(BOM 없음). 길이 `0` 또는 `MaxMessageBytes`(기본 **4 MiB = 4,194,304 바이트**) 초과 시 연결 종료. 응답 timeout 기본 `10,000 ms`. 한 연결에 요청 1건씩, 서버 선송신 금지.
  - **명령**: `type=100` (`getPhase`, `GET_PHASE`) / `type=200` (`reportResult`, `REPORT_RESULT`). `reportResult` 수신 전까지 재요청 시 동일 `jobId`·`phase` 반환(상태 변화 없음); 동일 `jobId`의 중복 `reportResult`에도 `resultCode=0` 응답.
  - **`phase` JSON 제약** (`ENG-2529`, 프로토콜 6장):
    - `columns`만 사용(컬럼 간 병렬 실행; 분배기 초안 4컬럼 = 왼팔 이동, 오른팔 이동, 왼팔 스팀 DIO, 오른팔 스팀 DIO — Notion `제품, 분배기 간 인터페이스`).
    - 흐름 필드(`nextId`, `nextPhaseConditions`, `validation`, `blockErrorPhase`) 값 입력 시 거부.
    - 컬럼·블록 `id` 필수·고유·레시피 블록과 비충돌·예약 구분자 `::` 금지; `library`/`template` 거부; `result` 무시.
    - 허용 `kind` 19종: `moveJ`, `moveP`, `moveL`, `stepL`, `moveW`, `moveJ_WholeBody`, `dhGripper`, `magneticGripper`, `dio`, `handGuiding`, `parameterWrite`, `timeWait`, `valueWait`, `syncWait`, `branchJump`, `flag`, `stop`, `messageBox`, `logWrite` (`socket`, `Modbus`, `AISA`, `Training`, `phaseStop`, `dynamicPhase` 등 거부).
    - 블렌딩은 같은 컬럼 연속 이동 블록의 `group-id`로 지정; 컬럼 간 동기화는 같은 `name`의 `syncWait`로 지정; 포즈는 직접 값 또는 `{ "poseId": "..." }` 참조; 새 Parameter 생성 불가.
- **Recovery · 유량제어 책임** (**조영훈**, `ENG-2024`, `ENG-2044`, `ENG-2045`, 12/1 회의):
  - **자동 복구**: 시트 다림질 경로 역순 복구(Staging까지)는 **분배기**, 그 뒤 Ready Pos·Home Pos 복구는 **제품** 담당(`ENG-2024`, `ENG-2044` 2026-12-08 조영훈 댓글; 상세 레지스터 규약은 `ENG-2179` 협의 중).
  - **유량제어**: 기본 토글 및 Ratio 제어는 **제품** 담당(표준화 쪽에서 노드 도착 시 토글 구현 가능), 오소진 제안 비례제어 솔밸브는 테스트 후 적용 여부 결정(`ENG-2045` 2026-12-08 조영훈 댓글; 단, `2026-12-14` SMC Korea 메일 회신에서 수증기용 비례 솔레노이드 밸브 불가 확인 및 다중 밸브 단계 제어 제안, 효신전기 문의는 미회신).

---

## 6. 다림질 작업방식 · 경로 생성 · AI 모델 · 통합 GUI (팀 회의 · 최승준 · 안효천 · 손영석)

- **다림질 방식 = A안 확정** (`[261215] 회의록 (다림질 방식)` 참석: 손영석·조영훈·이창준·박재우·안효천·최승준·배인철, `ENG-2451` 손영석 기안):
  - **A안 채택**: `카메라셀 → 로봇셀 1 → 로봇셀 2` (카메라셀 맨 앞 배치 + 두 로봇셀 반반 분담; J6 과꺾임 방지, 양팔 충돌 최소화, 생기팀 요청 초반 주름 계측 가능).
  - 12/1 회의 기본 컨셉(`개발 전 검토사항`, 최승준 공유): 주름 부위 반복 다림, 한 셀은 쿠션+옆판·다른 셀은 등받이+옆판(볼스터·커브는 양팔 동시), 손목 꺾임 전/후를 셀로 분리.
- **부위별 경로 생성 & 저작 방식** (`[261215] 회의록`, 최승준 추천·채택):
  - **쿠션 정면부 · 등받이 정면부**: **c안** — 면(Surface) 기반 저작(`seat-lane-author` 개편) + 툴 폭 고려 주름 마스크 기반 동적 경로 생성.
  - **커브 · 볼스터**: **b안** — 선(Line, 구역당 점 2개) 기반 저작 + 지정 선 기반 경로 생성.
  - **외곽 · 측면 (카메라 사각지대)**: 기존 **CAD 기반 티칭** 경로 유지.
- **초벌 다림질 정책** (`[261215] 회의록`, `ENG-2451`, `12/21 데일리 스크럼` 최승준):
  - 기본적으로 초벌 없이 국소 영역(주름 검출 부위) 동적 다림 위주로 진행하되, 품질 미확보 시 초벌을 적용할 수 있도록 시스템 구성(국소+전체 혼합 기준은 추후 결정).
- **동적 플래너 SILS 검증 및 설계 기준** (`ENG-2430`, `ENG-2496`, `pj_wrinkle_demo@bf2ff6a`, Slack `12/18`·`12/21` 최승준):
  - SILS 34/34 셀 `<= 27s` 택트 통과(최대 `26.911s`, `300 mm/s`, 최소 2패스, 횡방향 연속 밀착 슬라이드), 플래닝 시간 `25.8~28.9s → 17.8~18.0s`(목표 `15s` 최적화 진행; rev4 툴 STL·테스트베드 `T_base` 재확인 및 `12/27` 실기 기술 검증 예정). 전 플랜 백킹 플레이트 시트 접촉 허용, 눌린 상태 대기 금지 + `sync_time` 페어링 하강, URDF→DH 충돌 보정 적용. `ENG-2451` 양산 경로 생성 로직 포팅 일정은 `12/28~01/08`.
- **주름 검출 모델** (`12/17`·`12/21 데일리 스크럼`, `ENG-2565`, `ENG-2572`, `ENG-2575`, `ENG-2583`, Slack `12/15`·`12/18` 최승준·헌낭):
  - 모델 업무는 최승준 → 헌낭 인계, `s340_labeled_20261215`(342 Zivid Normal+SNR) 보정·재학습 진행(목표 `12/27`; `ENG-2584` 중간 F1 0.77/Dice 0.56). 개발용 mock weight `wrinkle_1216_best.pt`(837 MB) 전달 완료(`ENG-2565` `12/22` 완료, 스펙 유지 전제).
  - **16-bit normal/SNR 인코딩·정규화 필수 일치**(`ENG-2583`, `ENG-2575`): `code = round(snr * 32) + 1`, 배포 추론에서 `normal = (n + 1) / 2`, `SNR = clip(snr / 128)` 적용 필수. 노출 보정 `CoTF → MSLTNet`(MIT, `ENG-2572`) 교체 검토 중. *(참고: `12/15` 최승준 Slack은 `12/27` 전 ONNX 산출 언급)*
- **모션 테스트 · 도달 범위 · 에이징** (`12/22 데일리 스크럼`):
  - 승준님과 구성한 테스트베드에서 기본 모션 동작 확인 완료(추가 확인: 시트 캘리브레이션, 시트 고정, 힘 제어, 다림질 동작).
  - 쿠션 아래·앞부분 뒤집힘 구간 등 도달 한계 구간은 **툴 교체보다 다림질 방식과 모션 변경으로 대응하는 방향**.
  - 로봇 간 거리는 현재 수준 유지 가능 판단; 동작 중 떨림은 컨트롤 매니저와 동작 거리·속도 설정 확인 필요.
  - 모션 반복 테스트용 에이징 기능 구현 필요(세팅 전 작업 구역 접근 제한 및 대표 승인 전제).
- **통합 GUI 및 GUI 3종 구분** (`[261214] 회의록`, `ENG-2074`, `12/16` 안효천·`12/18` 조영훈·`12/21` 황교식 Slack, `12/22 데일리 스크럼`, `26.12.21 주간회의`):
  - GUI 3종: 제품 티칭팬던트 GUI(고객 미제공) / 통합 GUI(PLAIF 내부용 — `man_gui` + `seat-workbench`(`lane-author`, `seat-calib`, `camera-calib`) 통합 추진; **담당 분장 확정: 황교식 = 통합 GUI, 안효천 = 양팔로봇 제품**) / 패널 PC GUI(고객용).
  - **배치 확정**: 통합 GUI 서버는 **분배기 PC에서 별도 `systemd` 서비스**로 실행하며, Panel PC는 GUI + 기존 패널 앱을 실행한다(`12/18`·`12/21` Slack).
  - 통합 GUI 포함 범위: 신규 면 티칭 + 기존 경로 티칭, 분배기 연동 테스트(캡처·세그멘테이션·경로생성·로봇제어), 컨베이어↔카메라/로봇 캘리브레이션, 파라미터 수정·저장, 양산 현황 조회, 로봇셀 1·2 구역 조합 선택, 수동 모드(전체/생성/임의 경로 선택 및 분배기 경유 Zivid 제어). 로그 분석 기능은 보류.
  - 승준님·교식님 공동 단일 툴 개발 예정(목표 `01/08~10`, UI는 `12/22` 주 확정 가능성).
- **비전 규약 및 구현 현황** (`12/22 데일리 스크럼`): 비전 컨테이너 및 기본 I/O 구현 완료, 외부 오류 코드 전달 및 내부 주요 동작 구조 확정. 카메라·추론·폴리싱 하위 규약만 추후 변경 가능.

---

## 7. PLC · Safety · HW · 전원 · 레이아웃 결정 (배인철 · 손영석 · 박재우 · 조영훈 · 김경환)

- **PLC 연동** (**조영훈**, `ENG-2018`, `ENG-2178`, Notion `PLC 인터페이스`, Slack `2026-12-01`):
  - DIO 직결이 아닌 **Modbus TCP** 합의(홍진 PLC = Master, 분배기 `plaif_steam_plc_adapter` = Slave, 포트 `1502`, unit id `1`).
  - Holding(PLC→PLAIF)을 Input(PLAIF→PLC) 동일 주소에 미러링; HEARTBEAT 1초 주기 / 5초 단절 판정(PLAIF 알람 `1701`, PLC 측 ERROR + 경광등·스피커 수동조치 협의).
  - "모든 AI 컨트롤러에 Modbus 직접 연결" 제안은 취소(`PLC ↔ 분배기 ↔ 로봇셀` 유지, `개발 전 검토사항`, Slack `2026-12-01` 조영훈 검토, `12/02` 안효천 취소 확정).
- **Safety 신호 배선 (2026-12-14 변경 → 12/21 수량 확정)** (**배인철 PM 결정**, **손영석** `ENG-2135` 댓글, **박재우** `26.12.21 주간회의`):
  - 안전장치 배선(안전매트, 안전펜스, 라이트커튼, EMO×2)은 **홍진 PLC에 연결**하고, 홍진 PLC가 안전신호(Safety Output)를 **로봇당 DI 1개**로 전달해 **제품화 Control Manager가 DI로 정지**를 담당한다(배인철 PM 2번안 결정, `26.12.21 주간회의` 박재우 로봇당 DI 1개 확정; 기존 12/7 "RB Controller SafetyBoard 직렬 직결"안 및 `[261214]` 12/17 단일 컨트롤러 대비 "R1 2개 / R2 2개" 임시안 정리).
  - 상세 Safety 원인은 홍진 PLC가 Modbus `SAFETY_CODE` bit로 분배기에 전달해 알람(`1711`~`1716`) 기록.
  - 안전센서·EMO 감지 시 로봇셀 1·2 모두 정지, 물리버튼의 정지 버튼은 해당 셀 로봇만 정지(**조영훈** Slack `2026-12-16`, `12/16 데일리 스크럼`).
  - 물리버튼은 로봇셀마다 1세트(32라인 동일)를 2-in-1 로봇 컨트롤 박스 IO에 결선; 카메라셀은 물리버튼 없이 컨베이어 PLC 버튼 공유(`ENG-2019`, `[261207]`, `HW 구성도 및 운영안`).
- **PC · 네트워크 · 렉 · 전원 · 기구 · HW 입고**:
  - **분배기·예비 PC 사양** (**조영훈** `2026-12-14` Slack & Notion `네트워크 인터페이스`·시트): 제품 PC(`i5-13400F`, SSD 256GB, 600W 등)와 동일 기반에 **RAM 32GB(16GB×2, 제품 대비 +16GB), HDD 2TB, RTX 5060 8GB** 구성(제품 PC는 GPU·추가 NIC 제거; Zivid 2+ LR110은 2.5GbE 전용 연결). 예비 PC에 분배기 SW를 사전 설치해 고장 교체 대비.
  - **분배기 네트워크 확장 = B안(허브 2대 사용, PCIe 4포트 LAN 카드 미사용)** (**손영석** `2026-12-11` Notion 댓글: A안 슬롯 공간 부족; Slack `12/10` 허브 2대, `12/11` 분배기 쪽 1 ASSY 통합).
  - **컨트롤러 렉 2대** (**박재우**, `ENG-2124`, `ENG-2129`, `12/11 데일리 스크럼`): 12/1 3대안 → 12/8 **렉 2대**로 변경(렉 1: 1호기 2-in-1 + 로봇셀1 AI + 분배기 AI / 렉 2: 2호기 2-in-1 + 로봇셀2 AI; 배전반은 랙당 1개).
  - **1차 전원(UPS)**: 분배기·로봇1·로봇2 **3회선(회선당 20A 기준, 공장동 차단기 15A/20A)** 요청으로 현대 측 1차 협의(**손영석·배인철·김경환**, `12/11`·`12/16 데일리 스크럼`, Slack `2026-12-16`).
  - **케이블·팔 번호·스팀다리미 툴·HW 입고**: 케이블 고정은 **새들**로 변경(31·32라인 통일, `12/11` 손영석), 로봇 케이블 10m 적합(최대 7.65m)·FT 케이블 10m 필수(최대 8.75m, `12/21` 박재우 Slack). 팔 번호는 주름 공정 기준(로봇 1 = 오른팔, 로봇 2 = 왼팔) 통일(`12/11 데일리 스크럼` — *노션 페이지 하단에 자동 받아쓰기 부정확 가능성 명시, 원문 녹취 미첨부*). 스팀다리미 툴은 3D 프린팅 간섭 시험 후 1월 초 가공품 발주(판 길이 `127→160 mm`, SMC VX2 기준 등 — **박재우** `ENG-2138`~`2143`, Slack `12/16`). 테스트베드 Zivid 장착·배선 완료(`ENG-2148` `12/21`). 실전 HW 입고 일정(**김경환** Slack `12/17`, `ENG-2469`): Panel PC 입고 완료, Zivid 케이블 `12/21` 주, AI 컨트롤러 4대 `2027-01-11`, Zivid·키오스크 1월 중순.
  - **스테이션 수량 및 레이아웃 (2026-12-22 변경 — 사내 확정, 현대 검토 대기)**: 기존 5스테이션 2버퍼안(`R2-B-B-R1-Cam`, `12/16`·`12/21`)을 폐기하고 **3안 4스테이션(`로봇셀 2 – 로봇셀 1 – 버퍼 – 카메라셀`, 간격 1800/1100/1100 mm, 로봇 간 버퍼 없음)**으로 사내 확정 및 PPT 갱신(**박재우·배인철·손영석**, Slack `#_pj_현대자동차_ai_스팀_31라인` `2026-12-22 11:51~13:28 KST`; 현대 최종 검토 대기). 기존 안전펜스·렉 기준(`4,350 mm` / 비전부스 포함 약 `5,311 mm`, 깊이 `1,700 mm+`, 렉 2대 펜스 안 양 끝 / IO 함체 펜스 밖)은 현대 협의 결과에 따라 조정 가능.
  - **사내 원단·온도 테스트**: 협력사 연말 휴무로 12월 4주차 현장 스팀 작업 대신 본사 필립스 스팀다리미 + 해도사 커버로 원단·온도별 테스트 후 다음 주 1차 공유, 울산지사 동일 다리미 1대 구비(**배인철·최승준**, `12/21 데일리 스크럼`).

---

## 8. 크로스체크: 변경 이력(구안 → 현행) 및 원문 간 상충 · 미확정 항목

### 8-1. 원문에서 변경된 결정 (구 문서 주의)

| 항목 | 구안 (초기 문서) | 현행 확정본 | 변경 시점 / 출처 |
| --- | --- | --- | --- |
| `plaif_steam_core` 프로세스 수 | `control`, `cameracell`, `robotcell_N`, `gui_adapter`, `production_record` 별도 프로세스 5종 (`ENG-2026`, `ENG-2027`, `ENG-2152`) | `control_node` 1개에 `Control`+셀 객체 통합(함수 호출) + `gui_adapter_node` + `production_record_node` 총 3개 | `2026-12-16`~`19` (`ENG-2158`, `ENG-2169`, `plaif_steam_core` `808309d`) |
| `JobPolicy` 작업 대상 판별 셀 | 카메라셀에서만 판별 (`ENG-2156` 초기, Notion `노드 R&R`, `config/policy/job_policy.yaml` 구 주석 잔존) | **모든 셀**에서 판별(제외 시트는 전 셀 `3801`~`3803` PASS, `2802`는 경로 누락 NG 전용) | `2026-12-19` (`ENG-2030`, `ENG-2156`, `ENG-2173`, `plc_adapter` `a52ff7b`) |
| `RequestRoute` 타임아웃·취소·routes | 30초, `cancel` 거절(미사용), 몫 없는 로봇셀 제외 (`ENG-2031` 초안) | **60초**, `cancel` 요청 및 컨테이너 `canceled` 응답 필수, 로봇셀마다 1개씩 포함 | `2026-12-18`~`19` (`ENG-2031`, `ENG-2170`, `plaif_steam_msgs` `8ca3aeb`) |
| `control_node` 재기동 시 경로 영속화 | 경로를 파일로 보관 (Notion `분배기 노드 R&R` 12/08 본문) | 파일로 남기지 않음(메모리 소실, 라인 위 시트는 `2802` NG) | `2026-12-16`~`19` (`ENG-2158`, `ENG-2173`, Notion `Core 패키지` 토글) |
| Safety 신호 배선 · DI 수량 | 안전센서를 각 로봇 컨트롤러 SafetyBoard에 직렬 직결 (`ENG-2020`, `[261207]`); `[261214]` 12/17 임시 R1 2/R2 2 | **홍진 PLC 연결 → 로봇당 DI 1개 출력 → 제품 Control Manager가 정지 담당** *(구 표현이 Notion `HW 구성도 및 운영안`·`PLC 인터페이스` 본문에 일부 잔존)* | `2026-12-14` (`ENG-2135`, `[261214]`), `2026-12-21` (`26.12.21 주간회의` 박재우 DI 1개 확정) |
| 컨트롤러 렉 수량 | 렉 3대 (`[261201]` 기술 컨셉) | **렉 2대** (분배기 AI를 1호기 렉에 합침) | `2026-12-08` (`ENG-2124`, `ENG-2129`) |
| 스테이션 수량 · 버퍼 배치 | 5스테이션 2버퍼 `R2-B-B-R1-Cam` (`12/16`, `12/21`) | **3안 4스테이션 `R2-R1-B-Cam`** (1800/1100/1100 mm, 로봇 간 버퍼 없음, 사내 확정·현대 검토 대기) | `2026-12-22` (Slack `#_pj_현대자동차_ai_스팀_31라인` 박재우·배인철·손영석) |
| `[DynamicPhase]` · `WrinkleRouter` | TCP 프로토콜 초안 (`12/17~18`, `ENG-2529`) | `sw_plaif_studio_be` PR #293 **`develop` 구현·머지 완료** (`GET_PHASE` `parameterIds`, reload API, DB/파일 로깅 포함) | `2026-12-22` (`sw_plaif_studio_be` PR #293, `ENG-2555`, `ENG-2560`) |
| 비전 관련 구 에픽 | `ENG-2149` 별도 비전 에픽 | `ENG-2149` 취소 → `ENG-2025`·`ENG-2446`으로 통합 | `2026-12-15` (`ENG-2149` 조영훈) |

### 8-2. 미확정(추가 합의 필요) 항목

- **비전 컨테이너 ↔ 분배기** (`ENG-2031`, `ENG-2172`, `RequestRoute.action`): 컨테이너 `error_code` 세부 값 목록(현재 비-0 전부 `2604`), overlay `.jpg`(32라인 실제) vs `.jpeg`(영훈님 제안) 및 원본 `.png` 저장 경로·명명 규칙, `pj_hyundai_steam` `tools/steam-install-deps.sh`(`rclcpp_components`·CUDA) 정렬.
- **비전 컨테이너 내부 · 모델**: `plaif_camera` ↔ `plaif_segmentation` ↔ `plaif_polishing` 간 세부 인터페이스, `polishing`(가칭) 최종 명칭, 최종 가중치 납품 포맷(ONNX vs PyTorch `.pt`) 및 `CoTF→MSLTNet` 교체 여부, 통합 GUI 수동/테스트 연동 경계.
- **실물 장비 확인 항목** (Notion `RFID 패키지`·`PLC Adapter 패키지`): `rfid_reader` Tag present 레지스터 주소·bit 및 대기 시간 `250 ms`, `plc_adapter` 최초 연결 시 PLC의 HEARTBEAT·신호 쓰기 순서.
- **분배기 ↔ 제품** (`ENG-2179`): `COMMAND` 동작 코드, `ROBOT_STATE` 값, 문자열 제품 알람 전달 방식, `JOB_ACTIVE`·`CURRENT_STEP`·`POSE` 단위/표현, Drain 중 Jig Up 인터럽트, 자동복구 상세, Socket 생애주기, 10 ms Polling·502 포트·4 MiB 상한 조정 가능 여부.
- **분배기 ↔ 홍진 PLC** (`ENG-2178`, `12/28` 주 협의 예정): `SAFETY_CODE` 확정 bit 목록, 컨베이어 수동/패스 인터락, 작업 중 수동 전환 동작.
- **다림질·운영·HW** (`[261215] 회의록`, `12/11`·`12/21`·`12/22`, `ENG-2172`): 로봇셀 1·2 구역 분배 기준, 국소/초벌 혼합 기준, `GuiReport` 필드 및 Panel PC 명령 전달 경로, 4스테이션 3안(`R2-R1-B-Cam`) 현대 최종 승인 및 `cells.yaml` 영향, 1차 전원 회선당 최종 용량(15A/20A), 2-in-1 → 단일 컨트롤러 2대 실제 교체 여부(전원상 문제없으나 주성님 확답 전), 비례제어 솔밸브 대안(SMC 불가 확인, 효신전기 회신 대기).
