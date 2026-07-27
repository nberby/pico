/* date = July 17th 2026 11:02 pm */

#ifndef MATHUTIL_H
#define MATHUTIL_H

#include <math.h>

////////////////////////////////
/*
* Simple mathematics header.
* 64-bit builds mandate SSE intrinsics. 
* Turn them off by building with _NO_SIMD. 
* Uses FMA intrinsics when possible:
 *     - On MSVC, you must compile with AVX2 support (/arch:AVX2).
*/

////////////////////////////////
//~ nb: Floating-point vectors 
typedef struct Vec2 Vec2;
struct Vec2
{
  f32 x, y;
};
inline Vec2 vec2_add(Vec2 a, Vec2 b)  { return (Vec2){a.x + b.x, a.y + b.y}; }
inline Vec2 vec2_sub(Vec2 a, Vec2 b)  { return (Vec2){a.x - b.x, a.y - b.y}; }
inline Vec2 vec2_mul(Vec2 a, Vec2 b)  { return (Vec2){a.x * b.x, a.y * b.y}; }
inline f32  vec2_dot(Vec2 a, Vec2 b)  { return a.x * b.x + a.y * b.y; }
inline Vec2 vec2_scale(Vec2 v, f32 s) { return (Vec2){v.x * s, v.y * s}; }
inline f32  vec2_len(Vec2 v)          { return sqrtf(v.x * v.x + v.y * v.y); }
inline Vec2 vec2_zero()               { return (Vec2){0, 0}; }

