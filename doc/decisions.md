# Decision Log (`plaif_vision_container` — Nemotron-1 / `bf16`)

All decisions below were routed verbatim to custom CUDA Nemotron BF16 engine (`bf16_v3_sp_gptq.pack`, `--prune-spec 14:128 --prune-mode 5`) via `ask_nemotron.py`. Audit JSONL: `/home/changjoon/.agent-work/plaif-vision-nemotron-exp/nemotron-1-decisions.jsonl`.

## `n1-d01` — Core Contract & Open Items (`U1`–`U4`)

- Engine: `bf16`, VRAM peak: `3314.0 MiB`, wall: `1886.22 ms`

| Key | Options | Chosen Option | Confidence | Margin | Infer (ms) |
| --- | --- | --- | --- | --- | --- |
| `cancel_policy` | `accept_cooperative`, `reject_keep_a8`, `accept_best_effort_succeed` | `accept_cooperative` — CancelResponse::ACCEPT + VisionSession cooperative cancel + goal_handle->canceled(result) (error_code!=0, 만든 경로 포함), 완료 직전이면 succeed 허용, test A8 기대값 갱신 | `0.984451` | `0.976124` | `35.286` |
| `cancel_deadline_ms` | `ms_500`, `ms_1000`, `ms_2000`, `ms_5000` | `ms_1000` — 1000ms | `0.408567` | `0.202709` | `32.2519` |
| `empty_cell_policy` | `one_entry_per_cell`, `omit_empty_cells` | `one_entry_per_cell` — RequestRoute.action:24대로 로봇셀(robot_1, robot_2 등)마다 항상 1개 엔트리 포함 (빈 경로는 유효한 빈 4-column phase JSON), test A4 기대값 갱신 | `0.990284` | `0.980569` | `33.3793` |
| `route_json_schema` | `wrinkle_router_v1_nlohmann`, `flat_waypoints_escaped`, `dual_schema_v1_and_legacy` | `wrinkle_router_v1_nlohmann` — nlohmann::json으로 WrinkleRouter v1 4-column phase JSON (leftMove, rightMove, leftSteam, rightSteam, syncWait), 단위 m/rad 변환, 4 MiB 상한 검증 및 JSON 스키마 검증기 구현 | `0.988633` | `0.982879` | `37.5296` |
| `u1_alarm_mapping` | `uint8_enum_plus_map`, `offset_codes_10_to_99`, `leave_u1_unmapped` | `uint8_enum_plus_map` — uint8 wire 코드(0=OK, 1..7에 kCanceled 추가)를 유지하고 alarm_codes.yaml 26xx/6xx key 매핑 테이블·helper와 doc/open-items.md 정리 (plaif_steam_msgs 무수정) | `0.987755` | `0.981576` | `38.9652` |
| `u2_artifact_format` | `opencv_jpeg_png_atomic`, `libjpeg_libpng_atomic`, `keep_raw_files` | `opencv_jpeg_png_atomic` — OpenCV로 CurrentLogDirectory()/pictures/{seat_id}_overlay.jpeg(180일 보존 정리) 및 {seat_id}_raw.png(자동삭제 제외) 원자적 쓰기(tmp->rename) + seat_id 경로탈출 차단 구현 | `0.984613` | `0.976378` | `32.7772` |
| `u4_polishing_planner` | `dynamic_mask_with_fallback`, `keep_blind_spot_stub` | `dynamic_mask_with_fallback` — IPolishing 뒤에 국소 주름 마스크 클러스터 기반 동적 플래너(셀/양팔 분배, 스팀 On/Off, syncWait) + 빈 마스크/GPU 폴트 시 blind-spot 폴백 구현 (SimpleFlow 교체 가능 구조 유지) | `0.991868` | `0.983735` | `31.7962` |

## `n1-d02` — Slim 결정표, Approvals, Schema Layout & Modeler Gate

- Engine: `bf16`, VRAM peak: `3314.0 MiB`, wall: `1489.85 ms`

