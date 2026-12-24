import sys
from pathlib import Path

# Installer modules are shipped side by side and import each other by name. The tools do the same.
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / folder) for folder in ('installer', 'tools', 'tools/patch')]
