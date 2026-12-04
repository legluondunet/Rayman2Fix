"""Test the timing accumulator as real Rust, independent of WGL/game assets."""
import importlib.util
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("render_probe_patch", ROOT / "tools/gameframe/apply_render_probe.py")
patch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patch)

class FrameTimingTests(unittest.TestCase):
    def test_rust_accumulator(self):
        with tempfile.TemporaryDirectory() as d:
            source = pathlib.Path(d) / "frame_timing.rs"
            executable = pathlib.Path(d) / "frame_timing_tests"
            source.write_text(patch.TIMING_MODULE, encoding="utf-8")
            subprocess.run(["rustc", "--edition=2021", "--test", str(source), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)

if __name__ == "__main__":
    unittest.main()
