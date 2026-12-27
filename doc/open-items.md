# Open Items (plaif_vision_container)

최종 대조 기준: `2026-12-22 21:55 KST` (U13 갱신: `2026-12-27`) (세부 배경·원문은 [decisions.md](decisions.md), [team-decisions.md](team-decisions.md) 참조).

- `U1` **[미결]**: 컨테이너 `error_code` 값 목록 확정 및 `config/common/alarm_codes.yaml` 매핑 (`RequestRoute.action` §6-가; 현재 비-0 전부 `2604` 일괄 매핑, `12/22` 스크럼은 전달 구조만 확정).
- `U2` **[미결 · 원문 충돌]**: overlay 이미지 및 원본 `.png` 저장 경로·파일명·확장자 규칙 확정 (`RequestRoute.action` §6-나, `ENG-2172`). `RequestRoute.action` 제안은 `.jpeg`(`/plaif/logs/YY.MM/yymmdd/pictures/{seat_id}_overlay.jpeg`)이나 실제 32라인 운영(`4. 주름 검출과 모델`, `3. MAN GUI 화면`, `man_gui@a7d8ad0`)은 `.jpg`(90° CCW 회전) + `/plaif/logs/learning_image/{normal,snr,yml}/<seat_id>_*.png` 사용(`plaif_steam_core@808309d` `GuiAdapterNode`는 현재 빈 스텁).
- `U3` **[미결 · 변경 가능]**: 컨테이너 내부 노드(`camera_node`, `segmentation_node`, `polishing_node`, `coordinator_node`) 간 세부 Req/Resp 인터페이스 확정 (`12/22 데일리 스크럼`: 주요 동작 구조 확정, 하위 규약 변경 가능; `node/coordinator/core/interface/*.h` 비동기 Req/Resp 골격 반영 완료).
- `U4` **[진행 중]**: 동적 경로 플래너 실기 백엔드 연동 및 C++ 포팅 (`ENG-2451`, `ENG-2430`, `ENG-2496`). 최승준 `pj_wrinkle_demo@bf2ff6a` SILS 34/34 `<= 27s` 통과 및 `12/27` 실기 검증 예정(rev4 툴 STL·테스트베드 `T_base` 재확인 대기), 창준 C++ 포팅 `12/28~01/08`.
- `U5` **[창준 확정 · 팀 문서 반영 대기]**: 제어부(`coordinator`) 별도 `ComposableNode` 분리 여부 — `ENG-2046` (`2026-12-22`)에서 `coordinator`가 `controller` + `shm` 매니저(`frame-manager/`)를 소유하는 4-ComposableNode 구조로 창준 확정. Notion `분배기 소프트웨어 구성도`는 아직 3노드 표기.
- `U6` **[부분 해결]**: `plaif_vision_container` 단일 레포·1패키지 유지는 `ENG-2046` (`2026-12-22`) + `pj_hyundai_steam@feat/vision_container` (`2c5143d`)로 창준 확정(`main` 머지 전). `polishing`(가칭) 최종 명칭만 미결.
- `U7` **[신규 · 정렬 필요]**: 최종 주름 검출 모델 납품 포맷 정렬 — `12/15` 최승준 Slack(ONNX `< 12/27`) vs `12/17` 이창준 `데일리 스크럼`·`ENG-2565`(PyTorch `.pt` 직접 서빙, ONNX 변환 배제). 노출 보정 `CoTF → MSLTNet`(MIT, `ENG-2572`) 교체 여부 포함.
- `U8` **[신규 · 미결]**: `T_base_cad` 캘리브레이션 적용 주체 — 통합 GUI 공유 파일 → `polishing` 적용(`ENG-2026`, `[261214]`) vs 로봇셀 로컬 적용(`12/03` 이창준 Notion 댓글 제안).
- `U9` **[신규 · 미결]**: 통합 GUI(`man_gui` + `seat-workbench`, 황교식·최승준, 목표 `01/08~10`, 분배기 PC 별도 `systemd`) ↔ 비전 컨테이너 수동/테스트 연동 경계(캡처·세그멘테이션·경로생성·Zivid 수동 제어 호출 방식 및 파라미터·구역 조합 파일 스키마).
- `U10` **[신규 · 진행 중]**: `pj_hyundai_steam` 통합 빌드·배포 잔여 정렬 — `feat/vision_container` (`tools/steam-install-deps.sh`·`README.md` 의존성 반영 완료) `main` 머지, `plaif_steam_bringup` (`line_31`) launch 편입, 사내 `sw_cuda` vs `plaif_cuda` 네이밍 정리.
- `U11` **[신규 · 외부 대기]**: `2026-12-22` 사내 확정된 4스테이션 3안(`로봇셀 2 – 로봇셀 1 – 버퍼 – 카메라셀`, 로봇 간 버퍼 없음) 현대 최종 승인 시 `config/common/cells.yaml` 및 버퍼·동작 영향 확인.
- `U12` **[신규 · 보안 점검]**: `PLAIF-dev/plaif_vision_container` GitHub 저장소 공개 설정(`private: false`) 확인 및 형제 31라인 레포(`private: true`)와 동일하게 비공개 전환 여부 결정.
- `U13` **[부분 해결 · 2026-12-27]**: 단일 재사용 공간·동시 1노드 배타 소유 원칙(`Release()`는 성공적으로 `Acquire()`를 획득한 소유자만 1회 호출) 기반 raw-byte 저장소 + 기동 전용 동기 `QueryPayloadSize`(`ICameraClient`/`ISegmentationClient`) + `IFrameManager::Initialize(capture_bytes, mask_bytes)`/`Deinitialize()` + 프로세스 내 사전 할당 `std::unique_ptr<std::byte[]>`(`addr`+`bytes`) 계약 확정(`R5`–`R10`, `CaptureRequest`/`SegmentationRequest` 핸들 전달 및 응답은 `err_code`만 유지, 5-상태 락프리 FSM). 잔여 미결: 각 노드 내부 raw-byte 레이아웃, 크로스-프로세스 `moru` SHM 백엔드 교체 경로, `kAcquired` 상태 소멸자 정책, `Release()` 소유자 토큰 필요 여부 및 `QueryPayloadSize` ROS 2 타임아웃 매핑.
