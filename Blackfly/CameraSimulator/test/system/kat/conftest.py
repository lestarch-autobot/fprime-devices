"""Makes the modules of ../tests and ../bench importable by the known-answer tests."""
import sys
from pathlib import Path

for name in ("tests", "bench"):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / name))
