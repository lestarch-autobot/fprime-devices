"""Makes camsim_sys importable by the tests of this directory."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
