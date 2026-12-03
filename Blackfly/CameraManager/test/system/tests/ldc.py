"""Shared pieces of the LDC system tests: pacing helpers for the stimulus and the functions behind the named checks.

A check function takes the judge's context `h` (`h.window`, `h.windows[name]`, `h.evidence(action)`) and returns
`(holds, seen)`. Nothing here reads the run directory or the draw.
"""
import datetime
import re

J2000_UNIX = 946728000
RAW_BYTES = 24472147          # a 5320 x 4600 BayerRG8 product file
PFNC_BAYER_RG8 = 0x01080009
MEMORY_LIMIT = 4000000000
LIBRARIES = ("libusb-1.0", "libstdc++", "libgcc_s", "libm", "libc")
STATES = ("DISABLED", "IDLE", "STARTING", "CAPTURING", "STOPPING", "FAULTED")

RX = {
    "cameraCoordinator.CaptureStarted": r"Capture sequence (?P<sequence>\d+) started on slots 0x(?P<mask>[0-9a-fA-F]+) by (?P<source>\w+)",
    "cameraCoordinator.CaptureStopped": r"Capture sequence (?P<sequence>\d+) stopped: (?P<reason>\w+)",
    "cameraCoordinator.SlotFaulted": r"Slot (?P<slot>\d+) faulted \(sequence (?P<sequence>\d+)\)",
    "imageSender.RequestDone": r"sent (?P<sent>\d+) failed (?P<failed>\d+) of (?P<selected>\d+) selected: (?P<reason>\w+)",
    "imageSender.ProductSent": r"Sent (?P<form>\w+) slot (?P<slot>\d+) sequence (?P<sequence>\d+) index (?P<index>\d+): synced (?P<synced>\w+) J2000 (?P<sec>\d+) s (?P<usec>\d+) us",
    "jpegGenerator.GenerationDone": r"selected (?P<selected>\d+) generated (?P<generated>\d+) existing (?P<existing>\d+) failed (?P<failed>\d+) reason (?P<reason>\w+)",
    "imageCatalog.ProductDeleted": r"Deleted slot (?P<slot>\d+) sequence (?P<sequence>\d+) image (?P<index>\d+) \(JPEG (?P<jpeg>\w+)\)",
    "imageCatalog.StoreOpened": r"Store opened: boot (?P<boot>\d+), next sequence (?P<next>\d+), (?P<products>\d+) products, (?P<removed>\d+) files removed",
    "imageCatalog.ProductLost": r"Slot (?P<slot>\d+) sequence (?P<sequence>\d+) image (?P<index>\d+) lost",
    "timeSync.SyncAccepted": r"J2000 (?P<sec>\d+) s (?P<usec>\d+) us, boot offset (?P<off_sec>\d+) s (?P<off_usec>\d+) us",
}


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

def events(w, short, **want):
    """Events of the window with their text fields; `want` filters on fields (numbers as int)."""
    out = []
    for row in w.events(short):
        match = re.search(RX[short], row.text) if short in RX else None
        fields = {k: (int(v) if v.isdigit() else v) for k, v in match.groupdict().items()} if match else {}
        if short == "cameraCoordinator.CaptureStarted" and match:
            fields["mask"] = int(match.group("mask"), 16)
        if all(fields.get(k) == v for k, v in want.items()):
            out.append((row, fields))
    return out


def calls(h, action):
    """Evidence rows of each call of an action that starts with a summary row."""
    out = []
    for row in h.evidence(action):
        if row.get("kind") == "summary":
            out.append([])
        elif out:
            out[-1].append(row)
    return out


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
    """Ten per-slot counts of an array channel."""
    return [int(x) for x in re.findall(r"(?<![\w.])\d+(?![\w.])", str(row.raw))][-10:]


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
        want = [("CAPTURING" if slot in capturing else others) for slot in range(10)]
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
        summary = [r for r in h.evidence("products") if r.get("kind") == "summary"][call]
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
        before = {r["path"]: r.get("sha256") for r in listed[earlier] if r.get("form") == "RAW" and r["sequence"] in mine}
        after = {r["path"]: r.get("sha256") for r in listed[later]}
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


