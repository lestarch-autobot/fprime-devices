"""Known-answer tests of the check functions of `tests/ldc.py`: a hand-built record, one case that holds and one
that does not. Run: `python3 -m pytest test/system/kat -q` (no bench, no fth)."""
import sys
from pathlib import Path
from types import SimpleNamespace as NS

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
import ldc  # noqa: E402


class Window:
    def __init__(self, events=(), channels=None, cmds=()):
        self.ev = [NS(name=n, text=t, idx=i, line=t, fsw=float(i), recv=1000.0 + i) for i, (n, t) in enumerate(events)]
        self.channels = channels or {}
        self.cmds = list(cmds)

    def events(self, short):
        return [e for e in self.ev if e.name == short]

    def channel(self, name):
        return [NS(value=v, raw=v, fsw=float(i)) for i, v in enumerate(self.channels.get(name, []))]


class Ctx:
    def __init__(self, window, evidence=None, windows=None):
        self.window = window
        self.windows = windows or {"W": window}
        self.rows = evidence or {}

    def evidence(self, action):
        return self.rows.get(action, [])


def started(sequence, mask=0x3):
    return ("cameraCoordinator.CaptureStarted", f"Capture sequence {sequence} started on slots 0x{mask:x} by COMMAND")


def raw(slot, index, sequence=7, sha="a", t=None, path=None):
    t = index * 1.0 if t is None else t
    return {"form": "RAW", "slot": slot, "sequence": sequence, "index": index, "sec": int(t), "usec": int(t % 1 * 1e6),
            "sha256": sha, "path": path or f"/p/b1/Dp_{slot}_{sequence}_{index}.fdp", "time_base": 1}


def listing(*rows):
    return [{"kind": "summary"}] + list(rows)


def holds(result):
    return result[0]


def test_events_parse_fields_and_filter():
    w = Window([("imageSender.RequestDone", "sent 10 failed 0 of 10 selected: DONE"), started(7, 0x41)])
    assert ldc.events(w, "imageSender.RequestDone")[0][1] == {"sent": 10, "failed": 0, "selected": 10, "reason": "DONE"}
    assert ldc.events(w, "imageSender.RequestDone", sent=9) == []
    assert ldc.events(w, "cameraCoordinator.CaptureStarted")[0][1]["mask"] == 0x41


def test_event_count():
    h = Ctx(Window([("imageSender.RequestDone", "sent 10 failed 0 of 10 selected: DONE")]))
    assert holds(ldc.event_count("imageSender.RequestDone", 1, sent=10, failed=0)(h))
    assert not holds(ldc.event_count("imageSender.RequestDone", 1, sent=9, failed=0)(h))
    assert holds(ldc.event_count("imageSender.RequestDone", 1, ">=")(h))
    assert not holds(ldc.event_count("imageSender.RequestDone", 2, ">=")(h))


def test_stored_slots():
    h = Ctx(Window([started(7)]), {"products": listing(raw(0, 0), raw(1, 0), raw(2, 0, sequence=6))})
    assert holds(ldc.stored_slots([0, 1])(h))
    assert not holds(ldc.stored_slots([0, 1, 2])(h))
    assert not holds(ldc.stored_slots([0])(h))


def test_interval_within_five_percent():
    good = listing(*[raw(0, i, t=i * 0.5) for i in range(5)])
    bad = listing(*[raw(0, i, t=i * 0.53) for i in range(5)])
    few = listing(raw(0, 0), raw(0, 1))
    assert holds(ldc.interval({0: 2.0})(Ctx(Window([started(7)]), {"products": good})))
    assert not holds(ldc.interval({0: 2.0})(Ctx(Window([started(7)]), {"products": bad})))
    assert not holds(ldc.interval({0: 2.0})(Ctx(Window([started(7)]), {"products": few})))


def test_no_gap():
    w = Window([started(7)])
    assert holds(ldc.no_gap([0])(Ctx(w, {"products": listing(raw(0, 0), raw(0, 1), raw(0, 2))})))
    assert not holds(ldc.no_gap([0])(Ctx(w, {"products": listing(raw(0, 0), raw(0, 2))})))
    assert not holds(ldc.no_gap([0, 1])(Ctx(w, {"products": listing(raw(0, 0))})))


def test_stop_reason():
    stop = "cameraCoordinator.CaptureStopped"
    assert holds(ldc.stop_reason()(Ctx(Window([(stop, "Capture sequence 7 stopped: ALL_REPORTED")]))))
    assert not holds(ldc.stop_reason()(Ctx(Window([(stop, "Capture sequence 7 stopped: TIMEOUT")]))))
    assert not holds(ldc.stop_reason()(Ctx(Window())))


def test_slot_states_during():
    def sample(*capturing, other="DISABLED"):
        return ", ".join("CAPTURING" if i in capturing else other for i in range(10))
    name = "cameraCoordinator.SlotStates"
    idle = ", ".join(["IDLE"] * 2 + ["DISABLED"] * 8)
    h = Ctx(Window(channels={name: [sample(0, 1), idle]}))
    assert holds(ldc.slot_states_during({0, 1}, after="IDLE")(h))
    assert not holds(ldc.slot_states_during({0, 1, 2}, after="IDLE")(h))
    assert not holds(ldc.slot_states_during({0, 1}, after="IDLE")(Ctx(Window(channels={name: [sample(0, 1)]}))))


def test_last_within():
    h = Ctx(Window(channels={"c": [1.0, 5.0]}))
    assert holds(ldc.last_within("c", 5.2, 0.5)(h))
    assert not holds(ldc.last_within("c", 6.0, 0.5)(h))
    assert not holds(ldc.last_within("d", 6.0, 0.5)(h))


