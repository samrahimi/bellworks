// Fullscreen sampling passes. The same downsampler builds the soft highlight
// pyramid and the prefiltered floor reflection, always reading a separate mip.
struct Quad {
    @builtin(position) pos: vec4f,
    @location(0) uv: vec2f,
}
@vertex fn screen(@builtin(vertex_index) i: u32) -> Quad {
    let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
    return Quad(vec4f(p * vec2f(2,-2) + vec2f(-1,1), 0, 1), p);
}
@group(0) @binding(0) var src: texture_2d<f32>;
@group(0) @binding(1) var lin: sampler;
@group(0) @binding(2) var g1: texture_2d<f32>;
@group(0) @binding(3) var g2: texture_2d<f32>;
@group(0) @binding(4) var g3: texture_2d<f32>;
@group(0) @binding(5) var g4: texture_2d<f32>;
@group(0) @binding(6) var g5: texture_2d<f32>;
@group(0) @binding(7) var<uniform> cam: Uniforms;

fn readColor(uv: vec2f) -> vec4f {
    return textureSampleLevel(src, lin, uv, 0);
}
@fragment fn albedoMip(v: Quad) -> @location(0) vec4f {
    return readColor(v.uv);
}
@fragment fn pyramid(v: Quad) -> @location(0) vec4f {
    let d = vec2f(1.21) / vec2f(textureDimensions(src));
    let t = vec2f(-d.x,d.y);
    return (4.0 * readColor(v.uv) + readColor(v.uv+d) + readColor(v.uv-d)
        + readColor(v.uv+t) + readColor(v.uv-t)) * 0.125;
}

fn hash(p: vec2f) -> f32 {
    var a = fract(p.xyx * vec3f(0.1031, 0.1030, 0.0973));
    a += vec3f(dot(a, a.yzx + vec3f(33.33)));
    return fract((a.x + a.y) * a.z);
}
override BLUR_SAMPLES: u32 = 28u;
override STREAK_SAMPLES: u32 = 10u;
@fragment fn develop(v: Quad) -> @location(0) vec4f {
    let size = vec2f(textureDimensions(src));
    let st = v.uv;
    let coords = st - vec2f(0.5);
    let a = readColor(st);
    let coc = abs(1.0 - cam.eye.w / max(0.05, a.w)) * cam.fill.w * size.y * 0.008;
    let rnd = hash(floor(v.pos.xy));
    var c = a.rgb;
    if (coc > 0.55 && BLUR_SAMPLES > 0u) {
        var rot = vec2f(cos(rnd*6.28),sin(rnd*6.28));
        var weight = 1.0;
        for (var i=0u; i<BLUR_SAMPLES; i++) {
            rot = vec2f(-0.73737*rot.x - 0.67549*rot.y, 0.67549*rot.x - 0.73737*rot.y);
            let k = rot * sqrt((f32(i)+0.4)/f32(BLUR_SAMPLES)) * min(coc,9.0) / size;
            let sample = readColor(st + k);
            let matchDepth = saturate(1.12 - abs(1.0 - sample.a/a.a) * 2.0);
            c += sample.rgb * matchDepth;
            weight += matchDepth;
        }
        c /= weight;
    }
    let light = textureSampleLevel(g1,lin,st,0).rgb * 0.21
              + textureSampleLevel(g2,lin,st,0).rgb * 0.36
              + textureSampleLevel(g3,lin,st,0).rgb * 0.48
              + textureSampleLevel(g4,lin,st,0).rgb * 0.52
              + textureSampleLevel(g5,lin,st,0).rgb * 0.54;
    var streak = vec3f(0);
    for (var j=1u; j<=STREAK_SAMPLES; j++) {
        let f = f32(j) * 10.0 / f32(STREAK_SAMPLES);
        let k = vec2f(0.00165*f*f,0);
        let s = textureSampleLevel(g2,lin,st+k,0).rgb + textureSampleLevel(g2,lin,st-k,0).rgb;
        streak += max(vec3f(0),s-vec3f(2)) * ((1.0-0.078*f) * 10.0 / f32(STREAK_SAMPLES));
    }
    c += cam.rim.w * max(vec3f(0), light-vec3f(0.19)) + cam.post.z*streak*vec3f(0.057,0.089,0.12);
    c *= cam.sunColor.w * (1.02 - 0.72 * dot(coords, coords));
    c *= 0.82;
    c = saturate(c * (2.51*c + vec3f(0.03)) / (c*(2.43*c + vec3f(0.59)) + vec3f(0.14)));
    c = mix(vec3f(dot(c,vec3f(0.2126,0.7152,0.0722))), c, 1.10);
    c = pow(saturate(c), vec3f(1.0/2.2)) + vec3f(0.008,0.009,0.022);
    let grain = hash(floor(v.pos.xy) + vec2f(27,51)*floor(cam.time.x*60.0));
    return vec4f(saturate(c + vec3f((grain+rnd-1.0)*0.012)),1);
}

// StageKit's edge-directed resolve for the narrow rails and trim.
@fragment fn present(v: Quad) -> @location(0) vec4f {
    let d = vec2f(1) / vec2f(textureDimensions(src));
    let s = readColor(v.uv).rgb;
    let a = readColor(v.uv + d*vec2f(-0.55,-0.55)).rgb;
    let b = readColor(v.uv + d*vec2f( 0.55,-0.55)).rgb;
    let c = readColor(v.uv + d*vec2f(-0.55, 0.55)).rgb;
    let e = readColor(v.uv + d*vec2f( 0.55, 0.55)).rgb;
    let l = vec3f(0.299,0.587,0.114);
    let normal = vec2f(dot(a+c-b-e,l),dot(a+b-c-e,l));
    let mag = length(normal);
    let dir = vec2f(-normal.y,normal.x)*d/max(0.15,mag);
    let sides = 0.5*(readColor(v.uv+0.74*dir).rgb + readColor(v.uv-0.74*dir).rgb);
    let softened = 0.25*(a+b+c+e);
    return vec4f(mix(s,0.52*s+0.34*sides+0.14*softened,smoothstep(0.16,0.62,mag)),1);
}
