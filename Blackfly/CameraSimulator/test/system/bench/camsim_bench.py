#!/usr/bin/env python3
"""Bench actions of the CameraSimulator component plan, beside the project's (uut/test/system/bench/ldc_bench.py).

Run from the campaign directory (uut/ = the project checkout): `python3 <this file> <action> <logs>`. The project's
bench script is imported from uut/ and never changed; its state file, run directory and pid files are used as they
are, so the project's `restart` and stop work after any action here. Nothing is killed by name.

  restart_twelve_simulators   stop the flight software and its simulators (stop-fsw.sh, by pid), start it with twelve
                           simulators, slots 0-11, and no camera (run-fsw.sh -n 12)
  control_traces           the control trace files this boot of the flight software wrote, one row each
  camsim_logs              the log of every simulator of this boot, one row each
  camsim_provenance        the program file of every running simulator (/proc/<pid>/exe) and its sha256, the sha256
                           of the simulator file of uut/, and `git describe` of uut/lib/fprime-devices
  camsim_products          first and last stored product of each slot, of the slot's newest capture sequence of this boot:
                           header fields, the stamp read from the picture, and for each pair of slots the share of
                           pixels in which their first pictures differ outside the stamp box
"""
import json
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(Path.cwd() / "uut/test/system/bench"))
sys.path.insert(0, str(HERE.parent / "tests"))
import camsim_checks as checks  # noqa: E402

ROW_LINES_MAX = 10  # problem lines of a log kept in its row; the count is kept whole
REFERENCE = HERE / "reference" / "start-stop.trace"


def evidence(data):
    print("EVIDENCE " + json.dumps(data, sort_keys=True), flush=True)


def act_restart_twelve_simulators(lb, logs, state):
    peak = lb.stop_fsw(state)  # None: stop-fsw.sh printed no memory peak (nothing was running, or it failed)
    state.setdefault("peaks", []).append(peak)
    state.pop("kill_paths", None)
    time.sleep(1)
    run = Path(state["work"]) / "run"
    subprocess.run([str(lb.HERE / "run-fsw.sh"), "-n", "12", "-r", state["root"], "-d", str(run), "-p", str(lb.FSW_PORT)],
                   check=True, timeout=60, stdout=subprocess.DEVNULL)
    pid = int((run / "fsw.pid").read_text())
    row = {"pid": pid, "start_unix": lb.process_start(pid), "root": state["root"],
           "simulators": [int(p) for p in (run / "camsim.pids").read_text().split()], "swap": None}
    state["fsw"] = row
    lb.save(logs, state)
    time.sleep(8)  # start-up, TCP connection and the first telemetry, as the project's restart
    evidence(dict(row, kind="restart_twelve_simulators", peak_before=peak))


def act_control_traces(lb, logs, state):
    run = Path(state["work"]) / "run"
    since = state["fsw"]["start_unix"]
    for path in sorted(run.glob("ControlTrace_slot*_seq*.txt")):
        if path.stat().st_mtime < since:
            continue  # a file of an earlier boot
        slot, sequence = (int(n) for n in path.stem.replace("ControlTrace_slot", "").split("_seq"))
        row = {"kind": "trace", "slot": slot, "sequence": sequence, "file": path.name, "mtime": path.stat().st_mtime}
        try:
            text = path.read_text(encoding="ascii")
            row["exchanges"] = checks.parse_trace(text)
            row["starts"] = checks.acquisition_starts(text)
        except (ValueError, UnicodeDecodeError) as exc:
            row["error"] = str(exc)
        evidence(row)
    row = {"kind": "reference", "file": REFERENCE.name}
    try:
        row["exchanges"] = checks.read_reference_trace(str(REFERENCE))
    except (ValueError, OSError, UnicodeDecodeError) as exc:
        row["error"] = str(exc)
    evidence(row)
    evidence({"kind": "summary", "time": time.time(), "fsw_start_unix": since})


def act_camsim_provenance(lb, logs, state):
    image = lb.ROOT / "build-fprime-automatic-native/bin/Linux/blackfly-camsim"
    for slot, pid in zip(simulator_slots(state), state["fsw"]["simulators"]):
        row = {"kind": "simulator", "slot": slot, "pid": pid}
        try:
            exe = Path(f"/proc/{pid}/exe").resolve(strict=True)
            row.update({"exe": str(exe), "sha256": lb.sha256(exe)})
        except OSError as exc:
            row["error"] = str(exc)
        evidence(row)
    out = subprocess.run(["git", "-C", str(lb.ROOT / "lib/fprime-devices"), "describe", "--tags", "--always"],
                         capture_output=True, text=True)
    row = {"kind": "image", "path": str(image), "describe": out.stdout.strip() or None}
    try:
        row["sha256"] = lb.sha256(image)
    except OSError as exc:
        row["error"] = str(exc)
    evidence(row)


