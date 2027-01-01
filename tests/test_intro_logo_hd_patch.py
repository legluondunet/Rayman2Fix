"""Ensure optional user-supplied logo never changes unrecognized GameFrame textures."""
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest
from tools.gameframe.apply_intro_logo_hd import install,MODULE

class PinnedIntroLogoHDTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("rustc"), "Rust compiler unavailable")
    def test_logo_diagnostics_respect_session_logging(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            game = root / "game"
            game.mkdir()
            source = root / "logo.rs"
            source.write_text(MODULE + """
fn main() {
    for _ in 0..2 {
        observe_source(64, 128, 11, 7);
        observe_source(32, 32, 12, 1);
        assert!(replacement(32, 32, 12, &[128u8; 4096]).is_none());
    }
}
""", encoding="utf-8")
            exe = root / ("logo.exe" if os.name == "nt" else "logo")
            subprocess.run(["rustc", "--edition=2021", str(source), "-o", str(exe)], check=True)
            log = root / "Rayman2Fix.log"
            previous = b"previous session\r\n"
            # Each game process reads its own logging flag once.
            for flag in ("0", None, "invalid", "1"):
                with self.subTest(flag=flag):
                    env = os.environ.copy()
                    env.pop("RAYMAN2FIX_GLIDE_PROBE", None)
                    if flag is not None:
                        env["RAYMAN2FIX_GLIDE_PROBE"] = flag
                    log.unlink(missing_ok=True)
                    subprocess.run([str(exe)], cwd=game, env=env, check=True)
                    self.assertFalse(log.exists())
                    log.write_bytes(previous)
                    subprocess.run([str(exe)], cwd=game, env=env, check=True)
                    data = log.read_bytes()
                    if flag != "1":
                        self.assertEqual(data, previous)
                    else:
                        self.assertTrue(data.startswith(previous))
                        lines = data[len(previous):].splitlines()
                        self.assertEqual(len(lines), 3)
                        self.assertIn(b"renderer hook ACTIVE", lines[0])
                        self.assertIn(b"observed source texture", lines[1])
                        self.assertIn(b"first 32x32 format-12 source", lines[2])

    def fixture(self,root):
        base=pathlib.Path(root)/"wrappers/glide/src"
        (base/"render").mkdir(parents=True)
        (base/"lib.rs").write_text("#[cfg(windows)]\nmod loading_image_fix;\n")
        (base/"render/textures.rs").write_text(
            "            for (k, (lod, &(a, b))) in levels.zip(&t.ranges).enumerate() {\n"
            "                    Ok(img) => unsafe {\n"
            "                        (gl.TexImage2D)(TEXTURE_2D, k as i32, RGBA8 as i32, lw as i32, lh as i32, 0, RGBA, UNSIGNED_BYTE, img.pixels.as_ptr().cast());\n"
            "                    },\n")
        return base
    def test_unknown_textures_preserve_original_upload(self):
        with tempfile.TemporaryDirectory() as tmp:
            base=self.fixture(tmp)
            install(pathlib.Path(tmp))
            contents=(base/"render/textures.rs").read_text()
            self.assertIn("crate::intro_logo_hd::replacement",contents)
            self.assertIn("let hd_chain_ok=",contents)
            self.assertIn("levels.clone().all",contents)
            self.assertIn("let mut hd_tile:Option<Vec<u8>>=None",contents)
            self.assertIn("crate::intro_logo_hd::mip_from_hd(base,lw,lh)",contents)
            self.assertIn("(lw*4) as i32,(lh*4) as i32",contents)
            self.assertNotIn("t.ranges.len()==1",contents)
            self.assertIn("crate::intro_logo_hd::observe_source",contents)
            self.assertIn("if let Some(pixels)",contents)
            self.assertIn("else",contents)
            self.assertIn("img.pixels.as_ptr().cast()",contents)
            self.assertIn("const TITLE_HASHES:[u64;18]",MODULE)
            self.assertIn('cwd.parent()?.join("mods").join("textures").join("logo.rgba")',MODULE)
            self.assertNotIn('Rayman2Fix_logo_hd.rgba',MODULE)
            self.assertIn("let n=17-index;",MODULE)
            self.assertIn("TILE-1-y",MODULE)
            self.assertIn("R2LOGOHD",MODULE)
            self.assertIn("pub fn compatible_mip",MODULE)
            self.assertIn("pub fn mip_from_hd",MODULE)
            self.assertIn("alpha_downsample_preserves_color_at_transparent_edges",MODULE)
            self.assertIn("renderer hook ACTIVE",MODULE)
            self.assertIn("recognized source logo tile but HD atlas",MODULE)
            self.assertIn("first 32x32 format-12 source is not",MODULE)
            with self.assertRaises(SystemExit):
                install(pathlib.Path(tmp))
    def test_unpinned_upstream_rejected_atomically(self):
        with tempfile.TemporaryDirectory() as tmp:
            base=self.fixture(tmp)
            before=(base/"lib.rs").read_text()
            (base/"render/textures.rs").write_text("changed upstream")
            with self.assertRaises(SystemExit):
                install(pathlib.Path(tmp))
            self.assertEqual(before,(base/"lib.rs").read_text())
            self.assertFalse((base/"intro_logo_hd.rs").exists())

if __name__=="__main__":unittest.main()
