# VisionEndpointRos2Impl 액션 서버 동시성 검증

2026-12-30 · **검증 실패** (기준 이력 기록). 현재 설정에서 수락된 goal의 성공 결과가 클라이언트에 전달되지 않는 경합을 재현했다. 활성 goal을 둔 채 endpoint를 즉시 소멸시키면 취소 결과도 보장되지 않는다.

> **2026-12-31 기준선 반영 메모**: 본 문서는 과거 스냅샷(`302e5466`, `7c920011`) 실험 원문을 보존한다. 현 트리의 `weak.lock()` 널 가드 누락은 이미 수정되어 있고, §1(`Reentrant` 등록 경합)은 `2026-12-31` 날짜 포함 리스크 수용(`doc/decisions.md` §2, `doc/open-items.md` `U14`), §2(즉시 소멸 시 취소 전달)는 best-effort 계약 명시(`doc/decisions.md` §2, `doc/open-items.md` `U15`)로 관리한다.

검증 대상은 작업 트리의 [서버](../../ros2/vision-endpoint/vision-endpoint-ros2.cpp)와 [P0-D 테스트](vision-endpoint-ros2-test.cpp)다. Git blob 앞 8자 기준으로 각각 `302e5466`, `7c920011`이다. Ubuntu WSL2, ROS 2 Jazzy, rclcpp_action 28.1.22, rmw_fastrtps_cpp 8.4.4, Debug, 4스레드 MultiThreadedExecutor를 사용했다. 별도 빌드에서 실제 ROS 클라이언트와 서버를 연결했다. [VisionControllerV1](../../core/vision-controller/vision-controller-v1.cpp)은 bool 반환도 구현되지 않아 FakeVisionController를 사용했다. 아래 빈도는 해당 실행의 관측값이다.

## 1. 수락 응답과 등록 사이에 GetResult가 먼저 처리된다

- 지연 주입 없이 같은 서버에서 요청 → 수락·StartGoal 확인 → 성공 완료 → 결과 대기를 2,000번씩 10회 실행했다. 20,000건 중 **26건이 UNKNOWN**이었다. 별도의 첫 2,000건에서도 6건을 관측했다. 두 실험은 TLC와 동시에 수행했다. TLC 종료 뒤 아래 재현 코드로 다시 실행한 20,000건은 전부 성공했다. 스케줄링에 따라 재현 여부가 달라진다.
- 설치된 librclcpp_action.so에서 `rcl_action_send_goal_response` 호출(0x2a184) 후 잠금을 풀고(0x2a18f) 다시 잠근 뒤(0x2a34a) `rcl_action_accept_new_goal`을 호출한다(0x2a366). 클라이언트는 result_callback이 있으면 응답 직후 GetResult를 보낸다(client.hpp 469–470). 서버의 Reentrant 그룹(구현 194행)은 다른 스레드가 등록 전에 이를 처리할 수 있다. endpoint의 mtx_는 그 구간을 보호하지 않는다.
- D8의 수락 응답 후 잠금을 푼 지점에서 50ms 양보하도록 했다. **20/20회** `수락 응답 → 결과 상태 0 → 등록` 순서였다. D8이 성공과 경로 1개를 기대한 곳에서 UNKNOWN과 빈 경로를 받았다. 클라이언트는 이 응답을 받은 뒤 goal을 지운다(client.hpp 770–794). 이후 서버가 성공해도 같은 요청에 대한 정상 결과를 다시 받지 못한다.
- 서버 그룹만 MutuallyExclusive로 바꾼 임시 빌드에서는 같은 실험 **20/20회** `수락 응답 → 등록 → 결과 상태 4` 순서로 통과했다. 지연 없는 비교 실험에서는 19,513건의 결과 중 UNKNOWN이 없었고, 한 회차는 1,514번째 goal 응답 대기 또는 수락 검사에서 중단됐다. 이 검사는 미응답과 거절을 구분하지 않았다.
- 인접 워크스페이스의 plaif_steam_core/ros2/remote_link_ros2.cpp 119–138행은 CANCELED 외 상태를 경로 처리기로 넘긴다. 따라서 기본값인 error_code 0과 빈 routes가 전달되면 CameraCell에서 경로 없음으로 처리될 수 있다. 분배기와의 실기 연동은 검증 범위 밖이다.

**우선 조치**로 서버 콜백 그룹 직렬화를 검토한다. 이 경우 StartGoal이 반환하기 전에는 취소 콜백도 실행할 수 없으므로 컨트롤러가 작업을 비동기로 넘기고 즉시 반환해야 한다. [결정표](../../../../doc/decisions.md)의 Reentrant 정책을 바꾸기 전에 이 조건과 취소 지연을 확인해야 한다.

