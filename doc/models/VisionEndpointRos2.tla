---------------------------- MODULE VisionEndpointRos2 ----------------------------
(***************************************************************************)
(* VisionEndpointRos2 (single-mutex design, decisions.md 2026-12-28 15:49) *)
(* on ROS 2 Jazzy MultiThreadedExecutor + one Reentrant callback group.    *)
(*                                                                         *)
(* 1:1 with vision-endpoint-ros2.cpp:                                      *)
(*  - ONE mutex VisionEndpointRos2Impl::mtx_ (variable mtx).  Every        *)
(*    lock_guard section that neither blocks nor calls out is ONE atomic   *)
(*    step guarded by mtx = NoP.  mtx is only held across steps where the  *)
(*    C++ holds it across a racy rclcpp call (PublishFeedback: is_executing*)
(*    -> publish_feedback) or where a mutation holds it across a ctrl call.*)
(*  - EndpointState 5 states (est); std::optional<Goal> goal_ =            *)
(*    (gid, gstate, ghas); GoalState kPending/kActive/kDone.               *)
(*  - active_ctrl_calls_ (acc): ++ under mtx_, StartGoal/CancelGoal called *)
(*    OUTSIDE mtx_, -- under mtx_.  Stop(): kStopping -> drain acc == 0 -> *)
(*    Deinitialize() outside mtx_ -> move out goal_ + reset + kStopped ->  *)
(*    drop moved goal outside mtx_.                                        *)
(*  - ~VisionEndpointRos2(): Stop(); under mtx_ kDestroyed + move out      *)
(*    ctrl/goal/action_server/cb_group; destroy ctrl -> goal -> srv -> cbg.*)
(*                                                                         *)
(* IVisionController abstract contract (cst/cg/ccancel):                   *)
(*  C1 busy released BEFORE on_complete; C2 Deinitialize releases the      *)
(*  reservation and returns only after all in-flight callbacks finished    *)
(*  (may complete the running goal inline with kCanceled); C3 dtor joins   *)
(*  its worker; C4 StartGoal<->CancelGoal may race out of lock: CancelGoal *)
(*  on a reserved-not-started goal returns true and StartGoal then         *)
(*  finishes it (inline or async).  StartGoal and CancelGoal may invoke    *)
(*  callbacks inline on the calling thread.                                *)
(*                                                                         *)
(* rclcpp_action Jazzy facts (server.hpp / server_goal_handle.hpp):        *)
(*  - ACCEPT_AND_EXECUTE: rcl goal EXECUTING before handle_accepted_.      *)
(*  - call_handle_cancel_callback holds a local shared_ptr<GoalHandle>,    *)
(*    calls _cancel_goal() only after handle_cancel_ returned ACCEPT and   *)
(*    CATCHES RCLError -> REJECT (not a fault under the 15:49 policy).     *)
(*  - succeed(): EXECUTING/CANCELING; canceled(): CANCELING only;          *)
(*    publish_feedback(): EXECUTING only per header contract (FbStrict).   *)
(*  - ~ServerGoalHandle on last ref: try_canceling() -> CANCELED; result   *)
(*    is delivered only if weak_ptr<Server> still locks.                   *)
(*  - goal_handles_ holds weak_ptr only; executor holds shared_ptr<Server> *)
(*    while one of its callbacks runs.                                     *)
(*                                                                         *)
(* T1 (FbStrict = TRUE): PublishFeedback sees is_executing() under mtx_,   *)
(* then the server's _cancel_goal() (no mtx_) moves EXEC -> CANCELING      *)
(* before publish_feedback().  MUT = "fix_fb_cancel_flag" models a         *)
(* candidate fix: Goal::cancel_accepted (gcf) set in the 2nd HandleCancel  *)
(* mtx_ section when CancelGoal() returned true; PublishFeedback skips it. *)
(*                                                                         *)
(* Mutations (MUT): complete_no_canceling_check, complete_no_done,         *)
(* fb_no_exec_check, hold_mtx_start, hold_mtx_cancel, stop_hold_mtx,       *)
(* stop_no_drain, stop_no_goal_reset, deinit_no_wait, ha_no_state_check,   *)
(* goal_no_busy_check, start_no_starting_guard, start_no_reset_on_fail,    *)
(* ctrl_busy_after_cb, dtor_skip_stop_ctrl_first, dtor_srv_before_goal,    *)
(* dtor_cbg_first.                                                         *)
(***************************************************************************)
EXTENDS Naturals, Sequences, FiniteSets, TLC

CONSTANTS
  NG,        \* number of goal requests (each gets its own cancel request)
  Ops1,      \* Start/Stop call budget of owner thread 1 (also runs the dtor)
  Ops2,      \* Start/Stop call budget of owner thread 2
  MaxFb,     \* total feedback callbacks (all goals; bounding abstraction)
  FbStrict,  \* TRUE: publish_feedback() outside EXECUTING is a fault (header contract)
  MUT        \* mutation selector, "none" for the implementation under review

G == 1..NG
O == {1, 2}
NoP == <<"n", 0>>
PO(o) == <<"o", o>>
PG(g) == <<"g", g>>
PC(g) == <<"c", g>>
PW == <<"w", 0>>
Term == {"SUCCEEDED", "CANCELED"}
Live == {"EXEC", "CANCELING"}

DS == CASE MUT = "dtor_skip_stop_ctrl_first" -> <<"ctrl", "lock", "goal", "srv", "cbg">>
        [] MUT = "dtor_srv_before_goal"      -> <<"stop", "lock", "ctrl", "srv", "goal", "cbg">>
        [] MUT = "dtor_cbg_first"            -> <<"stop", "lock", "ctrl", "goal", "cbg", "srv">>
        [] OTHER                             -> <<"stop", "lock", "ctrl", "goal", "srv", "cbg">>
DLogOk == <<"ctrl", "handles", "srv", "cbg">>

VARIABLES
  est, mtx, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart, \* Impl (guarded by mtx_)
  accHas, canHas, hold,                              \* other shared_ptr<ServerGoalHandle> holders
  rs, res, crej,                                     \* rcl goal status / result delivery / caught RCLError
  srvRef, cbgRef, dlog,                              \* owned ROS objects + destruction log
  cst, cg, ccancel, fbN, ctrlAlive, cres,            \* abstract IVisionController
  pco, ops, oret, ook, didx, dtorOn, ocg,            \* owner threads (Start/Stop/dtor)
  pcg, gacc, gep, gres,                              \* executor: goal request (HandleGoal + HandleAccepted)
  pcc, cok,                                          \* executor: cancel request (HandleCancel + _cancel_goal)
  pcw, wg, wres,                                     \* controller worker thread
  fault

ownerV == <<pco, ops, oret, ook, didx, dtorOn, ocg>>
goalV  == <<pcg, gacc, gep, gres>>
canV   == <<pcc, cok>>
wV     == <<pcw, wg, wres>>
ctrlV  == <<cst, cg, ccancel, fbN, ctrlAlive, cres>>
epV    == <<est, mtx, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart>>
refV   == <<accHas, canHas, hold>>
rosV   == <<rs, res, crej>>
lifeV  == <<srvRef, cbgRef, dlog>>
vars == <<ownerV, goalV, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

\* variables NOT touched by CompleteGoal (it writes gstate, ghas, rs, res, fault)
cgKeep == <<est, mtx, gid, gcf, acc, ctrlPtr, nStart, refV, crej, lifeV>>

B2N(b) == IF b THEN 1 ELSE 0
Refs(g) == B2N(ghas /\ gid = g) + B2N(accHas[g]) + B2N(canHas[g])
           + Cardinality({o \in O : hold[o] = g})

InFlightG(g) == pcg[g] \notin {"idle", "done"}
InFlightC(g) == pcc[g] \notin {"idle", "done"}
SrvAlive == srvRef \/ \E g \in G : InFlightG(g) \/ InFlightC(g)

Busy(g) == \E h \in G \ {g} : gacc[h] /\ rs[h] \notin Term

\* Dropping one shared_ptr<ServerGoalHandle>; last ref runs ~ServerGoalHandle.
LastDrop(g) == Refs(g) = 1 /\ rs[g] \in Live
DropRef(g) ==
  /\ rs'  = IF LastDrop(g) THEN [rs EXCEPT ![g] = "CANCELED"] ELSE rs
  /\ res' = IF LastDrop(g) THEN [res EXCEPT ![g] = IF SrvAlive THEN "OK" ELSE "LOST"] ELSE res

CtrlCallFault(okState) ==
  IF ~ctrlAlive THEN "ctrl_uaf" ELSE IF ~okState THEN "call_uninit" ELSE fault
Inited == cst \in {"IDLE", "RESERVED", "RUNNING"}

\* VisionEndpointRos2Impl::CompleteGoal: whole body in one mtx_ section.
\* is_canceling() -> canceled()/reset() is atomic w.r.t. other threads: only a
\* ref holder can leave EXECUTING/CANCELING except _cancel_goal (EXEC->CANCELING),
\* and succeed() is legal in both.
CompleteGoal(g, r) ==
  /\ mtx = NoP
  /\ IF ~(gid = g /\ gstate = "ACTIVE" /\ ghas)
       THEN UNCHANGED <<gstate, ghas, rs, res, fault>>
       ELSE /\ ghas' = FALSE
            /\ gstate' = IF MUT = "complete_no_done" THEN gstate ELSE "DONE"
            /\ CASE r = "S" ->
                      IF rs[g] \in Live
                        THEN /\ rs' = [rs EXCEPT ![g] = "SUCCEEDED"]
                             /\ res' = [res EXCEPT ![g] = IF SrvAlive THEN "OK" ELSE "LOST"]
                             /\ UNCHANGED fault
                        ELSE /\ UNCHANGED <<rs, res>> /\ fault' = "rcl_succeed"
                 [] r # "S" /\ (rs[g] = "CANCELING" \/ MUT = "complete_no_canceling_check") ->
                      IF rs[g] = "CANCELING"
                        THEN /\ rs' = [rs EXCEPT ![g] = "CANCELED"]
                             /\ res' = [res EXCEPT ![g] = IF SrvAlive THEN "OK" ELSE "LOST"]
                             /\ UNCHANGED fault
                        ELSE /\ UNCHANGED <<rs, res>> /\ fault' = "rcl_canceled"
                 [] OTHER -> DropRef(g) /\ UNCHANGED fault

\* PublishFeedback first mtx_ step: goal match && kActive && handle && is_executing()
FbCheck(g) ==
  /\ gid = g /\ gstate = "ACTIVE" /\ ghas /\ (rs[g] = "EXEC" \/ MUT = "fb_no_exec_check")
  /\ ~gcf  \* always TRUE unless MUT = "fix_fb_cancel_flag" (candidate fix for T1)
\* PublishFeedback second step: handle->publish_feedback()
FbFault(g) ==
  IF rs[g] \in Term \/ (FbStrict /\ rs[g] # "EXEC") THEN "rcl_feedback" ELSE fault

-----------------------------------------------------------------------------
Init ==
  /\ est = "STOPPED" /\ mtx = NoP /\ gid = 0 /\ gstate = "NONE" /\ ghas = FALSE /\ gcf = FALSE
  /\ acc = 0 /\ nStart = 0 /\ ctrlPtr \in BOOLEAN
  /\ accHas = [g \in G |-> FALSE] /\ canHas = [g \in G |-> FALSE] /\ hold = [o \in O |-> 0]
  /\ rs = [g \in G |-> "NONE"] /\ res = [g \in G |-> "NONE"] /\ crej = [g \in G |-> FALSE]
  /\ srvRef = TRUE /\ cbgRef = TRUE /\ dlog = <<>>
  /\ cst = (IF ctrlPtr THEN "UNINIT" ELSE "DEAD") /\ cg = 0 /\ ccancel = FALSE
  /\ fbN = 0 /\ ctrlAlive = ctrlPtr /\ cres = [g \in G |-> "NONE"]
  /\ pco = [o \in O |-> "idle"] /\ ops = [o \in O |-> IF o = 1 THEN Ops1 ELSE Ops2]
  /\ oret = [o \in O |-> "idle"] /\ ook = [o \in O |-> FALSE]
  /\ didx = 1 /\ dtorOn = FALSE /\ ocg = [o \in O |-> 0]
  /\ pcg = [g \in G |-> "idle"] /\ gacc = [g \in G |-> FALSE] /\ gep = [g \in G |-> 0]
  /\ gres = [g \in G |-> "S"]
  /\ pcc = [g \in G |-> "idle"] /\ cok = [g \in G |-> FALSE]
  /\ pcw = "w_idle" /\ wg = 1 /\ wres = "S"
  /\ fault = "none"

-----------------------------------------------------------------------------
(* Owner threads: Start(), Stop(), ~VisionEndpointRos2()                    *)
OCallStart(o) ==
  /\ pco[o] = "idle" /\ ops[o] > 0 /\ ~dtorOn
  /\ pco' = [pco EXCEPT ![o] = "st1"] /\ ops' = [ops EXCEPT ![o] = @ - 1]
  /\ UNCHANGED <<oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

OCallStop(o) ==
  /\ pco[o] = "idle" /\ ops[o] > 0 /\ ~dtorOn
  /\ pco' = [pco EXCEPT ![o] = "sp1"] /\ ops' = [ops EXCEPT ![o] = @ - 1]
  /\ oret' = [oret EXCEPT ![o] = "idle"]
  /\ UNCHANGED <<ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

OCallDtor ==
  /\ pco[1] = "idle" /\ pco[2] = "idle" /\ ~dtorOn
  /\ dtorOn' = TRUE /\ pco' = [pco EXCEPT ![1] = "dt"]
  /\ UNCHANGED <<ops, oret, ook, didx, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

\* Start() L253-259: lock; kStopped && ctrl_ -> kStarting, else return false
OSt1(o) ==
  /\ pco[o] = "st1" /\ mtx = NoP
  /\ IF est = "STOPPED" /\ ctrlPtr
       THEN /\ pco' = [pco EXCEPT ![o] = "st2"]
            /\ est' = IF MUT = "start_no_starting_guard" THEN est ELSE "STARTING"
       ELSE /\ pco' = [pco EXCEPT ![o] = "idle"] /\ UNCHANGED est
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV,
                 mtx, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* Start() L261: ctrl_->Initialize() outside mtx_
OSt2(o) ==
  /\ pco[o] = "st2"
  /\ \E ok \in BOOLEAN :
       /\ ook' = [ook EXCEPT ![o] = ok]
       /\ cst' = IF ok THEN "IDLE" ELSE cst
  /\ fault' = IF ~ctrlAlive THEN "ctrl_uaf" ELSE IF cst # "UNINIT" THEN "double_init" ELSE fault
  /\ pco' = [pco EXCEPT ![o] = "st3"]
  /\ UNCHANGED <<ops, oret, didx, dtorOn, ocg, goalV, canV, wV, cg, ccancel, fbN, ctrlAlive, cres,
                 epV, refV, rosV, lifeV>>

\* Start() L263-266: lock; kRunning on success else kStopped
OSt3(o) ==
  /\ pco[o] = "st3" /\ mtx = NoP
  /\ est' = IF ook[o] THEN "RUNNING" ELSE IF MUT = "start_no_reset_on_fail" THEN est ELSE "STOPPED"
  /\ nStart' = IF ook[o] THEN nStart + 1 ELSE nStart
  /\ pco' = [pco EXCEPT ![o] = "idle"]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV,
                 mtx, gid, gstate, ghas, gcf, acc, ctrlPtr, refV, rosV, lifeV, fault>>

\* Stop() L272-285: poll (sleep_for 1ms) while kStarting/kStopping; kRunning -> kStopping
OSp1(o) ==
  /\ pco[o] = "sp1" /\ mtx = NoP /\ est \notin {"STARTING", "STOPPING"}
  /\ IF est = "RUNNING"
       THEN /\ est' = "STOPPING" /\ pco' = [pco EXCEPT ![o] = "sp2"]
       ELSE /\ UNCHANGED est /\ pco' = [pco EXCEPT ![o] = oret[o]]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV,
                 mtx, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* Stop() L287-295: poll (sleep_for 1ms) until active_ctrl_calls_ == 0
OSp2(o) ==
  /\ pco[o] = "sp2" /\ mtx = NoP /\ (acc = 0 \/ MUT = "stop_no_drain")
  /\ mtx' = IF MUT = "stop_hold_mtx" THEN PO(o) ELSE mtx
  /\ pco' = [pco EXCEPT ![o] = "sp3"]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV,
                 est, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* Stop() L297: ctrl_->Deinitialize() outside mtx_ -- entry: no new callbacks
\* start; may finish the running goal inline with kCanceled (C1: busy first).
OSp3(o) ==
  /\ pco[o] = "sp3"
  /\ fault' = IF ~ctrlAlive THEN "ctrl_uaf" ELSE IF ~Inited THEN "call_uninit" ELSE fault
  /\ \E inl \in BOOLEAN :
       IF inl /\ cst = "RUNNING"
         THEN /\ cres' = [cres EXCEPT ![cg] = "C"] /\ ocg' = [ocg EXCEPT ![o] = cg]
              /\ pco' = [pco EXCEPT ![o] = "spk"]
         ELSE /\ UNCHANGED <<cres, ocg>> /\ pco' = [pco EXCEPT ![o] = "spw"]
  /\ cst' = "DEINIT" /\ cg' = 0 /\ ccancel' = FALSE
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, goalV, canV, wV, fbN, ctrlAlive, epV, refV, rosV, lifeV>>

\* Deinitialize(): inline on_complete(kCanceled) on the owner thread
OSpK(o) ==
  /\ pco[o] = "spk"
  /\ CompleteGoal(ocg[o], "C")
  /\ pco' = [pco EXCEPT ![o] = "spw"]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV, cgKeep>>

\* Deinitialize() exit (C2): returns only after in-flight callbacks finished
OSpW(o) ==
  /\ pco[o] = "spw" /\ (pcw = "w_idle" \/ MUT = "deinit_no_wait")
  /\ cst' = "UNINIT" /\ cg' = 0 /\ ccancel' = FALSE
  /\ mtx' = IF MUT = "stop_hold_mtx" THEN NoP ELSE mtx
  /\ pco' = [pco EXCEPT ![o] = "sp4"]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, fbN, ctrlAlive, cres,
                 est, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* Stop() L299-305: lock; goal = move(goal_); goal_.reset(); kStopped
OSp4(o) ==
  /\ pco[o] = "sp4" /\ mtx = NoP
  /\ IF MUT = "stop_no_goal_reset"
       THEN UNCHANGED <<gid, gstate, ghas, gcf, hold>>
       ELSE /\ hold' = [hold EXCEPT ![o] = IF ghas THEN gid ELSE 0]
            /\ gid' = 0 /\ gstate' = "NONE" /\ ghas' = FALSE /\ gcf' = FALSE
  /\ est' = "STOPPED"
  /\ pco' = [pco EXCEPT ![o] = "sp5"]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV,
                 mtx, acc, ctrlPtr, nStart, accHas, canHas, rosV, lifeV, fault>>

\* Stop() L306: goal.reset() outside mtx_ (try_canceling -> CANCELED)
OSp5(o) ==
  /\ pco[o] = "sp5"
  /\ IF hold[o] # 0
       THEN DropRef(hold[o]) /\ hold' = [hold EXCEPT ![o] = 0]
       ELSE UNCHANGED <<rs, res, hold>>
  /\ pco' = [pco EXCEPT ![o] = oret[o]]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV, epV,
                 accHas, canHas, crej, lifeV, fault>>

DtCur == DS[didx]
DtOn == pco[1] = "dt" /\ didx <= Len(DS)

\* ~VisionEndpointRos2() L232: Stop()
ODtStop ==
  /\ DtOn /\ DtCur = "stop"
  /\ pco' = [pco EXCEPT ![1] = "sp1"] /\ oret' = [oret EXCEPT ![1] = "dt"] /\ didx' = didx + 1
  /\ UNCHANGED <<ops, ook, dtorOn, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

\* ~VisionEndpointRos2() L237-245: under mtx_ kDestroyed + move out ctrl/goal/srv/cbg
ODtLock ==
  /\ DtOn /\ DtCur = "lock" /\ mtx = NoP
  /\ est' = "DESTROYED" /\ ctrlPtr' = FALSE
  /\ hold' = [hold EXCEPT ![1] = IF ghas THEN gid ELSE 0]
  /\ gid' = 0 /\ gstate' = "NONE" /\ ghas' = FALSE /\ gcf' = FALSE
  /\ didx' = didx + 1
  /\ UNCHANGED <<pco, ops, oret, ook, dtorOn, ocg, goalV, canV, wV, ctrlV,
                 mtx, acc, nStart, accHas, canHas, rosV, lifeV, fault>>

\* L246 ctrl.reset(): controller dtor joins its worker (C3)
ODtCtrl ==
  /\ DtOn /\ DtCur = "ctrl" /\ pcw = "w_idle"
  /\ ctrlAlive' = FALSE /\ cst' = "DEAD" /\ cg' = 0 /\ ccancel' = FALSE
  /\ dlog' = Append(dlog, "ctrl") /\ didx' = didx + 1
  /\ UNCHANGED <<pco, ops, oret, ook, dtorOn, ocg, goalV, canV, wV, fbN, cres, epV, refV, rosV,
                 srvRef, cbgRef, fault>>

\* L247 goal.reset(): residual ServerGoalHandle released while action_server alive
ODtGoal ==
  /\ DtOn /\ DtCur = "goal"
  /\ IF hold[1] # 0
       THEN DropRef(hold[1]) /\ hold' = [hold EXCEPT ![1] = 0]
       ELSE UNCHANGED <<rs, res, hold>>
  /\ dlog' = Append(dlog, "handles") /\ didx' = didx + 1
  /\ UNCHANGED <<pco, ops, oret, ook, dtorOn, ocg, goalV, canV, wV, ctrlV, epV,
                 accHas, canHas, crej, srvRef, cbgRef, fault>>

\* L248 action_server.reset()
ODtSrv ==
  /\ DtOn /\ DtCur = "srv"
  /\ srvRef' = FALSE /\ dlog' = Append(dlog, "srv") /\ didx' = didx + 1
  /\ UNCHANGED <<pco, ops, oret, ook, dtorOn, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, cbgRef, fault>>

\* L249 cb_group.reset()
ODtCbg ==
  /\ DtOn /\ DtCur = "cbg"
  /\ cbgRef' = FALSE /\ dlog' = Append(dlog, "cbg") /\ didx' = didx + 1
  /\ UNCHANGED <<pco, ops, oret, ook, dtorOn, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, srvRef, fault>>

ODtEnd ==
  /\ pco[1] = "dt" /\ didx > Len(DS)
  /\ pco' = [pco EXCEPT ![1] = "fin"]
  /\ UNCHANGED <<ops, oret, ook, didx, dtorOn, ocg, goalV, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

ORun(o) ==
  \/ OSt1(o) \/ OSt2(o) \/ OSt3(o)
  \/ OSp1(o) \/ OSp2(o) \/ OSp3(o) \/ OSpK(o) \/ OSpW(o) \/ OSp4(o) \/ OSp5(o)
  \/ (o = 1 /\ (ODtStop \/ ODtLock \/ ODtCtrl \/ ODtGoal \/ ODtSrv \/ ODtCbg \/ ODtEnd))

-----------------------------------------------------------------------------
(* Executor thread: goal request -> HandleGoal -> HandleAccepted            *)
GReq(g) ==
  /\ pcg[g] = "idle" /\ SrvAlive /\ (IF g = 1 THEN TRUE ELSE pcg[g - 1] # "idle")
  /\ pcg' = [pcg EXCEPT ![g] = "hg"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

\* HandleGoal L79-92: one mtx_ section incl. ctrl_->TryAcceptGoal().
\* goal_ = Goal{...} destroys the previous Goal (drops its handle, if any).
GHg(g) ==
  /\ pcg[g] = "hg" /\ mtx = NoP
  /\ IF est # "RUNNING" \/ ~ctrlPtr
       THEN /\ pcg' = [pcg EXCEPT ![g] = "done"]
            /\ UNCHANGED <<gacc, gep, ctrlV, gid, gstate, ghas, gcf, rs, res, fault>>
       ELSE IF gid # 0 /\ gstate # "DONE" /\ MUT # "goal_no_busy_check"
       THEN /\ pcg' = [pcg EXCEPT ![g] = "done"]
            /\ fault' = IF Busy(g) THEN fault ELSE "spurious_reject"
            /\ UNCHANGED <<gacc, gep, ctrlV, gid, gstate, ghas, gcf, rs, res>>
       ELSE IF cst = "IDLE" /\ ctrlAlive
       THEN /\ cst' = "RESERVED" /\ cg' = g /\ ccancel' = FALSE
            /\ gid' = g /\ gstate' = "PENDING" /\ ghas' = FALSE /\ gcf' = FALSE
            /\ IF ghas THEN DropRef(gid) ELSE UNCHANGED <<rs, res>>
            /\ gacc' = [gacc EXCEPT ![g] = TRUE] /\ gep' = [gep EXCEPT ![g] = nStart]
            /\ pcg' = [pcg EXCEPT ![g] = "srv"]
            /\ UNCHANGED <<fbN, ctrlAlive, cres, fault>>
       ELSE /\ pcg' = [pcg EXCEPT ![g] = "done"]
            /\ fault' = IF ~ctrlAlive THEN "ctrl_uaf"
                        ELSE IF ~Inited THEN "call_uninit"
                        ELSE IF Busy(g) THEN fault ELSE "spurious_reject"
            /\ UNCHANGED <<gacc, gep, ctrlV, gid, gstate, ghas, gcf, rs, res>>
  /\ UNCHANGED <<ownerV, gres, canV, wV, est, mtx, acc, ctrlPtr, nStart, refV, crej, lifeV>>

\* Server: send ACCEPT, rcl accept + EXECUTE, new ServerGoalHandle, goal_handles_[uuid]
GSrv(g) ==
  /\ pcg[g] = "srv"
  /\ rs' = [rs EXCEPT ![g] = "EXEC"] /\ accHas' = [accHas EXCEPT ![g] = TRUE]
  /\ pcg' = [pcg EXCEPT ![g] = "ha1"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, epV, canHas, hold, res, crej, lifeV, fault>>

\* HandleAccepted L97-107: kRunning && ctrl_ && goal_ uuid matches && kPending
\*   -> store handle, kActive, ++active_ctrl_calls_
GHa1(g) ==
  /\ pcg[g] = "ha1" /\ mtx = NoP
  /\ IF (est = "RUNNING" \/ MUT = "ha_no_state_check") /\ ctrlPtr /\ gid = g /\ gstate = "PENDING"
       THEN /\ ghas' = TRUE /\ gstate' = "ACTIVE" /\ acc' = acc + 1
            /\ mtx' = IF MUT = "hold_mtx_start" THEN PG(g) ELSE mtx
            /\ pcg' = [pcg EXCEPT ![g] = "ha2"]
       ELSE /\ UNCHANGED <<ghas, gstate, acc, mtx>> /\ pcg' = [pcg EXCEPT ![g] = "ha9"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, est, gid, gcf, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* HandleAccepted L111: ctrl_->StartGoal() OUTSIDE mtx_; may call back inline
GHa2(g) ==
  /\ pcg[g] = "ha2"
  /\ IF ~ctrlAlive \/ ~(cst = "RESERVED" /\ cg = g)
       THEN /\ fault' = IF ~ctrlAlive THEN "ctrl_uaf" ELSE "start_unreserved"
            /\ pcg' = [pcg EXCEPT ![g] = "ha6"]
            /\ UNCHANGED <<ctrlV, gres>>
       ELSE \E k \in {"none", "fb", "S", "C"} :
              /\ k = "fb" => fbN < MaxFb
              /\ k = "C"  => ccancel
              /\ CASE k = "none" ->
                        /\ cst' = "RUNNING" /\ pcg' = [pcg EXCEPT ![g] = "ha6"]
                        /\ UNCHANGED <<cg, ccancel, fbN, cres, gres>>
                   [] k = "fb" ->
                        /\ cst' = "RUNNING" /\ fbN' = fbN + 1
                        /\ pcg' = [pcg EXCEPT ![g] = "haf1"]
                        /\ UNCHANGED <<cg, ccancel, cres, gres>>
                   [] OTHER ->
                        /\ cst' = "IDLE" /\ cg' = 0 /\ ccancel' = FALSE
                        /\ cres' = [cres EXCEPT ![g] = k] /\ gres' = [gres EXCEPT ![g] = k]
                        /\ pcg' = [pcg EXCEPT ![g] = "hak"]
                        /\ UNCHANGED fbN
              /\ UNCHANGED fault
  /\ UNCHANGED <<ownerV, gacc, gep, canV, wV, ctrlAlive, epV, refV, rosV, lifeV>>

\* inline on_feedback inside StartGoal: PublishFeedback lock + is_executing()
GHaF1(g) ==
  /\ pcg[g] = "haf1" /\ mtx = NoP
  /\ IF FbCheck(g)
       THEN mtx' = PG(g) /\ pcg' = [pcg EXCEPT ![g] = "haf2"]
       ELSE UNCHANGED mtx /\ pcg' = [pcg EXCEPT ![g] = "ha6"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, est, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart,
                 refV, rosV, lifeV, fault>>

\* inline PublishFeedback: publish_feedback(); unlock
GHaF2(g) ==
  /\ pcg[g] = "haf2"
  /\ fault' = FbFault(g) /\ mtx' = NoP /\ pcg' = [pcg EXCEPT ![g] = "ha6"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, est, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart,
                 refV, rosV, lifeV>>

\* inline on_complete inside StartGoal: CompleteGoal
GHaK(g) ==
  /\ pcg[g] = "hak"
  /\ CompleteGoal(g, gres[g])
  /\ pcg' = [pcg EXCEPT ![g] = "ha6"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, cgKeep>>

\* HandleAccepted L128-131: --active_ctrl_calls_ under mtx_
GHa6(g) ==
  /\ pcg[g] = "ha6" /\ (mtx = NoP \/ mtx = PG(g))
  /\ acc' = acc - 1 /\ mtx' = NoP /\ pcg' = [pcg EXCEPT ![g] = "ha9"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, est, gid, gstate, ghas, gcf, ctrlPtr, nStart,
                 refV, rosV, lifeV, fault>>

\* Server: drop local shared_ptr<ServerGoalHandle> after handle_accepted_ returns
GHa9(g) ==
  /\ pcg[g] = "ha9"
  /\ accHas' = [accHas EXCEPT ![g] = FALSE] /\ DropRef(g)
  /\ pcg' = [pcg EXCEPT ![g] = "done"]
  /\ UNCHANGED <<ownerV, gacc, gep, gres, canV, wV, ctrlV, epV, canHas, hold, crej, lifeV, fault>>

GRun(g) == GHg(g) \/ GSrv(g) \/ GHa1(g) \/ GHa2(g) \/ GHaF1(g) \/ GHaF2(g) \/ GHaK(g) \/ GHa6(g) \/ GHa9(g)

-----------------------------------------------------------------------------
(* Executor thread: cancel request -> call_handle_cancel_callback          *)
CReq(g) ==
  /\ pcc[g] = "idle" /\ SrvAlive /\ rs[g] = "EXEC"
  /\ pcc' = [pcc EXCEPT ![g] = "c1"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, epV, refV, rosV, lifeV, fault>>

\* Server: goal_handles_[uuid].lock()
CC1(g) ==
  /\ pcc[g] = "c1"
  /\ IF Refs(g) > 0 /\ rs[g] \in Live
       THEN canHas' = [canHas EXCEPT ![g] = TRUE] /\ pcc' = [pcc EXCEPT ![g] = "c2"]
       ELSE UNCHANGED canHas /\ pcc' = [pcc EXCEPT ![g] = "done"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, epV, accHas, hold, rosV, lifeV, fault>>

\* HandleCancel L136-144: kRunning && ctrl_ && uuid matches && kActive -> ++acc; else REJECT
CC2(g) ==
  /\ pcc[g] = "c2" /\ mtx = NoP
  /\ IF est = "RUNNING" /\ ctrlPtr /\ gid = g /\ gstate = "ACTIVE"
       THEN /\ acc' = acc + 1 /\ pcc' = [pcc EXCEPT ![g] = "c3"]
            /\ mtx' = IF MUT = "hold_mtx_cancel" THEN PC(g) ELSE mtx
       ELSE /\ UNCHANGED <<acc, mtx>> /\ pcc' = [pcc EXCEPT ![g] = "c8"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, est, gid, gstate, ghas, gcf, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* HandleCancel L146: ctrl_->CancelGoal() OUTSIDE mtx_ (C4); may complete inline
CC3(g) ==
  /\ pcc[g] = "c3"
  /\ fault' = CtrlCallFault(Inited)
  /\ IF ctrlAlive /\ cst \in {"RESERVED", "RUNNING"} /\ cg = g
       THEN /\ cok' = [cok EXCEPT ![g] = TRUE]
            /\ \E inl \in BOOLEAN :
                 IF inl /\ cst = "RUNNING"
                   THEN /\ cst' = "IDLE" /\ cg' = 0 /\ ccancel' = FALSE
                        /\ cres' = [cres EXCEPT ![g] = "C"]
                        /\ pcc' = [pcc EXCEPT ![g] = "c4"]
                   ELSE /\ ccancel' = TRUE /\ UNCHANGED <<cst, cg, cres>>
                        /\ pcc' = [pcc EXCEPT ![g] = "c5"]
       ELSE /\ cok' = [cok EXCEPT ![g] = FALSE] /\ pcc' = [pcc EXCEPT ![g] = "c5"]
            /\ UNCHANGED <<cst, cg, ccancel, cres>>
  /\ UNCHANGED <<ownerV, goalV, wV, fbN, ctrlAlive, epV, refV, rosV, lifeV>>

\* inline on_complete(kCanceled) inside CancelGoal: CompleteGoal
CC4(g) ==
  /\ pcc[g] = "c4"
  /\ CompleteGoal(g, "C")
  /\ pcc' = [pcc EXCEPT ![g] = "c5"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, cgKeep>>

\* HandleCancel L148-153: --acc under mtx_; ACCEPT iff CancelGoal() returned true
CC5(g) ==
  /\ pcc[g] = "c5" /\ (mtx = NoP \/ mtx = PC(g))
  /\ acc' = acc - 1 /\ mtx' = NoP
  /\ gcf' = IF MUT = "fix_fb_cancel_flag" /\ cok[g] /\ gid = g THEN TRUE ELSE gcf
  /\ pcc' = [pcc EXCEPT ![g] = IF cok[g] THEN "c6" ELSE "c8"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, est, gid, gstate, ghas, ctrlPtr, nStart, refV, rosV, lifeV, fault>>

\* Server: _cancel_goal(): EXECUTING -> CANCELING; otherwise RCLError caught -> REJECT
CC6(g) ==
  /\ pcc[g] = "c6"
  /\ IF rs[g] = "EXEC"
       THEN rs' = [rs EXCEPT ![g] = "CANCELING"] /\ UNCHANGED crej
       ELSE crej' = [crej EXCEPT ![g] = TRUE] /\ UNCHANGED rs
  /\ pcc' = [pcc EXCEPT ![g] = "c8"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, epV, refV, res, lifeV, fault>>

\* Server: drop local shared_ptr<ServerGoalHandle>
CC8(g) ==
  /\ pcc[g] = "c8"
  /\ canHas' = [canHas EXCEPT ![g] = FALSE] /\ DropRef(g)
  /\ pcc' = [pcc EXCEPT ![g] = "done"]
  /\ UNCHANGED <<ownerV, goalV, cok, wV, ctrlV, epV, accHas, hold, crej, lifeV, fault>>

CRun(g) == CC1(g) \/ CC2(g) \/ CC3(g) \/ CC4(g) \/ CC5(g) \/ CC6(g) \/ CC8(g)

-----------------------------------------------------------------------------
(* Controller worker thread: on_feedback / on_complete                      *)
WPickFb ==
  /\ pcw = "w_idle" /\ cst = "RUNNING" /\ fbN < MaxFb
  /\ fbN' = fbN + 1 /\ wg' = cg /\ pcw' = "w_f1"
  /\ UNCHANGED <<ownerV, goalV, canV, wres, cst, cg, ccancel, ctrlAlive, cres, epV, refV, rosV, lifeV, fault>>

\* Controller finishes: clears busy BEFORE invoking on_complete (C1)
WPickDone(r) ==
  /\ pcw = "w_idle" /\ cst = "RUNNING" /\ (r = "S" \/ ccancel)
  /\ wg' = cg /\ wres' = r /\ pcw' = "w_k1" /\ cres' = [cres EXCEPT ![cg] = r]
  /\ IF MUT = "ctrl_busy_after_cb"
       THEN UNCHANGED <<cst, cg, ccancel>>
       ELSE cst' = "IDLE" /\ cg' = 0 /\ ccancel' = FALSE
  /\ UNCHANGED <<ownerV, goalV, canV, fbN, ctrlAlive, epV, refV, rosV, lifeV, fault>>

\* PublishFeedback L157-161: lock; match && kActive && handle && is_executing()
WF1 ==
  /\ pcw = "w_f1" /\ mtx = NoP
  /\ IF FbCheck(wg)
       THEN mtx' = PW /\ pcw' = "w_f2"
       ELSE UNCHANGED mtx /\ pcw' = "w_idle"
  /\ UNCHANGED <<ownerV, goalV, canV, wg, wres, ctrlV, est, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart,
                 refV, rosV, lifeV, fault>>

\* PublishFeedback L162-164: publish_feedback() still under mtx_; unlock
WF2 ==
  /\ pcw = "w_f2"
  /\ fault' = FbFault(wg) /\ mtx' = NoP /\ pcw' = "w_idle"
  /\ UNCHANGED <<ownerV, goalV, canV, wg, wres, ctrlV, est, gid, gstate, ghas, gcf, acc, ctrlPtr, nStart,
                 refV, rosV, lifeV>>

\* CompleteGoal L167-181
WK1 ==
  /\ pcw = "w_k1"
  /\ CompleteGoal(wg, wres)
  /\ pcw' = IF MUT = "ctrl_busy_after_cb" THEN "w_k3" ELSE "w_idle"
  /\ UNCHANGED <<ownerV, goalV, canV, wg, wres, ctrlV, cgKeep>>

\* Mutation only: controller clears busy after on_complete returned
WK3 ==
  /\ pcw = "w_k3"
  /\ IF cst = "RUNNING" /\ cg = wg
       THEN cst' = "IDLE" /\ cg' = 0 /\ ccancel' = FALSE
       ELSE UNCHANGED <<cst, cg, ccancel>>
  /\ pcw' = "w_idle"
  /\ UNCHANGED <<ownerV, goalV, canV, wg, wres, fbN, ctrlAlive, cres, epV, refV, rosV, lifeV, fault>>

WRun == WF1 \/ WF2 \/ WK1 \/ WK3

-----------------------------------------------------------------------------
AllRest ==
  /\ \A o \in O : pco[o] \in {"idle", "fin"}
  /\ \A g \in G : pcg[g] \in {"idle", "done"} /\ pcc[g] \in {"idle", "done"}
  /\ pcw = "w_idle"

Terminating == AllRest /\ UNCHANGED vars

Next ==
  \/ \E o \in O : OCallStart(o) \/ OCallStop(o) \/ ORun(o)
  \/ OCallDtor
  \/ \E g \in G : GReq(g) \/ GRun(g) \/ CReq(g) \/ CRun(g)
  \/ WPickFb \/ WPickDone("S") \/ WPickDone("C") \/ WRun
  \/ Terminating

Fairness ==
  /\ \A o \in O : WF_vars(ORun(o))
  /\ \A g \in G : WF_vars(GRun(g)) /\ WF_vars(CRun(g))
  /\ WF_vars(WRun) /\ WF_vars(WPickDone("S"))

Spec == Init /\ [][Next]_vars /\ Fairness

-----------------------------------------------------------------------------
(* Invariants                                                               *)
TypeOK ==
  /\ est \in {"STOPPED", "STARTING", "RUNNING", "STOPPING", "DESTROYED"}
  /\ gid \in 0..NG /\ gstate \in {"NONE", "PENDING", "ACTIVE", "DONE"}
  /\ (gid = 0) <=> (gstate = "NONE")
  /\ ghas => gid # 0
  /\ acc \in 0..(2 * NG)
  /\ rs \in [G -> {"NONE", "EXEC", "CANCELING", "SUCCEEDED", "CANCELED"}]
  /\ res \in [G -> {"NONE", "OK", "LOST"}]
  /\ cst \in {"UNINIT", "IDLE", "RESERVED", "RUNNING", "DEINIT", "DEAD"}
  /\ cres \in [G -> {"NONE", "S", "C"}]
  /\ hold \in [O -> 0..NG]

\* succeed()/canceled()/publish_feedback() in an illegal rcl state.
\* _cancel_goal() on a terminal goal is caught inside rclcpp_action (crej) and is NOT a fault.
NoRclError == fault \notin {"rcl_succeed", "rcl_canceled", "rcl_feedback"}
NoCtrlUAF == fault # "ctrl_uaf"
CtrlContract == fault \notin {"double_init", "start_unreserved", "call_uninit"}
NoSpuriousReject == fault # "spurious_reject"

\* the single controller reservation is always the endpoint's goal_
SingleActive ==
  /\ cst \in {"RESERVED", "RUNNING"} => (gid = cg /\ gstate \in {"PENDING", "ACTIVE"})
  /\ gid # 0 => gacc[gid]

NoLostResult == \A g \in G : res[g] # "LOST"
NoOrphanAtServerDeath == ~SrvAlive => \A g \in G : rs[g] \notin Live

\* controller-reported success is never turned into CANCELED for the client
NoResultOverride == \A g \in G : cres[g] = "S" => rs[g] # "CANCELED"

DestroyOrder ==
  /\ Len(dlog) <= Len(DLogOk) /\ dlog = SubSeq(DLogOk, 1, Len(dlog))
  /\ ~srvRef => (~ghas /\ \A o \in O : hold[o] = 0)
  /\ ~cbgRef => ~srvRef
  /\ Len(dlog) >= 1 => est = "DESTROYED"

Quiescent == AllRest /\ cst # "RUNNING"
NoWedge ==
  (Quiescent /\ est = "RUNNING") => ((gid = 0 \/ gstate = "DONE") /\ cst = "IDLE" /\ acc = 0)

(* Liveness                                                                 *)
GoalTerminates == \A g \in G : (rs[g] \in Live) ~> (rs[g] \in Term)
OwnerCallReturns == \A o \in O : (pco[o] \notin {"idle", "fin"}) ~> (pco[o] \in {"idle", "fin"})

-----------------------------------------------------------------------------
(* Reachability witnesses: each is EXPECTED to be violated by TLC           *)
W_InlineStartFeedback == ~(\E g \in G : pcg[g] = "haf2")
W_InlineStartComplete == ~(\E g \in G : pcg[g] = "hak" /\ gres[g] = "S")
W_InlineStartCanceledC4 == ~(\E g \in G : pcg[g] = "hak" /\ gres[g] = "C")
W_CancelBeforeStartC4 == ~(\E g \in G : pcc[g] = "c3" /\ pcg[g] = "ha2" /\ cst = "RESERVED")
W_InlineCancelComplete == ~(\E g \in G : pcc[g] = "c4")
W_InlineCancelDropPath == ~(\E g \in G : pcc[g] = "c4" /\ rs[g] = "EXEC" /\ gid = g /\ ghas)
W_CanceledViaIsCanceling == ~(pcw = "w_k1" /\ wres = "C" /\ rs[wg] = "CANCELING" /\ gid = wg /\ ghas)
W_CancelAcceptedThenSucceed == ~(\E g \in G : cok[g] /\ rs[g] = "SUCCEEDED")
W_CancelRejectedAfterSucceed == ~(\E g \in G : crej[g] /\ rs[g] = "SUCCEEDED")
W_CancelRejectedPending == ~(\E g \in G : pcc[g] = "c2" /\ gid = g /\ gstate = "PENDING" /\ rs[g] = "EXEC" /\ est = "RUNNING")
W_FeedbackDuringCanceling == ~(pcw = "w_f2" /\ rs[wg] = "CANCELING")
W_FeedbackVsStop == ~(pcw = "w_f2" /\ est = "STOPPING")
W_StopDrainWaits == ~(\E o \in O : pco[o] = "sp2" /\ acc > 0)
W_DeinitInlineComplete == ~(\E o \in O : pco[o] = "spk" /\ gid = ocg[o] /\ ghas)
W_DeinitWaitsWorker == ~(\E o \in O : pco[o] = "spw" /\ pcw = "w_k1")
W_StopCancelsGoal == ~(\E g \in G : rs[g] = "CANCELED" /\ pcc[g] = "idle" /\ res[g] = "OK" /\ cres[g] = "NONE")
W_AcceptedAfterStop == ~(\E g \in G : pcg[g] = "ha9" /\ gid # g /\ rs[g] = "EXEC" /\ est # "RUNNING")
W_SecondGoalRejected == ~(\E g, h \in G : g # h /\ gid = h /\ gstate = "ACTIVE" /\ pcg[g] = "hg" /\ est = "RUNNING")
W_C1WindowReject == ~(\E g, h \in G : g # h /\ gid = h /\ gstate = "ACTIVE" /\ cst = "IDLE" /\ pcg[g] = "hg" /\ est = "RUNNING")
W_ExecutorKeepsServer == ~(~srvRef /\ SrvAlive)
W_CallbackAfterDtor == ~(est = "DESTROYED" /\ \E g \in G : pcg[g] = "hg")
W_NextGoalAfterComplete == ~(\E g \in G : g > 1 /\ gacc[g] /\ rs[g - 1] = "SUCCEEDED" /\ gep[g] = gep[g - 1])
W_GoalAfterRestart == ~(\E g \in G : gacc[g] /\ gep[g] = 2)
W_DuplicateStart == ~(\E o \in O : pco[o] = "st1" /\ est = "STARTING")
W_StopWaitsStarting == ~(\E o \in O : pco[o] = "sp1" /\ est = "STARTING")
W_StartFail == ~(\E o \in O : pco[o] = "st3" /\ ~ook[o])
W_ServerLocalDtor == ~(\E g \in G : pcc[g] = "c8" /\ Refs(g) = 1 /\ rs[g] = "CANCELING")
W_QuiescentRunning == ~(Quiescent /\ est = "RUNNING" /\ \E g \in G : gacc[g])
W_DtorDone == ~(pco[1] = "fin" /\ \E g \in G : res[g] = "OK")
=============================================================================
