// PS Vita replacement: fixed 7x7 grid instead of a uniform-length loop (the
// Vita shader compiler cannot build those). Same uniforms and defaults as the
// game's shader.
extern vec2 c_size;          // canvas size
extern number c_ss;          // canvas supersampling
extern number thickness;     // pixels, default 1.5
extern int samples;          // unused here (fixed grid)
extern vec4 glow_color;      // default (1, 1, 0, 0.5)

vec4 effect(vec4 color, Image texture, vec2 texture_coords, vec2 screen_coords)
{
    number t = (thickness != 0.0) ? thickness : 1.5;
    vec4 gc = (glow_color != vec4(0.0)) ? glow_color : vec4(1.0, 1.0, 0.0, 0.5);

    vec2 d = vec2(t * c_ss / 3.0) / c_size;
    number total = 0.0;
    for (int x = -3; x <= 3; x++) {
        for (int y = -3; y <= 3; y++) {
            total += Texel(texture, texture_coords + vec2(float(x), float(y)) * d).a;
        }
    }
    number spread = sqrt(total / 49.0);

    vec4 tex = Texel(texture, texture_coords);
    vec4 blended = tex.a * tex + (1.0 - tex.a) * gc;
    vec4 glow = vec4(blended.rgb, spread * gc.a);
    return mix(glow, tex * color, step(1.0, tex.a));
}
