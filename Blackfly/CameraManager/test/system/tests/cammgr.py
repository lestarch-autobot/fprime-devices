"""Check functions of the CameraManager component plan beyond the project's (`ldc.py`).

As there: a check function takes the judge's context `h` and returns `(holds, seen)`; nothing here reads the run
directory or the draw."""
import ldc
import names


def idle_before_start(w=None):
    """The last SlotStates sample between the dispatch of SET_ENABLE_MASK and of START_CAPTURE (ordering key `t` of
    the record: boot epoch, then flight time): twelve slots IDLE."""
    def fn(h):
        window = ldc.win(h, w)
        mask, start = ldc.dispatch_time(window, "SET_ENABLE_MASK"), ldc.dispatch_time(window, "START_CAPTURE", 0)
        rows = [ldc.states(r) for r in window.channel("cameraCoordinator.SlotStates") if mask.t <= r.t < start.t]
        if not rows or len(rows[-1]) != ldc.SLOTS:
            return False, "no sample between the mask and the start"
        return all(state == "IDLE" for state in rows[-1]), f"before the start {rows[-1]}"
    return fn


def none_before_start(slots, short="CameraOpenFailed", w=None):
    """No event `short` of the camera instances of `slots` in the record before the dispatch of START_CAPTURE."""
    def fn(h):
        window = ldc.win(h, w)
        start = ldc.dispatch_time(window, "START_CAPTURE", 0)
        found = {slot: n for slot in slots
                 for n in [sum(1 for e in window.events(f"camera{slot}.{short}") if e.idx < start.idx)] if n}
        return not found, f"{short} before the start, per slot {found}"
    return fn


def severity(shorts, expected):
    """Each event seen at least once in the window, and every one of them sent with the severity `expected` (the
    severity of the event row of the record, which is what the unit sent)."""
    def fn(h):
        found = {short: sorted({str(e.severity) for e in h.window.events(short)}) for short in shorts}
        return all(seen == [expected] for seen in found.values()), f"severities seen {found}"
    return fn


def camera_states(slots, state, w=None):
    """The last sample of the State channel of each camera instance of `slots`."""
    def fn(h):
        last = {}
        for slot in slots:
            rows = ldc.win(h, w).channel(f"camera{slot}.State")
            last[slot] = str(rows[-1].value) if rows else None
        return all(v is not None and (v == state or v.endswith("." + state)) for v in last.values()), f"last State {last}"
    return fn


def none_started(slots, w=None):
    def fn(h):
        found = {slot: len(ldc.win(h, w).events(f"camera{slot}.CaptureStarted")) for slot in slots}
        return not any(found.values()), f"CaptureStarted per slot {found}"
    return fn


def timeout_after_start(slot, low, high, w=None):
    """Flight time from the last CaptureStarted of the camera instance before its one ImageTimeout to that event."""
    def fn(h):
        window = ldc.win(h, w)
        timeouts = window.events(f"camera{slot}.ImageTimeout")
        if len(timeouts) != 1:
            return False, f"{len(timeouts)} ImageTimeout"
        starts = [e for e in window.events(f"camera{slot}.CaptureStarted") if e.idx < timeouts[0].idx]
        if not starts:
            return False, "no CaptureStarted before the ImageTimeout"
        took = timeouts[0].fsw - starts[-1].fsw
        return low <= took <= high, f"ImageTimeout {took:.3f} s after CaptureStarted"
    return fn