def simulator_slots(state):
    count = len(state["fsw"]["simulators"])
    return list(range(12 - count, 12))


def log_row(slot, pid, path):
    """What the checks need of one simulator log (camsim_checks): counts, and the first lines of each kind of problem."""
    row = {"kind": "log", "slot": slot, "pid": pid, "present": path.is_file(), "alive": Path(f"/proc/{pid}").exists()}
    if not row["present"]:
        return row
    lines = checks.last_start(checks.read_log(str(path)))  # this boot's simulator only
    problems = checks.log_faults(lines)
    late = checks.leaders_after_stop(lines)
    row.update({"line_count": len(lines), "first_line": lines[0][1] if lines else None,
                "messages": sum(1 for _, text in lines if text.startswith("MSG ")),
                "problem_count": len(problems), "problems": problems[:ROW_LINES_MAX],
                "frames": checks.count_frames(lines), "leaders": checks.count_leaders(lines),
                "wall": checks.start_wall(lines), "starts_accepted": checks.starts_accepted(lines),
                "stop_seen": late is not None, "leaders_after_stop": None if late is None else len(late)})
    return row


def act_camsim_logs(lb, logs, state):
    run = Path(state["work"]) / "run"
    slots = simulator_slots(state)
    for slot, pid in zip(slots, state["fsw"]["simulators"]):
        evidence(log_row(slot, pid, run / "logs" / f"camsim-{slot}.log"))
    evidence({"kind": "summary", "time": time.time(), "slots": slots})


def differing(numpy, a, b, width, height):
    """camsim_checks.fraction_different with numpy (the pure function takes minutes on a 24-megapixel pair)."""
    box_width, box_height = checks.stamp_box(width)
    different = numpy.frombuffer(a, dtype=numpy.uint8).reshape(height, width) != \
        numpy.frombuffer(b, dtype=numpy.uint8).reshape(height, width)
    different[:min(box_height, height), :min(box_width, width)] = False
    total = width * height - min(box_height, height) * min(box_width, width)
    return (int(different.sum()) / total) if total else 0.0


def act_camsim_products(lb, logs, state):
    import numpy
    since = state["fsw"]["start_unix"]
    rows = []
    for path, _session, _boot in lb.store_files(state["root"]):  # session directories and staging, as the project lists them
        if path.suffix != ".fdp":
            continue
        try:
            if path.stat().st_mtime < since:
                continue
            row = lb.parse_product(path)
        except OSError as exc:
            evidence({"kind": "unread", "path": str(path), "error": str(exc)})
            continue
        if row is not None and row["form"] == "RAW":
            rows.append((row["sequence"], row["slot"], row["index"], path))
    first = {}
    newest = None
    for slot in sorted({r[1] for r in rows}):
        newest = max(r[0] for r in rows if r[1] == slot)  # the slot's newest capture
        ordered = sorted(r for r in rows if r[1] == slot and r[0] == newest)
        for which, (_, _, index, path) in (("first", ordered[0]), ("last", ordered[-1])):
            out = {"kind": "product", "which": which, "slot": slot, "sequence": newest, "index": index, "path": str(path),
                   "count": len(ordered)}
            try:
                info, pixels = checks.read_product(path.read_bytes())
                levels = checks.to_levels(pixels, info["pixelFormatCode"], info["width"], info["height"])
                stamp, character_height = checks.read_stamp(levels, info["width"], info["height"])
                out.update({"info": info, "stamp": stamp, "character_height": character_height, "bytes": len(pixels)})
                if which == "first":
                    first[slot] = (info["width"], info["height"], levels)
            except (ValueError, OSError, IndexError) as exc:
                out["error"] = str(exc)
            evidence(out)
    slots = sorted(first)
    for i, a in enumerate(slots):
        for b in slots[i + 1:]:
            same = first[a][:2] == first[b][:2]
            evidence({"kind": "pair", "a": a, "b": b, "same_size": same,
                      "fraction": differing(numpy, first[a][2], first[b][2], first[a][0], first[a][1]) if same else None})
    evidence({"kind": "summary", "time": time.time(), "sequence": newest, "slots": slots, "root": state["root"]})


ACTIONS = {"restart_twelve_simulators": act_restart_twelve_simulators, "control_traces": act_control_traces,
           "camsim_logs": act_camsim_logs, "camsim_provenance": act_camsim_provenance, "camsim_products": act_camsim_products}


def main(argv):
    if len(argv) != 3 or argv[1] not in ACTIONS:
        print(__doc__, file=sys.stderr)
        return 2
    import ldc_bench as lb
    state = lb.load(argv[2])
    ACTIONS[argv[1]](lb, argv[2], state)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
