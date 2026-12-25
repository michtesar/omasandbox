// One step of light spreading: each cell takes the average of its neighbours,
// loses a little, loses more inside solid things, and adds what it gives off
// itself. Repeated over frames this settles into a glow with soft shadows, and
// since each frame starts from the last one, a flickering flame still lights
// the room steadily.
in vec2 uv;
out vec4 color;
uniform sampler2D light;   // the last step; alpha carries how solid it is around
uniform sampler2D cells;   // the world: colour, and opacity in alpha
uniform sampler2D glow;    // what each cell gives off
uniform vec2 texel;
uniform float keep;        // how much survives a step, which sets the reach
uniform float follow;      // how fast it follows a change

void main() {
    vec4 around = (texture(light, uv + vec2(texel.x, 0.0)) + texture(light, uv - vec2(texel.x, 0.0))
                 + texture(light, uv + vec2(0.0, texel.y)) + texture(light, uv - vec2(0.0, texel.y))) * 0.25;
    vec4 here = texture(cells, uv);
    vec4 own = texture(glow, uv);
    float solid = own.a > 0.7 ? here.a : 0.0;
    vec3 passed = around.rgb * keep * mix(1.0, 0.72, solid);
    vec3 emitted = own.rgb * own.rgb * 3.0;
    vec4 last = texture(light, uv);
    color.rgb = mix(last.rgb, max(passed, emitted), follow);
    color.a = mix(around.a, solid, 0.25);
}
