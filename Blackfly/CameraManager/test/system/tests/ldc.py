"""Shared pieces of the LDC system tests: pacing helpers for the stimulus and the functions behind the named checks.

A check function takes the judge's context `h` (`h.window`, `h.windows[name]`, `h.evidence(action)`) and returns
`(holds, seen)`. Nothing here reads the run directory or the draw.
"""
import ast
import datetime
import os
import re

import names

J2000_UNIX = 946728000
RAW_BYTES = 24472147          # a 5320 x 4600 BayerRG8 product file
PFNC_BAYER_RG8 = 0x01080009
MEMORY_LIMIT = 4000000000
LIBRARIES = ("libusb-1.0", "libstdc++", "libgcc_s", "libm", "libc")
STATES = ("DISABLED", "IDLE", "STARTING", "CAPTURING", "STOPPING", "FAULTED")

# Names the check functions use for event arguments where the model's name is longer; the model's own names work too.
# Every event text is read with the pattern `names.py` forms from the model's format string: no text is written here.
SHORT_FIELDS = {
    "imageSender.ProductSent": {"synced": "timeSynced", "sec": "captureSeconds", "usec": "captureMicroseconds"},
    "imageCatalog.StoreOpened": {"boot": "bootNumber", "next": "nextSequence", "removed": "removing"},
    "imageCatalog.ProductDeleted": {"jpeg": "withJpeg"},
    "timeSync.SyncAccepted": {"sec": "seconds", "usec": "useconds", "off_sec": "offsetSeconds", "off_usec": "offsetUseconds"},
}
SLOTS = 12
DEFERRED = ("slow_catalog", "store_stall")  # rows of detached bench work, printed by a later action


# ---------------------------------------------------------------- stimulus pacing

def bracket(bench):
    """Two samples of the Health packet's channels: the channel history brackets what lies between."""
    bench.wait_samples("imageCatalog.ProductCount", 2, 30)


def sequence_of(rows):
    """Newest capture sequence in the rows of a `products` action (0 in a dry run)."""
    return max((r["sequence"] for r in rows if r.get("form") == "RAW"), default=0)


def span_j2000(rows, slots, sequence=None):
    """J2000 seconds that bracket the capture of the RAW products of `slots` (ground clock, from the file times)."""
    sequence = sequence_of(rows) if sequence is None else sequence
    times = [r["mtime"] for r in rows if r.get("form") == "RAW" and r["sequence"] == sequence and r["slot"] in slots]
    if not times:
        return 0, 0
    return int(min(times) - J2000_UNIX) - 4, int(max(times) - J2000_UNIX) + 2


def first(rows, key, default=0):
    return rows[0].get(key, default) if rows else default


# ---------------------------------------------------------------- record access

def event_fields(short, text):
    """Arguments of an event text by the model's names (and the short names above); {} for a text that is not the
    model's format."""
    try:
        fields = names.fields(short, text)
    except KeyError:
        return {}
    if fields is None:
        return {}
    for short_name, model_name in SHORT_FIELDS.get(short, {}).items():
        fields[short_name] = fields[model_name]
    return fields


def events(w, short, **want):
    """Events of the window with their text fields; `want` filters on fields (numbers as int)."""
    out = []
    for row in w.events(short):
        fields = event_fields(short, row.text)
        if all(fields.get(k) == v for k, v in want.items()):
            out.append((row, fields))
    return out


def judged_until(h):
    """Unix time at which the end marker of the window judged was sent (None: not known, nothing is left out)."""
    try:
        end = h.window.end_cmd
    except AttributeError:
        return None
    return unix(end) if end is not None else None


def calls(h, action, summaries=False):
    """Evidence rows of each call of an action that starts with a summary row (with `summaries`, the summary rows),
    up to the end of the window judged. A window is judged live when it ends, with the rows written so far; a replay
    holds the rows of the whole test, so a call made after the window's end marker was sent is left out and both
    read the same rows."""
    limit = judged_until(h)
    out, heads, keep = [], [], False
    for row in h.evidence(action):
        if row.get("kind") == "summary":
            keep = limit is None or row.get("time") is None or row["time"] <= limit
            if keep:
                out.append([])
                heads.append(row)
        elif keep and out and row.get("kind") not in DEFERRED:
            out[-1].append(row)
    return heads if summaries else out


def products(h, call=-1, form="RAW"):
    listed = calls(h, "products")
    if not listed:
        raise AssertionError("no products row")
    return [r for r in listed[call] if r.get("form") == form]


def sequences(w):
    """Sequences started in the window, in order."""
    return [f["sequence"] for _, f in events(w, "cameraCoordinator.CaptureStarted")]


def of_sequence(rows, sequence):
    slots = {}
    for row in rows:
        if row["sequence"] == sequence:
            slots.setdefault(row["slot"], []).append(row)
    return {slot: sorted(found, key=lambda r: r["index"]) for slot, found in slots.items()}


def capture_time(row):
    return row["sec"] + row["usec"] / 1e6


def dispatch_time(w, mnemonic, nth=-1):
    """FSW time of the OpCodeDispatched event of the nth sending of a command in the window."""
    codes = {c.opcode for c in w.cmds if c.name.endswith("." + mnemonic)}
    rows = [e for e in w.events("cmdDisp.OpCodeDispatched")
            if any(re.search(r"Opcode 0x0*%x dispatched" % code, e.text) for code in codes)]
    if not rows:
        raise AssertionError(f"no dispatch of {mnemonic}")
    return rows[nth]


def states(row):
    return re.findall("|".join(STATES), str(row.raw))


def counts(row):
    """The per-slot counts of an array channel, one per slot."""
    return [int(x) for x in re.findall(r"(?<![\w.])\d+(?![\w.])", str(row.raw))][-SLOTS:]


# ---------------------------------------------------------------- check functions

def event_count(short, expected, compare="==", w=None, **want):
    def fn(h):
        found = len(events(h.windows[w] if w else h.window, short, **want))
        holds = {"==": found == expected, ">=": found >= expected}[compare]
        return holds, f"{found} {short} {want or ''}"
    return fn


def stored_slots(slots, nth=-1, call=-1):
    def fn(h):
        sequence = sequences(h.window)[nth]
        got = sorted(of_sequence(products(h, call), sequence))
        return got == sorted(slots), f"sequence {sequence}: slots {got}"
    return fn


def interval(rates, nth=-1, call=-1, stored_only=False):
    """Mean capture interval of each slot within 5 percent of 1/rate. With `stored_only` (a `per slot:` check, plan
    decision 12) over the slots that stored a product; the slot count has its own check."""
    def fn(h):
        sequence = sequences(h.window)[nth]
        per = of_sequence(products(h, call), sequence)
        seen, holds = [], bool(per)
        for slot, rate in sorted(rates.items()):
            if stored_only and slot not in per:
                continue
            rows = per.get(slot, [])
            if len(rows) < 3:
                holds = False
                seen.append(f"slot {slot}: {len(rows)} products")
                continue
            mean = (capture_time(rows[-1]) - capture_time(rows[0])) / (len(rows) - 1)
            holds = holds and abs(mean - 1.0 / rate) <= 0.05 / rate
            seen.append(f"slot {slot}: {mean:.4f} s for {1.0 / rate:.4f} s")
        return holds, "; ".join(seen)
    return fn


def no_gap(slots, nth=-1, call=-1, minimum=1, grew_since=None, stored_only=False):
    """Indexes 0..n-1 of each slot; with `grew_since`, more products than in that earlier products row (the row taken
    before a transmission), so a capture that stored nothing through the transmission does not hold."""
    def fn(h):
        sequence = sequences(h.window)[nth]
        per = of_sequence(products(h, call), sequence)
        before = of_sequence(products(h, grew_since), sequence) if grew_since is not None else {}
        seen, holds = [], bool(per)
        for slot in slots:
            if stored_only and slot not in per:
                continue
            indexes = [r["index"] for r in per.get(slot, [])]
            holds = holds and len(indexes) >= minimum and indexes == list(range(len(indexes)))
            seen.append(f"slot {slot}: {len(indexes)} products, last index {indexes[-1] if indexes else None}")
            if grew_since is not None:
                holds = holds and len(indexes) > len(before.get(slot, []))
                seen.append(f"{len(before.get(slot, []))} before the transmission")
        return holds, "; ".join(seen)
    return fn


def newest_before_stop(slots, stored_only=False):
    def fn(h):
        stop = dispatch_time(h.window, "STOP_CAPTURE")
        per = of_sequence(products(h), sequences(h.window)[-1])
        slots_ = [slot for slot in slots if slot in per] if stored_only else list(slots)
        newest = {slot: capture_time(per[slot][-1]) for slot in slots_ if per.get(slot)}
        late = {slot: round(t - stop.fsw, 3) for slot, t in newest.items() if t > stop.fsw + 2}
        return bool(newest) and len(newest) == len(slots_) and not late, f"stop at {stop.fsw:.3f}; newest - stop: " + \
            ", ".join(f"{slot}: {t - stop.fsw:.3f}" for slot, t in sorted(newest.items()))
    return fn


def stop_reason(reason="ALL_REPORTED"):
    def fn(h):
        found = [f["reason"] for _, f in events(h.window, "cameraCoordinator.CaptureStopped")]
        return bool(found) and all(r == reason for r in found), f"reasons {found}"
    return fn


def slot_states_during(capturing, others="DISABLED", after=None):
    """A SlotStates sample with exactly `capturing` CAPTURING (the rest `others`), and the last sample `after`."""
    def fn(h):
        rows = h.window.channel("cameraCoordinator.SlotStates")
        want = [("CAPTURING" if slot in capturing else others) for slot in range(SLOTS)]
        during = [r for r in rows if states(r) == want]
        last = states(rows[-1]) if rows else []
        holds = bool(during)
        if after is not None:
            holds = holds and bool(last) and all(last[slot] == after for slot in capturing)
        return holds, f"{len(during)} samples with {sorted(capturing)} CAPTURING; last {last}"
    return fn


def last_within(channel, value, tolerance, w=None):
    def fn(h):
        rows = (h.windows[w] if w else h.window).channel(channel)
        if not rows:
            return False, "no sample", [], True
        got = float(rows[-1].value)
        return abs(got - value) <= tolerance, f"last {got}"
    return fn


def packet_ids(h):
    rows = h.evidence("ground_packets")
    if not rows:
        return False, "no ground_packets row"
    got, listed = set(rows[-1]["packet_ids"]), set(rows[-1]["listed"])
    return got == listed, f"received {sorted(got)}; listed {sorted(listed)}"


def packet_ids_listed(h):
    rows = h.evidence("ground_packets")
    if not rows:
        return False, "no ground_packets row"
    got, listed = set(rows[-1]["packet_ids"]), set(rows[-1]["listed"])
    return bool(got) and got <= listed, f"received {sorted(got)}; not listed {sorted(got - listed)}"


def packet_channels(h):
    """Every channel of the dictionary's packet list has a sample on the ground."""
    rows = h.evidence("ground_packets")
    if not rows:
        return False, "no ground_packets row"
    have = {c.name.split(".", 1)[-1] for c in h.record.channels} | {c.name for c in h.record.channels}
    missing = sorted(name for name in rows[-1].get("listed_channels", []) if name not in have)
    return bool(rows[-1].get("listed_channels")) and not missing, \
        f"{len(rows[-1].get('listed_channels', []))} listed, {len(missing)} missing {missing[:12]}"


def no_sequence_gap(h):
    """No gap in the per-APID sequence counts of the ground packets received since the test began (decision 10)."""
    rows = h.evidence("ground_packets")
    if not rows or "gap_rows" not in rows[-1]:
        return False, "no ground_packets row"
    start = window_start(h)
    mine = [g for g in rows[-1]["gap_rows"] if g["recv"] >= start and not g["boot"]]
    return bool(start) and not mine, f"{len(mine)} gaps since the test began {mine[:3]}"


def decode_errors(h):
    rows = h.evidence("ground_packets")
    return bool(rows) and rows[-1]["decode_errors"] == 0, f"{rows[-1]['decode_errors'] if rows else None} errors"


def provenance_platform(h):
    rows = h.evidence("provenance")
    return bool(rows) and rows[-1]["sysname"] == "Linux" and rows[-1]["machine"] == "x86_64", \
        f"{rows[-1]['sysname']} {rows[-1]['machine']}" if rows else "no provenance row"


def provenance_needed(h):
    rows = h.evidence("provenance")
    if not rows:
        return False, "no provenance row"
    names = [re.sub(r"\.so.*$", "", n) for n in rows[-1]["needed"]]
    return bool(names) and all(n in LIBRARIES for n in names), f"NEEDED {rows[-1]['needed']}"


def provenance_maps(h):
    rows = h.evidence("provenance")
    if not rows:
        return False, "no provenance row"
    closure = {path.rsplit("/", 1)[-1] for path in rows[-1]["libusb_closure"]}
    other = []
    for path in rows[-1]["maps"]:
        name = path.rsplit("/", 1)[-1]
        stem = re.sub(r"[-.](\d|so).*$", "", name)
        if not (re.sub(r"\.so.*$", "", name) in LIBRARIES or stem in LIBRARIES or name in closure
                or name.startswith("ld-linux")):
            other.append(name)
    return bool(rows[-1]["maps"]) and not other, f"{len(rows[-1]['maps'])} libraries mapped; others {other}"


def memory_peak(h):
    """REQ-LDC-094 (A16): peak resident memory of the process in every boot and no out-of-memory kill."""
    rows = h.evidence("memory_peak")
    boots = rows[-1].get("boots") if rows else None
    if not boots:
        return False, "no memory evidence"
    if any(b.get("vm_hwm") is None or b.get("oom_kill") is None for b in boots):
        return False, f"VmHWM or oom_kill not read in {sum(1 for b in boots if b.get('vm_hwm') is None or b.get('oom_kill') is None)} of {len(boots)} boots"
    peak = max(b["vm_hwm"] for b in boots)
    kills = sum(b["oom_kill"] for b in boots)
    return (peak <= MEMORY_LIMIT and kills == 0,
            f"VmHWM {peak} bytes, oom_kill {kills}, {len(boots)} boots (memory.peak of the scope {rows[-1].get('memory_peak')}, "
            f"anon {rows[-1].get('anon')}, file {rows[-1].get('file')}, scaling_max_freq {rows[-1].get('scaling_max_freq_khz')} kHz)")


def window_start(h):
    """Ground receive time of the first event of the test's first window."""
    first_window = h.windows[h.test.windows[0]["name"]]
    return min((e.recv for e in first_window.ev if e.recv), default=0)


def new_files_under(key, call=-1, literal=None):
    """Every product file written since the test began is under the directory `key` of the summary row."""
    def fn(h):
        summary = calls(h, "products", summaries=True)[call]
        start = window_start(h)
        rows = [r for r in calls(h, "products")[call] if r.get("mtime", 0) >= start - 1]
        prefix = summary[key] + "/"
        outside = [r["path"] for r in rows if not r["path"].startswith(prefix) or (literal and not r["path"].startswith(literal))]
        return bool(rows) and not outside, f"{len(rows)} new files under {prefix}; outside {outside[:3]}"
    return fn


def no_new_files_under(prefix, call=-1):
    def fn(h):
        start = window_start(h)
        rows = [r["path"] for r in calls(h, "products")[call] if r.get("mtime", 0) >= start - 1 and r["path"].startswith(prefix)]
        return not rows, f"{len(rows)} new files under {prefix} {rows[:3]}"
    return fn


