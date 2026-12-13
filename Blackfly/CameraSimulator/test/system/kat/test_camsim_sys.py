"""Known-answer tests of the named checks of tests/camsim_sys.py: each with a passing and a failing row set."""
import copy

import camsim_sys as sys_checks


class Event:
    def __init__(self, text):
        self.text = text


class Window:
    def __init__(self, events):
        self._events = events

    def events(self, name):
        return [Event(t) for t in self._events.get(name, [])]


class H:
    """The part of the harness handle a check reads: evidence rows per action and the events of the window."""
    def __init__(self, rows=None, events=None):
        self._rows = rows or {}
        self.window = Window(events or {})

    def evidence(self, action):
        return self._rows.get(action, [])


def holds(check, rows=None, events=None):
    return check(H(rows, events))[0]


def changed(rows, action, index, **fields):
    out = copy.deepcopy(rows)
    out[action][index].update(fields)
    return out


SHA = sys_checks.SIMULATOR_SHA256
EVENTS = {"version.ProjectVersion": ["Project Version: [5fc2c8a]"], "version.FrameworkVersion": ["Framework Version: [433db6e]"],
          "version.LibraryVersions": ["Library Versions: [fprime-devices@9706f37]"]}
IDENTITY = {"provenance": [{"describe": {"project": "5fc2c8a", "framework": "433db6e"}}],
            "camsim_provenance": [{"kind": "simulator", "slot": 1, "pid": 5, "sha256": SHA},
                                  {"kind": "image", "describe": "9706f37", "sha256": SHA}]}


def test_versions():
    assert holds(sys_checks.versions, IDENTITY, EVENTS)
    assert not holds(sys_checks.versions, IDENTITY, dict(EVENTS, **{"version.ProjectVersion": ["Project Version: [5fc2c8a-dirty]"]}))
    assert not holds(sys_checks.versions, IDENTITY, dict(EVENTS, **{"version.FrameworkVersion": []}))
    assert not holds(sys_checks.versions, {}, EVENTS)
    assert holds(sys_checks.library_version, IDENTITY, EVENTS)
    assert not holds(sys_checks.library_version, IDENTITY, dict(EVENTS, **{"version.LibraryVersions": ["Library Versions: [fprime-devices@deadbee]"]}))
    assert not holds(sys_checks.library_version, {}, EVENTS)
    two = dict(EVENTS, **{"version.LibraryVersions": [EVENTS["version.LibraryVersions"][0][:-1] + ", other@1234567]"]})
    assert holds(sys_checks.library_version, IDENTITY, two)


def test_simulator_binaries():
    assert holds(sys_checks.simulator_binaries([1]), IDENTITY)
    assert not holds(sys_checks.simulator_binaries([1]), changed(IDENTITY, "camsim_provenance", 0, sha256="cd" * 32))
    assert not holds(sys_checks.simulator_binaries([1]), changed(IDENTITY, "camsim_provenance", 1, sha256="cd" * 32))
    assert not holds(sys_checks.simulator_binaries([1]), {"camsim_provenance": [dict(r, sha256="cd" * 32) for r in IDENTITY["camsim_provenance"]]})
    assert not holds(sys_checks.simulator_binaries([1, 2]), IDENTITY)  # no row of slot 2
    assert not holds(sys_checks.simulator_binaries([1]), {"camsim_provenance": IDENTITY["camsim_provenance"][:1]})  # no image row


LOG = {"kind": "log", "slot": 1, "pid": 5, "present": True, "alive": True, "first_line": "START slot 1 socket x zip - wall 1000.5",
       "wall": 1000.5, "messages": 160, "problem_count": 0, "problems": [], "frames": 6, "leaders": 6, "starts_accepted": 1,
       "stop_seen": True, "leaders_after_stop": 0}
LOGS = {"camsim_logs": [dict(LOG)], "restart": [{"kind": "restart", "start_unix": 1001.0}]}


