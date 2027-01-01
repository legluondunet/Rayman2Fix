"""Recolour the local yellow wing texture for the three blue pairs."""
from pathlib import Path
import sys

# Private local-colour selector in a texture-only combiner. Ordinary Glide
# uses 0/1 here. Keep the original alpha, sampling and depth pipeline.
ANCHOR = "    vec4 tex = texture(uTex, vST);"
TINT = """    // Keep the black cutout for native keyed RGB565 before tinting.
    if ((uCC.z == 0x523242 || uCC.z == 0x523259) && uCC.w == 1 &&
        all(lessThan(tex.rgb, vec3(0.5 / 255.0)))) discard;
    if (uCC.z == 0x523242 && uCC.w == 1) {
        float luma = dot(tex.rgb, vec3(0.30, 0.60, 0.10));
        vec3 blue = mix(vec3(0.0, 0.06, 0.14), vec3(0.0, 0.47, 0.67),
                        smoothstep(0.20, 0.62, luma));
        blue = mix(blue, vec3(0.13, 0.74, 0.93), smoothstep(0.58, 0.85, luma));
        tex.rgb = mix(blue, vec3(0.95, 1.0, 1.0), smoothstep(0.85, 0.96, luma));
    }"""


def patch(root):
    path = Path(root) / "wrappers/glide/src/render/shaders.rs"
    src = path.read_text(encoding="utf-8")
    if TINT in src:
        return
    if src.count(ANCHOR) != 1 or "0x523242" in src:
        raise ValueError("unexpected GameFrame scene shader")
    path.write_text(src.replace(ANCHOR, ANCHOR + "\n" + TINT), encoding="utf-8")


if __name__ == "__main__":
    patch(sys.argv[1])