def test_packet_ids():
    def h(got):
        return Ctx(Window(), {"ground_packets": [{"packet_ids": got, "listed": [1, 2], "decode_errors": len(got) - 2}]})
    assert holds(ldc.packet_ids(h([1, 2]))) and not holds(ldc.packet_ids(h([1]))) and not holds(ldc.packet_ids(h([1, 2, 3])))
    assert holds(ldc.packet_ids_listed(h([1]))) and not holds(ldc.packet_ids_listed(h([1, 2, 3])))
    assert not holds(ldc.packet_ids_listed(h([]))) and not holds(ldc.packet_ids(Ctx(Window())))
    assert holds(ldc.decode_errors(h([1, 2]))) and not holds(ldc.decode_errors(h([1, 2, 3])))


def test_provenance():
    def h(needed, maps):
        return Ctx(Window(), {"provenance": [{"sysname": "Linux", "machine": "x86_64", "needed": needed, "maps": maps,
                                              "libusb_closure": ["/lib/libudev.so.1"]}]})
    good = h(["libusb-1.0.so.0", "libc.so.6"], ["/lib/libc.so.6", "/lib/libudev.so.1", "/lib/ld-linux-x86-64.so.2"])
    bad = h(["libSpinnaker.so.4", "libc.so.6"], ["/lib/libc.so.6", "/opt/libSpinnaker.so.4"])
    assert holds(ldc.provenance_needed(good)) and holds(ldc.provenance_maps(good)) and holds(ldc.provenance_platform(good))
    assert not holds(ldc.provenance_needed(bad)) and not holds(ldc.provenance_maps(bad))
    assert not holds(ldc.provenance_needed(Ctx(Window()))) and not holds(ldc.provenance_platform(Ctx(Window())))


def test_memory_peak_against_4_gb():
    def h(*boots):
        return Ctx(Window(), {"memory_peak": [{"memory_peak": 4000002048, "boots": [{"vm_hwm": v, "oom_kill": k} for v, k in boots]}]})
    assert holds(ldc.memory_peak(h((3999999999, 0), (1, 0))))
    assert holds(ldc.memory_peak(h((4000000000, 0))))
    assert not holds(ldc.memory_peak(h((4000000001, 0))))
    assert not holds(ldc.memory_peak(h((1, 0), (4000000001, 0))))
    assert not holds(ldc.memory_peak(h((1, 0), (1, 1))))
    assert not holds(ldc.memory_peak(h((None, 0))))
    assert not holds(ldc.memory_peak(h((1, None))))
    assert not holds(ldc.memory_peak(h()))
    assert not holds(ldc.memory_peak(Ctx(Window())))


SENT = ("imageSender.ProductSent", "Sent RAW slot 4 sequence 7 index 0: synced TRUE J2000 100 s 0 us")
SENT1 = ("imageSender.ProductSent", "Sent RAW slot 4 sequence 7 index 1: synced TRUE J2000 101 s 0 us")


def ground(index, digest="a", stored="a"):
    return {"form": "RAW", "slot": 4, "sequence": 7, "index": index, "ground_sha256": digest, "stored_sha256": stored}


def test_ground_identical_and_count():
    w = Window([SENT, SENT1])
    good = Ctx(w, {"ground_files": listing(ground(0), ground(1))})
    assert holds(ldc.ground_identical(count=2, slots=[4])(good)) and holds(ldc.ground_count(2)(good))
    assert not holds(ldc.ground_identical(count=3)(good)) and not holds(ldc.ground_count(3)(good))
    assert not holds(ldc.ground_identical(slots=[5])(good))
    assert not holds(ldc.ground_identical()(Ctx(w, {"ground_files": listing(ground(0), ground(1, digest="b"))})))
    assert not holds(ldc.ground_identical()(Ctx(w, {"ground_files": listing(ground(0), ground(1, stored=None))})))
    missing = Ctx(w, {"ground_files": listing(ground(0))})
    assert not holds(ldc.ground_identical()(missing)) and not holds(ldc.ground_count(2)(missing))
    assert not holds(ldc.ground_identical()(Ctx(Window(), {"ground_files": listing()})))


def test_hashes_unchanged():
    w = Window([started(7)])
    same = Ctx(w, {"products": listing(raw(0, 0)) + listing(raw(0, 0))})
    changed = Ctx(w, {"products": listing(raw(0, 0)) + listing(raw(0, 0, sha="b"))})
    gone = Ctx(w, {"products": listing(raw(0, 0)) + listing()})
    unhashed = Ctx(w, {"products": listing(raw(0, 0, sha=None)) + listing(raw(0, 0, sha=None))})
    assert holds(ldc.hashes_unchanged()(same))
    assert not holds(ldc.hashes_unchanged()(changed)) and not holds(ldc.hashes_unchanged()(gone))
    assert not holds(ldc.hashes_unchanged()(unhashed))


def test_request_done_nth():
    done = "imageSender.RequestDone"
    h = Ctx(Window([(done, "sent 0 failed 0 of 0 selected: DONE"), (done, "sent 2 failed 1 of 3 selected: DONE")]))
    assert holds(ldc.request_done_nth(0, sent=0, failed=0)(h)) and holds(ldc.request_done_nth(1, sent=2, failed=1)(h))
    assert not holds(ldc.request_done_nth(1, sent=3, failed=0)(h)) and not holds(ldc.request_done_nth(2, sent=2)(h))


def test_sent_includes_boot_time():
    w = Window([SENT])
    boot, synced = raw(4, 0), dict(raw(4, 0), time_base=3)
    assert holds(ldc.sent_includes_boot_time(Ctx(w, {"products": listing(boot)})))
    assert not holds(ldc.sent_includes_boot_time(Ctx(w, {"products": listing(synced)})))


def jpeg(slot, index):
    return dict(raw(slot, index), form="JPEG")


def decode(psnr, width=5320, mode="RGB"):
    return {"sequence": 7, "psnr_db": psnr, "width": width, "height": 4600, "mode": mode}


