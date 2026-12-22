# plaif_vision_container

31라인 분배기용 단일 프로세스 ROS 2 비전 컨테이너(`ComposableNodeContainer`) 패키지.
현재 단계에서는 **의존성 구성(`CMakeLists.txt`, `cmake/`, `package.xml`)**, **4 ComposableNode 런치 구성([plaif_vision_container.launch.py](launch/plaif_vision_container.launch.py))**, **`coordinator` 코어·ROS 2 인터페이스 골격(`node/coordinator/core/`, `node/coordinator/ros2/`)**, 그리고 **사내 확정 결정 문서([doc/decisions.md](doc/decisions.md))**를 유지한다(카메라·세그멘테이션·폴리싱 세부 규약 및 구현 진행 중).

## 빌드 (`pj_hyundai_steam` 정책)

사내 외부 의존성 3종(`plaif_cuda`, `plaif_logger`, `plaif_steam_msgs`)을 `pj_hyundai_steam.repos`로 함께 받아 `colcon build`로 일괄 빌드한다(`ENG-2046`, `pj_hyundai_steam` `feat/vision_container`).

```bash
cd pj_hyundai_steam
mkdir -p src
vcs import src < pj_hyundai_steam.repos
colcon build --base-paths src --cmake-args -DPLAIF_STEAM_CONFIG_DIR="$PWD/config"
source install/setup.bash
ros2 launch plaif_vision_container plaif_vision_container.launch.py
```

`package.xml` 사내 의존 패키지:
`plaif_cuda`, `plaif_logger`, `plaif_steam_msgs` → `plaif_vision_container`.

## 문서

- [비전 컨테이너 사내 결정 전체 (증분)](doc/decisions.md)
- [31라인 팀(타인) 확정 결정 정리](doc/team-decisions.md)
- [아키텍처 요약](doc/ARCHITECTURE.md)
- [미결 항목](doc/open-items.md)
