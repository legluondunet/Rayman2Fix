"""Add wing shading to the pinned GameFrame scene program."""
from pathlib import Path
import sys

# Private local-colour selectors in a texture-only combiner. Ordinary Glide
# uses 0/1 here. Retain the game's alpha, blending and depth pipeline.
ANCHOR = """void main() {
    vec4 tex = texture(uTex, vST);"""
WINGS = """    if ((uCC.z == 0x523242 || uCC.z == 0x523259) && uCC.w == 1) {
        // GameFrame substitutes solid white when a texture cannot bind.
        if (uTexFn == 10) discard;
        if (uCC.z == 0x523242) {
            tex = bfCyan(vST);
            if (tex.a == 0.0) discard;
        } else if (all(lessThan(tex.rgb, vec3(0.5 / 255.0)))) {
            // Keyed RGB565 black is transparent on the gold wings.
            discard;
        }
    }"""


def patch(root):
    path = Path(root) / "wrappers/glide/src/render/shaders.rs"
    src = path.read_text(encoding="utf-8")
    blue = Path(__file__).with_name("butterfly_blue.glsl").read_text(encoding="utf-8")
    replacement = blue.rstrip() + "\n\n" + ANCHOR + "\n" + WINGS
    if src.count(replacement) == 1:
        return
    if src.count(ANCHOR) != 1 or "bfCyan" in src or "0x523242" in src:
        raise ValueError("unexpected GameFrame scene shader")
    path.write_text(src.replace(ANCHOR, replacement), encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: apply_butterfly_tint.py game-frame")
    patch(sys.argv[1])
