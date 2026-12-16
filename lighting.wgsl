// Bellworks' studio lights and deferred shading, from StageKit/film.metal.
// Both passes share the same analytic highlights on brass, steel and enamel.
override AO_SAMPLES: u32 = 14u;
override SHADOW_SAMPLES: u32 = 10u;

@group(1) @binding(0) var paintMap: texture_2d<f32>;
@group(1) @binding(1) var normalMap: texture_2d<f32>;
@group(1) @binding(2) var sceneDepth: texture_depth_2d;
@group(1) @binding(3) var lightDepth: texture_depth_2d;
@group(1) @binding(4) var reflected: texture_2d<f32>;
@group(1) @binding(5) var reflectionSampler: sampler;
@group(1) @binding(6) var shadowSampler: sampler_comparison;

fn square(x: f32) -> f32 {
    return x * x;
}

fn lobe(r: vec3f, direction: vec3f, width: f32, rough: f32) -> f32 {
    let m = 1.0 + rough * rough * width * 0.48;
    return exp2(-max(0.0, 1.0 - dot(r, direction)) * width / m) / m;
}

fn studio(r: vec3f, rough: f32) -> vec3f {
    var c = mix(vec3f(0.028, 0.021, 0.047), vec3f(0.19, 0.26, 0.39), smoothstep(-0.18, 0.55, r.y));
    let sun = u.lightDir.xyz;
    c += u.sunColor.rgb * (lobe(r, sun, 155.0, rough) * 8.0 + lobe(r, sun, 12.0, rough) * 0.75);
    c += u.fill.rgb * (lobe(r, normalize(vec3f(0.77, 0.05, 0.50)), 60.0, rough) * 6.0
                    + lobe(r, normalize(vec3f(0.84, 0.5, -0.3)), 15.0, rough) * 1.3);
    c += u.rim.rgb * lobe(r, normalize(vec3f(0.54, 0.55, -0.7)), 30.0, rough) * 4.5;

    // Long softboxes reflected in curved surfaces.
    let streak = exp2(-square((r.y - 0.68 + 0.17 * r.x) / (0.028 + 0.36 * rough)));
    c += streak * vec3f(0.84, 0.94, 1.1) * 2.8 / (1.0 + rough * 1.8);
    c += u.fill.rgb * exp2(-square((r.y + 0.31 - 0.12 * r.z) / (0.025 + 0.23 * rough))) * 1.3;
    let stripe = exp2(-square((abs(r.x) - 0.92) / (0.024 + 0.2 * rough)));
    return c + mix(u.rim.rgb, u.sunColor.rgb, step(0.0, r.x)) * stripe * 0.96;
}

@fragment
fn mirror(v: Surf) -> @location(0) vec4f {
    let paint = pigment(v);
    if (v.world.y < 0.022) { discard; }
    let eye = u.eye.xyz * vec3f(1, -1, 1);
    let n = normalize(v.N);
    let r = reflect(normalize(v.world - eye), n);
    let diffuse = paint.rgb * (vec3f(0.19 + paint.w)
        + 0.73 * saturate(dot(n, u.lightDir.xyz)) * u.sunColor.rgb
        + 0.28 * u.fill.rgb + 0.26 * u.rim.rgb);
    let col = diffuse + studio(r, v.mat.y) * mix(vec3f(0.04), paint.rgb, v.mat.x) * 0.43;
    // Height in alpha controls how far the reflection spreads on the floor.
    return vec4f(min(col, vec3f(6.0)), v.world.y);
}

fn pixelHash(p: vec2f) -> f32 {
    var q = fract(p.xyx * vec3f(0.1031, 0.1030, 0.0973));
    q += vec3f(dot(q, q.yzx + vec3f(33.33)));
    return fract((q.x + q.y) * q.z);
}

fn floorNoise(p: vec2f) -> f32 {
    let a = floor(p);
    let d = smoothstep(vec2f(0), vec2f(1), fract(p));
    return mix(mix(pixelHash(a), pixelHash(a + vec2f(1, 0)), d.x),
               mix(pixelHash(a + vec2f(0, 1)), pixelHash(a + vec2f(1)), d.x), d.y);
}

fn unproject(st: vec2f, depth: f32) -> vec3f {
    let w = u.inv * vec4f(st * vec2f(2, -2) + vec2f(-1, 1), depth, 1);
    return w.xyz / w.w;
}

fn decodeNormal(oct: vec2f) -> vec3f {
    let z = 1.0 - dot(abs(oct), vec2f(1));
    let correction = select(vec2f(1), vec2f(-1), oct >= vec2f(0)) * saturate(-z);
    return normalize(vec3f(oct + correction, z));
}

fn spiralStep(d: vec2f) -> vec2f {
    return vec2f(-0.73737 * d.x - 0.67549 * d.y, 0.67549 * d.x - 0.73737 * d.y);
}