typedef struct Vec3 Vec3;
struct Vec3
{
  f32 x, y, z;
};
inline Vec3 vec3_add(Vec3 a, Vec3 b)   { return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 vec3_sub(Vec3 a, Vec3 b)   { return (Vec3){a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 vec3_mul(Vec3 a, Vec3 b)   { return (Vec3){a.x * b.x, a.y * b.y, a.z * b.z}; }
inline Vec3 vec3_scale(Vec3 v, f32 s)  { return (Vec3){v.x * s, v.y * s, v.z * s}; }
inline f32  vec3_dot(Vec3 a, Vec3 b)   { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 vec3_cross(Vec3 a, Vec3 b) 
{
  return (Vec3)
  {
    a.y * b.z - a.z * b.y,
    a.z * b.x - a.x * b.z,
    a.x * b.y - a.y * b.x
  };
}
inline f32 vec3_len(Vec3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
inline Vec3 vec3_zero()     { return (Vec3){0, 0, 0}; }
////////////////////////////////
//~ nb: Integer vectors
typedef struct iVec2 iVec2;
struct iVec2
{
  i32 x, y;
};
inline iVec2 ivec2_add(iVec2 a, iVec2 b) { return (iVec2){a.x + b.x, a.y + b.y}; }
inline iVec2 ivec2_sub(iVec2 a, iVec2 b) { return (iVec2){a.x - b.x, a.y - b.y}; }

typedef struct iVec3 iVec3;
struct iVec3 
{
  i32 x, y, z;
};
inline iVec3 ivec3_add(iVec3 a, iVec3 b) { return (iVec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
inline iVec3 ivec3_sub(iVec3 a, iVec3 b) { return (iVec3){a.x - b.x, a.y - b.y, a.z - b.z}; }

typedef struct uVec2 uVec2;
struct uVec2
{
  u32 x, y;
};
inline uVec2 uvec2_add(uVec2 a, uVec2 b) { return (uVec2){a.x + b.x, a.y + b.y}; }
inline uVec2 uvec2_sub(uVec2 a, uVec2 b) { return (uVec2){a.x - b.x, a.y - b.y}; }

typedef struct uVec3 uVec3;
struct uVec3
{
  u32 x, y, z;
};
inline uVec3 uvec3_add(uVec3 a, uVec3 b) { return (uVec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
inline uVec3 uvec3_sub(uVec3 a, uVec3 b) { return (uVec3){a.x - b.x, a.y - b.y, a.z - b.z}; }

////////////////////////////////
//~ nb: Linear algebra floating-point vector
typedef struct Vec4 Vec4;
__declspec(align(16)) struct Vec4
{
  union 
  {
    __m128 reg;
    struct { f32 x, y, z, w; };
    u32 u[4];
  };
};

////////////////////////////////
//~ nb: Matrix
typedef struct Mat4 Mat4;
__declspec(align(16)) struct Mat4 
{
  union 
  {
    __m128 rows[4];
    f32 m[4][4];
    f32 v[16];
  };
};

inline Mat4 __vectorcall mat4_translation(f32 x, f32 y, f32 z)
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
  m.rows[0] = _mm_set_ps(0.0f, 0.0f, 0.0f, 1.0f);
  m.rows[1] = _mm_set_ps(0.0f, 0.0f, 1.0f, 0.0f);
  m.rows[2] = _mm_set_ps(0.0f, 1.0f, 0.0f, 0.0f);
  m.rows[3] = _mm_set_ps(1.0f,    z,    y,    x);
  return m;
#endif
}

inline Mat4 __vectorcall mat4_scaling(f32 x, f32 y, f32 z)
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
  
  m.m[3][0] = 0.0f;
  m.m[3][1] = 0.0f;
  m.m[3][2] = 0.0f;
  m.m[3][3] = 1.0f;
  return m;
#else
  Mat4 m;
  m.rows[0] = _mm_set_ps(0.0f, 0.0f, 0.0f,    x);
  m.rows[1] = _mm_set_ps(0.0f, 0.0f,    y, 0.0f);
  m.rows[2] = _mm_set_ps(0.0f,    z, 0.0f, 0.0f);
  m.rows[3] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
  return m;
#endif
}

inline Mat4 __vectorcall mat4_mul(Mat4 a, Mat4 b)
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
  m.m[1][3] = (b.m[0][3] * x) + (b.m[1][3] * y) + (b.m[2][3] * z) + (b.m[3][3] * w);
  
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
  
#else
  Mat4 m;
  // nb: Row 1
  __m128 w = a.rows[0];
  // nb: permute
  __m128 x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  __m128 y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  __m128 z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w        = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
#if defined(__AVX2__)
  __m128 r = _mm_mul_ps(x, b.rows[0]);
  r = _mm_fmadd_ps(y, b.rows[1], r);
  r = _mm_fmadd_ps(z, b.rows[2], r);
  r = _mm_fmadd_ps(w, b.rows[3], r);
  m.rows[0] = r;
#else
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[0] = x;
#endif
  
  // nb: Row 2
  w = a.rows[1];
  x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
#if defined(__AVX2__)
  r = _mm_mul_ps(x, b.rows[0]);
  r = _mm_fmadd_ps(y, b.rows[1], r);
  r = _mm_fmadd_ps(z, b.rows[2], r);
  r = _mm_fmadd_ps(w, b.rows[3], r);
  m.rows[1] = r;
#else
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[1] = x;
#endif
  
  // nb: Row 3
  w = a.rows[2];
  x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
#if defined(__AVX2__)
  r = _mm_mul_ps(x, b.rows[0]);
  r = _mm_fmadd_ps(y, b.rows[1], r);
  r = _mm_fmadd_ps(z, b.rows[2], r);
  r = _mm_fmadd_ps(w, b.rows[3], r);
  m.rows[2] = r;
#else
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[2] = x;
#endif
  
  // nb: Row 4
  w = a.rows[3];
  x = _mm_shuffle_ps(w, w, _MM_SHUFFLE(0, 0, 0, 0));
  y = _mm_shuffle_ps(w, w, _MM_SHUFFLE(1, 1, 1, 1));
  z = _mm_shuffle_ps(w, w, _MM_SHUFFLE(2, 2, 2, 2));
  w = _mm_shuffle_ps(w, w, _MM_SHUFFLE(3, 3, 3, 3));
#if defined(__AVX2__)
  r = _mm_mul_ps(x, b.rows[0]);
  r = _mm_fmadd_ps(y, b.rows[1], r);
  r = _mm_fmadd_ps(z, b.rows[2], r);
  r = _mm_fmadd_ps(w, b.rows[3], r);
  m.rows[3] = r;
#else
  x = _mm_mul_ps(x, b.rows[0]);
  y = _mm_mul_ps(y, b.rows[1]);
  z = _mm_mul_ps(z, b.rows[2]);
  w = _mm_mul_ps(w, b.rows[3]);
  x = _mm_add_ps(x, z);
  y = _mm_add_ps(y, w);
  x = _mm_add_ps(x, y);
  m.rows[3] = x;
#endif
  return m;
#endif
}

inline Mat4 __vectorcall mat4_orthographics_off_center_lh(f32 left, 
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
  __m128 rmem = _mm_set_ps(1.0f, range, height, width);
  __m128 rmem2 = _mm_set_ps(1.0f, -near_z, -(top + bottom), -(left + right));
  
  // nb: copy from memory to SSE register
  __m128 values = rmem;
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
  values = _mm_mul_ps(values, rmem2);
  m.rows[3] = values;
  return m;
#endif
}


#endif //MATHUTIL_H
