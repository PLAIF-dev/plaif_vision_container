# P0-C Test Plan (`FrameManagerV1` Ownership & Concurrency)

`FrameManagerV1` 구현(`node/coordinator/core/frame-manager/frame-manager-v1.{h,cpp}`)의 단일 재사용 공간 배타 소유권·재사용·유휴 `Release` 상태 변화 없음·동시성 계약을 TDD Red→Green으로 검증한다.

- **로거 초기화 명시 (§19)**: `frame-manager-v1-test`는 로거를 초기화하지 않는다(순수 `coordinator-core` 단위 테스트, `PLAIF_VISION_BUILD_ROS2=OFF` 단독 실행 가능).
- **미결 제외**: 사전 할당 메모리 레이아웃·크기 결정 방식은 `U13` 미결이므로 본 표에 포함하지 않고, 확정된 소유권·재사용·유휴 `Release` 상태 변화 없음·동시성 계약만 검증한다(`doc/open-items.md` `U13`, `R3`).

| ID | 테스트 | Given/When/Then | 레벨 (U/I/H) | 근거 | 상태 (가능/차단) |
| --- | --- | --- | --- | --- | --- |
| C1 | `FrameManagerV1Test, TypeAndInterfaceContract` | Given `FrameManagerV1` 선언 / When 타입 특성과 인터페이스 주입 가능 여부를 확인 / Then `IFrameManager` 상속·`final`·기본 생성 가능·복사/이동 삭제를 만족하고 `std::shared_ptr<IFrameManager>`로 주입 가능하다 | U | `frame-manager.h`, `frame-manager-v1.h`, `R1`, `R3`, PLAIF C++ 표준 §5·§14 | 가능 |
| C2 | `FrameManagerV1Test, AcquiresFrameWhenAvailableAndRejectsSecondAcquire` | Given 초기(유휴) 상태 `FrameManagerV1` / When `Release()` 없이 `Acquire()`를 2회 연속 호출 / Then 첫 번째는 `has_value() == true`를 `return`하고 두 번째는 `has_value() == false`를 `return`한다 | U | `frame-manager.h:19-20`, `open-items.md:17`, `R3` | 가능 |
| C3 | `FrameManagerV1Test, ReusesFrameAfterRelease` | Given `Acquire()` 성공 후 `Release()` 호출을 마친 `FrameManagerV1` / When 다시 `Acquire()`를 2회 연속 호출 / Then 첫 번째 `Acquire()`는 `has_value() == true`를 `return`하고 `Release()` 전 두 번째 `Acquire()`는 `has_value() == false`를 `return`한다 | U | `frame-manager.h:19-20`, `open-items.md:17`, `R3` | 가능 |
| C4 | `FrameManagerV1Test, ReleaseWhenIdleCausesNoStateChange` | Given 유휴 상태(초기 상태 또는 `Acquire()` 후 이미 1회 `Release()` 완료) `FrameManagerV1` / When `Release()`를 추가 호출한 뒤 `Acquire()`를 연속 2회 호출 / Then 유휴·중복 `Release()`는 상태 변화 없음이고 첫 번째 `Acquire()`는 `has_value() == true`, 반납 전 두 번째 `Acquire()`는 `has_value() == false`를 `return`한다 | U | `frame-manager.h:19-20`, `R3` | 가능 |
| C5 | `FrameManagerV1Test, ConcurrentAcquireGrantsOnlyOneOwner` | Given 초기 상태 `FrameManagerV1`와 mutex/CV 또는 atomic 시작 배리어로 동기화된 워커 스레드 2개(`sleep`·plain `bool` 미사용) / When 반복 라운드마다 두 스레드가 동시에 `Acquire()` 호출 후 메인 스레드에서 `join` / Then 각 라운드마다 정확히 1개 스레드만 `has_value() == true`, 나머지 1개는 `has_value() == false`를 수신하며 `Release()` 후 다음 라운드도 동일하게 단일 소유권으로 획득된다 | U | `frame-manager.h:19-20`, `R2`, `R3`, PLAIF C++ 표준 §18 | 가능 |
