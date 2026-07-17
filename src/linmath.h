/* date = July 17th 2026 11:02 pm */

#ifndef LINMATH_H
#define LINMATH_H

#include <math.h>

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
    struct { f32 x, y, z, w; };
    __m128 reg;
  };
};

////////////////////////////////
//~ nb: Matrix
typedef struct Mat4 Mat4;
struct alignas(16) Mat4 
{
  union 
  {
    f32 m[4][4];
    f32 v[16];
    __m128 rows[4];
  };
};


#endif //LINMATH_H
