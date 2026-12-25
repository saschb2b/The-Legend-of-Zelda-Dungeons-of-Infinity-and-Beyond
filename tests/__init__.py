import sys
from pathlib import Path

# The tools import each other by name.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
