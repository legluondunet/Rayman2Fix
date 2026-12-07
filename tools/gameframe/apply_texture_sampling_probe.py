#!/usr/bin/env python3
"""Read-only texture sampling probe for the pinned GameFrame renderer."""
import pathlib
import sys

ANCHOR = "                (gl.TexParameteri)(TEXTURE_2D, TEXTURE_MAG_FILTER, f(s.filter.1));"
HOOK = r'''                if let Some(src) = s.source {
                    crate::render_probe::texture_sampling([
                        s.filter.0, s.filter.1, s.mipmap.0, u32::from(s.mipmap.1),
                        s.lod_bias.to_bits(), min as u32, f(s.filter.1) as u32,
                        s.depth_mode, u32::from(s.depth_mask), u32::from(s.chroma),
                        s.alpha_test[0], s.alpha_test[1],
                        s.blend[0], s.blend[1], s.blend[2], s.blend[3],
                        src.info.format, src.info.large_lod, src.info.small_lod,
                    ]);
                }'''
PROBE = r'''
// Actual bound texture state, sampled on the render thread. A 15-second
// window allows the same combination to be observed again in a later scene.
// Cap the number of records and the set size; never record texture addresses.
pub fn texture_sampling(key: [u32; 19]) {
    if !active() { return; }
    use std::collections::HashSet;
    use std::cell::RefCell;
    struct Seen {
        start: Instant,
        window: u64,
        keys: HashSet<[u32; 19]>,
        total: u32,
    }
    std::thread_local! {
        static SEEN: RefCell<Seen> = RefCell::new(Seen {
            start: Instant::now(), window: 0, keys: HashSet::new(), total: 0
        });
    }
    SEEN.with(|cell| {
        let mut seen = cell.borrow_mut();
        if seen.total >= 512 { return; }
        let secs = seen.start.elapsed().as_secs();
        let window = secs / 15;
        if window != seen.window {
            seen.window = window;
            seen.keys.clear();
        }
        if seen.keys.len() >= 48 || !seen.keys.insert(key) { return; }
        seen.total += 1;
        line(&format!(
            "TEXTURE-SAMPLING: t_s={} window={} min={} mag={} mip_mode={} lod_blend={} lod_bias={} gl_min=0x{:04x} gl_mag=0x{:04x} depth={} depth_write={} chroma={} alpha_test={} alpha_ref={} blend={},{},{},{} format={} lod={}..{} scope=bound-texture",
            secs,window,key[0],key[1],key[2],key[3],f32::from_bits(key[4]),
            key[5],key[6],key[7],key[8],key[9],key[10],key[11],
            key[12],key[13],key[14],key[15],key[16],key[17],key[18]));
    });
}
'''

def install(root):
    src = root / "wrappers/glide/src"
    state = src / "render/state.rs"
    probe = src / "render_probe.rs"
    s, p = (f.read_text(encoding="utf-8") for f in (state, probe))
    if s.count(ANCHOR) != 1 or "texture_sampling(" in s or "pub fn texture_sampling(" in p:
        raise SystemExit("Unexpected pinned GameFrame texture sampling layout")
    if "fn active() -> bool" not in p or "fn line(message: &str)" not in p:
        raise SystemExit("Missing existing render probe")
    state.write_text(s.replace(ANCHOR, ANCHOR + "\n" + HOOK), encoding="utf-8")
    probe.write_text(p + PROBE, encoding="utf-8")
    print("Applied read-only texture sampling probe")

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: apply_texture_sampling_probe.py <game-frame checkout>")
    install(pathlib.Path(sys.argv[1]))