def test_jpeg_checks():
    w = Window([started(7), started(8)])
    files = listing(raw(0, 0), raw(0, 1), jpeg(0, 0), jpeg(0, 1))
    assert holds(ldc.jpeg_selected([0], 0, 1, nth=0)(Ctx(w, {"products": files})))
    assert not holds(ldc.jpeg_selected([0], 0, 2, nth=0)(Ctx(w, {"products": files})))
    assert not holds(ldc.jpeg_selected([0], 0, 1)(Ctx(w, {"products": files})))  # the newest sequence holds none
    good = Ctx(w, {"decode_jpeg": [decode(41.0), decode(30.0)]})
    assert holds(ldc.jpeg_psnr(30, 2, nth=0)(good)) and holds(ldc.jpeg_decodes(2, nth=0)(good))
    assert not holds(ldc.jpeg_psnr(30, 3, nth=0)(good)) and not holds(ldc.jpeg_decodes(3, nth=0)(good))
    assert not holds(ldc.jpeg_psnr(30, 2, nth=0)(Ctx(w, {"decode_jpeg": [decode(41.0), decode(29.99)]})))
    assert not holds(ldc.jpeg_psnr(30, 2, nth=0)(Ctx(w, {"decode_jpeg": [decode(41.0), decode(None)]})))
    assert not holds(ldc.jpeg_decodes(2, nth=0)(Ctx(w, {"decode_jpeg": [decode(41.0), decode(41.0, mode="L")]})))
    assert not holds(ldc.jpeg_decodes(2, nth=0)(Ctx(w, {"decode_jpeg": [decode(41.0), decode(41.0, width=100)]})))


def test_opcode_error_and_boot():
    error, boot = ("cmdDisp.OpCodeError", "Opcode 0x1 completed with error EXECUTION_ERROR"), ("timeSync.BootTimeSet", "boot")
    clean = Window([boot])
    assert holds(ldc.no_opcode_error(Ctx(clean))) and holds(ldc.window_clean(Ctx(clean))) and holds(ldc.booted_once(Ctx(clean)))
    assert not holds(ldc.no_opcode_error(Ctx(clean, windows={"W": clean, "X": Window([error])})))
    assert not holds(ldc.window_clean(Ctx(Window([error]))))
    assert not holds(ldc.booted_once(Ctx(Window([boot, boot])))) and not holds(ldc.booted_once(Ctx(Window())))


def kill(opened, present, after):
    rows = [{"kind": "kill", "open_for_write": opened}] + [dict(r, kind="present") for r in present]
    return Ctx(Window(), {"kill": rows, "products": listing(*after)})


def test_kill_checks():
    a, b, c = (raw(0, i, path=f"/p/b2/Dp_536870912_1_{i}.fdp") for i in range(3))
    old = raw(0, 0, path="/p/b1/Dp_536870912_0_0.fdp")
    good = kill([c["path"]], [old, a, b, c], [a, b])
    assert holds(ldc.kill_had_open("RAW")(good)) and not holds(ldc.kill_had_open("JPEG")(good))
    assert holds(ldc.killed_files_absent(good)) and holds(ldc.killed_others_same(good))
    assert not holds(ldc.killed_files_absent(kill([c["path"]], [a, b, c], [a, b, c])))
    assert not holds(ldc.killed_files_absent(kill([], [a, b], [a, b])))
    assert not holds(ldc.killed_others_same(kill([c["path"]], [a, b, c], [a])))
    assert not holds(ldc.killed_others_same(kill([c["path"]], [a, b, c], [a, dict(b, sha256="x")])))
    assert not holds(ldc.killed_others_same(kill([c["path"]], [c], [])))
    with pytest.raises(AssertionError):
        ldc.kill_row(Ctx(Window()))


def test_kill_journaled_and_removed_bound():
    a, b, c, d = (dict(raw(0, i, path=f"/p/b2/Dp_536870912_1_{i}.fdp"), mtime=m) for i, m in enumerate((90.0, 98.5, 99.5, 99.9)))

    def ctx(after, journal=(a, b), opened=(d,), removed=None, stop=100.0, present=(a, b, c, d)):
        row = {"kind": "kill", "open_for_write": [r["path"] for r in opened], "stop_time": stop,
               "journal": None if journal is None else [["RAW", r["slot"], r["sequence"], r["index"]] for r in journal]}
        told = len(present) - len(after) if removed is None else removed
        r = Window([("imageCatalog.StoreOpened", f"Store opened: boot 3, next sequence 9, 2 products, {told} files removed")])
        return Ctx(Window(), {"kill": [row] + [dict(x, kind="present") for x in present], "products": listing(*after)},
                   windows={"R": r, "W2": Window()})
    bound = ldc.killed_removed_bounded("R")
    # c was closed 0.5 s before the kill and not journaled: startup may delete it, with the open file d
    assert holds(ldc.killed_journaled_same(ctx([a, b]))) and holds(bound(ctx([a, b])))
    assert holds(ldc.killed_journaled_same(ctx([a, b, c]))) and holds(bound(ctx([a, b, c])))
    # a journaled file absent or changed
    assert not holds(ldc.killed_journaled_same(ctx([a, c])))
    assert not holds(ldc.killed_journaled_same(ctx([a, dict(b, sha256="x"), c])))
    # no journal read, no journaled file, a hash missing at the kill
    assert not holds(ldc.killed_journaled_same(ctx([a, b], journal=None)))
    assert not holds(ldc.killed_journaled_same(ctx([a, b], journal=())))
    assert not holds(ldc.killed_journaled_same(ctx([a, b], present=(a, dict(b, sha256=None), c, d))))
    # the open file is never counted as kept, even when the journal names it
    assert holds(ldc.killed_journaled_same(ctx([a, b], journal=(a, b, d))))
    # three removed against one open and one late (b is 1.5 s old, not journaled here)
    assert not holds(bound(ctx([a], journal=(a,))))
    # the 1.0 s edge: closed exactly 1.0 s before the kill counts, earlier does not
    assert holds(bound(ctx([a], journal=(a,), stop=99.5)))
    assert not holds(bound(ctx([a], journal=(a,), stop=99.51)))
    # the startup event tells another number, no event, two events
    assert not holds(bound(ctx([a, b], removed=1)))
    assert not holds(bound(Ctx(Window(), ctx([a, b]).rows, windows={"R": Window()})))
    two = ctx([a, b]); two.windows["R"] = Window([("imageCatalog.StoreOpened", "Store opened: boot 3, next sequence 9, 2 products, 2 files removed")] * 2)
    assert not holds(bound(two))
    # no time of the kill
    late = ctx([a, b]); late.rows["kill"][0].pop("stop_time")
    assert not holds(bound(late))


