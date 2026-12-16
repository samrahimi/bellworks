// Same layout as StageKit::Uniforms up to the unused spotlights.
struct Uniforms {
    vp: mat4x4f, light: mat4x4f, inv: mat4x4f,
    eye: vec4f, forward: vec4f, lightDir: vec4f, sunColor: vec4f, fill: vec4f,
    rim: vec4f, sky: vec4f, fog: vec4f, time: vec4f, post: vec4f, lens: vec4f,
}