## 2. 결과 요청 처리와 서버 소멸이 겹친다

D9에서 `async_get_result`를 유지하고 984행의 50ms 대기만 제거했다. 즉시 `endpoint_.reset()`하면 **20회 중 19회** 3초 내 결과가 도착하지 않았다. 대기와 명시적 호출을 함께 제거하고 자동 결과 요청을 사용한 실험에서는 40회 중 26회 시간 초과였다. 같은 조건에서 명시적 호출 후 `Stop()`만 수행하고 서버를 유지하면 **40/40회 CANCELED**를 받았다.

핸들 해제 시 서버가 살아 있어도 클라이언트의 GetResult 요청을 서버가 처리했다는 보장은 없다. 종료 시 신규 요청을 막고 이미 수락한 goal의 결과 조회가 끝날 때까지 서버와 executor를 유지하는 절차가 필요하다. 고정 대기 시간으로 수신을 보장할 수 없다.

## 3. 인라인 취소 결과 필드가 달라진다

D4의 취소 입력을 error_code 7, routes 1개로 바꿔 비교했다. CancelGoal 안에서 인라인 완료하면 CANCELED, 0, 0개가 왔다. 취소 응답 후 동일하게 완료하면 CANCELED, 7, 1개가 왔다. 구현 161–174행에서 ROS가 아직 CANCELING이 아니면 핸들을 내려놓는다. 이후 Jazzy의 server_goal_handle.hpp 247–250행은 기본 결과를 만든다. 취소 상태만 쓰는 현 분배기에는 영향이 제한적이다. 취소 시 필드 보존이 필요한지 계약에 명시해야 한다.

## 반복·경합 검사

| 실험 | 관측 |
|---|---|
| 기존 D1–D15 CTest | 15/15 통과 |
| 동일 바이너리 순서 무작위화 30회 | 444/450 통과. D2 서버 사라짐 대기 실패 5회, D10 UnknownGoalHandle 예외 1회 |
| 서버 그룹 직렬화 비교 빌드 30회 | 447/450 통과. D2 대기 실패 3회 |
| 완료 전 8개씩 비동기 전송 | 1,000묶음 모두 한 건만 수락하고 성공 |
| CancelGoal 반환 차단 중 Stop | 10/10에서 차단 중 Deinitialize 미호출, 해제 후 취소·재시작 성공 |
| StartGoal과 CancelGoal 반환 동시 차단 후 Stop | 50/50에서 취소만 해제해도 Deinitialize 미호출, 둘 다 해제한 뒤 한 번 호출, 취소·재시작 성공 |
| GCC ThreadSanitizer로 D3·D4·D8·취소 중 Stop 각 10회 | ClientBase 소멸과 execute 사이 경고 3건. 임시로 테스트의 client_.reset()을 spin 스레드 join 뒤로 옮기고 같은 40건을 실행하자 경고 0건 |

D2 실패는 3초 내 action_server_is_ready()가 false가 되지 않은 관측이다. 공유 참조가 남은 시점이나 DDS 갱신 지연을 구별하지 못했다. D10 예외도 개별 원인은 확정하지 않았다. TSan은 서버와 테스트를 계측했고 시스템 ROS 라이브러리는 배포 바이너리를 사용했다. 서버 필드의 데이터 경합을 입증한 경고는 없었다. 실제 컨트롤러의 C1–C4 준수, 예외 경로, 콜백 수명은 별도 검증이 필요하다.

특히 테스트의 EmitFeedback과 Complete는 콜백을 지역 변수로 꺼내 잠금 밖에서 실행한다(203–228행). OnDeinitialize(259행)는 이미 꺼낸 콜백의 종료를 기다리지 않는다. 서버의 컨트롤러 콜백은 weak.lock() 결과를 바로 역참조한다(114–119행). C2·C3을 어기는 지연 콜백에는 취약하다. 이번 실험에서 해당 역참조로 인한 장애가 관측되지는 않았다.

## TLA+와 실측의 차이

[TLC 2.19로 검사한 모델](../../../../doc/models/VisionEndpointRos2.tla)과 [기본 설정](../../../../doc/models/VisionEndpointRos2.cfg)의 Git blob은 e48bb0e8과 5dc26a08이다. MaxFb=1, MUT="none"을 유지했다.