def test_delta_at_least():
    assert holds(ldc.delta_at_least("c", 1)(Ctx(Window(channels={"c": [3, 4]}))))
    assert not holds(ldc.delta_at_least("c", 1)(Ctx(Window(channels={"c": [3, 3]}))))
    assert not holds(ldc.delta_at_least("c", 1)(Ctx(Window(channels={"c": [3]}))))


def test_time_follows_ground():
    def ctx(shift):
        sync, noop = ("timeSync.SyncAccepted", "sync"), ("cmdDisp.OpCodeDispatched", "Opcode 0x10 dispatched to port 0")
        window = Window([("cmdDisp.OpCodeDispatched", "Opcode 0x20 dispatched to port 1"), sync, noop],
                        cmds=[NS(idx=1, opcode=0x20, sent="2026-12-02T08:00:01.000000"),
                              NS(idx=2, opcode=0x10, sent="2026-12-02T08:00:04.000000")])
        window.ev[2].fsw, window.ev[2].base = 5000.0 + 4.0 + shift, 3
        return Ctx(window, {"ground_time": [{"now_s": 5000, "now_us": 0, "stamp": "2026-12-02T08:00:00.000000"}]})
    assert holds(ldc.time_follows_ground(0)(ctx(0.4)))
    assert not holds(ldc.time_follows_ground(0)(ctx(1.5)))
    assert not holds(ldc.time_follows_ground(1)(ctx(0.0)))  # no second sync


# ---------------------------------------------------------------- review round 1 (M10): the remaining check functions

def sent(slot, index, sequence=7, sec=0, usec=0, form="RAW", synced="true"):
    return ("imageSender.ProductSent",
            f"Sent {form} slot {slot} sequence {sequence} index {index}: synced {synced} J2000 {sec} s {usec} us")


def done(count, failed=0):
    return ("imageSender.RequestDone", f"sent {count} failed {failed} of {count + failed} selected: DONE")


def ground_row(slot, index, sequence=7, form="RAW", same=True):
    return {"form": form, "slot": slot, "sequence": sequence, "index": index, "ground_sha256": "x",
            "stored_sha256": "x" if same else "y"}


def stop_window(late=0.0):
    window = Window([started(7), ("cmdDisp.OpCodeDispatched", "Opcode 0x30 dispatched to port 0")],
                    cmds=[NS(idx=1, opcode=0x30, name="Ldc.cameraCoordinator.STOP_CAPTURE")])
    window.ev[1].fsw = 10.0 - late
    return window


def test_no_gap_through_a_request():
    before = listing(*[raw(2, i) for i in range(7)])
    grown = Ctx(Window([started(7)]), {"products": before + listing(*[raw(2, i) for i in range(9)])})
    stalled = Ctx(Window([started(7)]), {"products": before + before})
    assert holds(ldc.no_gap([2], minimum=7, grew_since=0)(grown))
    assert not holds(ldc.no_gap([2], minimum=7, grew_since=0)(stalled))  # nothing stored through the request


def test_per_slot_checks_run_over_the_slots_that_stored():
    rows = {"products": listing(*[raw(0, i) for i in range(4)])}
    h = Ctx(stop_window(), rows)
    assert holds(ldc.no_gap([0, 9], stored_only=True)(h)) and not holds(ldc.no_gap([0, 9])(h))
    assert holds(ldc.interval({0: 1.0, 9: 1.0}, stored_only=True)(h)) and not holds(ldc.interval({0: 1.0, 9: 1.0})(h))
    assert holds(ldc.newest_before_stop([0, 9], stored_only=True)(h)) and not holds(ldc.newest_before_stop([0, 9])(h))
    assert not holds(ldc.no_gap([0, 9], stored_only=True)(Ctx(stop_window(), {"products": listing()})))
    assert not holds(ldc.newest_before_stop([0], stored_only=True)(Ctx(stop_window(late=9.5), rows)))  # 2.5 s after


def test_ground_identical_compares_the_selection():
    def ctx(indexes, stored=range(7)):
        events = [started(7)] + [sent(s, i) for s in (2, 3) for i in indexes] + [done(10)]
        return Ctx(Window(events), {"products": listing(*[raw(s, i) for s in (2, 3) for i in stored]),
                                    "ground_files": listing(*[ground_row(s, i) for s in (2, 3) for i in indexes])})
    assert holds(ldc.ground_identical(slots=[2, 3], indexes=(2, 6))(ctx(range(2, 7))))
    assert not holds(ldc.ground_identical(slots=[2, 3], indexes=(2, 6))(ctx(range(0, 5))))  # other indexes sent
    assert not holds(ldc.ground_identical(slots=[2, 3], indexes=(2, 6))(ctx(range(2, 6))))  # one short
    assert holds(ldc.ground_identical(slots=[2, 3], every=True)(ctx(range(7))))
    assert not holds(ldc.ground_identical(slots=[2, 3], every=True)(ctx(range(1))))  # 1 of 7 products of the range
    assert not holds(ldc.ground_identical(slots=[2, 3], every=True)(ctx([], stored=[])))


def test_ground_of_window():
    def ctx(indexes, count=None, same=True):
        w1 = Window([started(5, 0x8)])
        w = Window([started(9, 0x8)] + [sent(3, i, 5) for i in indexes] + [done(len(indexes))])  # record rows count from 1
        h = Ctx(w, {"products": listing(*[raw(3, i, 5) for i in range(4)]),
                    "ground_files": listing(*[ground_row(3, i, 5, same=same) for i in indexes])}, {"W1": w1, "W": w})
        return ldc.ground_of_window("W1", 0, count=count)(h)
    assert holds(ctx(range(3), count=3)) and holds(ctx(range(4)))
    assert not holds(ctx([1, 2, 3], count=3))  # three products, not the first three
    assert not holds(ctx(range(3)))  # not every product of the sequence
    assert not holds(ctx(range(4), same=False))