def ground_identical(count=None, form="RAW", slots=None, nth_request=None, indexes=None, every=False):
    """The ground files of the ProductSent events of the window equal their stored products, byte for byte, and the
    products sent are the selection: `slots` and the index range `indexes` (first, last) of the newest sequence of the
    products rows, or with `every` each RAW product stored by `slots` in that sequence."""
    def fn(h):
        sent = events(h.window, "imageSender.ProductSent")
        if nth_request is not None:
            done = [row.idx for row, _ in events(h.window, "imageSender.RequestDone")]
            low = done[nth_request - 1] if nth_request > 0 else 0
            sent = [(row, f) for row, f in sent if low < row.idx < done[nth_request]]
        ground = {(g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")): g
                  for g in (calls(h, "ground_files") or [[]])[-1]}
        bad, good = [], 0
        for _, f in sent:
            row = ground.get((f["form"], f["slot"], f["sequence"], f["index"]))
            if row is None or row.get("stored_sha256") is None or row["ground_sha256"] != row["stored_sha256"]:
                bad.append((f["slot"], f["sequence"], f["index"]))
            else:
                good += 1
        holds = not bad and good > 0
        if count is not None:
            holds = holds and good == count
        if slots is not None:
            holds = holds and all(f["slot"] in slots and f["form"] == form for _, f in sent)
        note = ""
        if indexes is not None or every:
            rows = [r for listed in calls(h, "products") for r in listed if r.get("form") == "RAW"]
            sequence = sequence_of(rows)
            if every:
                expected = {(slot, sequence, r["index"]) for slot in slots for r in rows
                            if r["slot"] == slot and r["sequence"] == sequence}
            else:
                expected = {(slot, sequence, i) for slot in slots for i in range(indexes[0], indexes[1] + 1)}
            got = sorted((f["slot"], f["sequence"], f["index"]) for _, f in sent)
            holds = holds and bool(expected) and got == sorted(expected)
            note = f"; sent {len(got)} of {len(expected)} selected, not selected {sorted(set(got) - expected)[:5]}, " \
                   f"not sent {sorted(expected - set(got))[:5]}"
        return holds, f"{good} ground files identical to the stored product; not identical or absent {bad[:5]}{note}"
    return fn


def ground_count(count):
    def fn(h):
        sent = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in events(h.window, "imageSender.ProductSent")}
        ground = [g for g in (calls(h, "ground_files") or [[]])[-1]
                  if (g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")) in sent]
        return len(ground) == count, f"{len(ground)} ground files of this window's ProductSent events"
    return fn


def hashes_unchanged(earlier=0, later=-1):
    """Every RAW product of the test's sequences in the earlier products row is in the later one with the same hash."""
    def fn(h):
        listed = calls(h, "products")
        mine = set(sequences(h.window)) | {s for w in h.windows.values() for s in sequences(w)}
        before = {place(r): r.get("sha256") for r in listed[earlier] if r.get("form") == "RAW" and r["sequence"] in mine}
        after = {place(r): r.get("sha256") for r in listed[later]}
        changed = [p for p, digest in before.items() if digest is None or after.get(p) != digest]
        return bool(before) and not changed, f"{len(before)} products, changed or gone {changed[:3]}"
    return fn


def time_base(base, w=None):
    """Every event time tag of the window is in the time base (1 boot, 3 J2000)."""
    def fn(h):
        rows = (h.windows[w] if w else h.window).ev
        other = [e.line for e in rows if (e.base or 1) != base]  # the exporter leaves base unset on boot-time rows
        return bool(rows) and not other, f"{len(rows)} events, {len(other)} in another time base {other[:5]}"
    return fn


def dispatch_pairs(win):
    """The commands of the window and their OpCodeDispatched events, in order."""
    pairs, queue = [], sorted(win.cmds, key=lambda c: c.idx)
    for e in win.events("cmdDisp.OpCodeDispatched"):
        code = re.search(r"Opcode 0x([0-9a-fA-F]+) dispatched", e.text)
        while queue and code and queue[0].opcode != int(code.group(1), 16):
            queue.pop(0)
        if queue and code:
            pairs.append((e, queue.pop(0)))
    return pairs


def sent_seconds(a, b):
    return (datetime.datetime.fromisoformat(b.sent) - datetime.datetime.fromisoformat(a.sent)).total_seconds()


def time_follows_ground(nth_sync, plus=0, w=None):
    """After the nth SyncAccepted of the window, the time tag of each command's OpCodeDispatched event equals the
    J2000 time of the ground_time row plus the ground time from that row to the sending of the command, within 1 s.
    Both ground times are read from the one ground clock (the row's stamp and the command log), so the only delay in
    the difference is the uplink; the downlink, which delivers events once a second, is not in it."""
    def fn(h):
        win = h.windows[w] if w else h.window
        syncs = [row for row, _ in events(win, "timeSync.SyncAccepted")]
        name = "ground_time_plus_1000" if plus else "ground_time"
        ground = h.evidence(name)
        if len(syncs) <= nth_sync or not ground:
            return False, f"{len(syncs)} SyncAccepted, {len(ground)} {name} rows"
        row = ground[-1]
        reference = row["now_s"] + row["now_us"] / 1e6
        taken = datetime.datetime.fromisoformat(row["stamp"])
        end = syncs[nth_sync + 1].idx if len(syncs) > nth_sync + 1 else None
        pairs = dispatch_pairs(win)
        rows = [(e, c) for e, c in pairs if e.idx > syncs[nth_sync].idx and (end is None or e.idx < end)]
        worst = max((abs(e.fsw - (reference + (datetime.datetime.fromisoformat(c.sent) - taken).total_seconds()))
                     for e, c in rows), default=None)
        wrong = [e.line for e, _ in rows if e.base != 3]
        return bool(rows) and worst <= 1.0 and not wrong, \
            f"{len(rows)} commands, largest difference {worst} s, not J2000 {wrong[:3]}"
    return fn


def sent_time_matches(nth_sync=-1, tolerance=0.1, w=None):
    """Each ProductSent J2000 time equals the stored boot capture time plus the offset of a sync."""
    def fn(h):
        win = h.windows[w] if w else h.window
        syncs = [row for row, _ in events(win, "timeSync.SyncAccepted")]
        given = sorted(h.evidence("ground_time") + h.evidence("ground_time_plus_1000"), key=lambda r: r["unix"])
        if not syncs or len(given) != len(syncs):
            return False, f"{len(syncs)} SyncAccepted, {len(given)} ground time rows"
        # Never the unit's own figure. The boot clock at a sync is the boot time tag of the last command dispatched
        # before the first sync plus the ground time from the sending of that command to the sending of TIME_SYNC;
        # the offset is the TIME_SYNC argument (the ground_time row) minus it.
        pairs = dispatch_pairs(win)
        anchor = [(e, c) for e, c in pairs if e.idx < syncs[0].idx and (e.base or 1) == 1]  # the exporter leaves base unset on boot-time rows
        sync_cmds = [c for _, c in pairs if c.name.endswith(".TIME_SYNC")]
        if not anchor or len(sync_cmds) != len(syncs):
            return False, f"{len(anchor)} commands dispatched in boot time before the sync, {len(sync_cmds)} TIME_SYNC"
        row, command = given[nth_sync], sync_cmds[nth_sync]
        offset = row["now_s"] + row["now_us"] / 1e6 - (anchor[-1][0].fsw + sent_seconds(anchor[-1][1], command))
        stored = {(r["form"], r["slot"], r["sequence"], r["index"]): r for r in calls(h, "products")[-1]}
        worst, n = 0.0, 0
        for _, f in events(h.window, "imageSender.ProductSent"):
            row = stored.get((f["form"], f["slot"], f["sequence"], f["index"]))
            if row is None or f["synced"].lower() != "true":
                return False, f"slot {f['slot']} index {f['index']}: synced {f['synced']}, stored {row is not None}"
            base = capture_time(row) + (offset if row["time_base"] == 1 else 0)
            worst = max(worst, abs(f["sec"] + f["usec"] / 1e6 - base))
            n += 1
        return n > 0 and worst <= tolerance, f"{n} ProductSent, largest difference {worst:.6f} s, offset {offset:.6f} s"
    return fn


def jpeg_per_raw(expected=None, nth=-1, slots=None, sequence_window=None):
    """One JPEG product per RAW product of the selection."""
    def fn(h):
        sequence = sequences(h.windows[sequence_window] if sequence_window else h.window)[nth]
        raw = {(r["slot"], r["index"]) for r in products(h) if r["sequence"] == sequence and (slots is None or r["slot"] in slots)}
        jpeg = {(r["slot"], r["index"]) for r in products(h, form="JPEG") if r["sequence"] == sequence
                and (slots is None or r["slot"] in slots)}
        holds = jpeg <= raw and (len(jpeg) == expected if expected is not None else jpeg == raw and bool(raw))
        return holds, f"sequence {sequence}: {len(jpeg)} JPEG, {len(raw)} RAW"
    return fn


def jpeg_none(h):
    sequence = sequences(h.window)[-1]
    found = [r for r in products(h, form="JPEG") if r["sequence"] == sequence]
    return not found, f"{len(found)} JPEG files of sequence {sequence}"


def delta(channel, w=None):
    def value(h):
        rows = (h.windows[w] if w else h.window).channel(channel)
        return (rows[-1].value - rows[0].value) if len(rows) >= 2 else None
    return value


def jpeg_plus_skipped(h):
    sequence = sequences(h.window)[-1]
    raw = len([r for r in products(h) if r["sequence"] == sequence])
    jpeg = len([r for r in products(h, form="JPEG") if r["sequence"] == sequence])
    skipped = delta("jpegGenerator.Skipped")(h)
    if skipped is None:
        return False, "fewer than 2 samples of jpegGenerator.Skipped", [], True
    return raw > 0 and jpeg + skipped == raw, f"{jpeg} JPEG + {skipped} skipped, {raw} RAW"


def lost_rises(slot, minimum):
    def fn(h):
        rows = h.window.channel("imageCatalog.LostCount")
        if len(rows) < 2:
            return False, "fewer than 2 samples", [], True
        rise = counts(rows[-1])[slot] - counts(rows[0])[slot]
        return rise >= minimum, f"slot {slot} LostCount rose by {rise}"
    return fn


def lost_unchanged(h):
    rows = h.window.channel("imageCatalog.LostCount")
    if len(rows) < 2:
        return False, "fewer than 2 samples", [], True
    return counts(rows[0]) == counts(rows[-1]), f"{counts(rows[0])} then {counts(rows[-1])}"


DELETE_LAG = 1.0   # seconds: the harness's bound (plan decisions 25, 26) on the second round of removals of a product with a JPEG or thumbnail file


def thumbnails_held(h):
    """(slot, sequence, index) of every product the test's evidence shows with a thumbnail file: the `thumbnails` row
    taken before the deletions and every `products` row."""
    rows = h.evidence("thumbnails") + [r for call in calls(h, "products") for r in call]
    return {(r["slot"], r["sequence"], r["index"]) for r in rows if r.get("form") == "JPEG_THUMB"}


def deleted_in_order(h):
    """One order over all slots: (sequence, index, slot) never decreases. ProductDeleted is raised when the removals of
    the product's files are answered, and the RAW file is requested only when the thumbnail and the JPEG are answered
    (ImageCatalog SDD, removal requests), so the event of a product with a JPEG or a thumbnail file can follow that of
    a later product: such an event counts as in order when it is raised at most DELETE_LAG after the first event of a
    later product. The event's flag reports the JPEG only; a thumbnail is known from the bench rows. The events of
    products with neither file never go back."""
    thumbs = thumbnails_held(h)
    rows = [(row, f, (f["sequence"], f["index"], f["slot"])) for row, f in events(h.window, "imageCatalog.ProductDeleted")]
    back, late, highest, passed = [], 0, None, []
    for row, f, key in rows:
        if highest is not None and key < highest:
            first = next(r for r, k in passed if k > key)
            second_round = str(f.get("withJpeg", f.get("jpeg"))).lower() == "true" or (f["slot"], f["sequence"], f["index"]) in thumbs
            if second_round and row.fsw - first.fsw <= DELETE_LAG:
                late += 1
            else:
                back.append((highest, key))
        else:
            highest = key
        passed.append((row, key))
    return not back, f"{len(rows)} ProductDeleted events, {len(back)} out of order {back[:3]}, " \
                     f"{late} of products with a JPEG or a thumbnail at most {DELETE_LAG} s after a later product"


def restart_started_capture(w="R", later="W2"):
    """One CaptureStarted after the restart with no START_CAPTURE command dispatched."""
    def fn(h):
        rows = events(h.windows[w], "cameraCoordinator.CaptureStarted") + events(h.windows[later], "cameraCoordinator.CaptureStarted")
        commanded = [c for name in (w, later) for c in h.windows[name].cmds if c.name.endswith(".START_CAPTURE")]
        return len(rows) == 1 and not commanded, f"{len(rows)} CaptureStarted ({[f['source'] for _, f in rows]}), {len(commanded)} START_CAPTURE"
    return fn


def first_product_within(seconds, call=-1):
    """First product file of the boot's sequence written within `seconds` of the process start of the restart row."""
    def fn(h):
        restart = [r for r in h.evidence("restart") if r.get("kind") == "restart"]
        if not restart:
            return False, "no restart row"
        rows = [r for r in products(h, call) if r["mtime"] >= restart[-1]["start_unix"]]
        if not rows:
            return False, "no product after the restart"
        took = min(r["mtime"] for r in rows) - restart[-1]["start_unix"]
        return took <= seconds, f"first product {took:.2f} s after process start"
    return fn


def outage_rows(h):
    down, up = h.evidence("link_down"), h.evidence("link_up")
    if not down or not up:
        return False, "link rows absent"
    gap = up[-1]["time"] - down[-1]["time"]
    during = up[-1].get("packets_during_outage")  # counted by the recorder, not by the action that cut the link
    return abs(gap - 30) <= 2 and during == 0, f"link down for {gap:.2f} s, {during} packets received in it"


def resumed_within(seconds):
    def fn(h):
        up = h.evidence("link_up")
        if not up:
            return False, "no link_up row"
        later = [e.recv for e in h.window.ev if e.recv and e.recv > up[-1]["time"]]
        return bool(later) and min(later) - up[-1]["time"] <= seconds, \
            f"first event received {min(later) - up[-1]['time']:.2f} s after link_up" if later else "nothing received"
    return fn


def no_boot_in_window(h):
    found = h.window.events("timeSync.BootTimeSet")
    return len(h.window.epochs) <= 1 and not found, f"{len(found)} boot events, epochs {h.window.epochs}"


def versions(h):
    rows = h.evidence("provenance")
    if not rows or not rows[-1].get("describe"):
        return False, "no describe strings in the provenance row"
    want = rows[-1]["describe"]
    project = [e.text for e in h.window.events("version.ProjectVersion")]
    framework = [e.text for e in h.window.events("version.FrameworkVersion")]
    holds = bool(want.get("project")) and bool(want.get("framework")) and \
        any(want["project"] in t for t in project) and any(want["framework"] in t for t in framework)
    return holds, f"project {project} for {want.get('project')}; framework {framework} for {want.get('framework')}"


def slots_last(slots, state):
    def fn(h):
        rows = h.window.channel("cameraCoordinator.SlotStates")
        last = states(rows[-1]) if rows else []
        return bool(last) and all(last[slot] == state for slot in slots), f"last {last}"
    return fn


def products_in_first(slot, seconds, minimum):
    def fn(h):
        rows = of_sequence(products(h), sequences(h.window)[-1]).get(slot, [])
        if not rows:
            return False, "no product"
        began = capture_time(rows[0])
        found = len([r for r in rows if capture_time(r) <= began + seconds])
        return found >= minimum, f"{found} products in {seconds} s"
    return fn


def block_ids_continuous(slot):
    def fn(h):
        rows = of_sequence(products(h), sequences(h.window)[-1]).get(slot, [])
        ids = [r.get("block_id") for r in rows]
        breaks = [(a, b) for a, b in zip(ids, ids[1:]) if a is None or b is None or b != a + 1]
        return len(ids) > 1 and not breaks, f"{len(ids)} block ids, breaks {breaks[:5]}"
    return fn


def geometry(slot):
    def fn(h):
        rows = of_sequence(products(h), sequences(h.window)[-1]).get(slot, [])
        other = [r["path"] for r in rows if (r["width"], r["height"], r.get("pfnc"), r["size"]) != (5320, 4600, PFNC_BAYER_RG8, RAW_BYTES)]
        return bool(rows) and not other, f"{len(rows)} products, {len(other)} of another geometry {other[:2]}"
    return fn


def no_opcode_error(h):
    found = [e.line for w in h.windows.values() for e in w.events("cmdDisp.OpCodeError")]
    return not found, f"{len(found)} OpCodeError in the test's windows {found[:5]}"


def booted_once(h):
    """A restart window holds the boot event of exactly one start of the flight software."""
    rows = events(h.window, "timeSync.BootTimeSet")
    return len(rows) == 1, f"{len(rows)} timeSync.BootTimeSet"


def window_clean(h):
    """No command of this window was answered with OpCodeError."""
    found = [e.line for e in h.window.events("cmdDisp.OpCodeError")]
    return not found, f"{len(found)} OpCodeError {found[:5]}"


def request_done_nth(nth, **want):
    def fn(h):
        rows = events(h.window, "imageSender.RequestDone")
        if len(rows) <= nth:
            return False, f"{len(rows)} RequestDone"
        fields = rows[nth][1]
        matching = len(events(h.window, "imageSender.RequestDone", **want))
        return all(fields.get(k) == v for k, v in want.items()) and matching == 1, f"transmit {nth}: {fields}; {matching} such events"
    return fn


def sent_rows(h):
    stored = {(r["form"], r["slot"], r["sequence"], r["index"]): r for listed in calls(h, "products") for r in listed if "slot" in r}
    return [stored.get((f["form"], f["slot"], f["sequence"], f["index"])) for _, f in events(h.window, "imageSender.ProductSent")]


def sent_includes_boot_time(h):
    rows = sent_rows(h)
    boot = [r for r in rows if r is not None and r["time_base"] == 1]
    return bool(boot), f"{len(boot)} of {len(rows)} sent products carry a boot capture time"


def jpeg_selected(slots, low, high, sequence_window=None, nth=-1):
    def fn(h):
        sequence = sequences(h.windows[sequence_window] if sequence_window else h.window)[nth]
        want = {(slot, index) for slot in slots for index in range(low, high + 1)}
        jpeg = sorted((r["slot"], r["index"]) for r in products(h, form="JPEG") if r["sequence"] == sequence)
        raw = {(r["slot"], r["index"]) for r in products(h) if r["sequence"] == sequence}
        return jpeg == sorted(want) and want <= raw, f"sequence {sequence}: {len(jpeg)} JPEG files, {len(want)} selected"
    return fn


def decoded(h, nth=-1):
    sequence = sequences(h.window)[nth]
    return [r for r in h.evidence("decode_jpeg") if r.get("sequence") == sequence]


def jpeg_psnr(minimum, count, nth=-1):
    def fn(h):
        values = [r.get("psnr_db") for r in decoded(h, nth)]
        return len(values) == count and all(v is not None and v >= minimum for v in values), \
            f"PSNR {[round(v, 2) if v is not None else None for v in values]} dB"
    return fn


def jpeg_decodes(count, nth=-1):
    def fn(h):
        rows = decoded(h, nth)
        other = [r for r in rows if (r.get("width"), r.get("height"), r.get("mode")) != (5320, 4600, "RGB")]
        return len(rows) == count and not other, f"{len(rows)} decoded, {len(other)} not 5320 x 4600 RGB {[r.get('error') for r in other][:2]}"
    return fn


def jpeg_at_least(minimum):
    def fn(h):
        sequence = sequences(h.window)[-1]
        found = len([r for r in products(h, form="JPEG") if r["sequence"] == sequence])
        return found >= minimum, f"{found} JPEG files"
    return fn


def dispatched_before(mnemonic, short, **want):
    def fn(h):
        sent = dispatch_time(h.window, mnemonic)
        rows = events(h.window, short, **want)
        return bool(rows) and sent.idx < rows[0][0].idx, f"dispatch {sent.line}, {short} {[r.line for r, _ in rows]}"
    return fn


def first_equals(channel, value):
    def fn(h):
        rows = h.window.channel(channel)
        if not rows:
            return False, "no sample", [], True
        return rows[0].value == value, f"first {rows[0].value}"
    return fn


def started(h, names):
    return [seq for name in names for seq in sequences(h.windows[name])]


def sequence_after(earlier, later):
    def fn(h):
        before, after = started(h, [earlier]), started(h, later)
        return bool(before) and bool(after) and min(after) > max(before), f"{before} then {after}"
    return fn


def sequences_rise(names):
    def fn(h):
        found = [started(h, [name]) for name in names]
        flat = [s[-1] for s in found if s]
        return len(flat) == len(names) and flat == sorted(set(flat)), f"sequences {found}"
    return fn


def ground_of_window(name, nth, count=None):
    """The files of the nth transmit command are the products of the sequence of window `name`, byte for byte."""
    def fn(h):
        sequence = sequences(h.windows[name])[-1]
        done = [row.idx for row, _ in events(h.window, "imageSender.RequestDone")]
        if len(done) <= nth:
            return False, f"{len(done)} RequestDone"
        low = done[nth - 1] if nth > 0 else 0
        sent = [f for row, f in events(h.window, "imageSender.ProductSent") if low < row.idx < done[nth]]
        ground = {(g.get("slot"), g.get("sequence"), g.get("index")): g for g in (calls(h, "ground_files") or [[]])[-1]}
        same = [f for f in sent if f["sequence"] == sequence and (f["slot"], f["sequence"], f["index"]) in ground
                and ground[(f["slot"], f["sequence"], f["index"])].get("stored_sha256") == ground[(f["slot"], f["sequence"], f["index"])]["ground_sha256"]]
        stored = {(r["slot"], r["index"]) for listed in calls(h, "products") for r in listed
                  if r.get("form") == "RAW" and r["sequence"] == sequence}
        holds = bool(sent) and len(same) == len(sent)
        wanted = {(slot, i) for slot in {slot for slot, _ in stored} for i in range(count)} if count is not None else stored
        holds = holds and sorted((f["slot"], f["index"]) for f in sent) == sorted(wanted)
        return holds, f"sequence {sequence}: {len(sent)} sent, {len(same)} identical on the ground, {len(stored)} stored"
    return fn


def kill_row(h):
    rows = [r for r in h.evidence("kill") if r.get("kind") == "kill"]
    if not rows:
        raise AssertionError("no kill row")
    return rows[-1]


def kill_had_open(form):
    def fn(h):
        names = [path.rsplit("/", 1)[-1] for path in kill_row(h)["open_for_write"]]
        jpeg = [n for n in names if n.startswith("Dp_268574720_")]
        found = jpeg if form == "JPEG" else [n for n in names if n not in jpeg]
        return bool(found), f"held for writing: {names}"
    return fn


def killed_files_absent(h):
    opened = kill_row(h)["open_for_write"]
    after = {r["path"] for r in calls(h, "products")[-1]}
    left = [p for p in opened if p in after]
    return bool(opened) and not left, f"{len(opened)} held for writing at the kill, still present {left}"


def killed_boot(h):
    """Files of the killed boot at the kill (rows of the kill evidence: its sequence and its staging directory), and
    the hash of each file after startup, by product (the catalog moves a file out of the staging directory)."""
    present = [r for r in h.evidence("kill") if r.get("kind") == "present" and r.get("killed_boot")]
    return present, {place(r): r.get("sha256") for r in calls(h, "products")[-1]}


def killed_others_same(h):
    opened = set(kill_row(h)["open_for_write"])
    present, after = killed_boot(h)
    present = [r for r in present if r["path"] not in opened]
    changed = [r["path"] for r in present if r.get("sha256") is None or after.get(place(r)) != r["sha256"]]
    return bool(present) and not changed, f"{len(present)} other files of the killed boot, absent or changed {len(changed)} {changed[:3]}"


def killed_journaled_same(h):
    """A18: every file of the killed boot whose confirmation ImageCatalog had journaled at the kill is kept unchanged."""
    row = kill_row(h)
    if row.get("journal") is None:
        return False, "the journal of the killed boot was not read"
    journaled = {tuple(r) for r in row["journal"]}
    opened = set(row["open_for_write"])
    present, after = killed_boot(h)
    kept = [r for r in present if r["path"] not in opened and (r.get("form"), r.get("slot"), r.get("sequence"), r.get("index")) in journaled]
    changed = [r["path"] for r in kept if r.get("sha256") is None or after.get(place(r)) != r["sha256"]]
    return bool(kept) and not changed, f"{len(kept)} journaled files of {len(present)} at the kill, absent or changed {len(changed)} {changed[:3]}"


def killed_removed_bounded(w="R", seconds=1.0):
    """A18: startup removes at most the files held for writing at the kill and those closed in the last `seconds`, and reports each."""
    def fn(h):
        row = kill_row(h)
        if row.get("stop_time") is None:
            return False, "no time of the kill"
        opened = set(row["open_for_write"])
        present, after = killed_boot(h)
        removed = [r["path"] for r in present if place(r) not in after]
        late = [r for r in present if r["path"] not in opened and r["mtime"] >= row["stop_time"] - seconds]
        told = [f["removed"] for _, f in events(h.windows[w], "imageCatalog.StoreOpened")]
        ok = len(removed) <= len(opened) + len(late) and told == [len(removed)]
        return ok, f"{len(removed)} removed, {len(opened)} held for writing and {len(late)} closed in the last {seconds} s, StoreOpened removed {told}"
    return fn


def faulted_in_first(slots):
    def fn(h):
        starts = [row for row, _ in events(h.window, "cameraCoordinator.CaptureStarted")]
        rows = [r for r in h.window.channel("cameraCoordinator.SlotStates") if len(starts) < 2 or r.fsw < starts[1].fsw]
        found = [r for r in rows if states(r) and all(states(r)[slot] == "FAULTED" for slot in slots)]
        return bool(found), f"{len(found)} of {len(rows)} samples of the first sequence with slots {slots} FAULTED"
    return fn


def slot_stores(slot, nth):
    def fn(h):
        found = sequences(h.window)
        if len(found) <= nth:
            return False, f"{len(found)} sequences"
        rows = of_sequence(products(h), found[nth]).get(slot, [])
        return bool(rows), f"sequence {found[nth]}: {len(rows)} products of slot {slot}"
    return fn


def slot_stores_none(slot, nths):
    def fn(h):
        found = sequences(h.window)
        if len(found) <= max(nths):
            return False, f"{len(found)} sequences"
        stored = {found[n]: len(of_sequence(products(h), found[n]).get(slot, [])) for n in nths}
        return not any(stored.values()), f"products of slot {slot} per sequence {stored}"
    return fn


def slot1_second_sequence(h):
    starts = [(row, f) for row, f in events(h.window, "cameraCoordinator.CaptureStarted")]
    if len(starts) < 2:
        return False, f"{len(starts)} sequences"
    rows = [states(r) for r in h.window.channel("cameraCoordinator.SlotStates") if r.fsw >= starts[1][0].fsw]
    seen = sorted({s[1] for s in rows if s})
    faulted = events(h.window, "cameraCoordinator.SlotFaulted", slot=1, sequence=starts[1][1]["sequence"])
    return "CAPTURING" in seen or ("FAULTED" in seen and bool(faulted)), f"slot 1 states {seen}, {len(faulted)} SlotFaulted of the second sequence"


def interval_each(rates, count):
    def fn(h):
        found = sequences(h.window)
        if len(found) != count:
            return False, f"{len(found)} sequences"
        results = [interval(rates, nth=n)(h) for n in range(count)]
        return all(r[0] for r in results), " | ".join(r[1] for r in results)
    return fn


def action_time(h, action, nth, key="time"):
    rows = h.evidence(action)
    if len(rows) <= nth and nth >= 0:
        raise AssertionError(f"no {action} row {nth}")
    return rows[nth][key]


def stores_around_readonly(slot):
    def fn(h):
        closed, writable = action_time(h, "store_readonly", 0), action_time(h, "store_writable", 0)
        rows = of_sequence(products(h), sequences(h.window)[-1]).get(slot, [])
        before = len([r for r in rows if r["mtime"] < closed])
        after = len([r for r in rows if r["mtime"] > writable])
        return before > 0 and after > 0, f"{before} products before, {after} after the read-only interval"
    return fn


def stores_after_writable(slot):
    def fn(h):
        writable = action_time(h, "store_writable", -1)
        rows = of_sequence(products(h), sequences(h.window)[-1]).get(slot, [])
        after = len([r for r in rows if r["mtime"] > writable])
        return after > 0, f"{after} products after the store was writable again"
    return fn


def store_was_empty(h):
    listed = calls(h, "products")
    waited = h.evidence("wait_store_empty")
    summary = calls(h, "products", summaries=True)
    root = summary[0]["root"] + "/" if summary else ""
    mine = [r for r in listed[0] if r["path"].startswith(root)] if listed else None  # the other store directory is not this store
    return bool(root) and mine == [] and bool(waited) and waited[0]["files"] == 0, \
        f"{len(mine) if mine is not None else None} files of the store in the first products row"


def first_deleted_is_index_1(h):
    """Index 1 of the first sequence is the oldest product deleted after the transmit command, at most DELETE_LAG after
    the first deletion event (its event waits for the removal of its JPEG file), and index 0 is not deleted."""
    sequence = sequences(h.window)[0]
    hold = dispatch_time(h.window, "SEND_BY_INDEX")
    rows = [(row, f) for row, f in events(h.window, "imageCatalog.ProductDeleted") if row.idx > hold.idx]
    if not rows:
        return False, "no ProductDeleted after the transmit command"
    lowest_row, lowest = min(rows, key=lambda pair: (pair[1]["sequence"], pair[1]["index"], pair[1]["slot"]))
    lag = lowest_row.fsw - rows[0][0].fsw
    return (lowest["sequence"], lowest["index"]) == (sequence, 1) and lag <= DELETE_LAG, \
        f"oldest deleted {lowest} {lag:.3f} s after the first deletion event (first sequence {sequence})"


def held_on_disk(h):
    sequence = sequences(h.window)[0]
    listed = calls(h, "products")
    if len(listed) < 4:
        return False, f"{len(listed)} products rows"
    held = [r["form"] for r in listed[3] if r.get("sequence") == sequence and r.get("index") == 0]
    return sorted(held) == ["JPEG", "RAW"], f"index 0 of sequence {sequence} during the hold: {sorted(held)}"


def deleted_jpeg_gone(h):
    gone = {(f["slot"], f["sequence"], f["index"]) for _, f in events(h.window, "imageCatalog.ProductDeleted")}
    left = [r["path"] for r in products(h, form="JPEG") if (r["slot"], r["sequence"], r["index"]) in gone]
    return bool(gone) and not left, f"{len(gone)} deleted products, JPEG files left {left[:3]}"


def request_total(total, failed_min=0):
    def fn(h):
        rows = [f for _, f in events(h.window, "imageSender.RequestDone")]
        if len(rows) != 1:
            return False, f"{len(rows)} RequestDone"
        return rows[0]["sent"] + rows[0]["failed"] == total and rows[0]["failed"] >= failed_min, f"{rows[0]}"
    return fn


def held_ground_identical(h):
    rows = [f for _, f in events(h.window, "imageSender.RequestDone")]
    if len(rows) != 1:
        return False, f"{len(rows)} RequestDone"
    if rows[0]["sent"] == 0:
        return True, "not sent: the transfer was abandoned"
    sequence = sequences(h.window)[0]
    held = [r for r in calls(h, "products")[3] if r.get("form") == "RAW" and r["sequence"] == sequence and r["index"] == 0]
    ground = [g for g in (calls(h, "ground_files") or [[]])[-1] if held and g["ground"].endswith(held[0]["path"].replace("/", "_"))]
    return bool(held) and bool(ground) and ground[0]["ground_sha256"] == held[0].get("sha256"), \
        f"{len(ground)} ground file of the held product"


WRITERS = ("dpWriter", "dpWriter1", "dpWriter2", "dpWriter3")
WRITTEN = re.compile(r"/Dp_(\d+)_(\d+)_(\d+)\.fdp")


def deleted_below_newest(h):
    sequence = sequences(h.window)[-1]
    left = sorted(of_sequence(products(h), sequence).get(0, []), key=capture_time)
    # A product deleted later is not on disk at the end, yet it was stored: the slot 0 files written since the
    # sequence started count too. k of them written means an index of at least k - 1 is stored.
    start = [row for row, f in events(h.window, "cameraCoordinator.CaptureStarted") if f["sequence"] == sequence][-1]
    written = []
    for writer in WRITERS:
        for row in h.window.events(writer + ".FileWritten"):
            name = WRITTEN.search(row.text)
            if name and int(name.group(1)) == 0x20000000 and int(name.group(2)) + int(name.group(3)) / 1e6 >= start.fsw:
                written.append(row.idx)
    bad, n = [], 0
    for row, f in events(h.window, "imageCatalog.ProductDeleted"):
        if f["sequence"] != sequence:
            continue
        n += 1
        known = [r["index"] for r in left if capture_time(r) <= row.fsw]
        count = sum(1 for idx in written if idx < row.idx)
        if count:
            known.append(count - 1)
        newest = max(known, default=None)
        if newest is None or f["index"] >= newest:
            bad.append((f["index"], newest))
    return not bad, f"{n} ProductDeleted of the sequence being written; at or above the newest stored {bad[:5]}"


def files_complete(h):
    rows = calls(h, "products")[-1]
    bad = [r["path"] for r in rows if r.get("form") == "PARTIAL"
           or (r.get("form") == "RAW" and (r["size"] != RAW_BYTES or r.get("pfnc") != PFNC_BAYER_RG8 or r["width"] != 5320))]
    return bool(rows) and not bad, f"{len(rows)} files, incomplete or with a bad header {bad[:3]}"


def request_done_after_link_up(h):
    rows = [row for row, _ in events(h.window, "imageSender.RequestDone")]
    up = action_time(h, "link_up", -1)
    return len(rows) == 1 and rows[0].recv is not None and rows[0].recv > up, \
        f"{len(rows)} RequestDone, received {[round(r.recv - up, 2) for r in rows if r.recv]} s after link_up"


def delta_at_least(channel, minimum):
    def fn(h):
        change = delta(channel)(h)
        if change is None:
            return False, "fewer than 2 samples", [], True
        return change >= minimum, f"delta {change}"
    return fn


def ground_equals_sent(h):
    rows = [f for _, f in events(h.window, "imageSender.RequestDone")]
    if len(rows) != 1:
        return False, f"{len(rows)} RequestDone"
    named = len(events(h.window, "imageSender.ProductSent"))
    if rows[0]["sent"] == 0:
        return named == 0, f"sent 0, {named} ProductSent"
    result = ground_identical(count=rows[0]["sent"])(h)
    return result[0] and named == rows[0]["sent"], f"sent {rows[0]['sent']}, {named} ProductSent; {result[1]}"


def simulator_regenerated(count):
    def fn(h):
        rows = [r for r in h.evidence("simulator_logs") if r.get("kind") != "summary"]
        sent = {(f["slot"], f["sequence"], f["index"]) for _, f in events(h.window, "imageSender.ProductSent") if f["slot"] > 0}
        rows = [r for r in rows if (r["slot"], r["sequence"], r["index"]) in sent]
        bad = [(r["slot"], r["index"]) for r in rows if not r["equal"] or r["log_ns"] != r["product_ns"]]
        return len(rows) == count and len(sent) == count and not bad, \
            f"{len(rows)} simulator products regenerated, {len(bad)} differ {bad[:5]}"
    return fn


# ---------------------------------------------------------------- stress test (L7-2)

STRESS_RATES = {0: 1.0, 1: 1.0, 2: 10.0, 3: 5.0, 4: 15.0, 5: 2.0, 6: 1.0, 7: 2.0, 8: 1.0, 9: 2.0, 10: 1.0, 11: 1.0}
STRESS_SIZE = {slot: (5320, 4600) if slot == 4 else (1920, 1080) for slot in range(SLOTS)}  # width, height
STRESS_SECONDS = 60
# slot mask, index of the RAW image sent, timeout of the JPEG request of the group (s); the plan's values
STRESS_GROUPS = ((0x010, 300, 6000), (0x004, 200, 3000), (0x008, 100, 1500), (0xD43, 20, 1800), (0x2A0, 40, 1800))
STRESS_LIMIT = 11400.0  # s: JPEG generation and downlink together
DROP_CHANNELS = ("ImagesDropped", "ImagesDiscarded", "CameraFramesMissed")


def stress_rows(h, form="RAW"):
    return of_sequence(products(h, form=form), sequences(h.window)[-1])


def stress_total(h):
    return sum(len(found) for found in stress_rows(h).values())


def stress_counts(rates=None, seconds=STRESS_SECONDS, most=1.1):
    """Each slot stored at least rate x seconds images and at most `most` times that (the capture lasts 62 s)."""
    rates = STRESS_RATES if rates is None else rates

    def fn(h):
        per = stress_rows(h)
        seen = {slot: len(per.get(slot, [])) for slot in rates}
        bad = {slot: n for slot, n in seen.items() if not rates[slot] * seconds <= n <= rates[slot] * seconds * most}
        return not bad, f"stored per slot {seen}; outside rate x {seconds} s to {most} times that: {bad}"
    return fn


def stress_no_loss(slots=range(SLOTS)):
    """No slot dropped, discarded or missed an image: the three counters of each slot did not move and the block ids
    and the image indexes of its products are consecutive."""
    def fn(h):
        per = stress_rows(h)
        bad = []
        for slot in slots:
            for name in DROP_CHANNELS:
                rows = h.window.channel(f"camera{slot}.{name}")
                if not rows:
                    bad.append(f"camera{slot}.{name} no sample")
                elif int(rows[-1].value) != int(rows[0].value):
                    bad.append(f"camera{slot}.{name} {rows[0].value} to {rows[-1].value}")
            rows = per.get(slot, [])
            ids = [r.get("block_id") for r in rows]
            if len(ids) < 2 or any(a is None or b is None or b != a + 1 for a, b in zip(ids, ids[1:])):
                bad.append(f"slot {slot} block ids not consecutive ({len(ids)})")
            if [r["index"] for r in rows] != list(range(len(rows))):
                bad.append(f"slot {slot} indexes not 0 to {len(rows) - 1}")
        return not bad, f"{len(list(slots))} slots; {bad[:8] if bad else 'no counter moved, block ids and indexes consecutive'}"
    return fn


def stress_geometry(sizes=None):
    """Every product of each slot has the width and height the test set for that slot, BayerRG8."""
    sizes = STRESS_SIZE if sizes is None else sizes

    def fn(h):
        per = stress_rows(h)
        other = [r["path"] for slot, found in per.items() for r in found
                 if (r["width"], r["height"], r.get("pfnc")) != (sizes[slot][0], sizes[slot][1], PFNC_BAYER_RG8)]
        return len(per) == SLOTS and not other, f"{len(per)} slots, {len(other)} products of another geometry {other[:2]}"
    return fn


def stress_generated(h):
    """The one commanded generation made a JPEG of every RAW product of the sequence."""
    total = stress_total(h)
    rows = [f for _, f in events(h.window, "jpegGenerator.GenerationDone")]
    holds = total > 0 and len(rows) == 1 and (rows[0]["selected"], rows[0]["generated"], rows[0]["failed"]) == (total, total, 0)
    return holds, f"{total} RAW products; GenerationDone {rows[:2]}"


def stress_selection(h):
    """{slot: index of the RAW product sent}, read from the RAW transmit commands of the window (the first half of its
    transmit commands), so the rule follows the commands and not a table of its own."""
    sends = commands(h.window, "SEND_BY_INDEX")
    out = {}
    for c in sends[:len(sends) // 2]:
        given = arguments(c)
        mask, low = int(given[1]), int(given[3])
        for slot in range(SLOTS):
            if mask >> slot & 1:
                out[slot] = low
    return out


def stress_sends(h):
    """Ten requests, none failed, each with sent == selected == the stored products its command selects: form, slots
    of the mask and index range."""
    sends = commands(h.window, "SEND_BY_INDEX")
    rows = [(f["sent"], f["failed"], f["selected"]) for _, f in events(h.window, "imageSender.RequestDone")]
    want = []
    for c in sends:
        given = arguments(c)
        form, mask, low, high = str(given[0]), int(given[1]), int(given[3]), int(given[4])
        per = stress_rows(h, form=form.split(".")[-1])
        n = sum(1 for slot, found in per.items() if mask >> slot & 1 for r in found if low <= r["index"] <= high)
        want.append((n, 0, n))
    return len(sends) == 10 and rows == want and all(n > 0 for n, _, _ in want), f"RequestDone (sent, failed, selected) {rows}, expected {want}"


def stress_ground(h):
    """Every product sent was received and equals the stored product; what was sent is one RAW product per slot and
    the JPEG product of every stored image."""
    sequence = sequences(h.window)[-1]
    per = stress_rows(h)
    want = {("RAW", slot, sequence, index) for slot, index in stress_selection(h).items()} | \
           {("JPEG", slot, sequence, r["index"]) for slot, found in per.items() for r in found}
    ground = {(g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")): g for g in (calls(h, "ground_files") or [[]])[-1]}
    same = {key for key in want if key in ground and ground[key].get("stored_sha256") is not None
            and ground[key]["ground_sha256"] == ground[key]["stored_sha256"]}
    sent = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in events(h.window, "imageSender.ProductSent")}
    return len(want) > SLOTS and same == want and sent == want, \
        f"{len(same)} of {len(want)} products received identical; sent {len(sent)}; not identical or absent {sorted(want - same)[:5]}"


def stress_pairs(minimum_db=30.0):
    """Of each slot one RAW received and converted: the PNG holds the Bayer bytes exactly, the derived colour PNG and
    the JPEG of the same image exist, and the JPEG decodes to that image."""
    def fn(h):
        rows = [r for r in h.evidence("stress_evidence") if r.get("kind") == "pair"]
        sequence = sequences(h.window)[-1]
        chosen = stress_selection(h)
        good = {r["slot"] for r in rows if r.get("sequence") == sequence and r.get("slot") in chosen and r.get("index") == chosen[r["slot"]]
                and r.get("png_exact") is True and r.get("colour_png_sha256") and r.get("jpeg_sha256")
                and (r.get("jpeg_width"), r.get("jpeg_height")) == (r.get("width"), r.get("height")) == STRESS_SIZE[r["slot"]]
                and r.get("psnr_db") is not None and r["psnr_db"] >= minimum_db}
        return good == set(range(SLOTS)) and len(rows) == SLOTS, \
            f"{len(rows)} pair rows, complete for slots {sorted(good)}; PSNR {[round(r['psnr_db'], 1) if r.get('psnr_db') is not None else None for r in rows]}; errors {[r['error'] for r in rows if 'error' in r][:2]}"
    return fn


def stress_listed(h):
    """The hash list has one row per RAW product and one per JPEG product of the sequence (row counts against the
    stored products; the rows themselves are evidence, not judged)."""
    rows = [r for r in h.evidence("stress_evidence") if r.get("kind") == "summary"]
    total = stress_total(h)
    jpeg = sum(len(found) for found in stress_rows(h, form="JPEG").values())
    if not rows:
        return False, "no list"
    row = rows[-1]
    holds = total > 0 and row.get("sequence") == sequences(h.window)[-1] and row.get("listed_raw") == total and \
        row.get("listed_jpeg") == jpeg == total and bool(row.get("list_sha256"))
    return holds, f"list of {row.get('listed_raw')} RAW and {row.get('listed_jpeg')} JPEG, sha256 {row.get('list_sha256')}; products rows {total} RAW, {jpeg} JPEG"


def video_row(h):
    rows = [r for r in h.evidence("stress_video") if r.get("kind") == "video"]
    if not rows:
        raise AssertionError("no video row")
    return rows[-1]


def stress_video_inputs(h):
    """The video is made on the ground of the JPEG files received: every input file is a ground file of the
    ground_files row with the same hash, none is a MOV file, the inputs of each slot are the JPEG files received of
    that slot, and the picture has twelve tiles, one per slot."""
    row = video_row(h)
    ground = {g["ground"]: g for g in ground_rows(h)}
    inputs = row.get("inputs", [])
    foreign = [i["path"] for i in inputs if i["path"] not in ground or ground[i["path"]]["ground_sha256"] != i["sha256"]]
    movies = [i["path"] for i in inputs if i.get("form") != "JPEG" or i["path"].endswith(".mov")
              or ground.get(i["path"], {}).get("form") in ("MOV", "MOV_THUMB")]
    sequence = sequences(h.window)[-1]
    per = {slot: sum(1 for g in ground.values() if g.get("form") == "JPEG" and g.get("slot") == slot and g.get("sequence") == sequence)
           for slot in range(SLOTS)}
    used = {slot: sum(1 for i in inputs if i["slot"] == slot) for slot in range(SLOTS)}
    tiles = row.get("tile_of", {})
    places = {tuple(v) for v in tiles.values()}
    holds = bool(inputs) and not foreign and not movies and used == per and all(per.values()) and row.get("tiles") == SLOTS and \
        sorted(tiles) == sorted(str(s) for s in range(SLOTS)) and len(places) == SLOTS and \
        row.get("source") == "ground JPEG products"
    return holds, f"{len(inputs)} inputs, {len(foreign)} not ground files, {len(movies)} not JPEG; per slot used {used}, received {per}; " \
                  f"{row.get('tiles')} tiles at {len(places)} places"


def stress_video(fps=60, shown=0.99, least=float(STRESS_SECONDS)):
    """The video has one frame per 1/fps of the capture span of the stored products, plays for that span (at least
    `least` seconds), and shows of every slot at least `shown` of its images."""
    def fn(h):
        row = video_row(h)
        per = stress_rows(h)
        stamps = [capture_time(r) for found in per.values() for r in found]
        span = max(stamps) - min(stamps) if stamps else 0
        frames = int(round(span * fps)) + 1
        few = {slot: row.get("shown", {}).get(str(slot), 0) for slot in range(SLOTS)
               if row.get("shown", {}).get(str(slot), 0) < shown * len(per.get(slot, [])) or not per.get(slot)}
        holds = bool(stamps) and span >= least and row.get("frames") == frames and row.get("codec") == "h264" and \
            row.get("coder_exit") == 0 and \
            row.get("duration_s") is not None and abs(row["duration_s"] - frames / fps) <= 1.0 / fps and \
            not few and row.get("undecoded") == 0 and bool(row.get("sha256"))
        return holds, f"{row.get('frames')} frames of {frames} for a span of {span:.2f} s, {row.get('duration_s')} s, " \
                      f"{row.get('codec')} {row.get('width')}x{row.get('height')}, shown {row.get('shown')}, too few {few}, " \
                      f"undecoded {row.get('undecoded')}, coder exit {row.get('coder_exit')}, sha256 {row.get('sha256')} {row.get('error', '')}"
    return fn


def stress_times(limit=STRESS_LIMIT, requests=10):
    """The on-board JPEG generation and the downlink requests together take at most `limit` seconds."""
    def fn(h):
        done = [row for row, _ in events(h.window, "jpegGenerator.GenerationDone")]
        start = list(h.window.events("jpegGenerator.GenerationByIndexStarted"))
        sends = list(h.window.events("imageSender.SendByIndexStarted"))
        ends = [row for row, _ in events(h.window, "imageSender.RequestDone")]
        if not (len(done) == 1 and len(start) == 1 and len(sends) == requests and len(ends) == requests):
            return False, f"{len(start)} generation starts, {len(done)} ends, {len(sends)} send starts, {len(ends)} ends"
        half = requests // 2
        parts = (done[0].fsw - start[0].fsw, sum(e.fsw - b.fsw for b, e in zip(sends[:half], ends[:half])),
                 sum(e.fsw - b.fsw for b, e in zip(sends[half:], ends[half:])))
        return 0 < sum(parts) <= limit and all(p > 0 for p in parts), \
            f"JPEG generation {parts[0]:.1f} s, RAW downlink {parts[1]:.1f} s, JPEG downlink {parts[2]:.1f} s, together {sum(parts):.1f} s"
    return fn


# ---------------------------------------------------------------- modes, sessions, forms (SSDD of 2026-12-11)

MODE_CHANGED = "systemManager.ModeChanged"
MODE_PACKET = 26  # the packet that holds systemManager.Mode (Ldc/Deployment/Top/LdcPackets.fppi)
SAFE_ENTERED = (MODE_CHANGED, {"from": "SAFING", "to": "SAFE"})


def wait_mode(bench, timeout, changes=1, base=None):
    """Waits for `changes` more mode events than at the last send: 2 for COMMAND to SAFING to SAFE (the event of SAFE
    is the second), 1 for one change. The check functions judge the arguments. After a mode command that the unit
    answers at once, `base` is `bench.count_events(MODE_CHANGED)` taken before the command is sent: SystemManager
    raises the event on its own thread and the dispatcher's row of the command can follow it in the record, so a
    replay that counts from that row misses the event the live wait saw. With `base` the live wait records its
    outcome and the replay reads it."""
    bench.wait_event(MODE_CHANGED, timeout, min_new=changes, **({} if base is None else {"base": base}))


def win(h, w=None):
    return h.windows[w] if w else h.window


def unix(command):
    return datetime.datetime.fromisoformat(command.sent).timestamp()


def arguments(command):
    """The arguments of a command as the bench sent them (the text logged when it was sent: a list)."""
    return ast.literal_eval(command.raw)


def commands(w, mnemonic):
    return sorted((c for c in w.cmds if c.name.endswith("." + mnemonic)), key=lambda c: c.idx)


def answers(w, mnemonic, short="cmdDisp.OpCodeCompleted"):
    """Rows of the dispatcher's event `short` (OpCodeCompleted, OpCodeError, OpCodeDispatched) for a command."""
    codes = {c.opcode for c in w.cmds if c.name.endswith("." + mnemonic)}
    return [row for row, f in events(w, short) if f.get("Opcode") in codes]


def mode_rows(w, source, target):
    return [row for row, f in events(w, MODE_CHANGED) if (f["from"], f["to"]) == (source, target)]


def marks(w, short, **want):
    return [row for row, _ in events(w, short, **want)]


def same(row, value):
    """A channel sample against a number or the name of an enumeration constant."""
    if isinstance(value, int):
        try:
            return int(str(row.value), 0) == value
        except ValueError:
            return False
    return str(row.value) == value or str(row.value).endswith("." + value)


def number(row):
    return int(str(row.value), 0)


def all_rows(h, call=-1):
    listed = calls(h, "products")
    if not listed:
        raise AssertionError("no products row")
    return listed[call]


def rows_of(h, action, kind):
    """Rows of one kind; a row that carries its time and was written after the window judged ended is left out (see
    `calls`)."""
    limit = judged_until(h)
    return [r for r in h.evidence(action) if r.get("kind") == kind
            and (limit is None or not isinstance(r.get("time"), (int, float)) or r["time"] <= limit)]


def start_row(h, action="restart", nth=-1):
    rows = rows_of(h, action, "restart")
    if not rows:
        raise AssertionError(f"no restart row of {action}")
    return rows[nth]


def sent_at(low, high, action="start_at_10", mnemonic="VERSION"):
    """The command after the bench action was sent `low` to `high` seconds after the process start: the time of its
    sending in the command log against the kernel start time of the process in the row of the action. (The row of
    `sent_time` is written by the step after the send, a second or more after the send returned; it stays in the
    record as context and is not the time judged.)"""
    def fn(h):
        sent = [c for c in h.window.cmds if c.name.endswith("." + mnemonic)]
        if not sent:
            return False, f"no {mnemonic} command in the window"
        took = unix(sent[0]) - start_row(h, action)["start_unix"]
        return low <= took <= high, f"sent {took:.2f} s after the process start"
    return fn


def store_holds(minimum, call=0):
    def fn(h):
        found = len(all_rows(h, call))
        return found >= minimum, f"{found} files in the store"
    return fn


def completed(mnemonic, count=1, w=None, after=None, before=None):
    """The command was answered as completed `count` times (and with no error); `after`/`before`: (event, fields) of
    the window, the answers counted being later/earlier than its first row."""
    def fn(h):
        window = win(h, w)
        done, errors = answers(window, mnemonic), answers(window, mnemonic, "cmdDisp.OpCodeError")
        note = ""
        for edge, later in ((after, True), (before, False)):
            if edge is not None:
                found = marks(window, edge[0], **edge[1])
                if not found:
                    return False, f"no {edge[0]} {edge[1]}"
                done = [r for r in done if (r.idx > found[0].idx) == later]
                note += f" {'after' if later else 'before'} {edge[0]}"
        return len(done) == count and not errors, f"{len(done)} completed{note}, {len(errors)} with error"
    return fn


def rejected(mnemonic, count=1, w=None, also=None):
    """The command was answered with an error `count` times and never completed; `also`: an event that did not occur."""
    def fn(h):
        window = win(h, w)
        done, errors = answers(window, mnemonic), answers(window, mnemonic, "cmdDisp.OpCodeError")
        other = len(window.events(also)) if also else 0
        return len(errors) == count and not done and other == 0, \
            f"{len(errors)} answered with error, {len(done)} completed" + (f", {other} {also}" if also else "")
    return fn


def versions_restart(h):
    """`versions` for a window that has no provenance row: the describe strings of the restart row of the window."""
    rows = [r for name in ("start_at_10", "restart") for r in rows_of(h, name, "restart") if r.get("describe")]
    if not rows:
        return False, "no describe strings in a restart row"
    want = rows[-1]["describe"]
    project = [e.text for e in h.window.events("version.ProjectVersion")]
    framework = [e.text for e in h.window.events("version.FrameworkVersion")]
    holds = bool(want.get("project")) and bool(want.get("framework")) and \
        any(want["project"] in t for t in project) and any(want["framework"] in t for t in framework)
    return holds, f"project {project} for {want.get('project')}; framework {framework} for {want.get('framework')}"


def command_within(seconds, action="restart", nth=-1, w=None):
    """One event START to COMMAND in the window, received within `seconds` of the process start of the bench row."""
    def fn(h):
        rows = mode_rows(win(h, w), "START", "COMMAND")
        if len(rows) != 1:
            return False, f"{len(rows)} events START to COMMAND"
        took = rows[0].recv - start_row(h, action, nth)["start_unix"]
        return 0 <= took <= seconds, f"COMMAND {took:.2f} s after the process start"
    return fn


def command_after_scan(seconds=1.0):
    def fn(h):
        rows, scans = mode_rows(h.window, "START", "COMMAND"), h.window.events("imageCatalog.ScanDone")
        if len(rows) != 1 or len(scans) != 1:
            return False, f"{len(rows)} events START to COMMAND, {len(scans)} ScanDone"
        took = rows[0].recv - scans[0].recv
        return rows[0].idx > scans[0].idx and took <= seconds, f"COMMAND {took:.2f} s after ScanDone"
    return fn


def last_is(channel, value, w=None, at=None, nth=0):
    """The last sample of the channel; with `at` (event, fields), the first sample not earlier than the nth such
    event of the window (the value the unit reported once the event had occurred)."""
    def fn(h):
        window = win(h, w)
        rows = window.channel(channel)
        if at is not None:
            found = marks(window, at[0], **at[1])
            if len(found) <= nth:
                return False, f"{len(found)} {at[0]} {at[1]}"
            rows = [r for r in rows if r.fsw >= found[nth].fsw][:1]
        if not rows:
            return False, "no sample", [], True
        return same(rows[-1], value), f"{channel} {rows[-1].value}"
    return fn


# The handler of a command runs in its component's thread, which may write its channel before cmdDisp's thread logs
# OpCodeDispatched (d1: PowerMask 47 to 108 us before the event); commands of a test are 1 s or more apart.
HANDLER_LEAD = 0.01


def boot_of(row):
    """The boot a row belongs to: a window with a restart holds the last samples of the boot before it."""
    return row.epoch


def across(row, lead=0.0):
    """Order of a row over the boots of a window: the flight time starts again at each boot, so a sample of the boot
    before is not after an event of this boot whatever its flight time."""
    return (row.epoch, row.fsw + lead)


def values_in_order(channel, values, w=None, after_command=None, after=None, seed_from=None):
    """The values the channel took, consecutive repeats as one, equal `values`; counted from the dispatch of the first
    `after_command` or from the first event `after` of the window."""
    def fn(h):
        window = win(h, w)
        rows = window.channel(channel)
        if after_command is not None:
            found = answers(window, after_command, "cmdDisp.OpCodeDispatched")
            if not found:
                return False, f"no dispatch of {after_command}"
            rows = [r for r in rows if across(r, HANDLER_LEAD) >= across(found[0])]
        if after is not None:
            found = marks(window, after[0], **after[1])
            if not found:
                return False, f"no {after[0]}"
            rows = [r for r in rows if across(r) >= across(found[0])]
        seen = []
        if seed_from is not None:  # the value the channel had when the window began: its last sample of the window before
            earlier = h.windows[seed_from].channel(channel)
            if not earlier:
                return False, f"no sample in {seed_from}"
            seen.append(number(earlier[-1]))
        for row in rows:
            if not seen or number(row) != seen[-1]:
                seen.append(number(row))
        return seen == list(values), "values " + ", ".join(f"0x{v:03X}" for v in seen)
    return fn


def always_is(channel, value, w=None, until_command=None, nth=0, minimum=1):
    """Every sample of the window (up to the dispatch of the nth `until_command`) has the value."""
    def fn(h):
        window = win(h, w)
        rows = window.channel(channel)
        if until_command is not None:
            found = answers(window, until_command, "cmdDisp.OpCodeDispatched")
            if len(found) <= nth:
                return False, f"{len(found)} dispatches of {until_command}"
            rows = [r for r in rows if boot_of(r) == boot_of(found[nth]) and r.fsw < found[nth].fsw]  # of the command's boot
        other = [str(r.value) for r in rows if not same(r, value)]
        return len(rows) >= minimum and not other, f"{len(rows)} samples, others {other[:4]}"
    return fn


def in_order(steps, w=None, exact=None):
    """The events `steps` [(event, fields)] occur in this order in the window; with `exact`, the rows of that event
    are these and no others."""
    def fn(h):
        window = win(h, w)
        at, seen = -1, []
        for short, want in steps:
            later = [row for row in marks(window, short, **want) if row.idx > at]
            if not later:
                return False, f"after {seen}: no {short} {want}"
            at = later[0].idx
            seen.append(short.split(".")[-1] + str(sorted(want.values())))
        if exact is not None:
            total = len(window.events(exact))
            wanted = sum(1 for short, _ in steps if short == exact)
            return total == wanted, f"in order; {total} {exact} for {wanted}"
        return True, f"in order: {seen}"
    return fn


def safe_within(seconds, count=1, w=None, not_safe=None):
    """Each of the `count` SAFE commands of the window is followed by the event SAFING to SAFE, received within
    `seconds` of the sending; `not_safe`: the number of NotSafe events the window may hold at most."""
    def fn(h):
        window = win(h, w)
        sent, entered = commands(window, "SAFE"), mode_rows(window, "SAFING", "SAFE")
        if len(sent) != count or len(entered) != count:
            return False, f"{len(sent)} SAFE commands, {len(entered)} events of SAFE"
        took = [row.recv - unix(c) for c, row in zip(sent, entered)]
        holds = all(0 <= t <= seconds for t in took)
        note = ""
        if not_safe is not None:
            found = len(window.events("systemManager.NotSafe"))
            holds, note = holds and found <= not_safe, f"; {found} NotSafe"
        return holds, "SAFE after " + ", ".join(f"{t:.2f} s" for t in took) + note
    return fn


def count_around(short, expected, edge, later=True, compare="==", w=None, nth=0, **want):
    """Events `short` later (or earlier) than the nth event `edge` (event, fields) of the window."""
    def fn(h):
        window = win(h, w)
        found = marks(window, edge[0], **edge[1])
        if len(found) <= nth:
            return False, f"{len(found)} {edge[0]} {edge[1]}"
        rows = [row for row in marks(window, short, **want) if (row.idx > found[nth].idx) == later]
        holds = {"==": len(rows) == expected, "<=": len(rows) <= expected, ">=": len(rows) >= expected}[compare]
        return holds, f"{len(rows)} {short} {want or ''} {'after' if later else 'before'} {edge[0]}"
    return fn


def none_before_command(shorts, mnemonic, w=None):
    """No event of `shorts` before the dispatch of the first `mnemonic` of the window."""
    def fn(h):
        window = win(h, w)
        found = answers(window, mnemonic, "cmdDisp.OpCodeDispatched")
        if not found:
            return False, f"no dispatch of {mnemonic}"
        early = [e.name for short in shorts for e in window.events(short) if e.idx < found[0].idx]
        return not early, f"{len(early)} events before {mnemonic} {early[:4]}"
    return fn


def work_in_progress(shorts, w=None):
    """Requirement: none of the end events `shorts` is in the window (the work was unfinished at its end)."""
    def fn(h):
        found = {short: len(win(h, w).events(short)) for short in shorts}
        return not any(found.values()), f"end events {found}"
    return fn


def none_at_dispatch(short, mnemonic, nth=-1):
    """Requirement: no event `short` earlier than the dispatch of the nth `mnemonic` command of the window."""
    def fn(h):
        found = answers(h.window, mnemonic, "cmdDisp.OpCodeDispatched")
        if not found:
            return False, f"no dispatch of {mnemonic}"
        early = [e for e in h.window.events(short) if e.idx < found[nth].idx]
        return not early, f"{len(early)} {short} before the dispatch"
    return fn


def place(row):
    """One name of a file wherever the catalog keeps it: a product is named by form, slot, sequence and index, because
    ImageCatalog moves its file from the staging directory of the boot into the session directory after the
    confirmation (SDD 4.4, Placement); any other file by its path."""
    if row.get("form") in ("RAW", "JPEG", "JPEG_THUMB") and "index" in row and "sequence" in row:
        return f'{row["form"]}/{row["slot"]}/{row["sequence"]}/{row["index"]}'
    return row["path"]


def file_key(row):
    return (row["path"], row["size"], row.get("sha256"))


def rows_same(earlier, later, minimum=1):
    """Two products rows of the test (numbers of the `products` calls) list the same files with the same sizes and,
    where the bench hashed them, the same hashes."""
    def fn(h):
        a = {place(r): r for r in all_rows(h, earlier)}
        b = {place(r): r for r in all_rows(h, later)}
        differ = sorted(p for p in set(a) | set(b) if p not in a or p not in b or differs(a[p], b[p]))
        hashed = sum(1 for p, r in a.items() if r.get("sha256") and b.get(p, {}).get("sha256"))
        return len(a) >= minimum and hashed > 0 and not differ, f"{len(a)} and {len(b)} files, {hashed} hashed, different {differ[:3]}"
    return fn


def nothing_open(calls_=(-1,)):
    """Rows of the action `open_files`: the flight software runs and holds no file below the product directory for writing."""
    def fn(h):
        rows = rows_of(h, "open_files", "open_files")
        if not rows:
            return False, "no open_files row"
        try:
            chosen = [rows[c] for c in calls_]
        except IndexError:
            return False, f"{len(rows)} open_files rows"
        opened = [p for r in chosen for p in r["open_for_write"]]
        return all(r.get("alive") for r in chosen) and not opened, f"{len(chosen)} rows, held for writing {opened[:3]}"
    return fn


def new_only(slots, earlier=-2, later=-1, minimum=1):
    """The files of the later products row that the earlier one does not hold are products of `slots` only."""
    def fn(h):
        before = {place(r) for r in all_rows(h, earlier)}
        fresh = [r for r in all_rows(h, later) if place(r) not in before]
        other = [place(r) for r in fresh if r.get("slot") not in slots]
        return len(fresh) >= minimum and not other, f"{len(fresh)} new files, {len(other)} of other slots {other[:3]}"
    return fn


def ground_rows(h, call=-1):
    return (calls(h, "ground_files") or [[]])[call]


def identical(row):
    return row.get("stored_sha256") is not None and row.get("ground_sha256") == row["stored_sha256"]


def sent_of_request(w, nth):
    """ProductSent and VideoSent fields of the nth transmit command of the window (between its RequestDone and the
    one before)."""
    done = [row.idx for row in marks(w, "imageSender.RequestDone")]
    if len(done) <= nth:
        raise AssertionError(f"{len(done)} RequestDone")
    low = done[nth - 1] if nth > 0 else -1
    return [f for short in ("imageSender.ProductSent", "imageSender.VideoSent") for row, f in events(w, short)
            if low < row.idx < done[nth]]


def numbered(h, call=-1):
    """Identifier of the newest session directory whose name is a decimal number (a session started without a name)."""
    rows = [r for r in calls(h, "sessions")[call] if str(r["session"]).isdigit()]
    if not rows:
        raise AssertionError("no numbered session directory")
    return max(rows, key=lambda r: int(r["session"]))["session"]


def session_of(h, name, call=-1):
    """The row of a session directory; `name` None for the numbered one."""
    name = numbered(h, call) if name is None else name
    rows = [r for r in calls(h, "sessions")[call] if r["session"] == name]
    if not rows:
        raise AssertionError(f"no session directory {name}")
    return rows[0]


def ground_request(nth, session, slots, indexes, form="RAW", w=None, total=None):
    """The files of the nth transmit command are the products `form` of `slots` and `indexes` (first, last) stored in
    session directory `session` (None: the numbered one), each received byte-identical; `total`: ground files of the
    whole window's sent products."""
    def fn(h):
        window = win(h, w)
        name = numbered(h) if session is None else session
        sent = sent_of_request(window, nth)
        want = sorted((form, slot, i) for slot in slots for i in range(indexes[0], indexes[1] + 1))
        got = sorted((f["form"], f["slot"], f["index"]) for f in sent if "index" in f)
        ground = {(g.get("session"), g.get("form"), g.get("slot"), g.get("index")): g for g in ground_rows(h)}
        good = [key for key in want if identical(ground.get((name,) + key, {}))]
        return got == want and len(good) == len(want) and len(sent) == len(want), \
            f"directory {name}: sent {got}, {len(good)} of {len(want)} received identical"
    return fn


def ground_total(count, w=None, compare="=="):
    """Ground files of the last ground_files row that are the files the window's ProductSent and VideoSent name."""
    def fn(h):
        window = win(h, w)
        sent = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in events(window, "imageSender.ProductSent")}
        sent |= {(f["form"], f["slot"], f["sequence"], f["firstIndex"]) for _, f in events(window, "imageSender.VideoSent")}
        ground = [g for g in ground_rows(h) if (g.get("form"), g.get("slot"), g.get("sequence"), g.get("index", g.get("first"))) in sent]
        # a ground row of a MOV file names its session directory and no sequence number: the file is the one sent when
        # it was received in this test, equals a stored file and has the form, slot and first index of a VideoSent
        named = {(form, slot, first) for form, slot, _, first in sent if form in ("MOV", "MOV_THUMB")}
        ground += [g for g in ground_rows(h) if g.get("sequence") is None and g.get("stored") is not None and
                   g.get("ground_mtime", 0) >= min((e.recv for e in window.ev if e.recv), default=0) and
                   (g.get("form"), g.get("slot"), g.get("first")) in named]
        return {"==": len(ground) == count, "<": len(ground) < count}[compare], f"{len(ground)} ground files of this window's sent files"
    return fn


def session_has_no(form, session):
    def fn(h):
        row = session_of(h, session) if calls(h, "sessions") else None
        files = [r["path"] for r in all_rows(h) if r.get("session") == session and r.get("form") == form]
        present = any(r.get("session") == session for r in all_rows(h))
        return present and not files, f"directory {session}: {len(files)} {form} files" + ("" if row is None else f", {row['forms']}")
    return fn


def safe_reported(first="W2", second="W3"):
    """One SafeReported in each window, the argument count of the second one more than that of the first."""
    def fn(h):
        a = [f["count"] for _, f in events(h.windows[first], "cameraCoordinator.SafeReported")]
        b = [f["count"] for _, f in events(h.windows[second], "cameraCoordinator.SafeReported")]
        return len(a) == 1 and len(b) == 1 and b[0] == a[0] + 1, f"SAFING count {a} in {first}, {b} in {second}"
    return fn


def scan_clean(w=None):
    def fn(h):
        rows = [f for _, f in events(win(h, w), "imageCatalog.ScanDone")]
        return len(rows) == 1 and rows[0]["incomplete"] == 0, f"ScanDone {rows[:2]}"
    return fn


def stopped_alive(action="restart", nth=-1, products_call=-1):
    """The restart row stopped a live process, and it is the process the products row `products_call` of the window
    before found running (its summary names the process id)."""
    def fn(h):
        row = start_row(h, action, nth)
        seen = [r["fsw_pid"] for r in calls(h, "products", summaries=True)]
        if not seen or len(seen) <= products_call:
            return False, f"{len(seen)} products rows"
        known = seen[products_call]
        return bool(row.get("stopped_alive")) and row.get("stopped_pid") == known, \
            f"stopped pid {row.get('stopped_pid')} alive {row.get('stopped_alive')}; pid of the window before {known}"
    return fn


def transmit_before_safe(limit=10, earlier="W1"):
    """Ground files of the products sent in window `earlier` and this one <= ProductSent before the event of SAFE
    + 1, and < `limit`."""
    def fn(h):
        entered = mode_rows(h.window, "SAFING", "SAFE")
        if not entered:
            return False, "no event of SAFE"
        before = events(h.windows[earlier], "imageSender.ProductSent")
        here = events(h.window, "imageSender.ProductSent")
        early = len(before) + sum(1 for row, _ in here if row.idx < entered[0].idx)
        keys = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in before + here}
        rows = ground_rows(h)
        ground = [g for g in rows if (g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")) in keys]
        # a file that is on the ground and is no stored product (cut short) counts as well; only files received since
        # the first window began: the ground directory keeps the files of earlier tests, whose products may have been deleted since
        began = min((e.recv for e in h.windows[earlier].ev if e.recv), default=0)
        loose = [g for g in rows if g.get("stored") is None and g.get("ground_mtime", 0) >= began]
        total = len(ground) + len(loose)
        return total <= early + 1 and total < limit, f"{len(ground)} ground files and {len(loose)} of no stored product, {early} ProductSent before SAFE"
    return fn


def reject_keeps_states(mnemonic="START_CAPTURE"):
    """The command is answered with an error once and every SlotStates sample after it equals the last one before.
    The channel is sent on change, so no sample after it is no change, provided telemetry kept arriving: a sample of
    imageCatalog.ProductCount (sent every second) after the rejection."""
    def fn(h):
        errors = answers(h.window, mnemonic, "cmdDisp.OpCodeError")
        if len(errors) != 1 or answers(h.window, mnemonic):
            return False, f"{len(errors)} errors, {len(answers(h.window, mnemonic))} completed"
        rows = h.window.channel("cameraCoordinator.SlotStates")
        before = [states(r) for r in rows if r.fsw < errors[0].fsw]
        after = [states(r) for r in rows if r.fsw >= errors[0].fsw]
        moved = [s for s in after if before and s != before[-1]]
        alive = [r for r in h.window.channel("imageCatalog.ProductCount") if r.fsw > errors[0].fsw]
        return bool(before) and bool(alive) and not moved, \
            f"{len(after)} samples after the rejection, {len(moved)} differ; {len(alive)} telemetry samples after it"
    return fn


# ---------------------------------------------------------------- slots: stop of some, no camera

def slots_stop(stopped, rest, seconds=2.0):
    """SlotStates: `stopped` IDLE in a sample within `seconds` of the dispatch of STOP_SLOTS and in every later one;
    `rest` CAPTURING in every sample from the first with all of them CAPTURING to the dispatch of STOP_CAPTURE."""
    def fn(h):
        some, every = dispatch_time(h.window, "STOP_SLOTS", 0), dispatch_time(h.window, "STOP_CAPTURE")
        rows = [(r.fsw, states(r)) for r in h.window.channel("cameraCoordinator.SlotStates")]
        rows = [(t, s) for t, s in rows if len(s) == SLOTS]
        idle = [t for t, s in rows if t >= some.fsw and all(s[i] == "IDLE" for i in stopped)]
        back = [t for t, s in rows if idle and idle[0] < t < every.fsw and not all(s[i] == "IDLE" for i in stopped)]
        running = [t for t, s in rows if all(s[i] == "CAPTURING" for i in rest)]
        broken = [t for t, s in rows if running and running[0] < t < every.fsw and not all(s[i] == "CAPTURING" for i in rest)]
        holds = bool(idle) and idle[0] - some.fsw <= seconds and not back and bool(running) and running[0] < some.fsw and not broken
        return holds, f"IDLE {idle[0] - some.fsw if idle else None} s after STOP_SLOTS; {len(back)} samples not IDLE after; " \
                      f"{len(running)} samples with the others CAPTURING, {len(broken)} not"
    return fn


def newest_before(slots, mnemonic="STOP_SLOTS", nth=-1, call=-1, seconds=2.0):
    def fn(h):
        stop = dispatch_time(h.window, mnemonic, 0)
        per = of_sequence(products(h, call), sequences(h.window)[nth])
        newest = {slot: capture_time(per[slot][-1]) for slot in slots if per.get(slot)}
        late = {slot: round(t - stop.fsw, 3) for slot, t in newest.items() if t > stop.fsw + seconds}
        return len(newest) == len(list(slots)) and not late, \
            f"newest - {mnemonic}: " + ", ".join(f"{slot}: {t - stop.fsw:.3f}" for slot, t in sorted(newest.items()))
    return fn


def interval_after(rates, mnemonic="STOP_SLOTS", seconds=60.0, call=-1):
    """Mean capture interval of each slot over the products captured in the `seconds` after the dispatch."""
    def fn(h):
        stop = dispatch_time(h.window, mnemonic, 0)
        per = of_sequence(products(h, call), sequences(h.window)[-1])
        seen, holds = [], True
        for slot, rate in sorted(rates.items()):
            rows = [r for r in per.get(slot, []) if stop.fsw <= capture_time(r) <= stop.fsw + seconds]
            if len(rows) < 0.9 * seconds * rate:
                holds = False
                seen.append(f"slot {slot}: {len(rows)} products")
                continue
            mean = (capture_time(rows[-1]) - capture_time(rows[0])) / (len(rows) - 1)
            holds = holds and abs(mean - 1.0 / rate) <= 0.05 / rate
            seen.append(f"slot {slot}: {mean:.4f} s")
        return holds, "; ".join(seen)
    return fn


def slot_goes_on(stopped, other, minimum=3, nth=1, call=-1):
    """Session `nth` of the window: the newest product of `stopped` is not later than STOP_SLOTS + 2 s and `other`
    stores at least `minimum` products captured after it, its indexes without a gap."""
    def fn(h):
        stop = dispatch_time(h.window, "STOP_SLOTS", 0)
        per = of_sequence(products(h, call), sequences(h.window)[nth])
        a, b = per.get(stopped, []), per.get(other, [])
        later = [r for r in b if capture_time(r) > stop.fsw]
        holds = bool(a) and capture_time(a[-1]) <= stop.fsw + 2 and len(later) >= minimum and \
            [r["index"] for r in b] == list(range(len(b)))
        return holds, f"slot {stopped}: {len(a)} products, newest {capture_time(a[-1]) - stop.fsw if a else None} s after STOP_SLOTS; " \
                      f"slot {other}: {len(later)} later of {len(b)}"
    return fn


def open_failed(slots, w=None):
    def fn(h):
        found = {slot: len(win(h, w).events(f"camera{slot}.CameraOpenFailed")) for slot in slots}
        return all(n == 1 for n in found.values()), f"CameraOpenFailed per slot {found}"
    return fn


def slots_faulted(slots, w=None):
    """One SlotFaulted per slot of `slots` and none of another, severity WARNING_HI (the model's `warning high`)."""
    def fn(h):
        rows = sorted(f["slot"] for _, f in events(win(h, w), "cameraCoordinator.SlotFaulted"))
        severity = names.severity("cameraCoordinator.SlotFaulted")
        return rows == sorted(slots) and severity == "warning high", f"SlotFaulted slots {rows}, severity {severity}"
    return fn


def states_before_stop(want, w=None):
    """The last SlotStates sample before the dispatch of STOP_CAPTURE: {state: slots}."""
    def fn(h):
        window = win(h, w)
        stop = dispatch_time(window, "STOP_CAPTURE")
        rows = [states(r) for r in window.channel("cameraCoordinator.SlotStates") if r.fsw < stop.fsw]
        if not rows or len(rows[-1]) != SLOTS:
            return False, "no sample before the stop"
        wrong = [slot for state, slots in want.items() for slot in slots if rows[-1][slot] != state]
        return not wrong, f"before the stop {rows[-1]}"
    return fn


def stores_nothing(action, call=-1):
    """No file of the products row was written since the process start of the restart row `action`."""
    def fn(h):
        began = start_row(h, action)["start_unix"]
        rows = [r["path"] for r in all_rows(h, call) if r["mtime"] >= began]
        return not rows, f"{len(rows)} files written since the start {rows[:3]}"
    return fn


def new_sessions(h, call=-1):
    """Rows of the session directories of the sessions the window started, by sequence number."""
    started_ = sequences(h.window)
    rows = [r for r in calls(h, "sessions")[call] if r["sequences"] and set(r["sequences"]) <= set(started_)]
    return sorted(rows, key=lambda r: r["sequences"][0])


def session_names(expected):
    """The directories of the window's sessions, in the order started: `expected` names, None for the decimal
    sequence number of that session; each holds product files of one sequence only, and only RAW products."""
    def fn(h):
        rows = new_sessions(h)
        got = [r["session"] for r in rows]
        want = [name if name is not None else (str(rows[i]["sequences"][0]) if i < len(rows) else None) for i, name in enumerate(expected)]
        mixed = [r["session"] for r in rows if len(r["sequences"]) != 1 or set(r["forms"]) != {"RAW"}]
        every = [r for r in calls(h, "sessions")[-1] if set(r["sequences"]) & set(sequences(h.window))]
        return got == want and not mixed and len(every) == len(rows), f"directories {got}, of several sessions or forms {mixed}"
    return fn


def session_numbers(count=4):
    def fn(h):
        got = [r["sequences"][0] for r in new_sessions(h)]
        journal = [r.get("journal_sequence") for r in new_sessions(h)]
        return len(got) == count and all(b == a + 1 for a, b in zip(got, got[1:])) and journal in (got, [None] * count), \
            f"sequence numbers {got}, in the session journal {journal}"
    return fn


def stop_within(seconds=2.0, nth=0):
    """CaptureStopped `nth` of the window is received within `seconds` of the sending of STOP_CAPTURE `nth`."""
    def fn(h):
        sent, rows = commands(h.window, "STOP_CAPTURE"), h.window.events("cameraCoordinator.CaptureStopped")
        if len(sent) <= nth or len(rows) <= nth:
            return False, f"{len(sent)} STOP_CAPTURE, {len(rows)} CaptureStopped"
        took = rows[nth].recv - unix(sent[nth])
        return 0 <= took <= seconds, f"CaptureStopped {took:.3f} s after the command was sent"
    return fn


# ---------------------------------------------------------------- thumbnails and MOV files

def decoded_rows(h, call=-1, **want):
    rows = h.evidence("decode_jpeg")
    return [r for r in rows if all(r.get(k) == v for k, v in want.items())]


def thumbs_of(session, count, slots):
    """Thumbnail files of a session directory (None: the numbered one of the last sessions row is not needed; the
    newest sequence): one per RAW product of `slots` and the indexes 0 to count / slots - 1, none else."""
    def fn(h):
        rows = [r for r in all_rows(h) if r.get("session") == session]
        thumbs = sorted((r["slot"], r["index"]) for r in rows if r["form"] == "JPEG_THUMB")
        raws = {(r["slot"], r["index"]) for r in rows if r["form"] == "RAW"}
        want = sorted((slot, i) for slot in slots for i in range(count // len(slots)))
        return thumbs == want and set(thumbs) <= raws, f"directory {session}: {len(thumbs)} thumbnails {thumbs[:4]}, {len(raws)} RAW"
    return fn


def thumbs_of_slot(slot, w=None):
    """In the newest session: one thumbnail per RAW product of the slot; no thumbnail of the slot in another session."""
    def fn(h):
        sequence = sequences(win(h, w))[-1]
        rows = [r for r in all_rows(h) if r.get("slot") == slot]
        raws = sorted(r["index"] for r in rows if r["form"] == "RAW" and r["sequence"] == sequence)
        thumbs = sorted(r["index"] for r in rows if r["form"] == "JPEG_THUMB" and r["sequence"] == sequence)
        other = [r["path"] for r in rows if r["form"] == "JPEG_THUMB" and r["sequence"] != sequence]
        return bool(raws) and thumbs == raws and not other, f"sequence {sequence}: {len(thumbs)} thumbnails of {len(raws)} RAW, {len(other)} elsewhere"
    return fn


def tables_of(rows):
    return [tuple(tuple(t) for t in r.get("tables") or ()) for r in rows]


def coarser(low, high):
    """Every quantization entry of `low` (the lower quality) >= that of `high`, and the sum larger."""
    a, b = [x for t in low for x in t], [x for t in high for x in t]
    return bool(a) and len(a) == len(b) and all(x >= y for x, y in zip(a, b)) and sum(a) > sum(b)


def thumb_tables(session, high_slot, low_slot, each=5):
    """The thumbnails of `high_slot` share one set of quantization tables, those of `low_slot` another, coarser."""
    def fn(h):
        rows = decoded_rows(h, where="store", form="JPEG_THUMB", session=session)
        high, low = (tables_of([r for r in rows if r["slot"] == slot]) for slot in (high_slot, low_slot))
        holds = len(high) == len(low) == each and len(set(high)) == 1 and len(set(low)) == 1 and coarser(low[0], high[0])
        return holds, f"{len(high)} and {len(low)} thumbnails, {len(set(high))} and {len(set(low))} table sets, " \
                      f"sums {sum(map(sum, high[0])) if high else None} and {sum(map(sum, low[0])) if low else None}"
    return fn


def thumbs_decode(minimum_db=None, where="store", count=None):
    """Each thumbnail decodes to floor(width / 8) x floor(height / 8) of its RAW product (and, with `minimum_db`, has
    at least that PSNR against the reduced demosaiced RAW). The thumbnails judged are `count`, or with no count every
    thumbnail file of the last products row."""
    def fn(h):
        rows = decoded_rows(h, where=where, form="JPEG_THUMB")
        if where == "ground":
            sent = {(f["slot"], f["sequence"], f["index"]) for _, f in events(h.window, "imageSender.ProductSent")}
            rows = [r for r in rows if (r["slot"], r["sequence"], r["index"]) in sent]
        want = count if count is not None else sum(1 for r in all_rows(h) if r["form"] == "JPEG_THUMB")
        good = [r for r in rows if "error" not in r and r.get("raw_width") and
                (r.get("width"), r.get("height")) == (r["raw_width"] // 8, r["raw_height"] // 8) and
                (minimum_db is None or (r.get("psnr_db") is not None and r["psnr_db"] >= minimum_db))]
        worst = min((r.get("psnr_db") or 0 for r in rows), default=None)
        return want > 0 and len(rows) == want and len(good) == want, f"{len(good)} of {len(rows)} thumbnails as required, {want} expected; lowest PSNR {worst}"
    return fn


def time_of(rows, slot, index):
    """Capture time, whole J2000 seconds, of the RAW product of the newest sequence in the rows of a `products`
    action (0 in a dry run)."""
    sequence = sequence_of(rows)
    found = [r for r in rows if r.get("form") == "RAW" and r["sequence"] == sequence and r["slot"] == slot and r["index"] == index]
    return found[0]["sec"] if found else 0


def video_spans(rows, slot, form):
    """(first second, second after the last, known) of each file of the form and slot in the rows of a `products`
    action. The frames of a MOV file are the RAW products of its sequence, slot and index range; known is false when
    a frame's RAW product is not in the rows or its time tag is not J2000."""
    spans = []
    for video in (r for r in rows if r.get("form") == form and r.get("slot") == slot):
        frames = [r for r in rows if r.get("form") == "RAW" and r.get("slot") == slot and "sequence" in video
                  and r.get("sequence") == video["sequence"] and video["first"] <= r["index"] <= video["last"]]
        times = [r["sec"] for r in frames]
        # the unit compares J2000 seconds; a boot-time tag is not one (ImageCatalog SDD, REQ-ImgCat-023)
        known = len(times) == video["last"] - video["first"] + 1 and all(r.get("time_base") == 3 for r in frames)
        spans.append((min(times), max(times) + 1, known) if times else (0, 0, False))  # the whole second of the last frame
    return spans


def empty_span(rows, slot, form, before, length=50, gap=50):
    """(from, to), whole seconds: the latest span of `length` s that ends at least `gap` s before `before` and holds no
    frame of a file of the form and slot in the rows of a `products` action (`video_spans`)."""
    spans = video_spans(rows, slot, form)
    end = before - gap
    while True:
        hit = [low for low, high, known in spans if low <= end and high >= end - length]
        if not hit:
            return end - length, end
        end = min(hit) - gap


def frames_known(slot, form):
    """Each file of the form and slot in the last `products` row has every RAW product of its frames in the row, with a
    J2000 time tag: the span `empty_span` gives is then known to hold no frame of them."""
    def fn(h):
        listed = calls(h, "products")
        spans = video_spans(listed[-1], slot, form) if listed else []
        unknown = len([s for s in spans if not s[2]])
        return bool(spans) and unknown == 0, f"{len(spans)} {form} files of slot {slot}, {unknown} with a frame's RAW product not in the row or not in J2000 time"
    return fn


def movs(h, where="store", call=-1):
    listed = calls(h, "mov_inspect")
    return [r for r in (listed[call] if listed else []) if r.get("where") == where]


def mov_files(expected):
    """sessions row: the forms MOV and MOV_THUMB of each directory, `expected` {session or None: (MOV, MOV_THUMB)}."""
    def fn(h):
        found = {}
        for name, want in expected.items():
            forms = session_of(h, name)["forms"]
            found[name or "numbered"] = (forms.get("MOV", 0), forms.get("MOV_THUMB", 0))
        return list(found.values()) == [tuple(v) for v in expected.values()], f"MOV and MOV thumbnail files {found}"
    return fn


def mov_parses(samples, where="store", count=None):
    """Each file is a QuickTime file with one video track of codec type jpeg; `samples` {session or None: frames}."""
    def fn(h):
        rows = movs(h, where)
        want = {(numbered(h) if name is None else name): n for name, n in samples.items()}
        bad = [r["path"] for r in rows if "error" in r or "mov" not in str(r.get("format")) or r.get("video_tracks") != 1
               or r.get("tracks") != 1 or r.get("codec_tag") != "jpeg" or r.get("samples") != want.get(r["session"])
               or len(r["frames"]) != r.get("samples")]
        return len(rows) == (count if count is not None else 2 * len(want)) and not bad, \
            f"{len(rows)} files, {[(r['session'], r['form'], r.get('codec_tag'), r.get('samples')) for r in rows]}; not as required {bad[:3]}"
    return fn


def mov_sizes(full=(5320, 4600), thumb=(665, 575)):
    def fn(h):
        rows = movs(h)
        bad = [r["path"] for r in rows for f in r["frames"]
               if (f.get("width"), f.get("height")) != (full if r["form"] == "MOV" else thumb)]
        return bool(rows) and all(r["frames"] for r in rows) and not bad, f"{len(rows)} files, frames of another size in {sorted(set(bad))[:3]}"
    return fn


def mov_tables(form, high, low):
    """Quantization tables the same in all frames of each file of `form`; those of session `low` (None: numbered)
    coarser than those of session `high`."""
    def fn(h):
        per = {}
        for r in movs(h):
            if r["form"] == form:
                per[r["session"]] = set(tables_of(r["frames"]))
        a, b = per.get(numbered(h) if high is None else high), per.get(numbered(h) if low is None else low)
        if not a or not b or len(a) != 1 or len(b) != 1:
            return False, f"table sets per file {dict((k, len(v)) for k, v in per.items())}"
        return coarser(next(iter(b)), next(iter(a))), f"one table set per {form} file; the lower quality coarser: {coarser(next(iter(b)), next(iter(a)))}"
    return fn


def mov_frames_match(minimum_db=25.0):
    def fn(h):
        rows = movs(h)
        frames = [(r["path"], f) for r in rows for f in r["frames"]]
        bad = [(p, f["frame"]) for p, f in frames if "error" in f or f.get("psnr_db") is None or f["psnr_db"] < minimum_db]
        return bool(frames) and not bad, f"{len(frames)} frames, lowest PSNR {min((f.get('psnr_db') or 0 for _, f in frames), default=None)}, not matching {bad[:3]}"
    return fn


def hashes_same(earlier=0, later=-1, forms=("RAW",)):
    """Every file of `forms` of the earlier products row is in the later one with the same size and hash."""
    def fn(h):
        before = {place(r): r for r in all_rows(h, earlier) if r.get("form") in forms}
        after = {place(r): r for r in all_rows(h, later)}
        changed = [p for p, r in before.items() if p not in after or differs(r, after[p])]
        hashed = sum(1 for p, r in before.items() if r.get("sha256") and after.get(p, {}).get("sha256"))
        return bool(before) and hashed > 0 and not changed, f"{len(before)} files, {hashed} hashed, changed or gone {changed[:3]}"
    return fn


def forms_received(expected, w=None):
    """The ground files of the window's sent files are exactly `expected` [(form, slot, first index, count)] of the
    newest session, each byte-identical."""
    def fn(h):
        window = win(h, w)
        sent = [(f["form"], f["slot"], f.get("index", f.get("firstIndex"))) for short in ("imageSender.ProductSent", "imageSender.VideoSent")
                for _, f in events(window, short)]
        want = sorted((form, slot, first + i if form == "JPEG_THUMB" else first) for form, slot, first, count in expected
                      for i in range(count if form == "JPEG_THUMB" else 1))
        ground = {(g.get("form"), g.get("slot"), g.get("index", g.get("first"))): g for g in ground_rows(h)}
        good = [key for key in want if identical(ground.get(key, {}))]
        return sorted(sent) == want and len(good) == len(want), f"sent {len(sent)} of {len(want)} files, {len(good)} received identical"
    return fn


def requests_done(expected, w=None):
    """RequestDone of the window in order: [(sent, selected)], each with failed == 0."""
    def fn(h):
        rows = [(f["sent"], f["selected"], f["failed"]) for _, f in events(win(h, w), "imageSender.RequestDone")]
        return rows == [(s, n, 0) for s, n in expected], f"RequestDone (sent, selected, failed) {rows}"
    return fn


def mov_once(first, last, absent, w=None):
    """The window's ground files are the MOV file of indexes first to last once, identical; the MOV file of the
    indexes `absent` is on no ground row."""
    def fn(h):
        sent = [f for _, f in events(win(h, w), "imageSender.VideoSent")]
        ground = [g for g in ground_rows(h) if g.get("form") == "MOV"]
        mine = [g for g in ground if (g.get("first"), g.get("last")) == (first, last)]
        other = [g["ground"] for g in ground if (g.get("first"), g.get("last")) == tuple(absent)]
        holds = len(sent) == 1 and (sent[0]["firstIndex"], sent[0]["lastIndex"]) == (first, last) and len(mine) == 1 and \
            identical(mine[0]) and not other and not win(h, w).events("imageSender.ProductSent")
        return holds, f"{len(sent)} VideoSent, {len(mine)} ground MOV files of {first} to {last}, {len(other)} of {absent}"
    return fn


def mov_received(frames):
    def fn(h):
        rows = movs(h, "ground")
        forms = sorted(r["form"] for r in rows)
        bad = [r["path"] for r in rows if r.get("codec_tag") != "jpeg" or r.get("samples") != frames or len(r["frames"]) != frames]
        return forms == ["MOV", "MOV_THUMB"] and not bad, f"received {forms}, not {frames} jpeg frames: {bad[:2]}"
    return fn


# ---------------------------------------------------------------- lists, counts, disk usage, delete

def listings(h):
    return rows_of(h, "listing", "listing")


def listing_lines(h, nth):
    rows = listings(h)
    if len(rows) <= nth:
        raise AssertionError(f"{len(rows)} listing rows")
    return rows[nth]["lines"]


PLACED_NAME = {"RAW": "raw", "JPEG": "jpg", "JPEG_THUMB": "thm"}  # ImageCatalog SDD 4.3


def relative(h, row):
    """Path of a stored file relative to the store, as a listing names it: <session>/<file name>."""
    if row.get("placed") is False:  # still in the staging directory: listed under the name it will be placed at
        return f'{row["session"]}/{PLACED_NAME[row["form"]]}_{row["slot"]}_{row["index"]}.fdp'
    return row["session"] + "/" + row["path"].rsplit("/", 1)[1]


def listed_name(h, rows, name):
    """The name `relative` gives a file for the name a listing gives it. A product is selectable before it is moved
    and is then read at its staging path (ImageCatalog SDD, placement), so a listing made before the move names
    `_stage/<boot>/<writer's file name>`; one made after it names the placed file."""
    if name.startswith("_stage/"):
        for r in rows:
            if r.get("placed") is False and r["path"].endswith("/" + name):
                return relative(h, r)
    return name


def session_files(h, session, call=-1):
    name = numbered(h) if session is None else session
    return [r for r in all_rows(h, call) if r.get("session") == name]


def listing_names(nth, session, slot, first, last, form="RAW", call=-1):
    """Listing `nth`: after its first line, the names of the `form` files of the slot and indexes, and nothing else."""
    def fn(h):
        lines = listing_lines(h, nth)
        rows = session_files(h, session, call)
        want = sorted(relative(h, r) for r in rows
                      if r["form"] == form and r["slot"] == slot and first <= r["index"] <= last)
        got = sorted(listed_name(h, rows, line) for line in lines[1:])
        return bool(want) and len(want) == last - first + 1 and got == want and lines[0].startswith("session,"), \
            f"{len(lines) - 1} file lines for {len(want)} files; {lines[1:3]}"
    return fn


def listing_detail(nth, session, call=-1):
    """Listing `nth`: one line per product file of the directory, with the file's size, slot, index, form and capture
    time (Table 2 of the CatalogLister SDD: path, size, slot, index, form, capture time)."""
    def fn(h):
        lines = listing_lines(h, nth)[1:]
        rows = session_files(h, session, call)
        files = {relative(h, r): r for r in rows}
        bad, names = [], []
        for line in lines:
            part = line.split(",")
            names.append(listed_name(h, rows, part[0]))
            row = files.get(names[-1])
            if row is None or len(part) < 6:
                bad.append(line)
                continue
            try:
                same_ = (int(part[1]), int(part[2]), int(part[3]), part[4]) == (row["size"], row["slot"], row["index"], row["form"]) \
                    and abs(float(part[5]) - capture_time(row)) < 0.001
            except ValueError:
                same_ = False
            if not same_:
                bad.append(line)
        return bool(files) and sorted(names) == sorted(files) and not bad, \
            f"{len(lines)} lines for {len(files)} files, not equal to the file {bad[:2]}"
    return fn


def listing_one_per_file(session, nth=-1, call=-1):
    def fn(h):
        lines = listing_lines(h, nth)[1:]
        rows = session_files(h, session, call)
        want = sorted(relative(h, r) for r in rows)
        return bool(want) and sorted(listed_name(h, rows, line.split(",")[0]) for line in lines) == want, \
            f"{len(lines)} lines for {len(want)} files left"
    return fn


def listing_events(count=4):
    """Each ListingWritten of the window gives the lines of the listing row taken after it (the file lines of a file
    listing, the session lines of a session listing: CatalogLister REQ-CatList-013)."""
    def fn(h):
        found = [f["lines"] for _, f in events(h.window, "imageCatalog.ListingWritten")]
        rows = listings(h)
        lines = [len(r["lines"]) - (0 if r["name"] == "sessions.txt" else 1) for r in rows]
        return len(found) == count and found == lines, f"events {found}, listing files {lines}"
    return fn


def file_count(nth, session, slot=None, form=None, call=-1, minimum=None, forms=("RAW", "JPEG", "JPEG_THUMB", "MOV", "MOV_THUMB")):
    """Event FileCount `nth`: sequence of the directory, and count and bytes of its files (of `slot` and `form`); with
    `minimum`, count >= minimum instead (a count taken while the session is written)."""
    def fn(h):
        rows = [f for _, f in events(h.window, "imageCatalog.FileCount")]
        if len(rows) <= nth:
            return False, f"{len(rows)} FileCount"
        row = session_of(h, session)
        files = [r for r in session_files(h, session, call) if r["form"] in forms and (slot is None or r.get("slot") == slot)
                 and (form is None or r["form"] == form)]
        sequence = row["sequences"][0] if row["sequences"] else None
        got = rows[nth]
        if minimum is not None:
            holds = got["count"] >= minimum
        else:
            holds = bool(files) and (got["count"], got["bytes"]) == (len(files), sum(r["size"] for r in files))
        return holds and got["sequence"] == sequence, f"FileCount {got}; directory {row['session']} sequence {sequence}: {len(files)} files, {sum(r['size'] for r in files)} bytes"
    return fn


def listed_time(text):
    """A time of a listing: seconds in the J2000 time base as a number; a time of the boot time base (a session of
    before the time sync, REQ-LDC-049), which the listing writes with the prefix `b`, as ("boot", seconds)."""
    return ("boot", float(text[1:])) if text.startswith("b") else float(text)


def session_lines(h, nth):
    """Lines of a session listing as {identifier: (sequence, files, bytes, start, end)}."""
    out = {}
    for line in listing_lines(h, nth):
        part = line.split(",")
        if len(part) == 6:
            out[part[1]] = (int(part[0]), int(part[2]), int(part[3]), listed_time(part[4]), listed_time(part[5]))
    return out


def listing_sessions(nth):
    """Listing `nth`: one line per session directory with its sequence number, identifier, file count and bytes."""
    def fn(h):
        lines = session_lines(h, nth)
        rows = calls(h, "sessions")[-1]
        bad = [r["session"] for r in rows if r["session"] not in lines or
               lines[r["session"]][:3] != (r["sequences"][0] if r["sequences"] else None, r["files"], r["bytes"])]
        return bool(rows) and len(lines) == len(rows) == len(listing_lines(h, nth)) and not bad, \
            f"{len(lines)} session lines for {len(rows)} directories, not equal {bad[:3]}"
    return fn


def listing_times(nth, named, tolerance=1.0):
    """Start and end time of session `named` and of the last session are J2000 times within `tolerance` of the send
    times of their capture start and stop commands (command_times row: start and stop in order, two sessions)."""
    def fn(h):
        lines = session_lines(h, nth)
        times = [r for r in h.evidence("command_times") if "command" in r][-4:]  # the log holds the whole run
        order = [r["command"].startswith("START_CAPTURE") for r in times]
        if order != [True, False, True, False] or named not in lines:
            return False, f"{len(times)} command times, {named} listed: {named in lines}"
        last = lines[numbered(h)]
        if any(isinstance(x, tuple) for x in lines[named][3:] + last[3:]):
            return False, f"times not in the J2000 time base: {lines[named][3:]} {last[3:]}"
        pairs = [(lines[named][3], times[0]["j2000"]), (lines[named][4], times[1]["j2000"]),
                 (last[3], times[2]["j2000"]), (last[4], times[3]["j2000"])]
        off = [round(a - b, 3) for a, b in pairs]
        return all(abs(d) <= tolerance for d in off), f"listed - commanded {off} s"
    return fn


def listing_first_lines(file_listings, session_listing, sessions_):
    """The first line of each file listing gives the times of its session, equal to that session's line."""
    def fn(h):
        lines = session_lines(h, session_listing)
        bad = []
        for nth, name in zip(file_listings, sessions_):
            name = numbered(h) if name is None else name
            part = listing_lines(h, nth)[0].split(",")
            want = lines.get(name)
            if want is None or len(part) != 5 or part[0] != "session" or part[2] != name or int(part[1]) != want[0] or \
                    (listed_time(part[3]), listed_time(part[4])) != want[3:]:
                bad.append(",".join(part))
        return not bad, f"{len(file_listings)} first lines, not equal to the session line {bad[:2]}"
    return fn


def session_count(call=-1):
    def fn(h):
        rows = [f for _, f in events(h.window, "imageCatalog.SessionCount")]
        found = calls(h, "sessions")[call]
        highest = max((r["sequences"][0] for r in found if r["sequences"]), default=None)
        return len(rows) >= 1 and (rows[-1]["sessions"], rows[-1]["highest"]) == (len(found), highest), \
            f"SessionCount {rows[-1:]}, {len(found)} directories, highest sequence {highest}"
    return fn


def session_number(call=-1):
    def fn(h):
        rows = [f for _, f in events(h.window, "imageCatalog.SessionCount")]
        found = calls(h, "sessions")[call]
        return len(rows) >= 1 and rows[-1]["sessions"] == len(found), f"SessionCount {rows[-1:]}, {len(found)} directories"
    return fn


def disk_usage(margin=64 * 1024 * 1024):
    """DiskUsage: size of the file system as statvfs gives it, used and free within `margin` of the disk_free row,
    stored bytes the sum of the product file sizes of the last products row."""
    def fn(h):
        rows = [f for _, f in events(h.window, "imageCatalog.DiskUsage")]
        free = h.evidence("disk_free")
        if len(rows) != 1 or not free:
            return False, f"{len(rows)} DiskUsage, {len(free)} disk_free rows"
        got, row = rows[0], free[-1]
        root = [r["root"] + "/" for r in rows_of(h, "products", "summary") if r.get("root")]
        if not root:
            return False, "no store directory in the products row"
        # the products row also lists the other store directory (L2-14), which is not this file system's store
        stored = sum(r["size"] for r in all_rows(h)
                     if r.get("session") and r["form"] != "PARTIAL" and r["path"].startswith(root[-1]))
        holds = got["size"] == row.get("size_bytes") and abs(got["free"] - row["free_bytes"]) <= margin and \
            abs(got["used"] - (row["size_bytes"] - row["free_bytes"])) <= margin and got["stored"] == stored
        return holds, f"DiskUsage {got}; statvfs size {row.get('size_bytes')}, free {row['free_bytes']}; files {stored} bytes"
    return fn


def deleted(nth, count):
    def fn(h):
        rows = [f for _, f in events(h.window, "imageCatalog.FilesDeleted")]
        return len(rows) > nth and rows[nth]["deleted"] == count, f"FilesDeleted {rows[nth] if len(rows) > nth else len(rows)}"
    return fn


def gone(call, absent, earlier=None):
    """In products row `call`: the files `absent` [(session or None, form, slot, index)] of the row before it are not
    there, and every other file of the row before (`earlier`, default call - 1) is, with the same size and hash."""
    def fn(h):
        before, after = all_rows(h, call - 1 if earlier is None else earlier), {place(r): r for r in all_rows(h, call)}
        keys = {((numbered_in(before) if s is None else s), form, slot, index) for s, form, slot, index in absent}
        wanted = [r for r in before if (r.get("session"), r["form"], r.get("slot"), r.get("index")) in keys]
        left = [place(r) for r in wanted if place(r) in after]
        rest = [r for r in before if r not in wanted]
        changed = [place(r) for r in rest if place(r) not in after or differs(r, after[place(r)])]
        return len(wanted) == len(keys) and not left and bool(rest) and not changed, \
            f"{len(wanted)} of {len(keys)} files were there, {len(left)} still there; of {len(rest)} others {len(changed)} changed or gone {changed[:2]}"
    return fn


def kept(call, session, form, slot, index):
    def fn(h):
        rows = [r for r in all_rows(h, call) if (r.get("session"), r["form"], r.get("slot"), r.get("index")) == (session, form, slot, index)]
        before = [r for r in all_rows(h, call - 1) if rows and r["path"] == rows[0]["path"]]
        holds = len(rows) == 1 and len(before) == 1 and rows[0].get("sha256") is not None and rows[0]["sha256"] == before[0].get("sha256")
        return holds, f"{len(rows)} such file, hash {rows[0].get('sha256') if rows else None}, before {before[0].get('sha256') if before else None}"
    return fn


def session_gone(call, kept_session):
    """In products row `call` no file of the newest session of the row before is left and its directory is not in
    the last sessions row; directory `kept_session` is as in the row before."""
    def fn(h):
        before, after = all_rows(h, call - 1), all_rows(h, call)
        name = numbered_in(before)
        left = [r["path"] for r in after if r.get("session") == name]
        listed = [r["session"] for r in calls(h, "sessions")[-1]]
        a = sorted((r["path"], r["size"]) for r in before if r.get("session") == kept_session)
        b = sorted((r["path"], r["size"]) for r in after if r.get("session") == kept_session)
        return any(r.get("session") == name for r in before) and not left and name not in listed and bool(a) and a == b, \
            f"directory {name}: {len(left)} files left, listed {name in listed}; {kept_session}: {len(a)} files, same {a == b}"
    return fn


def not_listed(nth=-1):
    """The session listing does not hold the newest numbered session of the first products row."""
    def fn(h):
        name = numbered_in(all_rows(h, 0))
        lines = session_lines(h, nth)
        return bool(lines) and name not in lines, f"{len(lines)} session lines, {name} listed: {name in lines}"
    return fn


def usage_balance(before_call, after_call=-1):
    """Stored bytes of DiskUsage 2 == those of DiskUsage 1 + the MOV file - the files deleted (products rows)."""
    def fn(h):
        rows = [f["stored"] for _, f in events(h.window, "imageCatalog.DiskUsage")]
        if len(rows) != 2:
            return False, f"{len(rows)} DiskUsage"
        a, b = {place(r): r["size"] for r in all_rows(h, before_call)}, {place(r): r["size"] for r in all_rows(h, after_call)}
        mov = sum(size for path, size in b.items() if path not in a)
        removed = sum(size for path, size in a.items() if path not in b)
        return mov > 0 and removed > 0 and rows[1] == rows[0] + mov - removed, f"stored {rows[0]} then {rows[1]}; new {mov}, deleted {removed} bytes"
    return fn


# ---------------------------------------------------------------- transmit queue

def sent_order(expected, w=None):
    """ProductSent of the window in order: [(slot, index)]."""
    def fn(h):
        rows = [(f["slot"], f["index"]) for _, f in events(win(h, w), "imageSender.ProductSent")]
        return rows == list(expected), f"ProductSent (slot, index) {rows}"
    return fn


def ground_order(expected):
    """The ground files of the window's sent products, by the time the ground service finished each: [(slot, index)]."""
    def fn(h):
        keys = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in events(h.window, "imageSender.ProductSent")}
        rows = sorted((g for g in ground_rows(h) if (g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")) in keys),
                      key=lambda g: g["ground_mtime"])
        got = [(g["slot"], g["index"]) for g in rows]
        return got == list(expected), f"ground receive order {got}"
    return fn


def all_done(count, w=None):
    def fn(h):
        rows = [f for _, f in events(win(h, w), "imageSender.RequestDone")]
        bad = [f for f in rows if f["failed"] != 0]
        return len(rows) == count and not bad, f"{len(rows)} RequestDone, {len(bad)} with failures"
    return fn


def done_order(expected):
    """RequestDone in the order of the requests as numbered by the commands of the window (1 the first): the numbers
    the events carry, less the smallest + 1."""
    def fn(h):
        rows = [f["requ" "est"] for _, f in events(h.window, "imageSender.RequestDone")]
        got = [r - min(rows) + 1 for r in rows] if rows else []
        return got == list(expected), f"RequestDone of requests {got}"
    return fn


def queue_depth(largest):
    def fn(h):
        rows = [number(r) for r in h.window.channel("imageSender.QueuedRequests")]
        return bool(rows) and rows[-1] == 0 and max(rows) == largest, f"QueuedRequests last {rows[-1] if rows else None}, largest {max(rows) if rows else None}"
    return fn


def ground_products_identical(expected, w=None):
    """The window's sent products are `expected` [(slot, index)] of the newest sequence, each received identical."""
    def fn(h):
        sent = sorted((f["slot"], f["index"]) for _, f in events(win(h, w), "imageSender.ProductSent"))
        keys = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in events(win(h, w), "imageSender.ProductSent")}
        good = [g for g in ground_rows(h) if (g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")) in keys and identical(g)]
        return sent == sorted(expected) and len(good) == len(keys) == len(expected), f"sent {sent}; {len(good)} received identical"
    return fn


# ---------------------------------------------------------------- start failures and a stalled store

def held(low, high):
    """Requirement, row of the catalog hold (printed by open_files or the next restart): held `low` to `high` s."""
    def fn(h):
        rows = [r for name in ("restart", "open_files", "products") for r in rows_of(h, name, "slow_catalog")]
        if not rows:
            return False, "no row of the catalog hold"
        return low <= rows[-1]["held_s"] <= high, f"catalog load held {rows[-1]['held_s']:.2f} s"
    return fn


def start_failed(cause, low=None, high=None, action="restart_slow_catalog"):
    def fn(h):
        rows = events(h.window, "systemManager.StartFailed")
        if len(rows) != 1 or rows[0][1]["cause"] != cause:
            return False, f"StartFailed {[f for _, f in rows]}"
        if low is None:
            return True, f"StartFailed {cause}"
        took = rows[0][0].recv - start_row(h, action)["start_unix"]
        return low <= took <= high, f"StartFailed {cause} {took:.2f} s after the process start"
    return fn


def start_to_safe(h):
    a, b = mode_rows(h.window, "START", "SAFE"), mode_rows(h.window, "START", "COMMAND")
    return len(a) == 1 and not b, f"{len(a)} events START to SAFE, {len(b)} START to COMMAND"


def before_event(mnemonic, channel, value, short):
    """The nth command completed and the channel had the value in a sample, both before the first event `short`."""
    def fn(h):
        edge = h.window.events(short)
        done = answers(h.window, mnemonic)
        if not edge or not done:
            return False, f"{len(edge)} {short}, {len(done)} {mnemonic} completed"
        rows = [r for r in h.window.channel(channel) if r.fsw <= edge[0].fsw and same(r, value)]
        return done[0].idx < edge[0].idx and bool(rows), f"{mnemonic} completed before {short}; {len(rows)} samples of {channel} with the value"
    return fn


def mode_at_response(mnemonic, value="SAFE", rejected_=None):
    """`mnemonic` completed; the last Mode sample at or before its answer is `value`; `rejected_` was answered with
    an error."""
    def fn(h):
        done = answers(h.window, mnemonic)
        errors = answers(h.window, rejected_, "cmdDisp.OpCodeError") if rejected_ else [None]
        if not done or len(errors) != 1:
            return False, f"{len(done)} {mnemonic} completed, {len(errors)} {rejected_} errors"
        rows = [r for r in h.window.channel("systemManager.Mode") if r.fsw <= done[0].fsw]
        return bool(rows) and same(rows[-1], value), f"Mode at the answer {rows[-1].value if rows else None}"
    return fn


def command_after_release(w=None):
    """One event SAFE to COMMAND, received after the bench released the catalog load; one StoreOpened in the boot."""
    def fn(h):
        rows = mode_rows(win(h, w), "SAFE", "COMMAND")
        hold = [r for name in ("restart", "open_files", "products") for r in rows_of(h, name, "slow_catalog")]
        opened = win(h, w).events("imageCatalog.StoreOpened")
        if len(rows) != 1 or not hold:
            return False, f"{len(rows)} events SAFE to COMMAND, {len(hold)} rows of the hold"
        return rows[0].recv > hold[-1]["released"] and len(opened) == 1, \
            f"COMMAND {rows[0].recv - hold[-1]['released']:.2f} s after the release, {len(opened)} StoreOpened"
    return fn


def stores_slot(slot, w=None, call=-1, minimum=1):
    def fn(h):
        sequence = sequences(win(h, w))[-1]
        per = of_sequence(products(h, call), sequence)
        return sorted(per) == [slot] and len(per[slot]) >= minimum, f"sequence {sequence}: products per slot {dict((s, len(v)) for s, v in per.items())}"
    return fn


def load_failed_between(h):
    """Both COMMAND commands completed; one LoadFailed, after the first and before the second; no mode event between
    it and the second."""
    done = answers(h.window, "COMMAND")
    sent = answers(h.window, "COMMAND", "cmdDisp.OpCodeDispatched")
    failed = h.window.events("systemManager.LoadFailed")
    if len(done) != 2 or len(sent) != 2 or len(failed) != 1:
        return False, f"{len(done)} COMMAND completed, {len(failed)} LoadFailed"
    between = [e for e in h.window.events(MODE_CHANGED) if failed[0].idx < e.idx < sent[1].idx]
    return sent[0].idx < failed[0].idx < sent[1].idx and not between, f"LoadFailed between the commands, {len(between)} mode events after it"


def command_after_second(h):
    rows, sent = mode_rows(h.window, "SAFE", "COMMAND"), answers(h.window, "COMMAND", "cmdDisp.OpCodeDispatched")
    restarts = len(rows_of(h, "restart_bad_catalog", "restart"))
    boots = len(h.window.events("timeSync.BootTimeSet"))
    return len(rows) == 1 and len(sent) == 2 and rows[0].idx > sent[1].idx and restarts == 1 and boots == 1, \
        f"{len(rows)} events SAFE to COMMAND, {restarts} restart rows, {boots} boots"


def safe_at_brackets(h):
    """Mode SAFE in every sample up to the dispatch of the second COMMAND command (the channel is sent on change, so the last sample is SAFE), and no
    RestoreComplete before it."""
    sent = answers(h.window, "COMMAND", "cmdDisp.OpCodeDispatched")
    if len(sent) != 2:
        return False, f"{len(sent)} COMMAND dispatched"
    rows = [r for r in h.window.channel("systemManager.Mode") if boot_of(r) == boot_of(sent[1]) and r.fsw < sent[1].fsw]
    other = [str(r.value) for r in rows if not same(r, "SAFE") and not same(r, "START")]
    early = [e for e in h.window.events("catalogRestorer.RestoreComplete") if e.idx < sent[1].idx]
    # The channel is sent on change (SystemManager.fpp): the last sample holds until the next one
    return bool(rows) and same(rows[-1], "SAFE") and not other and not early, f"{len(rows)} Mode samples, others {other[:3]}, {len(early)} RestoreComplete before the command"


def loads(failed=2, complete=1):
    def fn(h):
        a, b = len(h.window.events("catalogRestorer.RestoreFailed")), len(h.window.events("catalogRestorer.RestoreComplete"))
        return (a, b) == (failed, complete), f"{a} RestoreFailed, {b} RestoreComplete"
    return fn


def stall_row(h):
    rows = [r for name in ("store_stall_15", "store_stall_30", "open_files", "products") for r in rows_of(h, name, "store_stall")]
    if not rows:
        raise AssertionError("no row of the store hold")
    return rows[-1]


def stall_lasted(seconds):
    def fn(h):
        row = stall_row(h)
        return row["freeze_exit"] == 0 and row["thaw_exit"] == 0 and row["held_s"] >= seconds, f"hold {row['held_s']:.2f} s, exits {row['freeze_exit']}, {row['thaw_exit']}"
    return fn


def stall_still(h):
    row = stall_row(h)
    return row["freeze_exit"] == 0 and not row.get("grew") and not row.get("new_files"), f"files that grew {row.get('grew', [])[:2]}, new {row.get('new_files', [])[:2]}"


def stall_spans_safe(h):
    """The hold began before the SAFE command was sent and ended after the event of SAFE was received."""
    row, sent, entered = stall_row(h), commands(h.window, "SAFE"), mode_rows(h.window, "SAFING", "SAFE")
    if not sent or not entered:
        return False, f"{len(sent)} SAFE commands, {len(entered)} events of SAFE"
    return row["freeze_exit"] == 0 and row["begin"] < unix(sent[0]) and row["end"] > entered[0].recv, \
        f"hold began {unix(sent[0]) - row['begin']:.2f} s before SAFE was sent, ended {row['end'] - entered[0].recv:.2f} s after the event"


def not_safe_names(component="IMAGE_CATALOG"):
    def fn(h):
        rows = [f["component"] for _, f in events(h.window, "systemManager.NotSafe")]
        return component in rows, f"NotSafe {rows}"
    return fn


def rise(channel, w=None):
    rows = w.channel(channel)
    if len(rows) < 2:
        raise AssertionError(f"{len(rows)} samples of {channel}")
    if channel.endswith("LostCount"):
        return [b - a for a, b in zip(counts(rows[0]), counts(rows[-1]))]
    return number(rows[-1]) - number(rows[0])


def dropped(minimum=1):
    def fn(h):
        got = rise("productRouter.ProductsDropped", h.window)
        return got >= minimum, f"ProductsDropped rose by {got}"
    return fn


def lost_bounds(margin=20):
    def fn(h):
        drop, lost = rise("productRouter.ProductsDropped", h.window), sum(rise("imageCatalog.LostCount", h.window))
        return drop <= lost <= drop + margin, f"LostCount rose by {lost}, ProductsDropped by {drop}"
    return fn


def complete_files(call=0):
    """Every product file of the window's first sequence in the products row is whole: none is a partial file, and
    the hashes the file holds match its bytes (bench row `hash_ok`)."""
    def fn(h):
        sequence = sequences(h.window)[0]
        rows = [r for r in all_rows(h, call) if r.get("sequence") == sequence and r["form"] not in ("MOV", "MOV_THUMB")]
        partial = [r["path"] for r in all_rows(h, call) if r["form"] == "PARTIAL"]
        bad = [r["path"] for r in rows if r.get("hash_ok") is not True]
        return bool(rows) and not partial and not bad, f"{len(rows)} product files, {len(bad)} with a hash that does not match {bad[:2]}, {len(partial)} partial {partial[:2]}"
    return fn


def buffers_back(h):
    rows = h.window.channel("dpBufferManager.CurrBuffs")
    return bool(rows) and number(rows[-1]) == 0, f"CurrBuffs {rows[-1].value if rows else None}"


def stores_after_hold(seconds=5.0):
    def fn(h):
        end = stall_row(h)["end"] - J2000_UNIX
        per = of_sequence(products(h), sequences(h.window)[-1])
        base = h.window.events("cameraCoordinator.CaptureStarted")[0]
        offset = base.recv - J2000_UNIX - base.fsw if (base.base or 1) != 3 else 0.0  # boot time tags: by the receive time of the start
        late = {slot: sum(1 for r in rows if capture_time(r) + offset > end + seconds) for slot, rows in per.items()}
        return len(per) == SLOTS and all(late.values()), f"products later than the hold + {seconds} s per slot {late}"
    return fn


def accounted(h):
    """Per slot: products stored + rise of LostCount + rise of ImagesDropped == image indexes used (highest + 1)."""
    per = of_sequence(products(h), sequences(h.window)[-1])
    lost = rise("imageCatalog.LostCount", h.window)
    bad = {}
    for slot in range(SLOTS):
        rows = per.get(slot, [])
        used = max((r["index"] for r in rows), default=-1) + 1
        total = len(rows) + lost[slot] + rise(f"camera{slot}.ImagesDropped", h.window)
        if not rows or total != used:
            bad[slot] = (len(rows), lost[slot], used)
    return not bad, f"slots that do not add up (stored, lost, indexes used) {bad}"


def opcode_errors(count):
    """OpCodeError events in the test's windows: the commands the plan sends to be rejected, and no other."""
    def fn(h):
        found = [e.line for w in h.windows.values() for e in w.events("cmdDisp.OpCodeError")]
        return len(found) == count, f"{len(found)} OpCodeError in the test's windows {found[:5]}"
    return fn


def capture_after_command(w="R", later="W2"):
    """The capture started at boot is later than the event START to COMMAND of the boot, and no product of its
    sequence has a capture time earlier than that event's time tag."""
    def fn(h):
        entered = mode_rows(h.windows[w], "START", "COMMAND")
        rows = [(row, f) for name in (w, later) for row, f in events(h.windows[name], "cameraCoordinator.CaptureStarted")]
        if len(entered) != 1 or len(rows) != 1:
            return False, f"{len(entered)} events START to COMMAND, {len(rows)} CaptureStarted"
        found = [r for r in products(h) if r["sequence"] == rows[0][1]["sequence"]]
        early = [r["path"] for r in found if capture_time(r) < entered[0].fsw]
        return rows[0][0].recv >= entered[0].recv and rows[0][0].fsw >= entered[0].fsw and bool(found) and not early, \
            f"CaptureStarted {rows[0][0].fsw - entered[0].fsw:.3f} s after COMMAND; {len(found)} products, {len(early)} earlier"
    return fn


def no_start_after_command(earlier=-2, later=-1):
    """No CaptureStarted after the event SAFE to COMMAND of the window, and the two products rows are the same."""
    def fn(h):
        entered = mode_rows(h.window, "SAFE", "COMMAND")
        if len(entered) != 1:
            return False, f"{len(entered)} events SAFE to COMMAND"
        late = [e for e in h.window.events("cameraCoordinator.CaptureStarted") if e.idx > entered[0].idx]
        same_, note = rows_same(earlier, later)(h)
        return not late and same_, f"{len(late)} CaptureStarted after COMMAND; {note}"
    return fn


def both(*parts):
    """A check of several rules: holds when each holds; the detail is all of them."""
    def fn(h):
        results = [part(h) for part in parts]
        return all(r[0] for r in results), "; ".join(str(r[1]) for r in results)
    return fn


def numbered_in(rows):
    """Identifier of the newest session directory of a products row whose name is a decimal number."""
    found = {r["session"] for r in rows if str(r.get("session")).isdigit()}
    if not found:
        raise AssertionError("no numbered session directory")
    return max(found, key=int)


def last_before_command(channel, value, mnemonic, nth=-1):
    """The last sample of the channel before the dispatch of the nth `mnemonic` of the window has the value."""
    def fn(h):
        found = answers(h.window, mnemonic, "cmdDisp.OpCodeDispatched")
        if not found:
            return False, f"no dispatch of {mnemonic}"
        rows = [r for r in h.window.channel(channel) if r.fsw < dispatch_time(h.window, mnemonic, nth).fsw]
        return bool(rows) and same(rows[-1], value), f"{channel} before {mnemonic}: {rows[-1].value if rows else None}"
    return fn


def ground_selection(minimum=1):
    """The products the window sent are those its transmit commands select of the newest sequence (by index: slot
    mask and index range; by time: slot mask and capture time range, inclusive), each received byte-identical."""
    def fn(h):
        stored = of_sequence(products(h), sequences(h.window)[-1])
        want = set()
        for c in sorted(h.window.cmds, key=lambda c: c.idx):
            given = arguments(c) if c.name.endswith((".SEND_BY_INDEX", ".SEND_BY_TIME")) else None
            if given is None:
                continue
            for slot, rows in stored.items():
                if int(given[1]) >> slot & 1:
                    if c.name.endswith(".SEND_BY_INDEX"):
                        want |= {(slot, r["index"]) for r in rows if int(given[3]) <= r["index"] <= int(given[4])}
                    else:
                        want |= {(slot, r["index"]) for r in rows if int(given[2]) <= capture_time(r) <= int(given[3])}
        sent = events(h.window, "imageSender.ProductSent")
        got = sorted((f["slot"], f["index"]) for _, f in sent)
        keys = {(f["form"], f["slot"], f["sequence"], f["index"]) for _, f in sent}
        good = [g for g in ground_rows(h) if (g.get("form"), g.get("slot"), g.get("sequence"), g.get("index")) in keys and identical(g)]
        return len(want) >= minimum and got == sorted(want) and len(good) == len(want), \
            f"selected {len(want)}, sent {len(got)}, received identical {len(good)}"
    return fn


def two_sessions(first, second, call=-1):
    """sessions row: both directories, the second with the higher sequence number."""
    def fn(h):
        rows = {r["session"]: r for r in calls(h, "sessions")[call]}
        if first not in rows or second not in rows or not rows[first]["sequences"] or not rows[second]["sequences"]:
            return False, f"directories {sorted(rows)}"
        a, b = rows[first]["sequences"], rows[second]["sequences"]
        return len(a) == len(b) == 1 and b[0] > a[0], f"{first} sequence {a}, {second} sequence {b}"
    return fn


def session_deleted(name, other, before=-2, after=-1):
    """Between two sessions rows directory `name` went and directory `other` stayed as it was; the last products row
    holds no file of `name`."""
    def fn(h):
        a = {r["session"]: r for r in calls(h, "sessions")[before]}
        b = {r["session"]: r for r in calls(h, "sessions")[after]}
        left = [r["path"] for r in all_rows(h) if r.get("session") == name]
        return name in a and name not in b and not left and other in a and a[other]["files"] > 0 and b.get(other) == a[other], \
            f"{name} before {name in a}, after {name in b}, {len(left)} files left; {other} unchanged {b.get(other) == a.get(other)}"
    return fn


def differs(a, b):
    """Two rows of one file: another size, or another hash where the bench hashed both."""
    return a["size"] != b["size"] or (a.get("sha256") and b.get("sha256") and a["sha256"] != b["sha256"])
