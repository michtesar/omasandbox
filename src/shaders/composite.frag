// The picture: crisp cells, lit by the two light layers. Nothing here moves on
// its own, so a world at rest is a still image. Heat haze is the one
// exception, and only where something is hot and only when it is turned on.
in vec2 uv;
out vec4 color;
uniform sampler2D cells;
uniform sampler2D glow;    // rgb: given off; a: 0 empty, .25 gas, .5 liquid, .75 clear solid, 1 solid
uniform sampler2D nearLight;
uniform sampler2D farLight;
uniform vec2 grid;         // the world's size in cells
uniform vec2 screen;       // the picture's size in pixels
uniform vec3 background;
uniform float ambient;     // how bright things are without a light on them
uniform float lighting;    // 0 plain cells, 1 everything
uniform float haze;
uniform float crt;
uniform float time;

float hash(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5); }

vec4 cellAt(ivec2 at) { return texelFetch(cells, clamp(at, ivec2(0), ivec2(grid) - 1), 0); }
float kindAt(ivec2 at) {
    if (at.x < 0 || at.x >= int(grid.x)) return 1.0;
    return texelFetch(glow, clamp(at, ivec2(0), ivec2(grid) - 1), 0).a;
}

vec3 picture(vec2 at) {
    vec2 place = at * grid;
    if (haze > 0.0) {
        // Hot light below bends what is seen through the air above it.
        vec3 heat = texture(farLight, at + vec2(0.0, 5.0) / grid).rgb;
        float amount = smoothstep(0.5, 1.6, heat.r - heat.b * 0.5) * haze;
        place.x += sin(place.y * 1.3 - time * 5.0) * amount * 0.45;
    }
    ivec2 cell = ivec2(floor(place));
    vec2 inside = fract(place);
    vec2 pixel = grid / screen; // one screen pixel, in cells
    vec4 c = cellAt(cell);
    vec4 g = texelFetch(glow, clamp(cell, ivec2(0), ivec2(grid) - 1), 0);
    float kind = g.a;

    // Behind everything: the theme's colour, a little lighter towards the
    // floor, in steps of a cell so it belongs to the same grid.
    float down = (floor(place.y) + hash(vec2(cell)) * 5.0) / grid.y;
    vec3 back = background * mix(0.72, 1.12, smoothstep(0.0, 1.0, floor(down * 14.0) / 14.0) * lighting + (1.0 - lighting) * 0.7);
    if (lighting <= 0.0)
        return mix(back, c.rgb, c.a);

    vec2 centre = (vec2(cell) + 0.5) / grid;
    vec4 close = texture(nearLight, centre);
    vec3 light = close.rgb + texture(farLight, at).rgb * 0.9;

    // Things near the wall throw a little shade on it.
    back *= 1.0 - 0.35 * smoothstep(0.0, 0.8, texture(nearLight, at).a);
    vec3 result = back * (0.55 + 0.45 * ambient) + light * mix(vec3(0.10), background * 1.4 + 0.10, 0.5);

    if (kind > 0.1) {
        vec3 body = c.rgb;
        float up = kindAt(cell + ivec2(0, -1)), below = kindAt(cell + ivec2(0, 1));
        float left = kindAt(cell + ivec2(-1, 0)), right = kindAt(cell + ivec2(1, 0));
        if (kind > 0.4 && kind < 0.6) {
            // Liquid: darker with depth, a bright line where it meets the air.
            body *= mix(1.08, 0.74, smoothstep(0.1, 1.0, close.a));
            if (up < 0.4)
                body = mix(body, vec3(1.0), inside.y < max(0.22, pixel.y) ? 0.5 : 0.10);
        } else if (kind > 0.6) {
            // Solid ground: lit on top, shaded underneath, darker inside.
            body *= mix(1.07, 0.80, smoothstep(0.45, 1.0, close.a));
            if (up < 0.6) body *= inside.y < max(0.25, pixel.y) ? 1.24 : 1.09;
            else if (below < 0.6) body *= 0.86;
            if (left < 0.6 && inside.x < max(0.16, pixel.x)) body *= 1.10;
            if (right < 0.6 && inside.x > 1.0 - max(0.16, pixel.x)) body *= 0.88;
        }
        vec3 lit = body * (ambient + light * 1.1) + g.rgb * g.rgb * 0.8 + light * 0.05;
        result = mix(result, lit, c.a);
    }
    return result;
}

void main() {
    vec2 at = vec2(uv.x, uv.y);
    vec3 rgb;
    if (crt > 0.0) {
        // A tube: colours a touch apart, scan lines, a mask, darker corners.
        // It stays flat, so the pointer is where it looks.
        vec2 off = vec2(0.9 / screen.x, 0.0) * crt;
        rgb = vec3(picture(at + off).r, picture(at).g, picture(at - off).b);
        vec2 px = at * screen;
        float line = 0.5 + 0.5 * cos(px.y * 6.28318 / 3.0);
        rgb *= mix(1.0, 0.72 + 0.42 * line, crt * 0.75);
        float column = mod(px.x, 3.0);
        vec3 mask = column < 1.0 ? vec3(1.12, 0.93, 0.93) : column < 2.0 ? vec3(0.93, 1.12, 0.93) : vec3(0.93, 0.93, 1.12);
        rgb *= mix(vec3(1.0), mask, crt * 0.8);
        vec2 edge = at * (1.0 - at);
        rgb *= mix(1.0, pow(clamp(edge.x * edge.y * 22.0, 0.0, 1.0), 0.22), crt);
        rgb *= 1.0 + 0.14 * crt;
    } else {
        rgb = picture(at);
    }
    // Only what is brighter than the screen is rolled off, so plain colours
    // come out exactly as they were picked.
    vec3 over = max(rgb - 0.8, 0.0);
    rgb = min(rgb, 0.8) + 0.2 * (1.0 - exp(-over * 3.0));
    color = vec4(rgb, 1.0);
}
