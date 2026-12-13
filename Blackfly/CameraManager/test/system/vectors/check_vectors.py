#!/usr/bin/env python3
"""Mutation-vector gate of the CameraManager component plan (the project's `test/system/vectors/check_vectors.py` beside this plan): `python3 check_vectors.py [vector ...]` (exit 0 = green).

`fth vectors` judges a record with the legacy engine, which refuses a plan whose checks live in the test
functions (this plan). This gate judges each vector the way the auditor does: the test functions are replayed
over the vector's exported record (`--fth-replay-record`, with the vector's planted fault) and the verdicts are
read from the replay's junit. A vector is `{record/, vector.json, expected-verdicts.json}`; vector.json =
`{"kind": "baseline" | "single-fault", "tests": [ids replayed], "plant": {test: fault}, "baseline": name,
"profile": "full" | "limited"}`; the replay runs in the profile the record was made in (default full), because the
profile sets the durations and counts of the stimulus and the replay must send exactly the recorded commands.

* every vector: verdict and failed list of each of its tests equal expected-verdicts.json;
* baseline: holds every test of the plan, each PASS;
* single-fault: the target is FAIL, its failed list is exactly the planted fault's declared `fails`, every declared
  check holds in the baseline (a check that fails without the fault shows nothing), and every other test of the
  vector judges as in the baseline.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

import fth
from fth.junit import replay_findings_from_junit, verdicts_from_junit
from fth.plan import load_plan
from fth.seal import pytest_clean_env, pytest_isolation_args

HERE = Path(__file__).resolve().parent
SYSTEM = HERE.parent


def replay(vdir, meta):
    with tempfile.TemporaryDirectory(prefix="cammgr-vector-") as td:
        junit = Path(td) / "junit.xml"
        args = [sys.executable, "-P", "-m", "pytest", "-q", "-p", "fth.pytest_plugin",
                f"--fth-plan={SYSTEM / 'plan.json'}", f"--fth-run-dir={td}", f"--fth-bench={SYSTEM / 'bench.json'}",
                "--fth-dry-run", "--fth-allow-partial", f"--fth-replay-record={vdir / 'record'}",
                f"--junitxml={junit}", "-o", "junit_family=xunit1", "-p", "no:cacheprovider"]
        args += [f"--fth-plant={test}={fault}" for test, fault in meta.get("plant", {}).items()]
        # the order of the plan, which is the order of the run: the replay takes the recorded commands in sequence
        names = ["test_" + t.replace("-", "_") for t in meta.get("tests") or load_plan(SYSTEM / "plan.json").test_ids]
        args += pytest_isolation_args(SYSTEM / "tests")
        args += [f"{SYSTEM / 'tests' / (n + '.py')}::{n}" for n in names]
        env = dict(pytest_clean_env(), PYTHONPATH=str(Path(fth.__file__).resolve().parents[1]),  # fth only
                   LDC_PROFILE=meta.get("profile", "full"))
        run = subprocess.run(args, cwd=td, capture_output=True, text=True, env=env)
        if not junit.is_file() or run.returncode not in (0, 1):
            raise RuntimeError(f"replay refused (pytest exit {run.returncode}): {run.stdout[-600:]} {run.stderr[-600:]}")
        tests = verdicts_from_junit(load_plan(SYSTEM / "plan.json"), junit)["tests"]
        return tests, replay_findings_from_junit(junit)  # findings: a command sent that the record lacks, or the reverse


def problems(vdir, plan, write):
    meta = json.loads((vdir / "vector.json").read_text())
    ids = meta.get("tests") or plan.test_ids
    tests, findings = replay(vdir, meta)
    got = {t: {"verdict": v["verdict"], "failed": v["failed"]} for t, v in tests.items() if t in ids}
    expected = vdir / "expected-verdicts.json"
    if write:
        expected.write_text(json.dumps({"tests": got}, indent=1, sort_keys=True) + "\n")
    want = json.loads(expected.read_text())["tests"]
    bad = [f"{t}: got {got.get(t)}, expected {want.get(t)}" for t in ids if got.get(t) != want.get(t)]
    bad += [f"{t}: replay did not send exactly the recorded commands: {f}" for t, found in sorted(findings.items()) for f in found]
    if meta["kind"] == "single-fault":
        base = json.loads((HERE / meta["baseline"] / "expected-verdicts.json").read_text())["tests"]
        if len(meta.get("plant", {})) != 1:
            return bad + ["single-fault vector must plant exactly one (test, fault)"]
        (target, fault), = meta["plant"].items()
        declared = plan.registry.planted_faults[fault].fails.get(target, [])
        failed = got[target]["failed"]
        if got[target]["verdict"] != "FAIL":
            bad.append(f"{target}: planted {fault} but verdict is {got[target]['verdict']}")
        bad += [f"{target}: declared check did not fail: {c}" for c in declared if c not in failed]
        # the vector shows the fault only where the check holds without it: a declared check that the baseline already
        # fails proves nothing (off the bench: L5-2 on a simulator in slot 0), and such a vector is refused
        bad += [f"{target}: declared check already fails in the baseline, the vector shows nothing: {c}"
                for c in declared if c in base.get(target, {"failed": declared})["failed"]]
        bad += [f"{target}: failed beyond the declared set: {c}" for c in failed if c not in declared]
        bad += [f"{t}: {got[t]} differs from the baseline {base[t]}" for t in ids if t != target and got[t] != base[t]]
    elif meta["kind"] == "baseline":
        bad += [f"baseline does not hold plan test {t}" for t in plan.test_ids if t not in ids]
        # a baseline with a failed test is no baseline: the gate stays closed until every test passes without a fault
        bad += [f"baseline: {t} is {got[t]['verdict']}, a baseline holds PASS only" for t in ids if got[t]["verdict"] != "PASS"]
    else:
        bad.append(f"unknown kind {meta['kind']}")
    return bad


def main(argv):
    write = "--write-expected" in argv  # development: pin what the replay gives now, then read it
    names = [a for a in argv if not a.startswith("--")]
    plan = load_plan(SYSTEM / "plan.json")
    dirs = sorted(p for p in HERE.iterdir() if (p / "vector.json").is_file() and (not names or p.name in names))
    faults, ok = set(), bool(dirs)
    for vdir in sorted(dirs, key=lambda p: json.loads((p / "vector.json").read_text())["kind"] != "baseline"):
        bad = problems(vdir, plan, write)
        ok = ok and not bad
        faults |= set(json.loads((vdir / "vector.json").read_text()).get("plant", {}).values())
        print(("ok  " if not bad else "FAIL"), vdir.name)
        for line in bad:
            print("    ", line)
    missing = sorted(set(plan.registry.planted_faults) - faults) if not names else []
    if missing:
        ok = False
        print("FAIL no vector for planted fault(s):", ", ".join(missing))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
