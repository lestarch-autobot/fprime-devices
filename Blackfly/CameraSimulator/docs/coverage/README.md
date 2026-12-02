# Coverage of the CameraSimulator unit tests

Sanitizer build (`Debug`, gcov) of the program and its tests, all 44 tests (the two load tests only with the optimized program), gcovr 8.8,
unreachable and throw branches excluded. The process tests ran the instrumented program, so
the highest rate of `ProcessFrameRate` was not run in this build.

| Measure | Covered | Total | Percent |
|---|---|---|---|
| Lines | 1341 | 1394 | 96 |
| Branches | 1128 | 1496 | 75 |

Target (SDD): 95 percent of lines. `lines.txt` and `branches.txt` list each file with its
uncovered lines; `summary.json` is the machine-readable summary. Branches not taken are mostly
the failing side of `FW_ASSERT` and of system calls that did not fail.
