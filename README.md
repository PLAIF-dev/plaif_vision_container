# plaif_vision_container

31라인 분배기용 단일 저장소 · 7패키지 ROS 2 `rclcpp_components` 비전 컨테이너 레포.
기능별 독립 패키지로 `CMakeLists.txt`·`package.xml`을 분리하고, 실행 시점에 표준 `rclcpp_components::component_container_mt` 단일 프로세스로 4개 `ComposableNode`를 묶어 `use_intra_process_comms=true`로 구동한다.

## 패키지 구성 (1 repo · 7 packages)

| 경로 | 패키지명 | 역할 |
| --- | --- | --- |
| `msgs/` | `plaif_vision_msgs` | 컨테이너 내부 노드 간 `.msg`/`.srv` 정의 (`FrameHandle`, `QueryPayloadSize`, `RequestCapture`, `RequestSegmentation`, `RequestPolishing`, `WriteBlock`, `ReadBlock`) |
| `storage/` | `plaif_vision_storage` | `SHARED` 라이브러리(공개: ROS 비의존 `interface/{block-storage,block-accessor}.h` + `storage-config.h` 및 Composition Root `block-storage-factory.h`, 구현체 `BlockStorage`/`BlockAccessor`/`SlotStore`는 `storage/src/` 비공개 `NO_EXPORT`, `rclcpp::Service`/`Client`·`CallbackGroup`, `std::thread` 0개, `-fvisibility=hidden`, `S1`–`S10`; `PLAIF_VISION_BUILD_ROS2=OFF` 시 `block-storage-factory.h` 미설치·헤더 전용 `INTERFACE` + `slot-store-test`) |
| `container/` | `plaif_vision_container` | `component_container_mt` 실행 launch([plaif_vision_container.launch.py](container/launch/plaif_vision_container.launch.py)) 및 컴포지션 통합 테스트(`P0-A` A9·A10·A13·A15) |
| `node/coordinator/` | `plaif_vision_coordinator` | `CoordinatorNode` (`plaif::logger::Configure("vision")`, 기동·종료 로그, `VisionEndpointRos2`, `VisionControllerV1`, `FrameManagerV1`, 내부 ROS 2 클라이언트 3종) 및 단위·액션 서버 테스트 |
| `node/camera/` | `plaif_vision_camera` | `CameraNode` (Zivid) 컴포넌트 및 서비스 서버 (`vision/camera/{query_payload_size,capture}`, `plaif_cuda` 미사용) |
| `node/segmentation/` | `plaif_vision_segmentation` | `SegmentationNode` 컴포넌트 및 서비스 서버 (`vision/segmentation/{query_payload_size,segment}`, `plaif_cuda` 조건부 의존) |
| `node/polishing/` | `plaif_vision_polishing` | `PolishingNode` 컴포넌트 및 서비스 서버 (`vision/polishing/plan`, `plaif_cuda` 조건부 의존) |

루트 `CMakeLists.txt`와 `package.xml`은 두지 않아 `colcon`이 7개 패키지를 자동 탐색한다. 각 패키지는 자기 의존성만 직접 `find_package`한다.

## 빌드 (`pj_hyundai_steam` 정책)

사내 외부 의존성(`plaif_cuda`, `plaif_logger`, `plaif_steam_msgs`)을 `pj_hyundai_steam.repos`로 함께 받아 `colcon build`로 일괄 빌드한다(`ENG-2046`). 기본 빌드는 GPU 워커 패키지(`plaif_vision_segmentation`, `plaif_vision_polishing`)에서 `plaif_cuda`(CUDA Toolkit `13.2.2` 정확 고정)를 필수로 요구한다(`plaif_vision_camera`/Zivid는 `plaif_cuda` 미사용). 개발 PC에서는 옵션 없이 빌드하면 `PLAIF_STEAM_CONFIG_DIR`이 자동으로 `pj_hyundai_steam/config`를, `PLAIF_STEAM_DATA_DIR`이 `pj_hyundai_steam/data`를 가리키며, 양산 PC에서는 `tools/steam-build.sh`가 `/etc/plaif/pj_hyundai_steam`과 `/plaif/data`를 전달한다.

```bash
cd pj_hyundai_steam
mkdir -p src
vcs import src < pj_hyundai_steam.repos
colcon build --packages-up-to plaif_vision_container
source install/setup.bash
ros2 launch plaif_vision_container plaif_vision_container.launch.py
```

CUDA가 없는 개발 PC에서 비전 컨테이너 기동·액션서버·로그만 확인할 때는 `plaif_cuda`를 제외하고 `-DWITHOUT_CUDA=ON`으로 빌드한다.

```bash
colcon build --packages-ignore plaif_cuda --cmake-args -DWITHOUT_CUDA=ON
```

ROS 2 없이 `storage/`(`plaif_vision_storage`)를 단독 빌드·설치한 뒤 `-DCMAKE_PREFIX_PATH`로 `plaif_vision_coordinator` 코어 로직과 단위 테스트만 단독 빌드할 수 있다.

```bash
cmake -S storage -B build-storage -DPLAIF_VISION_BUILD_ROS2=OFF -DCMAKE_INSTALL_PREFIX=install-storage
cmake --build build-storage -j 4
cmake --install build-storage
cmake -S node/coordinator -B build-core -DPLAIF_VISION_BUILD_ROS2=OFF -DCMAKE_PREFIX_PATH="$PWD/install-storage"
cmake --build build-core -j 4
```

## 문서

- [비전 컨테이너 사내 결정 전체 (증분)](doc/decisions.md)
- [31라인 팀(타인) 확정 결정 정리](doc/team-decisions.md)
- [아키텍처 요약](doc/ARCHITECTURE.md)
- [미결 항목](doc/open-items.md)
