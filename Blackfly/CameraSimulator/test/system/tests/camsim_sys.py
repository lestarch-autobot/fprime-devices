"""Stimulus helpers and named checks of the CameraSimulator component plan (../plan.json), run by `fth run`.

Needs the assembled Ldc deployment and the bench actions of ../bench.json. Every named check reads rows of the
record: events of the window and the evidence rows the bench actions printed (control traces, simulator logs,
stored products). The file checks are those of ../bench/camsim_checks.py; ../kat/test_camsim_sys.py tries each
check here with a passing and a failing row set.
"""
CAPTURE_S = 5
TIMEOUT_S = 8  # longer than the flight software's image timeout of 5000 ms
STOP_S = 3
BRACKET_S = 3
DIFFERENT_MIN = 0.25
CHARACTER_MIN = 64


def bracket(bench):
    """The Health sample after the last command (each command dispatched changes cmdDisp.CommandsDispatched; the
    packet is sent on the next 1 Hz tick). A fixed wait sized to that tick, not a wait for one more sample: that sample can arrive while
    `send` returns and is then not counted (RF-4). The window's `Health samples` check judges only that the packet
    flows, not that this sample is present."""
    bench.wait(BRACKET_S)


START_MS_MAX = 250
# blackfly-camsim of the optimised build (Release, -O2) of the project on the machine of the run (ledger: which); the manifest pins this file
SIMULATOR_SHA256 = "9e93b9a4b31c707b86046a6add4a9b3fc72a7659ac2837374525dcbb16222ef2"
BEFORE_S = 15  # run-fsw.sh starts the simulators, then the flight software: a START line is at most this much older


def _bracketed(texts, value):
    """One text names the value whole as a member of its bracketed list."""
    lists = [t[t.rfind("[") + 1:-1].split(", ") for t in texts if t.endswith("]") and "[" in t]
    return bool(value) and any(value in members for members in lists)


def versions(h):
    """Project and framework version events hold the describe strings of the checkout the image was built from."""
    rows = h.evidence("provenance")
    if not rows or not rows[-1].get("describe"):
        return False, "no describe strings in the provenance row"
    want = rows[-1]["describe"]
    project = [e.text for e in h.window.events("version.ProjectVersion")]
    framework = [e.text for e in h.window.events("version.FrameworkVersion")]
    holds = _bracketed(project, want.get("project")) and _bracketed(framework, want.get("framework"))
    return holds, f"project {project} for {want.get('project')}; framework {framework} for {want.get('framework')}"


def _image(h):
    rows = [r for r in h.evidence("camsim_provenance") if r.get("kind") == "image"]
    return rows[-1] if rows else {}


def library_version(h):
    """The library version event names the describe string of the fprime-devices checkout of the image."""
    want = _image(h).get("describe")
    texts = [e.text for e in h.window.events("version.LibraryVersions")]
    return _bracketed(texts, "fprime-devices@%s" % want if want else None), f"library {texts} for fprime-devices@{want}"


def simulator_binaries(slots):
    """Every running simulator's program file and the simulator file of uut/ have the sha256 the package pins."""
    def fn(h):
        want = SIMULATOR_SHA256
        if _image(h).get("sha256") != want:
            return False, f"simulator file of uut {_image(h).get('sha256')}, pinned {want}"
        rows = {r["slot"]: r for r in h.evidence("camsim_provenance") if r.get("kind") == "simulator"}
        bad = [s for s in slots if s not in rows or not want or rows[s].get("sha256") != want]
        return not bad, f"pinned simulator file sha256 {want}; slots running another file or none {bad}"
    return fn


# ---------------------------------------------------------------- simulator logs (rows of `camsim_logs`)

def _logs(h, slots):
    """The newest log row of each slot; None for a slot without a row or without a log file."""
    rows = {}
    for row in h.evidence("camsim_logs"):
        if row.get("kind") == "log" and row.get("present"):
            rows[row["slot"]] = row
    return {slot: rows.get(slot) for slot in slots}


def simulators_ran(slots, restart="restart"):
    """Each slot's log begins with the START line of that slot, written at this restart by a process still running."""
    def fn(h):
        starts = [r["start_unix"] for r in h.evidence(restart) if "start_unix" in r]
        if not starts:
            return False, f"no {restart} row"
        bad = [slot for slot, row in _logs(h, slots).items()
               if row is None or not (row["first_line"] or "").startswith("START slot %d " % slot)
               or row["wall"] is None or row["wall"] < starts[-1] - BEFORE_S or not row["alive"]]
        return not bad, f"slots without a running simulator started at this restart ({starts[-1]:.0f}) {bad}"
    return fn