def sync_ctx(wrong=0.0):
    """A command dispatched at boot time 10 s, TIME_SYNC sent 2 s after it with 5000 s: offset 4988 s. Product at 3 s."""
    window = Window([started(7), ("cmdDisp.OpCodeDispatched", "Opcode 0x30 dispatched to port 0"),
                     ("timeSync.SyncAccepted", f"J2000 5000 s 0 us, boot offset {int(4988 + wrong)} s 0 us"),
                     ("cmdDisp.OpCodeDispatched", "Opcode 0x40 dispatched to port 0"),
                     sent(4, 0, sec=int(4991 + wrong))],
                    cmds=[NS(idx=1, opcode=0x30, name="Ldc.cameraCoordinator.STOP_CAPTURE", sent="2026-12-02T10:00:00.000000"),
                          NS(idx=2, opcode=0x40, name="Ldc.timeSync.TIME_SYNC", sent="2026-12-02T10:00:02.000000")])
    window.ev[1].fsw, window.ev[1].base = 10.0, None  # as the exporter leaves it
    return Ctx(window, {"products": listing(raw(4, 0, t=3.0)), "ground_time": [{"unix": 1.0, "now_s": 5000, "now_us": 0}]})


def test_sent_time_matches_the_offset_of_the_command_argument():
    assert holds(ldc.sent_time_matches(-1)(sync_ctx()))
    assert not holds(ldc.sent_time_matches(-1)(sync_ctx(wrong=500)))  # consistent in the unit's two events, still wrong
    h = sync_ctx()
    h.rows["ground_time"] = []
    assert not holds(ldc.sent_time_matches(-1)(h))
    h = sync_ctx()
    h.window.ev[1].base = 3  # no command dispatched in boot time before the sync
    assert not holds(ldc.sent_time_matches(-1)(h))


def test_deleted_in_one_order_over_the_slots():
    def gone(slot, sequence, index):
        return ("imageCatalog.ProductDeleted", f"Deleted slot {slot} sequence {sequence} image {index} (JPEG false)")
    assert holds(ldc.deleted_in_order(Ctx(Window([gone(0, 3, 0), gone(1, 3, 0), gone(0, 3, 1), gone(0, 4, 0)]))))
    assert not holds(ldc.deleted_in_order(Ctx(Window([gone(1, 9, 0), gone(0, 3, 0)]))))  # each slot alone in order
    assert not holds(ldc.deleted_in_order(Ctx(Window([gone(1, 3, 0), gone(0, 3, 0)]))))


def test_outage_rows_need_a_silent_recorder():
    def ctx(up, during):
        return Ctx(Window(), {"link_down": [{"time": 100.0}], "link_up": [dict({"time": up}, **during)]})
    assert holds(ldc.outage_rows(ctx(130.4, {"packets_during_outage": 0})))
    assert not holds(ldc.outage_rows(ctx(130.4, {"packets_during_outage": 40})))  # the link was never cut
    assert not holds(ldc.outage_rows(ctx(130.4, {})))
    assert not holds(ldc.outage_rows(ctx(140.0, {"packets_during_outage": 0})))
    assert not holds(ldc.outage_rows(Ctx(Window())))


def test_resumed_within():
    h = Ctx(Window([started(7), started(8)]), {"link_up": [{"time": 990.0}]})
    assert holds(ldc.resumed_within(30)(h)) and not holds(ldc.resumed_within(5)(h))
    assert not holds(ldc.resumed_within(30)(Ctx(Window([started(7)]), {"link_up": [{"time": 2000.0}]})))


def test_no_sequence_gap():
    def ctx(gaps):
        h = Ctx(Window([started(7)]), {"ground_packets": [{"gap_rows": gaps}]})
        h.test = NS(windows=[{"name": "W"}])
        return h
    lost = {"apid": 4, "recv": 1001.0, "after": 7, "count": 9, "boot": False}
    assert holds(ldc.no_sequence_gap(ctx([])))
    assert holds(ldc.no_sequence_gap(ctx([dict(lost, recv=900.0), dict(lost, boot=True)])))  # earlier test, a boot
    assert not holds(ldc.no_sequence_gap(ctx([lost])))
    assert not holds(ldc.no_sequence_gap(Ctx(Window([started(7)]))))


def test_time_base():
    window = Window([started(7), started(8)])
    for e in window.ev:
        e.base = 3
    assert holds(ldc.time_base(3)(Ctx(window))) and not holds(ldc.time_base(1)(Ctx(window)))
    assert not holds(ldc.time_base(3)(Ctx(Window())))


def test_versions():
    def ctx(text):
        return Ctx(Window([("version.ProjectVersion", text), ("version.FrameworkVersion", "Framework v4.1")]),
                   {"provenance": [{"describe": {"project": "abc1234", "framework": "v4.1"}}]})
    assert holds(ldc.versions(ctx("Project abc1234"))) and not holds(ldc.versions(ctx("Project fff0000")))
    assert not holds(ldc.versions(Ctx(Window())))


def test_no_boot_in_window():
    quiet, booted = Window([started(7)]), Window([("timeSync.BootTimeSet", "boot")])
    quiet.epochs, booted.epochs = [0], [0]
    assert holds(ldc.no_boot_in_window(Ctx(quiet))) and not holds(ldc.no_boot_in_window(Ctx(booted)))
    quiet.epochs = [0, 1]
    assert not holds(ldc.no_boot_in_window(Ctx(quiet)))


