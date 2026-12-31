# plaif_vision_container

31라인 분배기용 단일 프로세스 ROS 2 비전 컨테이너(`vision_container_node`, `app/main.cpp` 수동 컴포지션) 패키지.
현재 단계에서는 **의존성 구성(`CMakeLists.txt`, `cmake/`, `package.xml`)**, **단일 프로세스 4노드 진입점([app/main.cpp](app/main.cpp)) 및 런치 구성([plaif_vision_container.launch.py](launch/plaif_vision_container.launch.py))**, **`coordinator` 코어·ROS 2 인터페이스 골격(`node/coordinator/core/`, `node/coordinator/ros2/`)**, 그리고 **사내 확정 결정 문서([doc/decisions.md](doc/decisions.md))**를 유지한다(카메라·세그멘테이션·폴리싱 세부 규약 및 구현 진행 중).

## 빌드 (`pj_hyundai_steam` 정책)

사내 외부 의존성 3종(`plaif_cuda`, `plaif_logger`, `plaif_steam_msgs`)을 `pj_hyundai_steam.repos`로 함께 받아 `colcon build`로 일괄 빌드한다(`ENG-2046`, `pj_hyundai_steam` `feat/vision_container`). 기본 빌드는 `plaif_cuda`(CUDA Toolkit `13.2.2` 정확 고정)를 필수로 요구한다. 개발 PC에서는 옵션 없이 `colcon build` 하면 `PLAIF_STEAM_CONFIG_DIR`이 자동으로 `pj_hyundai_steam/config`를 가리키며, 양산 PC에서는 `tools/steam-build.sh`가 `/etc/plaif/pj_hyundai_steam`을 전달한다.

```bash
cd pj_hyundai_steam
mkdir -p src
vcs import src < pj_hyundai_steam.repos
colcon build
source install/setup.bash
ros2 launch plaif_vision_container plaif_vision_container.launch.py
```

CUDA가 없는 개발 PC에서 비전 컨테이너 기동·액션서버·로그만 확인할 때는 `plaif_cuda`를 제외하고 `-DWITHOUT_CUDA=ON`으로 빌드한다.

```bash
colcon build --packages-ignore plaif_cuda --cmake-args -DWITHOUT_CUDA=ON
```

`package.xml` 사내 의존 패키지:
`plaif_cuda`, `plaif_logger`, `plaif_steam_msgs` → `plaif_vision_container`.

## 문서

- [비전 컨테이너 사내 결정 전체 (증분)](doc/decisions.md)
- [31라인 팀(타인) 확정 결정 정리](doc/team-decisions.md)
- [아키텍처 요약](doc/ARCHITECTURE.md)
- [미결 항목](doc/open-items.md)
