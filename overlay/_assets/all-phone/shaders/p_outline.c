// PS Vita replacement: the Vita shader compiler cannot build loops whose length
// depends on uniforms, so neighbours are read on a fixed 7x7 grid spread over
// the outline thickness. Same uniforms and defaults as the game's shader.
extern vec2 c_size;          // canvas size
extern number c_ss;          // canvas supersampling
extern number thickness;     // pixels, default 1.5
extern vec4 outline_color;   // default (1, 1, 0, 0.5)
extern int samples;          // unused here (fixed grid)
extern number threshold;     // alpha that counts as "inside", default 0.6

vec4 effect(vec4 color, Image texture, vec2 texture_coords, vec2 screen_coords)
{
    number t = (thickness != 0.0) ? thickness : 1.5;
    vec4 oc = (outline_color != vec4(0.0)) ? outline_color : vec4(1.0, 1.0, 0.0, 0.5);
    number th = (threshold != 0.0) ? threshold : 0.6;

    vec2 d = vec2(t * c_ss / 3.0) / c_size;
    number nearest = 0.0;
    for (int x = -3; x <= 3; x++) {
        for (int y = -3; y <= 3; y++) {
            nearest = max(nearest, Texel(texture, texture_coords + vec2(float(x), float(y)) * d).a);
        }
    }

    vec4 tex = Texel(texture, texture_coords);
    vec4 edged = tex.a * tex + (1.0 - tex.a) * oc;
    vec4 outlined = vec4(edged.rgb, oc.a);
    // outline where a neighbour is inside and this pixel is not fully opaque
    number use = step(th, nearest) * (1.0 - step(1.0, tex.a));
    return mix(tex, outlined, use) * color;
}