def test_slots_last_and_products_in_first():
    states = Ctx(Window(channels={"cameraCoordinator.SlotStates": ["[IDLE, FAULTED] " + "DISABLED " * 8]}))
    assert holds(ldc.slots_last([1], "FAULTED")(states)) and not holds(ldc.slots_last([0], "FAULTED")(states))
    h = Ctx(Window([started(7)]), {"products": listing(*[raw(0, i, t=i / 10) for i in range(30)])})
    assert holds(ldc.products_in_first(0, 2, 21)(h)) and not holds(ldc.products_in_first(0, 2, 22)(h))
    assert not holds(ldc.products_in_first(5, 2, 1)(h))


def test_block_ids_and_geometry():
    def ctx(ids, size=ldc.RAW_BYTES):
        rows = [dict(raw(0, i), block_id=b, width=5320, height=4600, pfnc=ldc.PFNC_BAYER_RG8, size=size)
                for i, b in enumerate(ids)]
        return Ctx(Window([started(7)]), {"products": listing(*rows)})
    assert holds(ldc.block_ids_continuous(0)(ctx([5, 6, 7]))) and not holds(ldc.block_ids_continuous(0)(ctx([5, 7, 8])))
    assert not holds(ldc.block_ids_continuous(0)(ctx([5])))
    assert holds(ldc.geometry(0)(ctx([5]))) and not holds(ldc.geometry(0)(ctx([5], size=100)))
    assert not holds(ldc.geometry(3)(ctx([5])))


def test_jpeg_counts():
    def ctx(jpegs):
        rows = [raw(1, i) for i in range(3)] + [dict(raw(1, i), form="JPEG") for i in jpegs]
        return Ctx(Window([started(7)], channels={"jpegGenerator.Skipped": [0, 1]}), {"products": listing(*rows)})
    assert holds(ldc.jpeg_per_raw()(ctx(range(3)))) and not holds(ldc.jpeg_per_raw()(ctx(range(2))))
    assert holds(ldc.jpeg_per_raw(expected=2)(ctx(range(2)))) and not holds(ldc.jpeg_per_raw(expected=2)(ctx(range(3))))
    assert holds(ldc.jpeg_at_least(2)(ctx(range(2)))) and not holds(ldc.jpeg_at_least(3)(ctx(range(2))))
    assert holds(ldc.jpeg_none(ctx([]))) and not holds(ldc.jpeg_none(ctx([0])))
    assert holds(ldc.jpeg_plus_skipped(ctx(range(2)))) and not holds(ldc.jpeg_plus_skipped(ctx(range(1))))


def test_dispatched_before():
    def ctx(order):
        rows = {"d": ("cmdDisp.OpCodeDispatched", "Opcode 0x30 dispatched to port 0"),
                "g": ("jpegGenerator.GenerationDone", "selected 25 generated 25 existing 0 failed 0 reason DONE")}
        return Ctx(Window([rows[k] for k in order], cmds=[NS(idx=1, opcode=0x30, name="Ldc.imageSender.SEND_BY_INDEX")]))
    check = ldc.dispatched_before("SEND_BY_INDEX", "jpegGenerator.GenerationDone", generated=25)
    assert holds(check(ctx("dg"))) and not holds(check(ctx("gd")))


def test_first_product_within():
    def ctx(mtime):
        return Ctx(Window(), {"restart": [{"kind": "restart", "start_unix": 100.0}],
                              "products": listing(dict(raw(0, 0), mtime=50.0), dict(raw(0, 1), mtime=mtime))})
    assert holds(ldc.first_product_within(30)(ctx(129.0))) and not holds(ldc.first_product_within(30)(ctx(131.0)))
    assert not holds(ldc.first_product_within(30)(Ctx(Window(), {"products": listing(raw(0, 0))})))


def test_first_equals():
    assert holds(ldc.first_equals("c", 4)(Ctx(Window(channels={"c": [4, 5]}))))
    assert not holds(ldc.first_equals("c", 4)(Ctx(Window(channels={"c": [5, 4]}))))
    assert not holds(ldc.first_equals("c", 4)(Ctx(Window())))


def test_sequences_across_windows():
    def ctx(first, second):
        return Ctx(Window(), windows={"W1": Window([started(first)]), "W2": Window([started(second)])})
    assert holds(ldc.sequence_after("W1", ["W2"])(ctx(4, 5))) and not holds(ldc.sequence_after("W1", ["W2"])(ctx(5, 5)))
    assert holds(ldc.sequences_rise(["W1", "W2"])(ctx(4, 5))) and not holds(ldc.sequences_rise(["W1", "W2"])(ctx(5, 4)))
    assert not holds(ldc.sequence_after("W1", ["W2"])(Ctx(Window(), windows={"W1": Window(), "W2": Window()})))


def test_restart_started_capture():
    def ctx(count, commanded=()):
        return Ctx(Window(), windows={"R": Window([started(8)] * count), "W2": Window(cmds=list(commanded))})
    assert holds(ldc.restart_started_capture()(ctx(1)))
    assert not holds(ldc.restart_started_capture()(ctx(0))) and not holds(ldc.restart_started_capture()(ctx(2)))
    assert not holds(ldc.restart_started_capture()(ctx(1, [NS(name="Ldc.cameraCoordinator.START_CAPTURE")])))


def test_faulted_in_first():
    def ctx(sample):
        return Ctx(Window([started(7)], channels={"cameraCoordinator.SlotStates": [sample]}))
    faulted = "FAULTED CAPTURING " + "DISABLED " * 8
    assert holds(ldc.faulted_in_first([0])(ctx(faulted))) and not holds(ldc.faulted_in_first([1])(ctx(faulted)))


def lost(first, last):
    return Ctx(Window(channels={"imageCatalog.LostCount": [str(first), str(last)]}))


def test_lost_counts():
    zero, one = [0] * 10, [0, 0, 1] + [0] * 7
    assert holds(ldc.lost_rises(2, 1)(lost(zero, one))) and not holds(ldc.lost_rises(3, 1)(lost(zero, one)))
    assert holds(ldc.lost_unchanged(lost(one, one))) and not holds(ldc.lost_unchanged(lost(zero, one)))
    assert not holds(ldc.lost_unchanged(Ctx(Window(channels={"imageCatalog.LostCount": [str(zero)]}))))


