import runpy
import sys
from pathlib import Path

build_dir = Path(__file__).resolve().parent / "build"
sys.path.insert(0, str(build_dir))

runpy.run_module('ui.main', run_name='__main__')