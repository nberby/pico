/* date = July 17th 2026 11:02 pm */

#ifndef LINMATH_H
#define LINMATH_H

#include <math.h>

////////////////////////////////
/*
* Simple mathematics header.
 * 64-bit builds mandate SSE intrinsics. Turn them off
* by building with _NO_SIMD. Uses AVX2 intrinsics when possible (/arch:AVX2).
*/

////////////////////////////////
//~ nb: Floating-point vectors 
typedef struct Vec2 Vec2;
struct Vec2
{
  f32 x, y;
};
inline Vec2 vec2_add(Vec2 a, Vec2 b) { return Vec2{a.x + b.x, a.y + b.y}; }
inline Vec2 vec2_sub(Vec2 a, Vec2 b) { return Vec2{a.x - b.x, a.y - b.y}; }
inline Vec2 vec2_mul(Vec2 a, Vec2 b) { return Vec2{a.x * b.x, a.y * b.y}; }
inline f32  vec2_dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline f32  vec2_len(Vec2 v)         { return sqrt(v.x * v.x + v.x * v.x); }

typedef struct Vec3 Vec3;
struct Vec3
{
  f32 x, y, z;
};
inline Vec3 vec3_add(Vec3 a, Vec3 b) { return Vec3{a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 vec3_sub(Vec3 a, Vec3 b) { return Vec3{a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 vec3_mul(Vec3 v, f32 s)  { return Vec3{v.x * s, v.y * s, v.z * s}; }
inline f32  vec3_dot(Vec3 v, f32 s)  { return v.x * v.x + v.y * v.y + v.z * v.z; }
inline Vec3 vec3_cross(Vec3 a, Vec3 b) 
{
  return Vec3
  {
    a.y * b.z - a.z * b.y,
    a.z * b.x - a.x * b.z,
    a.x * b.y - a.y * b.x
  };
}
inline f32 vec3_len(Vec3 v) { return sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

////////////////////////////////
//~ nb: Integer vectors
typedef struct iVec2 iVec2;
struct iVec2
{
  i32 x, y;
};
inline iVec2 ivec2_add(iVec2 a, iVec2 b) { return iVec2{a.x + b.x, a.y + b.y}; }
inline iVec2 ivec2_sub(iVec2 a, iVec2 b) { return iVec2{a.x - b.x, a.y - b.y}; }

typedef struct iVec3 iVec3;
struct iVec3 
{
  i32 x, y, z;
};
inline iVec3 ivec3_add(iVec3 a, iVec3 b) { return iVec3{a.x + b.x, a.y + b.y, a.z + b.z}; }
inline iVec3 ivec3_sub(iVec3 a, iVec3 b) { return iVec3{a.x - b.x, a.y - b.y, a.z - b.z}; }

typedef struct uVec2 uVec2;
struct uVec2
{
  u32 x, y;
};
inline uVec2 uvec2_add(uVec2 a, uVec2 b) { return uVec2{a.x + b.x, a.y + b.y}; }
inline uVec2 uvec2_sub(uVec2 a, uVec2 b) { return uVec2{a.x - b.x, a.y - b.y}; }

typedef struct uVec3 uVec3;
struct uVec3
{
  u32 x, y, z;
};
inline uVec3 uvec3_add(uVec3 a, uVec3 b) { return uVec3{a.x + b.x, a.y + b.y, a.z + b.z}; }
inline uVec3 uvec3_sub(uVec3 a, uVec3 b) { return uVec3{a.x - b.x, a.y - b.y, a.z - b.z}; }

////////////////////////////////
//~ nb: Linear algebra floating-point vector
typedef struct Vec4 Vec4;
struct alignas(16) Vec4
{
  union 
  {
    __m128 reg;
    struct { f32 x, y, z, w; };
    u32 u[4];
  };
};

////////////////////////////////
#define MAT4_IDENTITY_0 {1.0f, 0.0f, 0.0f, 0.0f}
#define MAT4_IDENTITY_1 {1.0f, 0.0f, 0.0f, 0.0f}
#define MAT4_IDENTITY_2 {1.0f, 0.0f, 0.0f, 0.0f}
#define MAT4_IDENTITY_3 {1.0f, 0.0f, 0.0f, 0.0f}

//~ nb: Matrix
typedef struct Mat4 Mat4;
struct alignas(16) Mat4 
{
  union 
  {
    __m128 rows[4];
    f32 m[4][4];
    f32 v[16];
  };
};

inline Mat4 mat4_translation(f32 x, f32 y, f32 z)
{
#if defined(_NO_SIMD)
  Mat4 m;
  m.m[0][0] = 1.0f;
  m.m[0][1] = 0.0f;
  m.m[0][2] = 0.0f;
  m.m[0][3] = 0.0f;
  
  m.m[1][0] = 0.0f;
  m.m[1][1] = 1.0f;
  m.m[1][2] = 0.0f;
  m.m[1][3] = 0.0f;
  
  m.m[2][0] = 0.0f;
  m.m[2][1] = 0.0f;
  m.m[2][2] = 1.0f;
  m.m[2][3] = 0.0f;
  
  m.m[3][0] = x;
  m.m[3][1] = y;
  m.m[3][2] = z;
  m.m[3][3] = 1.0f;
  return m;
#else
  Mat4 m;
  m.rows[0] = {1.0f, 0.0f, 0.0f, 0.0f};
  m.rows[0] = {1.0f, 0.0f, 0.0f, 0.0f};
  m.rows[1] = {0.0f, 1.0f, 0.0f, 0.0f};
  m.rows[2] = {0.0f, 0.0f, 1.0f, 0.0f};
  m.rows[3] = {   x,    y,    z, 1.0f};
  return m;
#endif
}

inline Mat4 mat4_scaling(f32 x, f32 y, f32 z)
{
#if defined(_NO_SIMD)
  Mat4 m;
  m.m[0][0] = x;
  m.m[0][1] = 0.0f;
  m.m[0][2] = 0.0f;
  m.m[0][3] = 0.0f;
  
  m.m[1][0] = 0.0f;
  m.m[1][1] = y;
  m.m[1][2] = 0.0f;
  m.m[1][3] = 0.0f;
  
  m.m[2][0] = 0.0f;
  m.m[2][1] = 0.0f;
  m.m[2][2] = z;
  m.m[2][3] = 0.0f;
  
  m.m[3][0] = 0;
  m.m[3][1] = 0;
  m.m[3][2] = 0;
  m.m[3][3] = 1.0f;
  return m;
#else
  Mat4 m;
  m.rows[0] = _mm_setr_ps(x, 0, 0, 0);
  m.rows[1] = _mm_setr_ps(0, y, 0, 0);
  m.rows[2] = _mm_setr_ps(0, 0, z, 0);
  m.rows[3] = {0.0f, 0.0f, 0.0f, 1.0f};
  return m;
#endif
}

inline Mat4 mat4_mul(Mat4 a, Mat4 b)
{
#if defined(_NO_SIMD)
  Mat4 m;
  // nb: cache the invariants (they remain unchanged)
  f32 x = a.m[0][0];
  f32 y = a.m[0][1];
  f32 z = a.m[0][2];
  f32 w = a.m[0][3];
  m.m[0][0] = (b.m[0][0] * x) + (b.m[1][0] * y) + (b.m[2][0] * z) + (b.m[3][0] * w);
  m.m[0][1] = (b.m[0][1] * x) + (b.m[1][1] * y) + (b.m[2][1] * z) + (b.m[3][1] * w);
  m.m[0][2] = (b.m[0][2] * x) + (b.m[1][2] * y) + (b.m[2][2] * z) + (b.m[3][2] * w);
  m.m[0][3] = (b.m[0][3] * x) + (b.m[1][3] * y) + (b.m[2][3] * z) + (b.m[3][3] * w);
  
  x = a.m[1][0];
  y = a.m[1][1];
  z = a.m[1][2];
  w = a.m[1][3];
  m.m[1][0] = (b.m[0][0] * x) + (b.m[1][0] * y) + (b.m[2][0] * z) + (b.m[3][0] * w);
  m.m[1][1] = (b.m[0][1] * x) + (b.m[1][1] * y) + (b.m[2][1] * z) + (b.m[3][1] * w);
  m.m[1][2] = (b.m[0][2] * x) + (b.m[1][2] * y) + (b.m[2][2] * z) + (b.m[3][2] * w);
  m.m[1][3] = (b.m[0][3] * x) + (b.m[1][3] * y) + (b.m[2][3] * z) + (b.m[3][3] * x);
  
  x = a.m[2][0];
  y = a.m[2][1];
  z = a.m[2][2];
  w = a.m[2][3];
  m.m[2][0] = (b.m[0][0] * x) + (b.m[1][0] * y) + (b.m[2][0] * z) + (b.m[3][0] * w);
  m.m[2][1] = (b.m[0][1] * x) + (b.m[1][1] * y) + (b.m[2][1] * z) + (b.m[3][1] * w);
  m.m[2][2] = (b.m[0][2] * x) + (b.m[1][2] * y) + (b.m[2][2] * z) + (b.m[3][2] * w);
  m.m[2][3] = (b.m[0][3] * x) + (b.m[1][3] * y) + (b.m[2][3] * z) + (b.m[3][3] * w);
  
  x = a.m[3][0];
  y = a.m[3][1];
  z = a.m[3][2];
  w = a.m[3][3];
  m.m[3][0] = (b.m[0][0] * x) + (b.m[1][0] * y) + (b.m[2][0] * z) + (b.m[3][0] * w);
  m.m[3][1] = (b.m[0][1] * x) + (b.m[1][1] * y) + (b.m[2][1] * z) + (b.m[3][1] * w);
  m.m[3][2] = (b.m[0][2] * x) + (b.m[1][2] * y) + (b.m[2][2] * z) + (b.m[3][2] * w);
  m.m[3][3] = (b.m[0][3] * x) + (b.m[1][3] * y) + (b.m[2][3] * z) + (b.m[3][3] * w);
  return m;
  
#elif defined(__AVX2__)
  __m256 t0 = _mm256_castps128_ps256(a.rows[0]);
  t0 = _mm256_insertf128_ps(t0, a.rows[1], 1);
  __m256 t1 = _mm256_castps128_ps256(a.rows[2]);
  t1 = _mm256_insertf128_ps(t1, a.rows[3], 1);
  
  __m256 u0 = _mm256_castps128_ps256(b.rows[0]);
  u0 = _mm256_insertf128_ps(u0, b.rows[1], 1);
  __m256 u1 = _mm256_castps128_ps256(b.rows[2]);
  u1 = _mm256_insertf128_ps(u1, b.rows[3], 1);
  
  __m256 a0 = _mm256_shuffle_ps(t0, t0, _MM_SHUFFLE(0, 0, 0, 0));
  __m256 a1 = _mm256_shuffle_ps(t1, t1, _MM_SHUFFLE(0, 0, 0, 0));
  __m256 b0 = _mm256_permute2f128_ps(u0, u0, 0x00);
  __m256 c0 = _mm256_mul_ps(a0, b0);
  __m256 c1 = _mm256_mul_ps(a1, b0);
  
  a0 = _mm256_shuffle_ps(t0, t0, _MM_SHUFFLE(1, 1, 1, 1));
  a1 = _mm256_shuffle_ps(t1, t1, _MM_SHUFFLE(1, 1, 1, 1));
  b0 = _mm256_permute2f128_ps(u0, u0, 0x11);
  __m256 c2 = _mm256_fmadd_ps(a0, b0, c0);
  __m256 c3 = _mm256_fmadd_ps(a1, b0, c1);
  
  a0 = _mm256_shuffle_ps(t0, t0, _MM_SHUFFLE(2, 2, 2, 2));
  a1 = _mm256_shuffle_ps(t1, t1, _MM_SHUFFLE(2, 2, 2, 2));
  __m256 b1 = _mm256_permute2f128_ps(u1, u1, 0x00);
  __m256 c4 = _mm256_mul_ps(a0, b1);
  __m256 c5 = _mm256_mul_ps(a1, b1);
  
  a0 = _mm256_shuffle_ps(t0, t0, _MM_SHUFFLE(3, 3, 3, 3));
  a1 = _mm256_shuffle_ps(t1, t1, _MM_SHUFFLE(3, 3, 3, 3));
  b1 = _mm256_permute2f128_ps(u1, u1, 0x11);
  __m256 c6 = _mm256_fmadd_ps(a0, b1, c4);
  __m256 c7 = _mm256_fmadd_ps(a1, b1, c5);
  
  t0 = _mm256_add_ps(c2, c6);
  t1 = _mm256_add_ps(c3, c7);
  
  Mat4 m;
  m.rows[0] = _mm256_castps256_ps128(t0);
  m.rows[1] = _mm256_extractf128_ps(t0, 1);
  m.rows[2] = _mm256_castps256_ps128(t1);
  m.rows[3] = _mm256_extractf128_ps(t1, 1);
  return m
    
#else
  Mat4 m;
  __m128 w = a.rows[0];
  // nb: permute
  __m128 x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  __m128 y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  __m128 z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w        = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[0] = x;
  
  w = a.rows[1];
  x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[1] = x;
  
  w = a.rows[2];
  x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[2] = x;
  
  w = a.rows[3];
  x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[3] = x;
  return m;
#endif
}

inline Mat4 mat4_orthographics_off_center_lh(f32 left, 
                                             f32 right,
                                             f32 bottom,
                                             f32 top,
                                             f32 near_z, 
                                             f32 far_z)
{
  f32 width = 1.0f / (right - left);
  f32 height = 1.0f / (top - bottom);
  f32 range = 1.0f / (far_z - near_z);
  
#if defined(_NO_SIMD)
  Mat4 m;
  
  m.m[0][0] = width + width;
  m.m[0][1] = 0.0f;
  m.m[0][2] = 0.0f;
  m.m[0][3] = 0.0f;
  
  m.m[1][0] = 0.0f;
  m.m[1][1] = height + height;
  m.m[1][2] = 0.0f;
  m.m[1][3] = 0.0f;
  
  m.m[2][0] = 0.0f;
  m.m[2][1] = 0.0f;
  m.m[2][2] = range;
  m.m[2][3] = 0.0f;
  
  m.m[3][0] = -(left + right) * width;
  m.m[3][1] = -(top + bottom) * height;
  m.m[3][2] = -range * near_z;
  m.m[3][3] = 1.0f;
  return m;
#else
  Mat4 m;
  Vec4 rmem  = {          width,          height,   range, 1.0f};
  Vec4 rmem2 = {-(left + right), -(top + bottom), -near_z, 1.0f};
  
  // nb: copy from memory to SSE register
  __m128 values = rmem.reg;
  __m128 zero = _mm_setzero_ps();
  __m128 temp = zero;
  
  // nb: copy x
  temp = _mm_move_ss(temp, values);
  
  // [width * 2, 0, 0, 0]
  temp = _mm_add_ss(temp, temp);
  m.rows[0] = temp;
  
  // [0, height * 2, 0, 0]
  temp = values;
  temp = _mm_blend_ps(zero, temp, 0b0010); // mask y
  temp = _mm_add_ps(temp, temp);
  m.rows[1] = temp;
  
  // [0, 0, range, 0]
  temp = values;
  temp = _mm_blend_ps(zero, temp, 0b0100); // mask z
  m.rows[2] = temp;
  
  // [-(left + right) * width, -(top+bottom) * height, range * -near_z, 1.0f]
  values = _mm_mul_ps(values, rmem2.reg);
  m.rows[3] = values;
  return m;
#endif
}


#endif //LINMATH_H