def two_sequences(rows, samples=()):
    window = Window([started(7), started(8)], channels={"cameraCoordinator.SlotStates": list(samples)})
    return Ctx(window, {"products": listing(*rows)})


def test_slot_stores_per_sequence():
    h = two_sequences([raw(0, 0, 7), raw(0, 0, 8), raw(1, 0, 8)])
    assert holds(ldc.slot_stores(1, 1)(h)) and not holds(ldc.slot_stores(1, 0)(h))
    assert holds(ldc.slot_stores_none(1, [0])(h)) and not holds(ldc.slot_stores_none(1, [0, 1])(h))
    assert not holds(ldc.slot_stores(1, 2)(h))


def test_slot1_second_sequence():
    capturing, faulted = "IDLE CAPTURING " + "DISABLED " * 8, "IDLE FAULTED " + "DISABLED " * 8
    assert holds(ldc.slot1_second_sequence(two_sequences([], ["x", capturing])))
    assert not holds(ldc.slot1_second_sequence(two_sequences([], ["x", faulted])))  # faulted with no SlotFaulted event
    h = two_sequences([], ["x", faulted])
    h.window.ev.append(NS(name="cameraCoordinator.SlotFaulted", text="Slot 1 faulted (sequence 8)", idx=9, line="", fsw=9.0))
    assert holds(ldc.slot1_second_sequence(h))
    assert not holds(ldc.slot1_second_sequence(Ctx(Window([started(7)]))))


def test_interval_each():
    good = two_sequences([raw(0, i, s) for s in (7, 8) for i in range(4)])
    slow = two_sequences([raw(0, i, 7) for i in range(4)] + [raw(0, i, 8, t=i * 2.0) for i in range(4)])
    assert holds(ldc.interval_each({0: 1.0}, 2)(good)) and not holds(ldc.interval_each({0: 1.0}, 2)(slow))
    assert not holds(ldc.interval_each({0: 1.0}, 3)(good))


def test_stores_around_the_read_only_interval():
    def ctx(times):
        return Ctx(Window([started(7)]), {"store_readonly": [{"time": 10.0}], "store_writable": [{"time": 20.0}],
                                          "products": listing(*[dict(raw(2, i), mtime=t) for i, t in enumerate(times)])})
    assert holds(ldc.stores_around_readonly(2)(ctx([5.0, 25.0]))) and not holds(ldc.stores_around_readonly(2)(ctx([5.0])))
    assert holds(ldc.stores_after_writable(2)(ctx([25.0]))) and not holds(ldc.stores_after_writable(2)(ctx([15.0])))
    with pytest.raises(AssertionError):
        ldc.stores_around_readonly(2)(Ctx(Window([started(7)]), {"products": listing()}))


def test_store_was_empty():
    def ctx(rows, files=0):
        return Ctx(Window(), {"products": [{"kind": "summary", "root": "/p"}] + rows, "wait_store_empty": [{"files": files}]})
    other = raw(0, 0, path="/alt/b1/Dp_0_7_0.fdp")
    assert holds(ldc.store_was_empty(ctx([other]))) and not holds(ldc.store_was_empty(ctx([raw(0, 0)])))
    assert not holds(ldc.store_was_empty(ctx([], files=2))) and not holds(ldc.store_was_empty(Ctx(Window())))


def gone(slot, sequence, index):
    return ("imageCatalog.ProductDeleted", f"Deleted slot {slot} sequence {sequence} image {index} (JPEG false)")


def test_hold_and_deletion():
    def ctx(first):
        window = Window([started(7), ("cmdDisp.OpCodeDispatched", "Opcode 0x30 dispatched to port 0"), gone(0, 7, first)],
                        cmds=[NS(idx=1, opcode=0x30, name="Ldc.imageSender.SEND_BY_INDEX")])
        held = listing(raw(0, 0), dict(raw(0, 0), form="JPEG"))
        return Ctx(window, {"products": listing() * 3 + held + listing(dict(raw(0, first), form="JPEG"))})
    assert holds(ldc.first_deleted_is_index_1(ctx(1))) and not holds(ldc.first_deleted_is_index_1(ctx(0)))
    assert holds(ldc.held_on_disk(ctx(1)))
    assert not holds(ldc.held_on_disk(Ctx(Window([started(7)]), {"products": listing() * 3 + listing(raw(0, 0))})))
    assert not holds(ldc.deleted_jpeg_gone(ctx(1)))  # the JPEG of the deleted product is still listed
    h = ctx(1)
    h.rows["products"] = h.rows["products"][:-1]
    assert holds(ldc.deleted_jpeg_gone(h)) and not holds(ldc.deleted_jpeg_gone(Ctx(Window(), {"products": listing()})))


def test_request_total():
    def ctx(*rows):
        return Ctx(Window(list(rows)))
    assert holds(ldc.request_total(6, failed_min=1)(ctx(done(4, 2))))
    assert not holds(ldc.request_total(6, failed_min=1)(ctx(done(6, 0))))  # no transfer failed
    assert not holds(ldc.request_total(6)(ctx(done(4, 1)))) and not holds(ldc.request_total(6)(ctx(done(6), done(6))))


def test_held_ground_identical():
    def ctx(count, digest="a"):
        held = raw(0, 0, path="/p/b1/Dp_0_7_0.fdp")
        return Ctx(Window([started(7), done(count, 1 - count)]),
                   {"products": listing() * 3 + listing(held),
                    "ground_files": listing({"ground": "/g/_p_b1_Dp_0_7_0.fdp", "ground_sha256": digest})})
    assert holds(ldc.held_ground_identical(ctx(1))) and not holds(ldc.held_ground_identical(ctx(1, digest="b")))
    assert holds(ldc.held_ground_identical(ctx(0)))  # the plan's check is conditional on sent == 1
    assert not holds(ldc.held_ground_identical(Ctx(Window([started(7)]))))


