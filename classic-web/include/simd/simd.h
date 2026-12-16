#pragma once

#include <cmath>
#include <utility>

// Only the Apple SIMD operations used by Classic. Clang's vector types keep
// StageKit's .xyz swizzles and the column layout shared with WGSL.
using simd_float3 = float __attribute__((ext_vector_type(3)));
using simd_float4 = float __attribute__((ext_vector_type(4)));
struct simd_float3x3 { simd_float3 columns[3]; };
struct simd_float4x4 { simd_float4 columns[4]; };
struct simd_quatf { simd_float4 vector; }; // x, y, z, real

static_assert(sizeof(simd_float3) == 16 && sizeof(simd_float4) == 16);
static_assert(alignof(simd_float4) == 16 && sizeof(simd_float4x4) == 64);

inline float simd_length(simd_float3 v) {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}
inline float simd_length(simd_float4 v) {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z + v.w * v.w);
}

inline simd_float4x4 simd_transpose(simd_float4x4 m) {
    simd_float4x4 result;
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) result.columns[c][r] = m.columns[r][c];
    return result;
}
inline simd_float4x4 simd_mul(simd_float4x4 a, simd_float4x4 b) {
    for (auto &v : b.columns)
        v = a.columns[0] * v.x + a.columns[1] * v.y + a.columns[2] * v.z + a.columns[3] * v.w;
    return b;
}
inline simd_float4x4 simd_inverse(simd_float4x4 m) {
    // One inverse per camera. Use double precision during elimination to
    // preserve depth accuracy when unprojecting distant pixels.
    double rows[4][8]{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) rows[r][c] = m.columns[c][r];
        rows[r][r + 4] = 1;
    }
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (std::abs(rows[r][c]) > std::abs(rows[pivot][c])) pivot = r;
        if (pivot != c) std::swap(rows[c], rows[pivot]);
        double divisor = rows[c][c];
        for (double &x : rows[c]) x /= divisor;
        for (int r = 0; r < 4; ++r) {
            if (r == c) continue;
            double scale = rows[r][c];
            for (int j = 0; j < 8; ++j) rows[r][j] -= scale * rows[c][j];
        }
    }
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) m.columns[c][r] = float(rows[r][c + 4]);
    return m;
}

inline simd_quatf simd_quaternion(float x, float y, float z, float w) {
    return {{x, y, z, w}};
}
inline simd_quatf simd_quaternion(float angle, simd_float3 axis) {
    auto v = axis * std::sin(angle * .5f);
    return simd_quaternion(v.x, v.y, v.z, std::cos(angle * .5f));
}
inline simd_quatf simd_mul(simd_quatf a, simd_quatf b) {
    auto p = a.vector, q = b.vector;
    auto v = p.w * q.xyz + q.w * p.xyz + p.yzx * q.zxy - p.zxy * q.yzx;
    return simd_quaternion(v.x, v.y, v.z, p.w * q.w - p.x * q.x - p.y * q.y - p.z * q.z);
}
inline simd_quatf simd_normalize(simd_quatf q) {
    return {q.vector / simd_length(q.vector)};
}
inline simd_float3x3 simd_matrix3x3(simd_quatf q) {
    float x = q.vector.x, y = q.vector.y, z = q.vector.z, w = q.vector.w;
    return {{
        {1 - 2 * (y*y + z*z), 2 * (x*y + z*w), 2 * (x*z - y*w)},
        {2 * (x*y - z*w), 1 - 2 * (x*x + z*z), 2 * (y*z + x*w)},
        {2 * (x*z + y*w), 2 * (y*z - x*w), 1 - 2 * (x*x + y*y)},
    }};
}