def logs_clean(slots):
    """No REJECTED or UNMODELLED message, no late frame, no FAULT and no CLIENT BACKLOG line."""
    def fn(h):
        bad = {}
        for slot, row in _logs(h, slots).items():
            if row is None:
                bad[slot] = "no log row"
            elif row["problem_count"] != 0:
                bad[slot] = "%d problem lines %s" % (row["problem_count"], row["problems"][:3])
        return not bad, f"{len(slots)} logs; failing {bad}"
    return fn


def spoken_to(slots):
    """The flight software spoke to each simulator: one MSG line or more in its log."""
    def fn(h):
        counts = {slot: (row["messages"] if row else None) for slot, row in _logs(h, slots).items()}
        bad = [slot for slot, count in counts.items() if not count]
        return not bad, f"MSG lines per slot {counts}; none in {bad}"
    return fn


def frames_sent(slot):
    def fn(h):
        row = _logs(h, [slot])[slot]
        count = row["frames"] if row else None
        return count is not None and count >= 1, f"{count} FRAME lines of frames sent whole in the log of slot {slot}"
    return fn


def no_frames(slot):
    """The simulator began and sent no frame."""
    def fn(h):
        row = _logs(h, [slot])[slot]
        if row is None:
            return False, f"no log row of slot {slot}"
        return row["frames"] == 0 and row["leaders"] == 0, f"{row['frames']} FRAME and {row['leaders']} LEADER lines in the log of slot {slot}"
    return fn


def no_leader_after_stop(slot):
    """An AcquisitionStop write is in the log and no LEADER line follows the last one."""
    def fn(h):
        row = _logs(h, [slot])[slot]
        if row is None or not row["stop_seen"]:
            return False, f"no AcquisitionStop write in the log of slot {slot}"
        return row["leaders_after_stop"] == 0, f"{row['leaders_after_stop']} LEADER lines after the last AcquisitionStop of slot {slot}"
    return fn


def start_accepted(slot):
    def fn(h):
        row = _logs(h, [slot])[slot]
        count = row["starts_accepted"] if row else None
        return count is not None and count >= 1, f"{count} AcquisitionStart writes answered with success in the log of slot {slot}"
    return fn


# ---------------------------------------------------------------- control traces (rows of `control_traces`)

def differences(reference, measured):
    """Differences of two exchange lists; empty when every exchange agrees in every field of the row."""
    out = []
    if len(reference) != len(measured):
        out.append("exchanges: reference %d, simulator %d" % (len(reference), len(measured)))
    for index, (want, got) in enumerate(zip(reference, measured)):
        if list(want) != list(got):
            out.append("exchange %d: reference %s, simulator %s" % (index, list(want), list(got)))
    return out


def _exchanges(h, kind, slot=None):
    rows = [r for r in h.evidence("control_traces") if r.get("kind") == kind and (slot is None or r.get("slot") == slot)]
    if len(rows) != 1 or "exchanges" not in rows[0]:
        return None, "%d %s rows%s%s" % (len(rows), kind, "" if slot is None else " of slot %d" % slot,
                                        ": %s" % rows[0].get("error") if rows else "")
    return rows[0]["exchanges"], ""


def _compare(reference, measured, why):
    if reference is None or measured is None:
        return False, why
    found = differences(reference, measured)
    return len(reference) > 0 and not found, f"{len(reference)} reference exchanges, {len(measured)} measured; {found[:3]}"


def start_within(slot):
    """The slot's trace holds one AcquisitionStart write: pending once or more, then success, in 250 ms or less."""
    def fn(h):
        rows = [r for r in h.evidence("control_traces") if r.get("kind") == "trace" and r.get("slot") == slot]
        starts = rows[0].get("starts") if len(rows) == 1 else None
        if not starts or len(starts) != 1:
            return False, f"AcquisitionStart writes in the trace of slot {slot}: {starts}"
        status, gencp, waited, pending = starts[0]
        return status == 0 and gencp == 0 and pending >= 1 and waited <= START_MS_MAX, \
            f"status {status}, GenCP status 0x{gencp:04X}, pending {pending}, waited {waited} ms"
    return fn


def trace_equals_file(slot):
    """The slot's control trace against the committed trace of the reference camera (the `reference` row)."""
    def fn(h):
        measured, why = _exchanges(h, "trace", slot)
        reference, why_reference = _exchanges(h, "reference")
        return _compare(reference, measured, why or why_reference)
    return fn


