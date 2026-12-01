# F´ (F Prime) Component Development Checklist

**Component Name:** CameraSimulator  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-01  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.2 for `Blackfly/CameraSimulator` at `28425ba3f0ae`. 🟢 YES 39, 🟠 NO 14, ⚪ N/A 8, 🔵 REVIEW 0, ⚫ UNCHECKED 12._
_Section fingerprints (inputs each section judges): 1=a020fecc92e5 2=a020fecc92e5 3=819d4258b62f 4=46280c15d5d8 5=036298e26bf8_
_Stage: **implementation** (implementation and unit test); sections due: 1, 2, 3, 4_

## Status Legend

| Status | Meaning |
|--------|---------|
| 🟢 YES | Item satisfied -- verified by a tool (or attested by the checked record). |
| 🟠 NO | Not satisfied -- a tool found a violation; see Notes. |
| ⚪ N/A | Not applicable -- the model declares nothing this item concerns. |
| 🔵 REVIEW | Needs a human or LLM judgement; the rule to apply is in Notes. |
| ⚫ UNCHECKED | The deciding tool did not run (missing input, tool or license ack); see Notes. |

**Note:** Any status other than **🟢 YES** requires an explanation in the **Notes** column. A Status cell reads `<status> @<commit>`: decided by the tool at that commit; `by review` when a reviewer decided a row the tool left open; `overridden by reviewer` when a reviewer replaced the tool's verdict (reason in Notes).

## Definitions

| Term | Definition |
|------|------------|
| SDD | Software Description Document — the design documentation for the component. |
| Block diagram | A diagram illustrating the component's ports (and their directions/types), used to visualize the component's interfaces. |

