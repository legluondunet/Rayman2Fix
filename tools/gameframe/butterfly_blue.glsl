// Procedural pigment and silhouette for one wing. The mirrored UVs
// of the articulated PC mesh provide the second wing.
float bfOval(vec2 p, vec2 c, vec2 radii) {
    return (length((p - c) / radii) - 1.0) * min(radii.x, radii.y);
}
float bfStroke(vec2 p, vec2 a, vec2 b) {
    vec2 ab = b - a;
    return length(p - a - ab * clamp(dot(p - a, ab) / dot(ab, ab), 0.0, 1.0));
}
float bfInk(float d, float aa) {
    return 1.0 - smoothstep(-aa, aa, d);
}
vec4 bfCyan(vec2 uv) {
    // Restore the unit square from Glide's inclusive 127/255 endpoints.
    vec2 p = uv * vec2(64.0 * 128.0 / 127.0, 128.0 * 256.0 / 255.0) - 0.5;
    float aa = clamp(0.45 * max(fwidth(p.x), fwidth(p.y)), 0.70, 4.0);
    vec3 navy = vec3(0.00, 0.065, 0.15);
    vec3 lemon = vec3(0.95, 0.98, 0.12);

    // Large rounded forewing, swept hindwing and a narrow waist.
    float fore = bfOval(p, vec2(34.5, 83.5), vec2(32.0, 31.0));
    vec2 swept = mat2(0.89, -0.46, 0.46, 0.89) * (p - vec2(45.0, 40.0));
    float hind = bfOval(swept, vec2(0.0), vec2(34.0, 19.2));
    float waist = bfOval(p, vec2(57.0, 62.0), vec2(38.0, 24.0));
    float wing = min(min(fore, hind), waist);
    wing = min(wing, max(48.0 - p.x, max(45.0 - p.y, p.y - 100.0)));
    wing = max(wing, 33.0 + 0.66 * (p.x - 64.0) - p.y);
    float curl = abs(bfOval(vec2(p.x, p.y - 0.36 * (p.x - 20.0)),
                            vec2(22.0, 13.0), vec2(15.0, 8.0))) - 1.65;
    curl = max(curl, 12.0 - p.x + 0.6 * (p.y - 12.0));
    curl = min(curl, bfOval(p, vec2(22.5,18.0), vec2(4.0,3.0)));
    float tail = bfOval(p, vec2(10.5, 12.0), vec2(5.5, 5.2));
    float stem = bfStroke(p, vec2(63.5, 101.0), vec2(43.0, 121.0)) - 1.25;
    float bulb = length(p - vec2(42.5, 121.0)) - 5.5;
    float outline = min(wing, min(min(curl, tail), min(stem, bulb)));

    // Blue pigment, darker perimeter, and small marks on both lobes.
    float glow = smoothstep(54.0, 89.0, p.y);
    vec3 dye = mix(vec3(0.0, 0.57, 0.77), vec3(0.19, 0.74, 0.94), glow);
    float rim = mix(2.5, 1.6, smoothstep(50.0, 82.0, p.y));
    float ocean = smoothstep(87.0,111.0,p.y);
    dye = mix(dye, vec3(0.0,0.22,0.38), ocean);
    dye = mix(dye, vec3(0.0,0.08,0.20), 1.0-smoothstep(13.0,35.0,p.y));
    float inner = min(wing, max(62.0 - p.x, max(42.0 - p.y, p.y - 104.0)) - 8.0);
    vec3 c = mix(navy, dye, smoothstep(rim - aa, rim + 4.0 + aa, -inner));
    float spots = min(min(length(p - vec2(11.0,92.0)) - 1.8,
                          length(p - vec2(17.5,98.0)) - 2.8),
                          length(p - vec2(29.5,103.0)) - 4.0);
    spots = min(spots, min(min(length(p - vec2(29.0,23.5)),
                           length(p - vec2(38.0,26.5))), length(p - vec2(46.0,31.0))) - 2.3);
    float vein = min(bfStroke(p, vec2(63.0,40.5), vec2(42.5,44.0)),
                     bfStroke(p, vec2(42.5,44.0), vec2(38.0,61.0)));
    c = mix(c, navy, bfInk(min(spots, vein - 0.9), aa));
    c = mix(c, vec3(0.03,0.38,0.55), bfInk(tail + 2.5, aa));
    float specks = min(length(p - vec2(33.0,70.5)) - 2.6,
                   min(length(p - vec2(37.0,76.0)), length(p - vec2(40.0,72.0))) - 1.7);
    c = mix(c, lemon, bfInk(specks, aa));

    // White eye, olive iris and a bright bead on the antenna.
    vec2 eye = p - vec2(53.0, 77.5);
    float white = length(vec2(eye.x, eye.y - 0.34 * eye.x) / vec2(10.3, 8.6));
    c = mix(c, vec3(1.0), bfInk((white - 1.0) * 9.0, aa));
    float pupil = bfOval(p, vec2(53.0,74.5), vec2(5.3,4.3));
    vec3 iris = mix(vec3(0.43,0.54,0.04), vec3(0.045,0.032,0.0), smoothstep(71.5,75.5,p.y));
    c = mix(c, iris, bfInk(pupil, aa));
    c = mix(c, vec3(1.0), bfInk(length(p - vec2(54.5,72.5)) - 1.0, aa));
    vec3 glowTip = mix(vec3(0.49,0.48,0.05), lemon, smoothstep(116.0,123.0,p.y));
    c = mix(c, glowTip, bfInk(bulb + 0.2, aa));
    c = mix(c, vec3(1.0), bfInk(length(p - vec2(41.5,122.5)) - 2.6, aa));
    return vec4(c, bfInk(outline, aa));
}