def test_simulators_ran():
    check = sys_checks.simulators_ran([1])
    assert holds(check, LOGS)
    assert not holds(check, changed(LOGS, "camsim_logs", 0, wall=900.0))  # the log of an earlier restart
    assert not holds(check, changed(LOGS, "camsim_logs", 0, wall=None))
    assert not holds(check, changed(LOGS, "camsim_logs", 0, alive=False))
    assert not holds(check, changed(LOGS, "camsim_logs", 0, first_line="START slot 2 socket x zip - wall 1000.5"))
    assert not holds(check, changed(LOGS, "camsim_logs", 0, present=False))
    assert not holds(check, {"camsim_logs": LOGS["camsim_logs"]})  # no restart row
    assert not holds(sys_checks.simulators_ran([1], "restart_twelve_simulators"), LOGS)


def test_log_checks():
    for check, field, bad in ((sys_checks.logs_clean([1]), "problem_count", 1), (sys_checks.spoken_to([1]), "messages", 0),
                              (sys_checks.frames_sent(1), "frames", 0), (sys_checks.start_accepted(1), "starts_accepted", 0),
                              (sys_checks.no_leader_after_stop(1), "leaders_after_stop", 1),
                              (sys_checks.no_leader_after_stop(1), "stop_seen", False)):
        assert holds(check, LOGS), field
        assert not holds(check, changed(LOGS, "camsim_logs", 0, **{field: bad})), field
        assert not holds(check, {}), field
    quiet = changed(LOGS, "camsim_logs", 0, frames=0, leaders=0)
    assert holds(sys_checks.no_frames(1), quiet)
    assert not holds(sys_checks.no_frames(1), changed(quiet, "camsim_logs", 0, frames=6))
    assert not holds(sys_checks.no_frames(1), changed(quiet, "camsim_logs", 0, leaders=1))
    assert not holds(sys_checks.no_frames(1), {})
    assert holds(sys_checks.logs_clean([1]), changed(LOGS, "camsim_logs", 0, messages=0))  # problems only


A = [0x0800, 0x81084, 4, 0, 0, 0]
B = [0x0802, 0xC0004, 4, 0, 0, 1]
TRACES = {"control_traces": [{"kind": "trace", "slot": 1, "exchanges": [A, B], "starts": [[0, 0, 162, 1]]},
                             {"kind": "trace", "slot": 0, "exchanges": [A, B], "starts": [[0, 0, 162, 1]]},
                             {"kind": "reference", "exchanges": [A, B]}]}


def test_trace_checks():
    assert sys_checks.differences([A, B], [list(A), list(B)]) == []
    assert len(sys_checks.differences([A, B], [A])) == 1
    for field, value in ((0, 0x0800), (1, 0xC0024), (2, 8), (3, 1), (4, 0x8006), (5, 0)):  # each kept field is compared
        other = list(B)
        other[field] = value
        assert len(sys_checks.differences([A, B], [A, other])) == 1, field
        differing = changed(TRACES, "control_traces", 0, exchanges=[A, other])
        assert not holds(sys_checks.trace_equals_file(1), differing), field
        assert not holds(sys_checks.trace_equals_slot(1, 0), differing), field
    assert holds(sys_checks.trace_equals_file(1), TRACES) and holds(sys_checks.trace_equals_slot(1, 0), TRACES)
    assert not holds(sys_checks.trace_equals_file(1), changed(TRACES, "control_traces", 0, exchanges=[A]))
    assert not holds(sys_checks.trace_equals_file(1), {"control_traces": TRACES["control_traces"][:2]})  # no reference row
    assert not holds(sys_checks.trace_equals_slot(1, 0), {"control_traces": TRACES["control_traces"][:1]})
    empty = changed(changed(TRACES, "control_traces", 0, exchanges=[]), "control_traces", 2, exchanges=[])
    assert not holds(sys_checks.trace_equals_file(1), empty)  # two empty traces are no evidence


def test_start_within():
    check = sys_checks.start_within(1)
    assert holds(check, TRACES)
    assert holds(check, changed(TRACES, "control_traces", 0, starts=[[0, 0, 250, 1]]))
    for bad in ([[0, 0, 251, 1]], [[0, 0, 100, 0]], [[1, 0, 100, 1]], [[0, 0x8006, 100, 1]], [], [[0, 0, 1, 1], [0, 0, 1, 1]]):
        assert not holds(check, changed(TRACES, "control_traces", 0, starts=bad)), bad
    assert not holds(check, {})


