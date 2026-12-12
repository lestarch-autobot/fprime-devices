# Coverage of the CameraSimulator unit tests

Unit-test build of the project (`fprime-util generate --ut`, gcc 11, gcov), all 51 tests: 49 passed, the two load
tests (`ProcessFiveHz`, `ProcessElevenInstances`) skipped because they run only with the optimized program. gcovr 8.2,
unreachable and throw branches excluded. The process tests ran the instrumented program, so
the highest rate of `ProcessFrameRate` was not run in this build.

| Measure | Covered | Total | Percent |
|---|---|---|---|
| Lines | 1353 | 1401 | 96 |
| Branches | 1154 | 1549 | 74 |

Target (SDD): 95 percent of lines. `lines.txt` and `branches.txt` list each file with its
uncovered lines; `summary.json` is the machine-readable summary. Branches not taken are mostly
the failing side of `FW_ASSERT` and of system calls that did not fail.
