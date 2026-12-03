#!/usr/bin/env python3
"""Development-time generator of RegisterTable.cpp for CameraSimulator.

Inputs (all already in this repository, none is vendor material):
  ../pathfinder/genicam/blackfly_regtable.json   generated register table
  ../pathfinder/truth/regsnap-01908168.txt       power-up values of the reference camera
  ../pathfinder/truth/02-bootstrap-01908168.trace  bootstrap register bytes
The committed table is made from the JSON of branch campaign/regtable @ bf327cd (142 features), the one
CameraManager's model is generated from, not from the older JSON of this branch. Run:
  git show bf327cd:Blackfly/pathfinder/genicam/blackfly_regtable.json > /tmp/regtable.json
  python3 tools/gen_registers.py /tmp/regtable.json > RegisterTable.cpp
The input must have the checksum below; any other input is refused, so the committed files can be
made again and compared (git diff shows no change).
  tools/regsnap-power-up-01908168.txt            every register of the table read from the reference
                                                 camera after a DeviceReset (u3vprobe, `0xADDR LEN HEX`); it
                                                 gives the registers the first snapshot does not hold
Features neither snapshot holds (commands, registers the camera refuses to read) power up as zero.
A register with one address per selector entry (JSON `variants`: BalanceRatio[Blue], AasRoi...[Ae]) is
in the table at every address. The snapshot holds the first entry only; the others power up with the
values of the first and are checked against their own range registers.
"""
import hashlib, json, os, re, struct, sys

TABLE_SHA256 = "b87359344493fc5a6a7b245947f3f9c3f5343cf39a12b933acf7558818898765"

HERE = os.path.dirname(os.path.abspath(__file__))
PF = os.path.join(HERE, "..", "..", "pathfinder")
RO, RW, WO = 0, 1, 2
ACC = {"RO": RO, "RW": RW, "WO": WO}
TYPES = {"Integer": 0, "Float": 0, "Enumeration": 1, "Boolean": 2, "Command": 3, "String": 4}
# Bootstrap registers the client may write (USB3 Vision 1.0): user name, timestamp latch,
# SIRM control and transfer sizes. 0x20014 answered WRITE_PROTECT on the reference camera.
BOOT_RW = {0x184: RW, 0x1F8: WO, 0x20004: RW, 0x20018: RW, 0x2001C: RW, 0x20020: RW,
           0x20024: RW, 0x20028: RW, 0x2002C: RW}
# Named addresses the simulator code attaches behaviour to.
NAMED = ["Width", "Height", "OffsetX", "OffsetY", "PixelFormat", "ReverseX", "ReverseY", "PayloadSize",
         "ExposureTime", "AcquisitionFrameRate", "AcquisitionFrameRateEnable",
         "AcquisitionResultingFrameRate", "DeviceLinkThroughputLimit", "AcquisitionStart",
         "AcquisitionStop", "TriggerMode", "TriggerSource", "TriggerSoftware", "TestPattern",
         "IspEnable", "AdcBitDepth", "TransferQueueCurrentBlockCount", "TransferQueueOverflowCount",
         "TestPendingAck", "WidthMax", "HeightMax", "AcquisitionMode", "AcquisitionFrameCount"]