_clang-tidy: 44 rules run; 0 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @28425ba3f0ae by review |  |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @28425ba3f0ae by review |  |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @28425ba3f0ae by review |  |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟢 YES @28425ba3f0ae by review |  |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @28425ba3f0ae by review | host process: no hardware I/O, its only I/O is a local socket and a log file |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🟢 YES @28425ba3f0ae by review |  |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @28425ba3f0ae | R8 pass (42 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @28425ba3f0ae | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @28425ba3f0ae | SDD pass (tier platinum) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @28425ba3f0ae | D9 pass (no failures concern this item) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | ⚪ N/A @28425ba3f0ae | D7: no typed ports in FPP model |
| 2.4 | Are the component input port behaviors described in the SDD? | ⚪ N/A @28425ba3f0ae | D10: no typed input ports in FPP model |
| 2.5 | Are the component input port handlers defined? | ⚫ UNCHECKED @28425ba3f0ae | D1 not run: no FPP files found |
| 2.6 | Are the component command handlers defined? | ⚫ UNCHECKED @28425ba3f0ae | D2 not run: no FPP files found |
| 2.7 | Are the component sequence diagrams documented? | 🟠 NO @28425ba3f0ae | D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @28425ba3f0ae | D9 pass (no failures concern this item) |
| 2.9 | Are the state machine actions defined? | ⚫ UNCHECKED @28425ba3f0ae | D3 not run: no FPP files found |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | ⚪ N/A @28425ba3f0ae | D8: FPP model declares no dictionary items |
| 2.11 | Are component data products documented and consistent with the FPP model? | ⚪ N/A @28425ba3f0ae | D8: FPP model declares no dictionary items |
| 2.12 | Are all data product containers assigned a default priority? | ⚫ UNCHECKED @28425ba3f0ae | D4 not run: no FPP files found |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | ⚫ UNCHECKED @28425ba3f0ae | R6 not run: no FPP files found<br>D10: no typed input ports in FPP model |
| 2.14 | Are port directions and types as expected? | ⚪ N/A @28425ba3f0ae | D7: no typed ports in FPP model |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @28425ba3f0ae | D9 pass (no failures concern this item) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟢 YES @28425ba3f0ae | D5 pass (42 requirement(s) checked) |
| 2.17 | Does the component FPP compile and generate auto-code? | ⚫ UNCHECKED @28425ba3f0ae | D6 not run: no build cache with locs.fpp under the project (run fprime-util generate) or fpp-depend missing |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @28425ba3f0ae | I1 pass (0 dependency module(s) checked; 1 provided by FPP/implicit framework dependencies) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @28425ba3f0ae | I2 pass (1 log(s) scanned) |
| 3.3 | Are all loops properly terminated/bounded? | 🟠 NO @28425ba3f0ae | `cpp/fprime/jpl-c/loop-bounds` Blackfly/CameraSimulator/CameraCore.cpp:424 The loop counter m_payloadLimit is not always decremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Blackfly/CameraSimulator/CameraCore.cpp:424 The loop counter m_payloadSent is not always incremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Blackfly/CameraSimulator/CameraCore.cpp:424 The loop counter m_transferIndex is not always decremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Blackfly/CameraSimulator/ImageRenderer.cpp:381 The loop counter done is not always incremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Blackfly/CameraSimulator/RegisterModel.cpp:95 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Blackfly/CameraSimulator/RegisterModel.cpp:137 The loop counter done is not always incremented in the loop body.<br>... 6 more |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @28425ba3f0ae | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @28425ba3f0ae | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @28425ba3f0ae | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟠 NO @28425ba3f0ae | `cpp/fprime/global-mutable-variable` Blackfly/CameraSimulator/Main.cpp:11 Function-static variable simulator is mutable; declare it local or as a member.<br>`cpp/fprime/global-mutable-variable` Blackfly/CameraSimulator/Main.cpp:12 Function-static variable options is mutable; declare it local or as a member. |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @28425ba3f0ae | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @28425ba3f0ae | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @28425ba3f0ae | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @28425ba3f0ae | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚫ UNCHECKED @28425ba3f0ae | I3 not run: no FPP files found |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @28425ba3f0ae | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @28425ba3f0ae | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @28425ba3f0ae | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟠 NO @28425ba3f0ae | `cpp/fprime/checking-parameter-values` Blackfly/CameraSimulator/ImageRenderer.cpp:97 Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Blackfly/CameraSimulator/ImageRenderer.cpp:98 Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Blackfly/CameraSimulator/ImageRenderer.cpp:99 Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Blackfly/CameraSimulator/ImageRenderer.cpp:102 Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Blackfly/CameraSimulator/ImageRenderer.cpp:103 Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Blackfly/CameraSimulator/ImageRenderer.cpp:104 Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>... 9 more |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @28425ba3f0ae | `cpp/fprime/jpl-c/use-of-assertions-density` Blackfly/CameraSimulator/CameraCore.cpp:75 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Blackfly/CameraSimulator/CameraCore.cpp:186 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Blackfly/CameraSimulator/CameraCore.cpp:248 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Blackfly/CameraSimulator/CameraCore.cpp:286 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Blackfly/CameraSimulator/ImageRenderer.cpp:192 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Blackfly/CameraSimulator/ImageRenderer.cpp:208 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>... 13 more |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @28425ba3f0ae | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @28425ba3f0ae | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @28425ba3f0ae | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @28425ba3f0ae by review | no interrupt handler; the SIGTERM handler sets one flag |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @28425ba3f0ae | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @28425ba3f0ae by review | no interrupts |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @28425ba3f0ae | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @28425ba3f0ae | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @28425ba3f0ae | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟠 NO @28425ba3f0ae | `cpp/fprime/division-guard` Blackfly/CameraSimulator/CameraCore.cpp:304 The divisor periodNs is not checked against zero before this / operation.<br>`cpp/fprime/division-guard` Blackfly/CameraSimulator/ImageRenderer.cpp:127 The divisor period is not checked against zero before this % operation.<br>`cpp/fprime/division-guard` Blackfly/CameraSimulator/ImageRenderer.cpp:128 The divisor period is not checked against zero before this % operation.<br>`cpp/fprime/division-guard` Blackfly/CameraSimulator/ImageRenderer.cpp:134 The divisor period is not checked against zero before this % operation.<br>`cpp/fprime/division-guard` Blackfly/CameraSimulator/ImageRenderer.cpp:152 The divisor period is not checked against zero before this / operation.<br>`cpp/fprime/division-guard` Blackfly/CameraSimulator/ImageRenderer.cpp:152 The divisor period is not checked against zero before this % operation.<br>... 7 more |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @28425ba3f0ae | `cpp/fprime/unchecked-array-index` Blackfly/CameraSimulator/CameraCore.cpp:345 Index m_queueHead is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Blackfly/CameraSimulator/ImageRenderer.cpp:344 Index rowPhase is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Blackfly/CameraSimulator/RegisterModel.cpp:78 Index powerUpOffset is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Blackfly/CameraSimulator/RegisterModel.cpp:146 Index powerUpOffset is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Blackfly/CameraSimulator/RegisterModel.cpp:231 Index powerUpOffset is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Blackfly/CameraSimulator/RegisterModel.cpp:239 Index powerUpOffset is not checked against the array bounds before this access.<br>... 22 more |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @28425ba3f0ae | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @28425ba3f0ae | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @28425ba3f0ae | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @28425ba3f0ae | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🟢 YES @28425ba3f0ae by review |  |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @28425ba3f0ae | `cpp/fprime/magic-numbers` Blackfly/CameraSimulator/CameraCore.cpp:92 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Blackfly/CameraSimulator/CameraCore.cpp:370 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Blackfly/CameraSimulator/CameraCore.cpp:372 Magic number 18; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Blackfly/CameraSimulator/CameraCore.cpp:373 Magic number 20; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Blackfly/CameraSimulator/CameraCore.cpp:374 Magic number 28; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Blackfly/CameraSimulator/CameraCore.cpp:376 Magic number 36; consider a named constant (enum, static constexpr, or #define).<br>... 37 more |
| 3.35 | Verify no use of printf | 🟠 NO @28425ba3f0ae | `cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:106 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:266 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:307 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:335 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:379 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:447 Call to snprintf; use F Prime events/logging instead.<br>... 15 more |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟠 NO @28425ba3f0ae | `cpp/fprime/jpl-c/basic-int-types` Blackfly/CameraSimulator/ImageRenderer.cpp:46 character uses the basic integral type char rather than a typedef with size and signedness.<br>`cpp/fprime/jpl-c/basic-int-types` Blackfly/CameraSimulator/Main.cpp:9 main uses the basic integral type int rather than a typedef with size and signedness.<br>`cpp/fprime/jpl-c/basic-int-types` Blackfly/CameraSimulator/Main.cpp:9 argc uses the basic integral type int rather than a typedef with size and signedness.<br>`cpp/fprime/jpl-c/basic-int-types` Blackfly/CameraSimulator/Main.cpp:9 argv uses the basic integral type char rather than a typedef with size and signedness.<br>`cpp/fprime/jpl-c/basic-int-types` Blackfly/CameraSimulator/Simulator.cpp:107 argv uses the basic integral type char rather than a typedef with size and signedness.<br>`cpp/fprime/jpl-c/basic-int-types` Blackfly/CameraSimulator/StampFont.hpp:20 character uses the basic integral type char rather than a typedef with size and signedness. |
| 3.37 | Does the component pass static analysis? | 🟠 NO @28425ba3f0ae | I4: Blackfly/CameraSimulator/ImageRenderer.cpp:97: [medium] cpp/fprime/checking-parameter-values: Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Blackfly/CameraSimulator/ImageRenderer.cpp:98: [medium] cpp/fprime/checking-parameter-values: Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Blackfly/CameraSimulator/ImageRenderer.cpp:99: [medium] cpp/fprime/checking-parameter-values: Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Blackfly/CameraSimulator/ImageRenderer.cpp:102: [medium] cpp/fprime/checking-parameter-values: Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Blackfly/CameraSimulator/ImageRenderer.cpp:103: [medium] cpp/fprime/checking-parameter-values: Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Blackfly/CameraSimulator/ImageRenderer.cpp:104: [medium] cpp/fprime/checking-parameter-values: Parameter rgb is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>... 72 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @28425ba3f0ae by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @28425ba3f0ae | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @28425ba3f0ae | U3 pass (0 dependency module(s) checked) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟢 YES @28425ba3f0ae by review |  |
| 4.4 | Do the unit tests pass a memory leak check? | ⚫ UNCHECKED @28425ba3f0ae | U4 not run: not done yet: the leak check (unit-test executable under LeakSanitizer/valgrind) has not been run |
| 4.5 | Is there sufficient code coverage? | ⚫ UNCHECKED @28425ba3f0ae | U5 not run: not done yet: no coverage/summary.txt; 'fprime-util check --coverage' has not been run for the module |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟠 NO @28425ba3f0ae | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:106 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:266 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:307 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:335 Call to snprintf; use F Prime events/logging instead.<br>`cpp/fprime/no-printf` Blackfly/CameraSimulator/CameraCore.cpp:379 Call to snprintf; use F Prime events/logging instead.<br>... 16 more |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚫ UNCHECKED @28425ba3f0ae | C1 not run: not done yet: no topology build performed by this run (pass --deployment with --build, or the process builds the deployment) |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @28425ba3f0ae | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @28425ba3f0ae | D7: no typed ports in FPP model<br>D8: FPP model declares no dictionary items<br>D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale)<br>SDD pass (tier platinum) |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @28425ba3f0ae | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Nothing to review at the **implementation** stage.