def product(slot, which, block, **fields):
    info = {"slot": slot, "width": 800, "height": 400, "pixelFormatCode": 0x01080009, "blockId": block,
            "cameraTimestamp": 98765432123456789}
    row = {"kind": "product", "slot": slot, "which": which, "info": info, "bytes": 320000, "character_height": 70,
           "stamp": sys_checks.stamp_of(slot, block, 98765432123456789)}
    row.update(fields)
    return row


PRODUCTS = {"camsim_products": [product(0, "first", 0), product(0, "last", 5), product(1, "first", 0), product(1, "last", 5),
                                {"kind": "pair", "a": 0, "b": 1, "same_size": True, "fraction": 0.25}]}


def test_stamp_of():
    assert sys_checks.stamp_of(7, 1234567890123, 98765432123456789) == ["SLOT 7", "IDX 567890123", "T 8765432.123"]


def test_product_checks():
    slots = [0, 1]
    checks = (sys_checks.products_of(slots), sys_checks.stamps_read(slots), sys_checks.characters_high(slots),
              sys_checks.pairs_differ(slots), sys_checks.products_whole(1))
    for check in checks:
        assert holds(check, PRODUCTS)
        assert not holds(check, {})
    of, stamps, high, pairs, whole = checks
    assert holds(sys_checks.same_size(0, 1), PRODUCTS)
    assert not holds(sys_checks.same_size(0, 1), {})
    assert not holds(sys_checks.same_size(0, 1), {"camsim_products": PRODUCTS["camsim_products"][:2]})
    half = dict(PRODUCTS["camsim_products"][0]["info"], width=PRODUCTS["camsim_products"][0]["info"]["width"] // 2)
    assert not holds(sys_checks.same_size(0, 1), changed(PRODUCTS, "camsim_products", 0, info=half))
    missing = {"camsim_products": PRODUCTS["camsim_products"][:3] + PRODUCTS["camsim_products"][4:]}
    assert not holds(of, missing) and not holds(stamps, missing) and not holds(high, missing) and not holds(whole, missing)
    assert not holds(sys_checks.products_of([0]), PRODUCTS)  # a product of a slot not asked for
    unread = {"camsim_products": PRODUCTS["camsim_products"] + [{"kind": "unread", "path": "x", "error": "y"}]}
    assert not holds(of, unread) and not holds(whole, unread)
    assert not holds(stamps, changed(PRODUCTS, "camsim_products", 2, stamp=["SLOT 2", "IDX 000000000", "T 8765432.123"]))
    assert holds(high, changed(PRODUCTS, "camsim_products", 2, character_height=64))
    assert not holds(high, changed(PRODUCTS, "camsim_products", 2, character_height=63))
    assert not holds(pairs, changed(PRODUCTS, "camsim_products", 4, fraction=0.2499))
    three = {"camsim_products": [{"kind": "pair", "a": a, "b": b, "same_size": True, "fraction": 0.5} for a, b in ((0, 1), (0, 2), (1, 2))]}
    assert holds(sys_checks.pairs_differ([0, 1, 2]), three)
    assert not holds(sys_checks.pairs_differ([0, 1, 2]), {"camsim_products": three["camsim_products"][:2]})  # one pair of three missing
    other = dict(PRODUCTS["camsim_products"][0]["info"], slot=1)
    assert not holds(of, changed(PRODUCTS, "camsim_products", 0, info=other))  # the header names another slot than the file
    assert not holds(pairs, changed(PRODUCTS, "camsim_products", 4, same_size=False, fraction=None))
    assert not holds(whole, changed(PRODUCTS, "camsim_products", 3, bytes=319999))
    packed = copy.deepcopy(PRODUCTS)
    for row in packed["camsim_products"][2:4]:
        row["info"]["pixelFormatCode"] = 0x010A0058  # BayerRG10p: 10 bits a pixel
    assert not holds(whole, packed)
    for row in packed["camsim_products"][2:4]:
        row["bytes"] = 400000
    assert holds(whole, packed)