fn occlusion(pos: vec2f, p: vec3f, n: vec3f, z: f32, dims: vec2f, direction: vec2f) -> f32 {
    if (AO_SAMPLES == 0u) { return 1.0; }
    let radius = clamp(z * 0.042, 0.21, 0.67);
    let pixels = clamp(radius * u.forward.w * 0.5 * dims.y / z, 4.0, 0.32 * dims.y);
    var dir = direction;
    var occ = 0.0;
    for (var j = 0u; j < AO_SAMPLES; j++) {
        let f = f32(j + 1u) / f32(AO_SAMPLES);
        let px = floor(pos + dir * pixels * (0.04 + 0.96 * f * f)) + vec2f(0.5);
        let coord = vec2i(clamp(px, vec2f(0), dims - vec2f(1)));
        let delta = unproject(px / dims, textureLoad(sceneDepth, coord, 0)) - p;
        let distSq = dot(delta, delta) + 1e-7;
        occ += saturate((dot(delta, n) - z * 0.00045) * inverseSqrt(distSq) - 0.05)
             * saturate(1.0 - distSq / (radius * radius));
        dir = spiralStep(dir);
    }
    return max(0.18, 1.0 - occ * (0.23 * 14.0 / f32(AO_SAMPLES)));
}

fn shadows(p: vec3f, n: vec3f, nl: f32, direction: vec2f) -> f32 {
    let width = f32(textureDimensions(lightDepth).x);
    let inc = 2.0 * u.lightDir.w / width;
    let s = (u.light * vec4f(p + n * inc * (1.45 - nl), 1)).xyz;
    let st = s.xy * vec2f(0.5, -0.5) + vec2f(0.5);
    let outer = smoothstep(0.89, 1.0, max(abs(s.x), abs(s.y)));
    if (outer >= 1.0 || SHADOW_SAMPLES == 0u) { return 1.0; }
    var value = 0.0;
    var dir = direction / width;
    for (var j = 0u; j < SHADOW_SAMPLES; j++) {
        let uv = st + dir * sqrt(4.5 * f32(j) / f32(SHADOW_SAMPLES));
        value += textureSampleCompareLevel(lightDepth, shadowSampler, uv, s.z - 0.007 * inc);
        dir = spiralStep(dir);
    }
    return mix(value / f32(SHADOW_SAMPLES), 1.0, outer);
}

@fragment
fn illuminate(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let dims = vec2f(textureDimensions(sceneDepth));
    let st = pos.xy / dims;
    let pixel = vec2i(pos.xy);
    let depth = textureLoad(sceneDepth, pixel, 0);
    let p = unproject(st, depth);
    let dist = distance(u.eye.xyz, p);
    let viewDir = (u.eye.xyz - p) / dist;
    let z = u.lens.x * u.lens.y / (u.lens.y * (1.0 - depth) + u.lens.x * depth);
    if (depth == 1.0) {
        return vec4f(mix(u.fog.rgb * 1.65, u.sky.rgb, smoothstep(-0.07, 0.52, -viewDir.y)), z);
    }

    let material = textureLoad(normalMap, pixel, 0);
    let paint = textureLoad(paintMap, pixel, 0);
    let n = decodeNormal(material.xy);
    let r = reflect(-viewDir, n);
    let metalness = material.z;
    let rough = material.w;
    let nv = saturate(dot(viewDir, n));
    let nl = saturate(dot(n, u.lightDir.xyz));
    let angle = pixelHash(floor(pos.xy)) * 6.283185;
    let dir = vec2f(cos(angle), sin(angle));
    let ao = occlusion(pos.xy, p, n, z, dims, dir);
    let sh = shadows(p, n, nl, dir);

    let ambient = mix(vec3f(0.042, 0.035, 0.058), vec3f(0.29, 0.33, 0.40), n.y * 0.5 + 0.5);
    let cool = normalize(vec3f(0.87, 0.35, 0.58));
    let edge = normalize(vec3f(0.44, 0.66, -0.72));
    var diff = ambient + u.sunColor.rgb * (nl * 0.78 * sh) + u.fill.rgb * max(0.0, dot(n, cool)) * 0.67;
    diff += u.rim.rgb * max(0.0, dot(n, edge)) * 0.75;
    let grazing = (1.0 - nv) * square(1.0 - nv);
    diff += grazing * (u.fill.rgb * max(0.0, -n.x) + u.rim.rgb * max(0.0, n.x)) * 0.88;
    let base = paint.rgb;
    let f0 = mix(vec3f(0.045), base, metalness);
    let fresnel = f0 + (vec3f(1) - f0) * pow(1.0 - nv, 4.5) * (1.0 - rough * 0.74);
    var c = ao * (diff * base * (1.0 - 0.76 * metalness)
        + studio(r, rough) * fresnel * (0.5 + 0.5 * sh) * (1.0 - 0.6 * rough));
    c += base * paint.w;

    if (n.y > 0.997 && abs(p.y) < 0.009 && u.eye.y > 0.01 && paint.w < 0.5) {
        let grain = floorNoise(p.xz * vec2f(17, 155));
        let height = textureSampleLevel(reflected, reflectionSampler, st, 0.0).w;
        let spread = clamp(height, 0.0, 5.0) * rough;
        let adj = st + vec2f(0, (grain - 0.5) * 0.002);
        let lod = clamp(1.0 + log2(0.8 + spread * 1.64), 1.0, 3.2);
        let bounce = textureSampleLevel(reflected, reflectionSampler, adj, lod).rgb;
        let strength = (0.061 + 0.24 * grazing) * (1.0 - rough) * ao;
        c = c * 0.67 + bounce * strength * (grain * 0.21 + 0.89);
    }
    let fog = saturate(1.0 - exp2(-u.fog.w * max(0.0, dist - u.eye.w * 0.62)));
    return vec4f(mix(c, u.fog.rgb * 1.7, fog), z);
}
