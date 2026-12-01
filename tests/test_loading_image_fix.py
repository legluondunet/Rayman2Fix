"""Tests for the scoped GameFrame LFB loading art correction."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest
from tools.gameframe.apply_loading_image_fix import install, MODULE
from tools.gameframe.apply_render_probe import COMPANION_QUEUE

class LoadingImageFixTests(unittest.TestCase):
    def fixtures(self, root):
        base = pathlib.Path(root)/"wrappers/glide/src"
        (base/"api").mkdir(parents=True)
        (base/"render").mkdir(parents=True)
        (base/"lib.rs").write_text("#[cfg(windows)]\nmod render_probe;\n")
        (base/"cmd.rs").write_text("    pub rgba: Vec<u8>,\n    /// Through the pixel pipeline\n")
        (base/"api/lfb.rs").write_text(
            "    let alpha = if l.bypass { 0xff } else { l.constant_alpha };\n"
            "    let mut rgba_out = Vec::with_capacity((x1 - x0) * (y1 - y0) * 4);\n"
            "                    let mut c = rgba(l.mode, l.format, v, alpha);\n"
            "    Some(LfbImage { x: x0 as u32, y: y0 as u32, w: (x1 - x0) as u32, h: (y1 - y0) as u32, rgba: rgba_out, pipeline: !l.bypass })\n")
        (base/"render/mod.rs").write_text(
            "        let same = g.lfb_size == (img.w, img.h);\n"
            "img.rgba.as_ptr().cast());\n"
            "img.rgba.as_ptr().cast());\n"
            "let filter = if crate::config::get().lfb_linear { LINEAR } else { NEAREST };\n"
            "            let (x, y) = (img.x as f32, img.y as f32);\n"
            '            (gl.Uniform4f)(p.loc("uRect"), x, y, x + img.w as f32, y + img.h as f32);\n'
            "            (gl.ColorMask)(1, 1, 1, 1);\n"
            "            (gl.DrawArrays)(0x0005, 0, 4);\n"
            "                    unsafe { g.frame.present(&g.gl, &g.programs.present, self.state.gamma, cw, ch, g.dc) };\n"
            "    unsafe fn clear(&mut self, color: u32, alpha: u32, depth: u32) {\n"
            "            Open { width, height, out, hwnd } => {\n")
        return base

    def test_strict_scoping_color_order_and_centered_canvas(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = self.fixtures(tmp)
            install(pathlib.Path(tmp))
            self.assertIn("mod loading_image_fix;",(base/"lib.rs").read_text())
            self.assertIn("mod loading_art_source;",(base/"lib.rs").read_text())
            self.assertTrue((base/"loading_art_source.rs").is_file())
            lfb=(base/"api/lfb.rs").read_text()
            self.assertIn("if loading_art",lfb)
            self.assertIn("rgba_argb(l.mode, v, alpha)",lfb)
            self.assertIn("four_three_loading: loading_art",lfb)
            self.assertIn("!l.bypass",lfb)
            renderer=(base/"render/mod.rs").read_text()
            self.assertIn("loading_image_fix::rect",renderer)
            self.assertIn("loading_art_source::restore(&img.rgba, img.w, img.h, !img.pipeline)",renderer)
            self.assertEqual(renderer.count("upload.as_ptr().cast());"),2)
            self.assertIn("if img.four_three_loading",renderer)
            self.assertIn("Clear)(COLOR_BUFFER_BIT)",renderer)
            self.assertIn("img.four_three_loading || crate::config::get().lfb_linear",renderer)
            self.assertIn("img.four_three_loading && !g.frame.front",renderer)
            self.assertIn("render_probe::loading_drawn(g.frame.ow, g.frame.oh)",renderer)
            self.assertIn("render_probe::loading_source(&source_report, &img.rgba, img.w, img.h)",renderer)
            self.assertIn("render_probe::loading_presented()",renderer)
            self.assertNotIn("thread::sleep",renderer)
            self.assertIn("loading_image_fix::before_present();",renderer)
            self.assertIn("render_probe::loading_skipped(skipped)",renderer)
            self.assertIn("Rayman2Fix_LoadingSkipPadDown",MODULE)
            self.assertIn("remaining.min(Duration::from_millis(8))",MODULE)
            self.assertIn("if !candidate { SKIP.with",MODULE)
            self.assertIn("loading_image_fix::after_present();",renderer)
            self.assertIn("loading_image_fix::cancel_candidate();",renderer)
            self.assertIn("loading_image_fix::reset();",renderer)
            self.assertIn("render_probe::loading_cancelled();",renderer)
            self.assertIn("period.saturating_sub(d)",MODULE)
            self.assertIn("RAYMAN2FIX_LOADING_TRANSITION_DURATION",MODULE)
            self.assertIn("format == COLORFORMAT_ABGR",MODULE)
            self.assertIn("mode == LFB_565",MODULE)
            self.assertIn("x1 == w && y1 == h",MODULE)
            self.assertIn("w == 1024 && h == 768",MODULE)
            # 1920x1080: 4:3 canvas is 1440 px wide, 240 px margins.
            factor=(1024/768)/(1920/1080)
            self.assertAlmostEqual(factor, 0.75)
            self.assertEqual(1920*(1-factor)/2,240)
            with self.assertRaises(SystemExit):
                install(pathlib.Path(tmp))

    @unittest.skipUnless(shutil.which("rustc"), "Rust compiler unavailable")
    def test_rust_cadence_and_geometry(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=pathlib.Path(tmp)
            (root/"loading_image_fix.rs").write_text(MODULE,encoding="utf-8")
            (root/"harness.rs").write_text(
                "mod consts {pub const COLORFORMAT_ABGR:u32=1;pub const LFB_565:u32=0;}\n"
                "mod loading_image_fix;\nmod loading_art_source;\n",encoding="utf-8")
            shutil.copyfile(pathlib.Path(__file__).resolve().parents[1]/"tools/gameframe/loading_art_source.rs",root/"loading_art_source.rs")
            binary=root/"loading-tests"
            subprocess.run(["rustc","--edition=2021","--test",str(root/"harness.rs"),"-o",str(binary)],check=True)
            subprocess.run([str(binary)],check=True)

    @unittest.skipUnless(shutil.which("rustc"), "Rust compiler unavailable")
    def test_rust_companion_motion_and_first_frame_geometry(self):
        # Compile the exact production pure helpers and their embedded
        # Rust tests, independently of the Win32 renderer and queue.
        start = COMPANION_QUEUE.index("#[derive(Default)]\nstruct CompanionMotion")
        end = COMPANION_QUEUE.index("thread_local! {", start)
        offset_start = COMPANION_QUEUE.index("fn companion_offset(")
        offset_end = COMPANION_QUEUE.index("pub fn end_companion(", offset_start)
        tests_start = COMPANION_QUEUE.index("#[cfg(test)]\nmod companion_tests")
        source = (COMPANION_QUEUE[start:end] +
                  COMPANION_QUEUE[offset_start:offset_end] +
                  COMPANION_QUEUE[tests_start:])
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            (root/"companion.rs").write_text(source, encoding="utf-8")
            binary = root/"companion-tests"
            subprocess.run(["rustc","--edition=2021","--test",str(root/"companion.rs"),"-o",str(binary)],check=True)
            subprocess.run([str(binary)],check=True)

    def test_upstream_drift_aborts_without_writing(self):
        with tempfile.TemporaryDirectory() as tmp:
            base=self.fixtures(tmp)
            (base/"render/mod.rs").write_text("upstream changed\n")
            with self.assertRaises(SystemExit):
                install(pathlib.Path(tmp))
            self.assertNotIn("loading_image_fix",(base/"lib.rs").read_text())

if __name__=="__main__":
    unittest.main()