def test_deleted_below_newest():
    def ctx(index):
        window = Window([started(7), gone(0, 7, index)])
        window.ev[1].fsw = 5.0
        return Ctx(window, {"products": listing(*[raw(0, i) for i in range(9)])})
    assert holds(ldc.deleted_below_newest(ctx(2))) and not holds(ldc.deleted_below_newest(ctx(5)))  # 5 was being written

    def wrote(container, sec):
        return ("dpWriter1.FileWritten", f"Wrote 9 bytes to file /p/b1/Dp_{container}_{sec:08d}_00000000.fdp")

    def later(index, files, container=0x20000000):
        # nothing of the time of the deletion is left on disk: only the written files show what was stored
        window = Window([started(7)] + [wrote(container, 1 + i) for i in range(files)] + [gone(0, 7, index)])
        return Ctx(window, {"products": listing(raw(0, 40, t=40.0))})
    assert holds(ldc.deleted_below_newest(later(1, 3))) and not holds(ldc.deleted_below_newest(later(2, 3)))
    assert not holds(ldc.deleted_below_newest(later(0, 0)))  # nothing written: nothing is known to be stored
    assert not holds(ldc.deleted_below_newest(later(1, 3, container=0x20001000)))  # files of another slot
    early = Window([wrote(0x20000000, 0), wrote(0x20000000, 0), wrote(0x20000000, 0), started(7), gone(0, 7, 1)])
    early.ev[3].fsw = 3.0
    assert not holds(ldc.deleted_below_newest(Ctx(early, {"products": listing(raw(0, 40, t=40.0))})))  # written before


def test_files_complete():
    def ctx(**change):
        row = dict(raw(0, 0), size=ldc.RAW_BYTES, pfnc=ldc.PFNC_BAYER_RG8, width=5320)
        return Ctx(Window(), {"products": listing(dict(row, **change))})
    assert holds(ldc.files_complete(ctx())) and not holds(ldc.files_complete(ctx(size=1000)))
    assert not holds(ldc.files_complete(ctx(form="PARTIAL"))) and not holds(ldc.files_complete(Ctx(Window(), {"products": listing()})))


def test_request_done_after_link_up():
    def ctx(up, count=1):
        return Ctx(Window([started(7)] + [done(6)] * count), {"link_up": [{"time": up}]})
    assert holds(ldc.request_done_after_link_up(ctx(1000.5)))
    assert not holds(ldc.request_done_after_link_up(ctx(1001.5)))  # done before the link came back
    assert not holds(ldc.request_done_after_link_up(ctx(1000.5, count=2)))


def test_ground_equals_sent():
    def ctx(named, count, same=True):
        return Ctx(Window([started(7)] + [sent(2, i) for i in range(named)] + [done(count, 6 - count)]),
                   {"ground_files": listing(*[ground_row(2, i, same=same) for i in range(named)])})
    assert holds(ldc.ground_equals_sent(ctx(4, 4))) and holds(ldc.ground_equals_sent(ctx(0, 0)))
    assert not holds(ldc.ground_equals_sent(ctx(3, 4))) and not holds(ldc.ground_equals_sent(ctx(4, 4, same=False)))
    assert not holds(ldc.ground_equals_sent(ctx(1, 0)))


def test_simulator_regenerated():
    def ctx(equal=True, ns=5):
        rows = [{"slot": 1, "sequence": 7, "index": i, "equal": equal, "log_ns": 5, "product_ns": ns} for i in range(2)]
        return Ctx(Window([started(7), sent(0, 0), sent(1, 0), sent(1, 1)]), {"simulator_logs": listing(*rows)})
    assert holds(ldc.simulator_regenerated(2)(ctx())) and not holds(ldc.simulator_regenerated(3)(ctx()))
    assert not holds(ldc.simulator_regenerated(2)(ctx(equal=False))) and not holds(ldc.simulator_regenerated(2)(ctx(ns=6)))


def test_packet_channels():
    def ctx(listed):
        h = Ctx(Window(), {"ground_packets": [{"listed_channels": listed}]})
        h.record = NS(channels=[NS(name="Ldc.imageCatalog.ProductCount")])
        return h
    assert holds(ldc.packet_channels(ctx(["imageCatalog.ProductCount"])))
    assert not holds(ldc.packet_channels(ctx(["imageCatalog.ProductCount", "imageCatalog.FreeBytes"])))
    assert not holds(ldc.packet_channels(ctx([])))


def test_new_files_under():
    def ctx(path):
        h = Ctx(Window([started(7)]), {"products": [{"kind": "summary", "root": "/p", "alt_root": "/alt"},
                                                    dict(raw(0, 0, path=path), mtime=1001.0),
                                                    dict(raw(0, 1, path="/alt/b0/old.fdp"), mtime=10.0)]})
        h.test = NS(windows=[{"name": "W"}])
        return h
    assert holds(ldc.new_files_under("root")(ctx("/p/b1/a.fdp"))) and not holds(ldc.new_files_under("root")(ctx("/alt/b1/a.fdp")))
    assert holds(ldc.no_new_files_under("/alt/")(ctx("/p/b1/a.fdp"))) and not holds(ldc.no_new_files_under("/alt/")(ctx("/alt/b1/a.fdp")))


def test_span_j2000():
    rows = [{"form": "RAW", "slot": 2, "sequence": 7, "mtime": ldc.J2000_UNIX + 100.9},
            {"form": "RAW", "slot": 2, "sequence": 7, "mtime": ldc.J2000_UNIX + 103.2},
            {"form": "RAW", "slot": 3, "sequence": 7, "mtime": ldc.J2000_UNIX + 500.0},
            {"form": "JPEG", "slot": 2, "sequence": 7, "mtime": ldc.J2000_UNIX + 900.0},
            {"form": "RAW", "slot": 2, "sequence": 6, "mtime": ldc.J2000_UNIX + 10.0}]
    assert ldc.span_j2000(rows, {2}) == (96, 105)
    assert ldc.span_j2000(rows, {2}, sequence=6) == (6, 12)
    assert ldc.span_j2000(rows, {9}) == (0, 0)
