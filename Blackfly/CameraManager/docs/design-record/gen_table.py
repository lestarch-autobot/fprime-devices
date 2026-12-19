#!/usr/bin/env python3
"""Development-time generator of the static register table of CameraManager.

Reads the pathfinder's generated register table (JSON, never the vendor XML) and the
parameter list of gen_model.py, and writes RegisterTableData.cpp:
  FEATURES[]   every feature of the register table
  ENTRIES[]    enumeration entries, in the order of the FPP enumerations
  PARAMETERS[] one row per camera parameter, in parameter (write) order, with the
               addresses of its selector variant resolved
Usage: gen_table.py <blackfly_regtable.json> <CameraManager directory>
"""
import json, re, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_model

NONE = "NO_ADDRESS"
TYPES = {"Integer": "INTEGER", "Float": "FLOAT", "Enumeration": "ENUMERATION", "Boolean": "BOOLEAN",
         "Command": "COMMAND", "String": "STRING"}

def addr(reg, variant):
    """Address of a register node, for a selector entry when it has variants."""
    if reg is None or "address" not in reg:
        return None
    if variant is not None and "variants" in reg:
        hits = [v["address"] for v in reg["variants"] if variant in v["selector"].values()]
        assert len(hits) == 1, (reg["node"], variant)
        return hits[0]
    return reg["address"]

def flag(node, variant):
    """(address, bit) of a flag: a register bit, or the one register bit a formula reads."""
    if node is None:
        return None, None
    if "formula" in node:
        regs = [r for r in node["inputs"].values() if "address" in r]
        if len(regs) != 1:
            return None, None
        node = regs[0]
    if "address" not in node:
        return None, None
    assert node["lsb"] == node["msb"], node
    return addr(node, variant), node["lsb"]

def conversion(feat, variant):
    """(kind, aux address, scale) of the value conversion."""
    conv = feat["value"].get("conv", {"kind": "identity"})
    kind = conv["kind"]
    if kind == "identity":
        return "IDENTITY", None, 1.0
    if kind == "linear":
        return "LINEAR", None, conv["scale"]
    if kind == "fixed_point":
        return "FIXED_POINT", addr(conv["fraction_bits"], variant), conv["scale"]
    if kind == "reciprocal":
        return "RECIPROCAL", addr(conv["numerator"], variant), conv["scale"]
    # value = k * raw / SCALE register: the register is the one the limits are read through
    m = re.fullmatch(r"TO(\*(\d+))?/SCALE", conv.get("from_register", ""))
    if kind == "formula" and m and "min" in feat and "reg" in feat["min"]:
        return "DIVIDED", addr(feat["min"]["reg"], variant), float(m.group(2) or 1)
    return "UNSUPPORTED", None, 1.0

def row(feat, name, variant, entry_offset):
    v = feat["value"]
    reg = v.get("reg")
    a = addr(reg, variant)
    kind, aux, scale = conversion(feat, variant) if reg else ("UNSUPPORTED", None, 1.0)
    flags = [flag(feat.get(key), variant) for key in ("implemented", "available", "locked")]
    # One flag register per feature: the locked flag's, else the available flag's. A flag kept in
    # another register (TestPattern's available flag) is not read.
    held = [f[0] for f in (flags[2], flags[1], flags[0]) if f[0] is not None]
    fa = held[:1]
    bits = ["NO_BIT" if (f[0] is None or f[0] != fa[0]) else str(f[1]) for f in flags]
    whole = reg is None or ("lsb" not in reg)
    little = reg is None or reg.get("endianness", "little") == "little"
    if not (whole and little):
        kind = "UNSUPPORTED"
    x = lambda n: NONE if n is None else "0x%08Xu" % n
    return '    {"%s", FeatureType::%s, %s, %s, %d, %s, Conversion::%s, %s, %r, %s, %s, %s, %s, %du, %d, %d},' % (
        name, TYPES[feat["type"]], "true" if feat["access"] in ("RW", "WO") else "false", x(a),
        reg["length"] if reg else 0, "true" if reg and reg.get("sign") == "signed" else "false", kind, x(aux), scale,
        x(fa[0] if fa else None), bits[0], bits[1], bits[2], feat.get("command_value", 0) or 0,
        entry_offset, len(feat.get("entries", [])))

