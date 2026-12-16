// PS Vita replacement: fixed 7x7 grid instead of a uniform-length loop (the
// Vita shader compiler cannot build those). Same uniforms and defaults as the
// game's shader: text is filled with three horizontal colour bands, and near
// the glyph edges (within "margin" pixels) it fades toward the middle band.
extern vec2 c_size;          // canvas size
extern number c_ss;          // canvas supersampling
extern vec4 c1;              // top band colour
extern vec4 c2;              // middle band colour
extern vec4 c3;              // bottom band colour
extern number p1;            // end of the top band (texture y), typ. 0.33
extern number p2;            // end of the middle band, typ. 0.66
extern number margin;        // pixels, typ. 0.5
extern number sharpness;     // default 3

vec4 effect(vec4 color, Image texture, vec2 texture_coords, vec2 screen_coords)
{
    number sh = (sharpness != 0.0) ? sharpness : 3.0;
    vec4 tex = Texel(texture, texture_coords);

    vec2 d = vec2(max(margin, 0.0) * c_ss / 3.0) / c_size;
    number total = 0.0;
    for (int x = -3; x <= 3; x++) {
        for (int y = -3; y <= 3; y++) {
            total += Texel(texture, texture_coords + vec2(float(x), float(y)) * d).a;
        }
    }
    number inner = pow(total / 49.0, sh);
    number blend = (tex.a > 0.0 && margin > 0.0) ? inner : 1.0;

    vec4 band = (texture_coords.y < p1) ? c1 : ((texture_coords.y < p2) ? c2 : c3);
    vec4 o = blend * band + (1.0 - blend) * c2;
    return vec4(o.rgb, tex.a);
}