| Key | Options | Chosen Option | Confidence | Margin | Infer (ms) |
| --- | --- | --- | --- | --- | --- |
| `slim_table_confirm` | `false`, `true` | `true` — Slim 결정표와 락 레이아웃 확정 | `0.975687` | `0.951374` | `28.5768` |
| `src_cmake_edit_approval` | `false`, `true` | `true` — 승인함 (kebab-case, src/ 주석 0개, clang-format, .get()/friend/#ifdef TEST 금지 준수) | `0.969843` | `0.939686` | `28.289` |
| `test_update_approval` | `update_p0a_and_add_p1a`, `all_in_p0a` | `update_p0a_and_add_p1a` — test/p0-a의 A1/A4/A5/A7/A8/A9를 새 계약에 맞게 갱신하고, 신규 기능은 test/p1-a/plan.md 및 별도 테스트 바이너리로 1:1 추가 | `0.990728` | `0.981455` | `30.6555` |
| `ros2_param_default_stubs` | `default_true_safe`, `default_false_real` | `default_true_safe` — 기본 true(실제 카메라/세그멘터 없는 벤치 기동 안전)로 두고 launch/CLI 파라미터로 false 전환 가능 | `0.99288` | `0.985759` | `28.2102` |
| `json_schema_structure` | `top_level_four_cols`, `nested_phase_object` | `top_level_four_cols` — 최상위에 schema_version, seat_id, cell, mode, units({linear:m,angular:rad}), leftMove, rightMove, leftSteam, rightSteam 배치 (평면, 제품 파서 직관적) | `0.986376` | `0.972752` | `27.3367` |
| `overlay_extension` | `dot_jpeg`, `dot_jpg` | `dot_jpeg` — .jpeg ({seat_id}_overlay.jpeg)로 DiskArtifactWriter와 LoggingStubArtifactWriter 통일 | `0.972029` | `0.944057` | `26.3393` |
| `modeler_tla_check` | `skip_modeler_direct_tdd`, `run_modeler_first` | `run_modeler_first` — modeler로 TLA+ 모델 먼저 작성 후 구현 | `0.913598` | `0.827195` | `26.409` |

## Slim 결정표 (Confirmed by `n1-d02.slim_table_confirm`)

| 항목 | 결정 | 근거 | 상태 |
| --- | --- | --- | --- |
| 실행 소유자 (테스트 러너 포함) | 단일 `RequestRouteServerImpl` worker thread (`VisionSession` 단위 테스트는 호출 스레드) | `n1-d02.slim_table_confirm`, single-flight | 확정 |
| Fake HW 경계 포트 | `IZividCamera`, `IWrinkleSegmenter`, `IPolishing`, `IArtifactWriter` | 기존 인터페이스 계층 유지 | 확정 |
| Cancel deadline (ms) | `1000` ms (callback exit ~ stop return) | `n1-d01.cancel_deadline_ms` | 확정 |

### 내부 동기화/락 레이아웃 (공개 헤더 sync primitive 없음)

| 그룹 | 종류 | 멤버 | 프리미티브 |
| --- | --- | --- | --- |
| `VisionSessionImpl` | 내부 상태 | `state_`, `cancel_requested_` | `mutable std::mutex mtx_` (`n1-d02`) |
| `RequestRouteServerImpl` | Action worker + deadline watchdog | `worker_state_`, `pending_goal_`, `active_goal_`, `cancel_requested_`, `goal_resolved_`, `restart_requested_`, `cancel_deadline_at_`, `worker_done_` | `mutable std::mutex goal_mtx_`, `std::condition_variable goal_cv_`, `std::condition_variable watchdog_cv_`, `std::thread worker_thread_`, `std::thread watchdog_thread_` (`n1-d02`, `n1-d04`, `n1-d05`) |
| `DiskArtifactWriter` | 단일 worker 소유 | `last_pruned_day_` | 없음 — `retention_mtx_` 제거 (`n1-d05`) |

## `n1-d03` — Fine-Grained U1 / U2 / U4 Policies

- Engine: `bf16`, VRAM peak: `3314.0 MiB`, wall: `1249.49 ms`

| Key | Options | Chosen Option | Confidence | Margin | Infer (ms) |
| --- | --- | --- | --- | --- | --- |
| `u1_proposed_yaml_codes` | `map_to_existing_plus_proposed_26xx`, `map_all_errors_to_2604_only` | `map_to_existing_plus_proposed_26xx` — 기존 control 키(2602/2603/2604/2605)로 매핑하고 세부 제안 키(2611 capture, 2612 segmentation, 2613 gpu_fault_fallback, 2614 polishing, 2615 artifact_write)를 helper 및 doc/open-items.md에 명시 | `0.988994` | `0.977988` | `23.034` |
| `u2_retention_trigger` | `prune_on_write_and_date_change`, `doc_only_external_cron` | `prune_on_write_and_date_change` — 날짜가 바뀔 때(초기 쓰기 1회 포함) yy.mm/yymmdd/pictures/에서 180일 경과한 *_overlay.jpeg만 삭제하고 빈 pictures 폴더만 조용히 정리 (raw.png 보존) | `0.990016` | `0.980032` | `21.2224` |
| `u4_empty_mask_behavior` | `fallback_blind_spot`, `emit_empty_phase_json` | `fallback_blind_spot` — 빈 마스크일 때 blind-spot/예비 스팀 경로로 폴백하여 로봇셀별 유효한 4-column phase JSON 생성 (2605 방지) | `0.989175` | `0.97835` | `22.1153` |

## `n1-d04` — TLC Formal Model Approval & Cancel-Deadline Fail-Closed Policy

- Engine: `bf16`, VRAM peak: `3314.0 MiB`, wall: `1229.28 ms`
- Model: `/home/changjoon/.agent-work/plaif-vision-nemotron-exp/run-1/tla/RequestRouteCancel.tla` (`sha256=90cdcd0b25db296b98da4037d7a88f14caa7ae9c3f70cdc9555c022e01e9ecb9`)
- Config: `/home/changjoon/.agent-work/plaif-vision-nemotron-exp/run-1/tla/RequestRouteCancel.cfg` (`sha256=ad56d29231c4c4866303c5306b3bc691d94d34b8f82aa30736e661bab452891d`)
- TLC baseline: PASS (0 errors, 4503 generated, 2193 distinct, depth 22, all 9 invariants/liveness properties PASS, 6/6 mutants caught, 7/7 witnesses reachable)

| Key | Options | Chosen Option | Confidence | Margin | Infer (ms) |
| --- | --- | --- | --- | --- | --- |
| `approve_tlc_model_and_guards` | `false`, `true` | `true` — 승인함 (fail-closed FaultLatched on deadline expiry + 4 guards + 4 replay tests 반영) | `0.989041` | `0.978081` | `22.5024` |
| `cancel_deadline_expiry_policy` | `fail_closed_fault_latched`, `reset_idle_unsafe` | `fail_closed_fault_latched` — CANCELED 1회 확정 응답 후 FaultLatched로 잠그고 재시작 요청 (camera_cell이 영구 RUNNING되는 것 방지 + 세션 이중 실행 방지) | `0.988572` | `0.977143` | `24.1582` |

## `n1-d05` — Milestone Review Remediation Decisions

- Engine: `bf16`, VRAM peak: `3314.0 MiB`, wall: `1713.54 ms`

| Key | Options | Chosen Option | Confidence | Margin | Infer (ms) |
| --- | --- | --- | --- | --- | --- |
| `amend_lock_layout` | `add_watchdog_and_drop_retention_mtx`, `add_both_watchdog_and_retention_mtx` | `add_watchdog_and_drop_retention_mtx` — 결정표에 watchdog_thread_, watchdog_cv_, goal_resolved_, restart_requested_, cancel_deadline_at_(goal_mtx_, 근거 n1-d04) 추가하고 단일 worker 소유인 DiskArtifactWriter::retention_mtx_ 제거 | `0.988822` | `0.977645` | `25.1238` |
| `cancel_terminal_call_policy` | `canceled_if_is_canceling_else_abort`, `always_abort_on_shutdown_only` | `canceled_if_is_canceling_else_abort` — 클라이언트 cancel 시 is_canceling() 전환을 짧게 대기 후 canceled(result) 호출, 서버 주도 종료(Shutdown/HandleAccepted-during-stop) 또는 RCLError 시 abort(result) 호출 + try/catch 보호 | `0.989583` | `0.979165` | `25.94` |
| `one_entry_per_cell_all_outcomes` | `emit_empty_phase_everywhere`, `exempt_cancel_and_failures` | `emit_empty_phase_everywhere` — rejected가 아닌 모든 결과(실패, 검증실패 교체, cancel, deadline latch, stop drain)에서 configured cell_names마다 유효한 빈 4-column JSON 1개 반환 | `0.993002` | `0.986003` | `25.6829` |
| `post_latch_shutdown_exit` | `bounded_wait_detach_and_exit_1`, `unbounded_join_exit_0` | `bounded_wait_detach_and_exit_1` — RestartRequested()이면 main()이 exit code 1 반환(systemd 재시작 유도)하고, Shutdown()은 latched 상태에서 cancel_deadline_ms(최대 1000ms)까지 worker 완료를 기다린 뒤 미종료 시 detach하여 프로세스 hang 방지 | `0.981893` | `0.963787` | `24.8781` |

## `n1-d06` — Final Completion Gate Sign-Off

- Engine: `bf16`, VRAM peak: `3314.0 MiB`, wall: `1247.86 ms`

| Key | Options | Chosen Option | Confidence | Margin | Infer (ms) |
| --- | --- | --- | --- | --- | --- |
| `final_completion_signoff` | `approve_complete_with_residuals`, `hold_for_medium_fixes` | `approve_complete_with_residuals` — 완료 승인 (feat/nemotron-1 미커밋 유지, Medium 잔여 이슈와 compute-sanitizer 환경 갭은 doc/20261221-residual.md 및 핸드오프에 정직하게 명시) | `0.987134` | `0.974268` | `25.0399` |
