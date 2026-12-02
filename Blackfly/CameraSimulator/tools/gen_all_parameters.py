#!/usr/bin/env python3
"""Make test/int/all_parameters.json: every camera parameter of CameraManager off its default.

Rule (SDD, Tests, AllParameters): a numeric parameter gets its power-up value plus one register
increment (minus one at the maximum); an enumerated one its next entry; a boolean the other value.

Inputs, all on the branches of this repository, none of them vendor material:
  CameraParams.fppi and CameraFeatureTypes.fpp of Blackfly/CameraManager (branch campaign/CamMgr),
  blackfly_regtable.json and the reference camera's register snapshot of Blackfly/pathfinder.

Usage: gen_all_parameters.py CameraParams.fppi CameraFeatureTypes.fpp blackfly_regtable.json regsnap.txt
"""
import json
import os
import re
import sys

NOT_FEATURES = ("ACK_TIMEOUT", "IMAGE_TIMEOUT")  # CameraManager's own settings


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    params_text = open(sys.argv[1], encoding="utf-8").read()
    types_text = open(sys.argv[2], encoding="utf-8").read()
    features = {f["name"]: f for f in json.load(open(sys.argv[3], encoding="utf-8"))["features"]}
    by_name = {}
    by_address = {}
    for match in re.finditer(r"^get (\S+) @0x([0-9a-f]+) = (-?\d+) ", open(sys.argv[4], encoding="utf-8").read(), re.M):
        by_name[match.group(1)] = int(match.group(3))
        by_address[int(match.group(2), 16)] = int(match.group(3))
    enums = {name: body.split() for name, body in re.findall(r"enum (\w+) \{([^}]*)\}", types_text)}
    parameters = []
    not_set = []
    for feature_text, name, kind in re.findall(r"@ Camera feature `([^`]+)`[^\n]*\nparam (\w+): (\w+)", params_text):
        if name in NOT_FEATURES:
            continue
        selector = re.match(r"(\w+)\[(\w+)\]", feature_text)
        feature_name = selector.group(1) if selector else feature_text
        feature = features.get(feature_name)
        address = None
        if feature and "reg" in feature.get("value", {}):
            register = feature["value"]["reg"]
            address = register["address"]
            for variant in register.get("variants", []):
                if selector and selector.group(2) in variant["selector"].values():
                    address = variant["address"]
        raw = by_address.get(address)
        measured = raw is not None
        if raw is None and address is not None:
            # no measured power-up value: the simulator powers such a feature up as zero, an enumeration as its
            # first entry, and checks no range
            raw = feature["entries"][0]["value"] if feature.get("entries") else 0
        if raw is None:
            not_set.append([name, "no register in the table"])
            continue
        if kind == "bool":
            parameters.append([name, raw == 0])
        elif kind in enums:
            entries = {entry["value"]: entry["name"] for entry in feature.get("entries", [])}
            names = enums[kind]
            if entries.get(raw) not in names:
                not_set.append([name, "power-up entry not in the model"])
                continue
            parameters.append([name, names[(names.index(entries[raw]) + 1) % len(names)]])
        elif kind in ("U32", "F64"):
            increment = by_name.get(feature_name + ".inc", 1)
            maximum = by_name.get(feature_name + ".max")
            moved = raw - increment if (maximum is not None and raw + increment > maximum) else raw + increment
            minimum = by_name.get(feature_name + ".min")
            if maximum is not None and minimum is not None and not measured:
                moved = min(minimum, maximum) + increment  # a selector variant the snapshot does not hold
            if maximum is not None and minimum is not None and not min(minimum, maximum) <= moved <= max(minimum, maximum):
                not_set.append([name, "range %d to %d holds one value" % (minimum, maximum)])
                continue
            conv = feature["value"].get("conv", {"kind": "identity"})
            if kind == "U32" or (conv["kind"] == "identity" and measured):
                value = moved if kind == "U32" else float(moved)
            elif not measured:
                value = 1.0  # conversion registers not measured either: one unit above the zero power-up value
            elif conv["kind"] == "reciprocal" and moved != 0:
                value = by_address[conv["numerator"]["address"]] / moved
            elif conv["kind"] == "fixed_point" and (feature_name + ".fracbits") in by_name:
                value = moved * conv["scale"] / (1 << by_name[feature_name + ".fracbits"])
            elif conv["kind"] == "linear":
                value = moved * conv["scale"]
            elif conv["kind"] == "fixed_point" and by_address.get(conv["fraction_bits"].get("address")) is not None:
                value = moved * conv["scale"] / (1 << by_address[conv["fraction_bits"]["address"]])
            else:
                not_set.append([name, "conversion %s not known to this tool" % conv["kind"]])
                continue
            parameters.append([name, value])
        else:
            not_set.append([name, "type %s" % kind])
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "test", "int", "all_parameters.json")
    with open(out, "w", encoding="ascii") as handle:
        json.dump({"rule": "power-up value plus one register increment; next enumeration entry; other boolean",
                   "parameters": parameters, "not_set": not_set}, handle, indent=1)
        handle.write("\n")
    print("%d parameters, %d not set" % (len(parameters), len(not_set)))


if __name__ == "__main__":
    main()