def deleted_in_order(h):
    """One order over all slots: (sequence, index, slot) never decreases."""
    keys = [(f["sequence"], f["index"], f["slot"]) for _, f in events(h.window, "imageCatalog.ProductDeleted")]
    back = [(a, b) for a, b in zip(keys, keys[1:]) if b < a]
    return not back, f"{len(keys)} ProductDeleted events, {len(back)} out of order {back[:3]}"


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


def killed_others_same(h):
    opened = set(kill_row(h)["open_for_write"])
    present = [r for r in h.evidence("kill") if r.get("kind") == "present" and r["path"] not in opened]
    newest = max((r["path"].rsplit("/", 2)[-2] for r in present), default=None)
    present = [r for r in present if r["path"].rsplit("/", 2)[-2] == newest]
    after = {r["path"]: r.get("sha256") for r in calls(h, "products")[-1]}
    changed = [r["path"] for r in present if r.get("sha256") is None or after.get(r["path"]) != r["sha256"]]
    return bool(present) and not changed, f"{len(present)} other files of {newest}, absent or changed {len(changed)} {changed[:3]}"


def killed_boot(h):
    """Files of the killed boot's directory at the kill (rows of the kill evidence), and the listing after startup."""
    present = [r for r in h.evidence("kill") if r.get("kind") == "present"]
    newest = max((r["path"].rsplit("/", 2)[-2] for r in present), default=None)
    return [r for r in present if r["path"].rsplit("/", 2)[-2] == newest], {r["path"]: r.get("sha256") for r in calls(h, "products")[-1]}


def killed_journaled_same(h):
    """A18: every file of the killed boot whose confirmation ImageCatalog had journaled at the kill is kept unchanged."""
    row = kill_row(h)
    if row.get("journal") is None:
        return False, "the journal of the killed boot was not read"
    journaled = {tuple(r) for r in row["journal"]}
    opened = set(row["open_for_write"])
    present, after = killed_boot(h)
    kept = [r for r in present if r["path"] not in opened and (r.get("form"), r.get("slot"), r.get("sequence"), r.get("index")) in journaled]
    changed = [r["path"] for r in kept if r.get("sha256") is None or after.get(r["path"]) != r["sha256"]]
    return bool(kept) and not changed, f"{len(kept)} journaled files of {len(present)} at the kill, absent or changed {len(changed)} {changed[:3]}"


def killed_removed_bounded(w="R", seconds=1.0):
    """A18: startup removes at most the files held for writing at the kill and those closed in the last `seconds`, and reports each."""
    def fn(h):
        row = kill_row(h)
        if row.get("stop_time") is None:
            return False, "no time of the kill"
        opened = set(row["open_for_write"])
        present, after = killed_boot(h)
        removed = [r["path"] for r in present if r["path"] not in after]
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
    summary = [r for r in h.evidence("products") if r.get("kind") == "summary"]
    root = summary[0]["root"] + "/" if summary else ""
    mine = [r for r in listed[0] if r["path"].startswith(root)] if listed else None  # the other store directory is not this store
    return bool(root) and mine == [] and bool(waited) and waited[0]["files"] == 0, \
        f"{len(mine) if mine is not None else None} files of the store in the first products row"


def first_deleted_is_index_1(h):
    sequence = sequences(h.window)[0]
    hold = dispatch_time(h.window, "SEND_BY_INDEX")
    rows = [f for row, f in events(h.window, "imageCatalog.ProductDeleted") if row.idx > hold.idx]
    if not rows:
        return False, "no ProductDeleted after the transmit command"
    return (rows[0]["sequence"], rows[0]["index"]) == (sequence, 1) and \
        not any((f["sequence"], f["index"]) == (sequence, 0) for f in rows[:1]), f"first deleted {rows[0]} (first sequence {sequence})"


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
