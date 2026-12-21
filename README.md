# plaif_vision_container

31라인 분배기용 단일 프로세스 ROS 2 비전 컨테이너(`ComposableNodeContainer`) 패키지.
현재 단계에서는 **의존성 구성(`CMakeLists.txt`, `cmake/`, `package.xml`)**, **빈 컨테이너 런치 뼈대([plaif_vision_container.launch.py](launch/plaif_vision_container.launch.py))**, 그리고 **확정된 영훈님 원칙([doc/decisions.md](doc/decisions.md))**만 유지한다(내부 노드 간 인터페이스 및 구현은 미확정).

## 빌드 (`pj_hyundai_steam` 정책)

하위 C++17 SDK 4종(`plaif_cuda`, `plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing`)과 `plaif_logger`, `plaif_steam_msgs`를 `pj_hyundai_steam.repos`로 함께 받아 `colcon build`로 일괄 빌드한다.

```bash
cd pj_hyundai_steam
mkdir -p src
vcs import src < pj_hyundai_steam.repos
colcon build --base-paths src
source install/setup.bash
ros2 launch plaif_vision_container plaif_vision_container.launch.py
```

`package.xml` 의존 순서:
`plaif_logger`, `plaif_cuda`, `plaif_steam_msgs` → `plaif_zivid`, `plaif_steam_segmentation`, `plaif_steam_polishing` → `plaif_vision_container`.

## 문서

- [원칙 및 빌드 정책](doc/decisions.md)
- [아키텍처 요약](doc/ARCHITECTURE.md)
- [미결 항목](doc/open-items.md)