| NG, Ops1, Ops2 | 검사 | 고유 상태 수 | 결과 |
|---|---|---:|---|
| 2, 1, 0 | 기본 안전성·활성 | 724,354 | 통과, 깊이 52 |
| 2, 2, 1 | PROPERTIES 제외, 안전성 | 14,655,061 | 통과, 깊이 63 |
| 1, 2, 1 | 두 소유자 안전성·활성 | 72,286 | 통과, 깊이 47 |
| 1, 1, 0 | FbStrict=TRUE | 반례 | GHaF1 → CC6 → GHaF2로 NoRclError 위반 |

엄격한 피드백 반례는 실행 상태 확인과 발행 사이에 취소로 전이하는 기존 허용 경합이다. 실제 Jazzy에서 예외가 발생했다는 뜻은 아니다. 기본 모델의 GSrv는 수락 응답과 등록을 한 단계로 묶는다. DropRef와 CompleteGoal은 SrvAlive이면 결과를 OK로 기록한다. GetResult의 송수신, 취소 결과 필드가 모델에 없어 위 세 관측은 기본 검사로 검출되지 않는다.

## 재현

> **기준선 메모**: 아래 재현 명령은 5패키지 분할 이전 루트 `CMakeLists.txt` 스냅샷(`302e5466`) 기준의 역사적 재현 기록이다.

ROS 2 Jazzy와 plaif_steam_msgs, plaif_cuda가 설정된 Bash에서 저장소 루트를 기준으로 실행한다. [진단용 라이브러리](goal-registration-delay.c)는 이 버전의 수락 응답 직후 로그 레벨 검사 지점을 이용한다. D8 프로세스에만 적용한다. 출력에서 양보 지점이 등록보다 앞서지 않으면 해당 빌드에서는 실험이 성립하지 않는다.

```bash
work=$(mktemp -d)
cmake -S . -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build "$work/build" --target vision-endpoint-ros2-test -j4
bin="$work/build/test/vision-endpoint-ros2-test"
ctest --test-dir "$work/build" -R VisionEndpointRos2Test --output-on-failure
"$bin" --gtest_shuffle --gtest_random_seed=130 --gtest_repeat=30

inc=()
for dir in /opt/ros/jazzy/include/*/; do inc+=("-I$dir"); done
gcc -std=gnu11 -Wall -Wextra -Werror -shared -fPIC "${inc[@]}" \
  test/p0-d/goal-registration-delay.c -ldl -o "$work/d8.so"
env LD_PRELOAD="$work/d8.so" "$bin" \
  --gtest_filter='VisionEndpointRos2Test.GoalDuringActiveIsRejected' --gtest_repeat=20
```

D9의 대기 제거는 별도 복사본에서 수행한다.

```bash
mkdir "$work/src"
cp -r CMakeLists.txt package.xml app cmake launch node test "$work/src/"
sed -i '/TEST_F(VisionEndpointRos2Test, DestructorDeliversCanceledBeforeActionServerReset)/,/^}/ { /sleep_for/d; }' \
  "$work/src/test/p0-d/vision-endpoint-ros2-test.cpp"
cmake -S "$work/src" -B "$work/immediate" -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build "$work/immediate" --target vision-endpoint-ros2-test -j4
"$work/immediate/test/vision-endpoint-ros2-test" \
  --gtest_filter='*DestructorDeliversCanceledBeforeActionServerReset' --gtest_repeat=20
```

지연 주입 없이 반복하려면 위 D9 복사본에 다음 독립 테스트를 추가한다. 이 테스트는 D9를 실행하지 않는다. 특정 반복에서 UNKNOWN이 발생하지 않을 수도 있다.

```bash
cat >> "$work/src/test/p0-d/vision-endpoint-ros2-test.cpp" <<'CPP'

namespace vision::ros2 {
namespace {
TEST_F(VisionEndpointRos2Test, RapidResults) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());
  for (std::size_t i = 1; i <= 2000; ++i) {
    SCOPED_TRACE(i);
    const auto tracker = SendGoal(MakeGoalMsg("RAPID", 1, 0, 0, 0));
    const auto gh = tracker->goal_resp.Wait();
    ASSERT_TRUE(gh.has_value());
    ASSERT_NE(*gh, nullptr);
    ASSERT_TRUE(state->WaitForStartCalls(i));
    state->Complete(RouteResult{ActionResult::kSucceeded, 7, {}});
    const auto result = tracker->result.Wait();
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->code, rclcpp_action::ResultCode::SUCCEEDED);
    EXPECT_EQ(result->goal_id, (*gh)->get_goal_id());
  }
}
} // namespace
} // namespace vision::ros2
CPP
cmake --build "$work/immediate" --target vision-endpoint-ros2-test -j4
"$work/immediate/test/vision-endpoint-ros2-test" \
  --gtest_filter='*RapidResults' --gtest_repeat=10
```
