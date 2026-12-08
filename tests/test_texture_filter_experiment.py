import pathlib
import tempfile
import unittest
from tools.gameframe.apply_texture_filter_experiment import install, RULES, MODULE

class TextureFilterExperimentTests(unittest.TestCase):
    def fixture(self, root):
        src=pathlib.Path(root)/"wrappers/glide/src"
        for path,old,_ in RULES:
            p=src/path
            p.parent.mkdir(parents=True,exist_ok=True)
            with p.open("a",encoding="utf-8") as f:
                f.write(old+"\n")
        (src/"render_probe.rs").write_text("fn line(message: &str) {}\n")
        return src
    def test_scoped_dispatch_and_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            src=self.fixture(tmp)
            install(pathlib.Path(tmp))
            self.assertIn("TextureWorldTriangle",(src/"cmd.rs").read_text())
            self.assertIn("self.texture_world != world",(src/"render/mod.rs").read_text())
            self.assertIn("effective_min",(src/"render/state.rs").read_text())
            self.assertIn("if m==Mode::Native{return native;}",MODULE)
            self.assertIn("if apply{max}else{1.0}",MODULE)
            self.assertIn("src.info.format==0xa",MODULE)
            with self.assertRaises(SystemExit):
                install(pathlib.Path(tmp))
    def test_anchor_failure_no_mutation(self):
        with tempfile.TemporaryDirectory() as tmp:
            src=self.fixture(tmp)
            (src/"gl.rs").write_text("changed")
            old=(src/"cmd.rs").read_text()
            with self.assertRaises(SystemExit):
                install(pathlib.Path(tmp))
            self.assertEqual((src/"cmd.rs").read_text(),old)
            self.assertFalse((src/"texture_filter_experiment.rs").exists())
