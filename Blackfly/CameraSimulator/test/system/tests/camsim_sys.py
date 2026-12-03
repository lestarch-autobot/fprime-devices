"""Stimulus helpers and named checks of the CameraSimulator component plan (../plan.json), run by `fth run`.

Needs the assembled Ldc deployment and the bench actions of ../bench.json. Every named check reads rows of the
record: events of the window and the evidence rows the bench actions printed (control traces, simulator logs,
stored products). The file checks are those of camsim_checks.py.
"""
SAMPLE = "cmdDisp.CommandsDispatched"
CAPTURE_S = 5
STOP_S = 3
DIFFERENT_MIN = 0.25
CHARACTER_MIN = 64


def bracket(bench):
    """One Health sample after the last command (each command dispatched changes cmdDisp.CommandsDispatched)."""
    bench.wait_samples(SAMPLE, 1, 30)


def versions(h):
    """Version events of the window hold the describe strings of the checkout the image was built from."""
    rows = h.evidence("provenance")
    if not rows or not rows[-1].get("describe"):
        return False, "no describe strings in the provenance row"
    want = rows[-1]["describe"]
    project = [e.text for e in h.window.events("version.ProjectVersion")]
    framework = [e.text for e in h.window.events("version.FrameworkVersion")]
    holds = bool(want.get("project")) and bool(want.get("framework")) and \
        any(want["project"] in t for t in project) and any(want["framework"] in t for t in framework)
    return holds, f"project {project} for {want.get('project')}; framework {framework} for {want.get('framework')}"


# ---------------------------------------------------------------- simulator logs (rows of `camsim_logs`)

def _logs(h, slots):
    """The newest log row of each slot; None for a slot without a row or without a log file."""
    rows = {}
    for row in h.evidence("camsim_logs"):
        if row.get("kind") == "log" and row.get("present"):
            rows[row["slot"]] = row
    return {slot: rows.get(slot) for slot in slots}


def simulators_ran(slots):
    """Each slot's log begins with the START line of that slot: a simulator process stood in for that camera."""
    def fn(h):
        bad = [slot for slot, row in _logs(h, slots).items()
               if row is None or not (row["first_line"] or "").startswith("START slot %d " % slot)]
        return not bad, f"slots without a simulator START line {bad}"
    return fn


def logs_clean(slots, idle=False):
    """No REJECTED or UNMODELLED message, no late frame, no FAULT and no CLIENT BACKLOG line; at least one message.

    `idle`: the simulators were started and not yet spoken to (the flight software opens a camera at capture start),
    so no message is asked for.
    """
    def fn(h):
        bad, messages = {}, 0
        for slot, row in _logs(h, slots).items():
            if row is None:
                bad[slot] = "no log row"
            elif row["problem_count"] != 0 or (row["messages"] < 1 and not idle):
                bad[slot] = "%d messages, %d problem lines %s" % (row["messages"], row["problem_count"], row["problems"][:3])
            else:
                messages += row["messages"]
        return not bad, f"{messages} MSG lines in {len(slots)} logs; failing {bad}"
    return fn


def frames_sent(slot):
    def fn(h):
        row = _logs(h, [slot])[slot]
        count = row["frames"] if row else None
        return count is not None and count >= 1, f"{count} FRAME lines of frames sent whole in the log of slot {slot}"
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
        return not missing and not extra, f"{len(have)} products read; missing {missing}; other slots {extra}"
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
