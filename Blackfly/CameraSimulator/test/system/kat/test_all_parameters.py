"""The parameter commands of L2-2 (tests/test_L2_2.py) are the entries of test/int/all_parameters.json, in order."""
import ast
import json
import re
from pathlib import Path

SYSTEM = Path(__file__).resolve().parents[1]


def test_sends_equal_json():
    with open(SYSTEM.parent / "int" / "all_parameters.json", "r", encoding="ascii") as handle:
        want = [(name, value) for name, value in json.load(handle)["parameters"]]
    text = (SYSTEM / "tests" / "test_L2_2.py").read_text(encoding="ascii")
    sent = [(name, ast.literal_eval(value)) for name, value in re.findall(r'send\("camera1\.(\w+)_PRM_SET", \[(.+?)\]\)', text)]
    # CS-A1: three entries of the file are refused by the simulator by design (SDD Table 3 and Limits: a format not
    # rendered, a test pattern and a shutter mode not available at power-up); the test sends the next entry the simulator accepts
    for name, refused, sent_instead in (("PIXEL_FORMAT", "BayerGB8", "Mono8"),
                                        ("TEST_PATTERN", "Increment", "SensorTestPattern"),
                                        ("SHUTTER_MODE", "Rolling", "Global")):
        assert (name, refused) in want
        want[want.index((name, refused))] = (name, sent_instead)
    assert sent == want
    assert len(want) == 69