def glue(out):
    """CameraManagerParams.cpp: parameter value and read-back channel of each PARAMETERS row."""
    get, put = [], []
    for i, (feat, prm, typ, unit, dflt) in enumerate(gen_model.F):
        chan = re.sub(r"\[(\w+)\]", lambda m: "" if m.group(1) == "Ae" else m.group(1), feat)
        if typ.startswith("enum:"):
            g = "static_cast<F64>(this->paramGet_%s(valid).e)" % prm
            w = "this->tlmWrite_%s(static_cast<%s::T>(static_cast<U32>(value)));" % (chan, typ[5:])
        elif typ == "bool":
            g = "this->paramGet_%s(valid) ? 1.0 : 0.0" % prm
            w = "this->tlmWrite_%s(value != 0.0);" % chan
        elif typ == "U32":
            g = "static_cast<F64>(this->paramGet_%s(valid))" % prm
            w = "this->tlmWrite_%s(static_cast<U32>(value));" % chan
        else:
            g = "this->paramGet_%s(valid)" % prm
            w = "this->tlmWrite_%s(value);" % chan
        get.append("        case %d:\n            value = %s;\n            break;" % (i, g))
        put.append("        case %d:\n            %s\n            break;" % (i, w))
    text = """// GENERATED by docs/design-record/gen_table.py - do not edit.
#include "Blackfly/CameraManager/CameraManager.hpp"

namespace Blackfly {

bool CameraManager::parameterValue(U32 index, F64& value) {
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    switch (index) {
%s
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(index));
            break;
    }
    return (valid == Fw::ParamValid::VALID) || (valid == Fw::ParamValid::DEFAULT);
}

void CameraManager::writeReadBack(U32 index, F64 value) {
    switch (index) {
%s
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(index));
            break;
    }
}

}  // namespace Blackfly
""" % ("\n".join(get), "\n".join(put))
    open(out + "/CameraManagerParams.cpp", "w").write(text)

def main(table, out):
    doc = json.load(open(table))
    feats = {f["name"]: f for f in doc["features"]}
    entries, offsets = [], {}
    for f in doc["features"]:
        offsets[f["name"]] = len(entries)
        entries += ['    {"%s", %du},' % (e["name"], e["value"]) for e in f.get("entries", [])]
    lines = ["// GENERATED by docs/design-record/gen_table.py from the register table of device description",
             "// sha256 %s - do not edit." % doc["source"]["sha256"],
             '#include "Blackfly/CameraManager/RegisterTable.hpp"', "", "namespace Blackfly {", "namespace RegisterTable {", "",
             "const EnumEntry ENTRIES[] = {"] + entries + ["};", "",
             "const U32 ENTRY_COUNT = %d;" % len(entries), "", "const Feature FEATURES[] = {"]
    lines += [row(f, f["name"], None, offsets[f["name"]]) for f in doc["features"]]
    lines += ["};", "", "const U32 FEATURE_COUNT = %d;" % len(doc["features"]), "", "const Feature PARAMETERS[] = {"]
    for feat, prm, typ, unit, dflt in gen_model.F:
        base = re.sub(r"\[.*\]", "", feat)
        m = re.search(r"\[(\w+)\]", feat)
        r = row(feats[base], feat, m.group(1) if m else None, offsets[base])
        assert "UNSUPPORTED" not in r and NONE not in r.split(",")[3], feat
        lines.append(r)
    lines += ["};", "", "const U32 PARAMETER_COUNT = %d;" % len(gen_model.F), ""]
    # Write order of a capture start: positions in PARAMETERS, the Linear raw set-up rows first
    names = [p for (_, p, _, _, _) in gen_model.F]
    order = [names.index(n) for n in gen_model.write_order()]
    assert sorted(order) == list(range(len(names)))
    lines += ["const U8 WRITE_ORDER[] = {"]
    lines += ["    " + " ".join("%d," % i for i in order[k:k + 16]) for k in range(0, len(order), 16)]
    lines += ["};", ""]
    first = gen_model.WRITE_FIRST
    lines += ["const U32 WRITE_ROWS_BEFORE_LUT = %d;" % (first.index("BALANCE_RATIO_BLUE") + 1),
              "const U32 WRITE_ROWS_BEFORE_CHUNK = %d;" % (first.index("GAIN") + 1),
              "const U32 EXPOSURE_AUTO_PARAMETER = %d;" % names.index("EXPOSURE_AUTO"),
              "const U32 GAIN_AUTO_PARAMETER = %d;" % names.index("GAIN_AUTO"),
              "const U32 FRAME_RATE_PARAMETER = %d;" % names.index("FRAME_RATE"),
              "const U32 FRAME_RATE_ENABLE_PARAMETER = %d;" % names.index("FRAME_RATE_ENABLE"),
              "const U32 BLACK_LEVEL_PARAMETER = %d;" % names.index("BLACK_LEVEL"),
              "const U32 EXPOSURE_TIME_MIN_ADDRESS = 0x%08Xu;" % feats["ExposureTime"]["min"]["reg"]["address"],
              "const U32 EXPOSURE_TIME_MAX_ADDRESS = 0x%08Xu;" % feats["ExposureTime"]["max"]["reg"]["address"],
              "", "}", "}"]
    open(out + "/RegisterTableData.cpp", "w").write("\n".join(lines) + "\n")
    glue(out)
    print(len(doc["features"]), "features;", len(entries), "entries;", len(gen_model.F), "parameters")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
