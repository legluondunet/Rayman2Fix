import pathlib
import tempfile
import unittest
from tools.gameframe.apply_texture_sampling_probe import ANCHOR, PROBE, install

class TextureSamplingProbeTests(unittest.TestCase):
    def fixture(self, root):
        src = pathlib.Path(root) / "wrappers/glide/src"
        (src / "render").mkdir(parents=True)
        state, probe = src / "render/state.rs", src / "render_probe.rs"
        state.write_text(ANCHOR + "\n")
        probe.write_text("fn active() -> bool { true }\nfn line(message: &str) {}\n")
        return state, probe

    def test_patch_preserves_native_filter_and_bounds_probe(self):
        with tempfile.TemporaryDirectory() as root:
            state, probe = self.fixture(root)
            install(pathlib.Path(root))
            self.assertEqual(state.read_text().count(ANCHOR), 1)
            self.assertIn("crate::render_probe::texture_sampling", state.read_text())
            self.assertIn("if !active() { return; }", PROBE)
            self.assertIn("seen.total >= 512", PROBE)
            self.assertIn("seen.keys.len() >= 48", PROBE)
            self.assertNotIn("TexParameter", PROBE)
            with self.assertRaises(SystemExit):
                install(pathlib.Path(root))

    def test_anchor_mismatch_refused_without_writes(self):
        with tempfile.TemporaryDirectory() as root:
            state, probe = self.fixture(root)
            state.write_text("changed")
            before = probe.read_text()
            with self.assertRaises(SystemExit):
                install(pathlib.Path(root))
            self.assertEqual(probe.read_text(), before)
            self.assertEqual(state.read_text(), "changed")
