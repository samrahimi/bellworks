@group(0) @binding(0) var<uniform> u: Uniforms;
@group(0) @binding(1) var albedo: texture_2d<f32>;
@group(0) @binding(2) var tile: sampler;

struct Vertex {
    @location(0) position: vec4f, @location(1) normal: vec4f,
    @location(2) x: vec4f, @location(3) y: vec4f, @location(4) z: vec4f,
    @location(5) origin: vec4f, @location(6) paint: vec4f, @location(7) params: vec4f,
}
struct Surf {
    @builtin(position) pos: vec4f,
    @location(0) N: vec3f, @location(1) paint: vec4f,
    @location(2) mat: vec2f, @location(3) world: vec3f,
    @location(4) uv: vec2f,
}

// StageKit uses the same primitive for all bevel radii, cone slopes and rings.
fn geometry(a: Vertex) -> Surf {
    // A custom mesh carries UVs in the two spare vertex components.
    let kind = select(i32(a.position.w), 12, a.params.z < 0.0);
    var p = a.position.xyz;
    var n = a.normal.xyz;
    if (kind == 1 || kind == 2) {
        p = p * vec3f(a.x.w, a.y.w, a.z.w) + n * a.params.z;
    } else if (kind >= 6 && kind <= 8) {
        p = vec3f(p.xy * mix(a.params.z, a.params.w, p.z + 0.5), p.z);
        if (abs(n.z) < 0.5) { n.z = a.params.z - a.params.w; }
    } else if (kind == 9 || kind == 10) {
        p = (p - 0.25 * n) * a.params.z + n * a.params.w;
    }
    let r = mat3x3f(a.x.xyz, a.y.xyz, a.z.xyz);
    let world = r * p + a.origin.xyz;
    let squares = vec3f(dot(r[0], r[0]), dot(r[1], r[1]), dot(r[2], r[2]));
    let normal = normalize(r * (n / max(vec3f(1e-12), squares)));
    return Surf(u.vp * vec4f(world, 1), normal, a.paint, a.params.xy, world,
                vec2f(a.position.w, a.normal.w));
}
@vertex fn model(a: Vertex) -> Surf { return geometry(a); }
@vertex fn reflectedModel(a: Vertex) -> Surf {
    var s = geometry(a);
    s.pos = u.vp * vec4f(s.world.x, -s.world.y, s.world.z, 1);
    return s;
}
@vertex fn shadow(a: Vertex) -> @builtin(position) vec4f {
    return u.light * vec4f(geometry(a).world, 1);
}
struct SurfaceBuffers {
    @location(0) paint: vec4f, @location(1) material: vec4f,
}
fn pigment(v: Surf) -> vec4f {
    // Albedo is stored as sRGB. Alpha is independent of StageKit's glow.
    return v.paint * vec4f(textureSample(albedo, tile, v.uv).rgb, 1);
}
@fragment fn surface(v: Surf) -> SurfaceBuffers {
    let n = v.N / dot(abs(v.N), vec3f(1));
    let folded = (vec2f(1) - abs(n.yx)) * select(vec2f(-1), vec2f(1), n.xy >= vec2f(0));
    return SurfaceBuffers(pigment(v), vec4f(select(folded, n.xy, n.z >= 0), v.mat));
}
@vertex fn fullscreen(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
    return vec4f(p * vec2f(2,-2) + vec2f(-1,1), 0, 1);
}