def trace_equals_slot(slot, reference_slot):
    """The slot's control trace against the trace the reference camera of `reference_slot` gave in this test."""
    def fn(h):
        measured, why = _exchanges(h, "trace", slot)
        reference, why_reference = _exchanges(h, "trace", reference_slot)
        return _compare(reference, measured, why or why_reference)
    return fn


# ---------------------------------------------------------------- stored products (rows of `camsim_products`)

def stamp_of(slot, block_id, camera_timestamp_ns):
    """Stamp lines for a product's slot, block ID and camera timestamp (SDD, Table 7)."""
    milliseconds = camera_timestamp_ns // 1000000
    return ["SLOT %d" % slot, "IDX %09d" % (block_id % 1000000000),
            "T %07d.%03d" % ((milliseconds // 1000) % 10000000, milliseconds % 1000)]


def _products(h, slots):
    """Product rows read whole, of the slots asked for."""
    return [r for r in h.evidence("camsim_products") if r.get("kind") == "product" and "info" in r and r["slot"] in slots]


def products_of(slots):
    """A first and a last stored product of every slot, each read whole, each naming its own slot; no other slot."""
    def fn(h):
        rows = [r for r in h.evidence("camsim_products") if r.get("kind") == "product"]
        have = {(r["slot"], r["which"]) for r in _products(h, slots) if r["info"]["slot"] == r["slot"]}
        missing = [(s, w) for s in slots for w in ("first", "last") if (s, w) not in have]
        extra = sorted({r["slot"] for r in rows} - set(slots))
        unread = [r for r in h.evidence("camsim_products") if r.get("kind") == "unread"]
        return not missing and not extra and not unread, f"{len(have)} products read; missing {missing}; other slots {extra}; {len(unread)} files unread"
    return fn


def same_size(a, b):
    """The first stored products of two slots have one width and one height: the reference camera is in the simulator's geometry."""
    def fn(h):
        first = {r["slot"]: (r["info"]["width"], r["info"]["height"]) for r in _products(h, [a, b]) if r["which"] == "first"}
        return a in first and b in first and first[a] == first[b], f"(width, height) of the first product by slot {first}"
    return fn


def products_whole(slot):
    """The slot's first and last stored product hold width x height pixels of the bits of their pixel format."""
    def fn(h):
        rows = _products(h, [slot])
        unread = [r for r in h.evidence("camsim_products") if r.get("kind") == "unread"]
        sizes = [(r["which"], r["bytes"], (r["info"]["width"] * r["info"]["height"] * ((r["info"]["pixelFormatCode"] >> 16) & 0xFF) + 7) // 8)
                 for r in rows]
        bad = [size for size in sizes if size[1] != size[2] or size[2] == 0]
        return len(rows) == 2 and not bad and not unread, f"(product, pixel bytes, bytes of the size and format) {sizes}; {len(unread)} files unread"
    return fn


def stamps_read(slots):
    """The characters read from each picture equal the product's slot, block ID and camera timestamp."""
    def fn(h):
        rows = _products(h, slots)
        bad = [(r["slot"], r["which"], r["stamp"]) for r in rows
               if r["stamp"] != stamp_of(r["info"]["slot"], r["info"]["blockId"], r["info"]["cameraTimestamp"])]
        return len(rows) == 2 * len(slots) and not bad, f"{len(rows)} stamps read; differing {bad[:3]}"
    return fn


def characters_high(slots):
    def fn(h):
        rows = _products(h, slots)
        low = [(r["slot"], r["which"], r["character_height"]) for r in rows if r["character_height"] < CHARACTER_MIN]
        heights = sorted({r["character_height"] for r in rows})
        return len(rows) == 2 * len(slots) and not low, f"{len(rows)} pictures; character heights {heights}; below {CHARACTER_MIN}: {low[:3]}"
    return fn


def pairs_differ(slots):
    """Every pair of slots: the first pictures have one size and differ in 25 percent of pixels or more."""
    def fn(h):
        rows = {(r["a"], r["b"]): r for r in h.evidence("camsim_products") if r.get("kind") == "pair"}
        want = [(a, b) for i, a in enumerate(slots) for b in slots[i + 1:]]
        bad = [(a, b, rows.get((a, b), {}).get("fraction")) for a, b in want
               if (a, b) not in rows or not rows[(a, b)]["same_size"] or rows[(a, b)]["fraction"] < DIFFERENT_MIN]
        shares = [r["fraction"] for r in rows.values() if r.get("fraction") is not None]
        return not bad, f"{len(want)} pairs; smallest share {min(shares) if shares else None}; failing {bad[:3]}"
    return fn