def main():
    # The register table of every exposed camera feature (142) is on branch campaign/regtable; its path is given
    source = sys.argv[1] if len(sys.argv) > 1 else os.path.join(PF, "genicam", "blackfly_regtable.json")
    raw = open(source, "rb").read()
    if hashlib.sha256(raw).hexdigest() != TABLE_SHA256:
        sys.exit("%s is not the register table of campaign/regtable @ bf327cd (sha256 %s)" % (source, TABLE_SHA256))
    table = json.loads(raw)
    regs = {}  # address -> [length, access, signed]
    variant_of = {}  # address of a later selector entry -> address of the first entry
    def walk(o):
        if isinstance(o, dict):
            if "address" in o and "node" in o:
                regs.setdefault(o["address"], [o["length"], ACC[o["access"]], o.get("sign") == "signed"])
                for v in o.get("variants", []):
                    regs.setdefault(v["address"], regs[o["address"]])
                    if v["address"] != o["address"]:
                        variant_of[v["address"]] = o["address"]
            for v in o.values():
                walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)
    walk(table["features"])
    values = {}
    for line in open(os.path.join(PF, "truth", "regsnap-01908168.txt")):
        m = re.match(r'get \S+ @0x([0-9a-f]+) = .*register (0x[0-9a-f]+)\)', line)
        if m:
            a = int(m.group(1), 16)
            values[a] = int(m.group(2), 16).to_bytes(regs[a][0], "little")
            continue
        m = re.match(r'get \S+ @0x([0-9a-f]+) = "(.*)"', line)
        if m:
            a = int(m.group(1), 16)
            values[a] = m.group(2).encode()[:regs[a][0]].ljust(regs[a][0], b"\0")
    first_snapshot = set(values)
    # Registers the first snapshot does not hold: the full read of the reference camera at power-up
    for line in open(os.path.join(HERE, "regsnap-power-up-01908168.txt")):
        a, length, data = line.split(None, 2)
        a = int(a, 16)
        if a in regs and a not in values and not data.startswith("ERROR"):
            raw_value = bytes.fromhex(data.strip())
            if len(raw_value) != regs[a][0] or int(length) != regs[a][0]:
                sys.exit("regsnap-power-up: length of 0x%X" % a)
            values[a] = raw_value
    for a in sorted(variant_of):
        if variant_of[a] in values:
            values.setdefault(a, values[variant_of[a]])
    # Bootstrap bytes from the recorded trace: every successful READMEM is one or more registers.
    last = None
    for line in open(os.path.join(PF, "truth", "02-bootstrap-01908168.trace")):
        if line.startswith("#") or ":" not in line:
            continue
        head, hexbytes = line.split(":", 1)
        data = bytes.fromhex(hexbytes.strip().replace(" ", ""))
        if " OUT " in head:
            last = data
        elif last is not None and len(data) > 12 and data[4:6] == b"\0\0":
            addr, _, count = struct.unpack("<QHH", last[12:24])
            body = data[12:12 + count]
            if addr >= 0x60000000:
                continue
            if addr in (0x20000, 0x28000):  # SIRM, EIRM: blocks of 4-byte registers
                for i in range(0, count, 4):
                    regs.setdefault(addr + i, [4, BOOT_RW.get(addr + i, RO), False])
                    values.setdefault(addr + i, body[i:i + 4])
            else:
                regs.setdefault(addr, [count, BOOT_RW.get(addr, RO), False])
                values.setdefault(addr, body)
    regs.setdefault(0x1F8, [4, WO, False])
    for a, acc in BOOT_RW.items():
        regs[a][1] = acc
    feats, enums = [], []
    named = {}
    role = {}  # address -> feature index (value registers only)
    unmeasured = []
    def variant(o, i):
        # the feature with every register at the address of selector entry i
        if isinstance(o, dict):
            c = {k: variant(v, i) for k, v in o.items() if k != "variants"}
            if "address" in o and len(o.get("variants", [])) > i:
                c["address"] = o["variants"][i]["address"]
            return c
        return [variant(v, i) for v in o] if isinstance(o, list) else o
    features = []
    for f in table["features"]:
        features.append(f)
        entries = f["value"].get("reg", {}).get("variants", [])
        for i in range(1, len(entries)):
            v = variant(f, i)
            v["name"] = "%s[%s]" % (f["name"], "/".join(entries[i]["selector"].values()))
            features.append(v)
    for f in features:
        if "reg" not in f["value"]:
            continue  # constant or formula: no register of its own
        reg = f["value"]["reg"]
        # A feature the reference camera's snapshot does not hold has no measured power-up value, range or
        # implemented flags: it powers up as zero (an enumeration as its first entry), accepts any value
        # (an enumeration any entry) and reads back what was written.
        measured = reg["address"] in values
        def addr(key):
            # A limit that is a formula over another register (a scale) is not a limit register
            if not (measured and key in f and "reg" in f[key]):
                return 0xFFFFFFFF
            if f[key].get("conv", {}).get("kind") == "reciprocal" and reg["address"] not in first_snapshot:
                return 0xFFFFFFFF
            return f[key]["reg"]["address"]
        if not measured:
            unmeasured.append(f["name"])
            if f.get("entries"):
                values[reg["address"]] = f["entries"][0]["value"].to_bytes(reg["length"], "little")
        off = len(enums)
        for e in f.get("entries", []):
            imp, avl = (e.get("implemented"), e.get("available")) if measured else (None, None)
            enums.append((e["value"],
                          imp["address"] if imp and "address" in imp else 0xFFFFFFFF, imp.get("lsb", 0) if imp else 0,
                          avl["address"] if avl and "address" in avl else 0xFFFFFFFF, avl.get("lsb", 0) if avl else 0))
        if f["name"] in NAMED:
            named[f["name"]] = reg["address"]
            for k in ("min", "max", "inc"):
                if addr(k) != 0xFFFFFFFF:
                    named[f["name"] + k.capitalize()] = addr(k)
        if reg["address"] in role:
            continue  # two features on one register: the first one rules
        role[reg["address"]] = len(feats)
        feats.append((f["name"], TYPES[f["type"]], 1 if reg.get("sign") == "signed" else 0,
                      addr("min"), addr("max"), addr("inc"), off, len(enums) - off))
    blob = bytearray()
    rows = []
    for a in sorted(regs):
        length, acc, _ = regs[a]
        v = values.get(a, b"\0" * length)
        rows.append((a, length, acc, role.get(a, 0xFFFF), len(blob)))
        blob += v
    out = sys.stdout
    out.write("// GENERATED by tools/gen_registers.py - do not edit.\n")
    out.write("// Sources: blackfly_regtable.json of campaign/regtable @ bf327cd (sha256 %s),\n" % TABLE_SHA256)
    out.write("// truth/regsnap-01908168.txt, truth/02-bootstrap-01908168.trace\n")
    out.write('#include "Blackfly/CameraSimulator/RegisterTable.hpp"\n\nnamespace Blackfly {\nnamespace CamSim {\n\n')
    out.write("const RegDef REG_DEFS[] = {\n")
    for r in rows:
        out.write("    {0x%08Xu, %d, %d, 0x%04X, %d},\n" % r)
    out.write("};\nconst U32 REG_COUNT = %d;\n\n" % len(rows))
    out.write("const FeatureDef FEATURE_DEFS[] = {\n")
    for f in feats:
        out.write('    {"%s", %d, %d, 0x%08Xu, 0x%08Xu, 0x%08Xu, %d, %d},\n' % f)
    out.write("};\nconst U32 FEATURE_COUNT = %d;\n\n" % len(feats))
    out.write("const EnumDef ENUM_DEFS[] = {\n")
    for e in enums:
        out.write("    {0x%08Xu, 0x%08Xu, %d, 0x%08Xu, %d},\n" % e)
    out.write("};\nconst U32 ENUM_COUNT = %d;\n\n" % len(enums))
    out.write("const U8 POWER_UP[] = {")
    for i, b in enumerate(blob):
        out.write(("\n    " if i % 24 == 0 else "") + "%d," % b)
    out.write("\n};\nconst U32 POWER_UP_SIZE = %d;\n\n}  // namespace CamSim\n}  // namespace Blackfly\n" % len(blob))
    sys.stderr.write("%d features without a measured power-up value: %s\n" % (len(unmeasured), " ".join(unmeasured)))
    with open(os.path.join(HERE, "..", "RegisterAddresses.hpp"), "w") as h:
        h.write("// GENERATED by tools/gen_registers.py - do not edit.\n#ifndef BLACKFLY_CAMSIM_REGISTER_ADDRESSES_HPP\n#define BLACKFLY_CAMSIM_REGISTER_ADDRESSES_HPP\n")
        h.write("#include <Fw/FPrimeBasicTypes.hpp>\nnamespace Blackfly {\nnamespace CamSim {\nnamespace Addr {\n")
        for n in sorted(named):
            h.write("static const U32 %s = 0x%08Xu;\n" % (re.sub(r'(?<!^)(?=[A-Z])', '_', n).upper().replace("_X", "X").replace("_Y", "Y"), named[n]))
        h.write("}  // namespace Addr\n}  // namespace CamSim\n}  // namespace Blackfly\n#endif\n")

main()
