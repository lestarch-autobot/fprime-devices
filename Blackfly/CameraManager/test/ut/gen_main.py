#!/usr/bin/env python3
"""Development aid: writes CameraManagerTestMain.cpp from names.txt and the test table of SDD section 8."""
import pathlib
import re
import sys

here = pathlib.Path(__file__).resolve().parent
sdd = (here / "../../docs/sdd.md").read_text()
sources = "".join(p.read_text() for p in here.glob("*.cpp") if p.name != "CameraManagerTestMain.cpp")
rows = {}
for line in sdd.splitlines():
    cells = [c.strip() for c in line.strip().strip("|").split("|")]
    if len(cells) == 3 and re.fullmatch(r"[A-Z][A-Za-z0-9]+", cells[0]) and ("REQ-CamMgr-" in cells[2] or cells[2].startswith("none")):
        rows[cells[0]] = (cells[1], cells[2])
out = [
    "// ======================================================================",
    "// \\title  CameraManagerTestMain.cpp",
    "// \\brief  Unit tests of CameraManager: one test per row of SDD section 8",
    "//         Written by gen_main.py from names.txt and docs/sdd.md",
    "// ======================================================================",
    '#include "CameraManagerTester.hpp"',
    '#include "Fw/Test/UnitTest.hpp"',
    '#include "STest/Random/Random.hpp"',
    "",
]
missing = []
count = 0
for name in (here / "names.txt").read_text().split():
    if ("void CameraManagerTester::%s()" % name) not in sources or name not in rows:
        missing.append(name)
        continue
    comment, requirements = rows[name]
    comment = comment.replace("\\", "\\\\").replace('"', '\\"').replace("`", "")
    out.append("TEST(CameraManager, %s) {" % name)
    for requirement in re.findall(r"REQ-CamMgr-\d+", requirements):
        out.append('    REQUIREMENT("%s");' % requirement)
    out.append('    COMMENT("%s");' % comment)
    out.append("    Blackfly::CameraManagerTester tester;")
    out.append("    tester.%s();" % name)
    out.append("}")
    out.append("")
    count += 1
out += [
    "// Not a test of SDD section 8: prints memory and time figures (--gtest_also_run_disabled_tests)",
    "TEST(CameraManager, DISABLED_Measure) {",
    "    Blackfly::CameraManagerTester tester;",
    "    tester.Measure();",
    "}",
    "",
    "// Component tests CM-1 to CM-3 (SDD section 9): need a camera or a camera process, see test/component/README.md",
    "TEST(CameraManager, DISABLED_BenchCapture) {",
    "    Blackfly::CameraManagerTester::BenchCapture();",
    "}",
    "",
]
# Component tests CM-4 to CM-10 (SDD section 9): against the simulator program, read back with ldc_ground
SIM = [
    ("SimRawGround", "CM-4", ["023", "060", "062"]),
    ("SimFullSizeGround", "CM-5", ["023", "060"]),
    ("SimAutoExposure", "CM-6", ["083", "084"]),
    ("SimLateArrival", "CM-7", ["094", "096", "099", "103"]),
    ("SimRefusal", "CM-8", ["096"]),
    ("SimTwelveSlots", "CM-9", ["001", "023"]),
    ("DISABLED_SimFullRate", "CM-10", ["086"]),
]
for name, row, requirements in SIM:
    out.append("TEST(CameraManagerSim, %s) {" % name)
    for requirement in requirements:
        out.append('    REQUIREMENT("REQ-CamMgr-%s");' % requirement)
    out.append('    COMMENT("Component test %s of SDD section 9.");' % row)
    out.append("    Blackfly::CameraManagerTester::%s();" % name.replace("DISABLED_", ""))
    out.append("}")
    out.append("")
out += [
    "int main(int argc, char** argv) {",
    "    ::testing::InitGoogleTest(&argc, argv);",
    "    STest::Random::seed();",
    "    return RUN_ALL_TESTS();",
    "}",
    "",
]
(here / "CameraManagerTestMain.cpp").write_text("\n".join(out))
print(count, "tests; missing:", missing)
sys.exit(1 if missing else 0)
