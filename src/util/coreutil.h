/* date = August 2nd 2026 4:03 pm */

#ifndef COREUTIL_H
#define COREUTIL_H

#include <intrin.h>

#if defined(_DEBUG)
#define Assert(cond) do{ if(!(cond)) __debugbreak(); } while(0)
#define AssertPow2(x) Assert(x > 0 && ( x & (x - 1)) == 0)
#define AssertHR(hr) Assert(SUCCEEDED(hr))
#else
#define Assert(x) 
#define AssertPow2(x)
#define AssertHR(x) 
#endif //_DEBUG

#define Alert(message) MessageBox(0, message, "Alert", MB_OK)

#define SafeRelease(COM) \
do{\
if(COM != NULL) {\
(COM)->lpVtbl->Release(COM);\
COM = NULL;\
}\
}while(0)

#include <stdint.h>
typedef int8_t      i8;
typedef uint8_t     u8;
typedef int16_t     i16;
typedef uint16_t    u16;
typedef int32_t     i32;
typedef uint32_t    u32;
typedef int64_t     i64;
typedef uint64_t    u64;
typedef float       f32;
typedef double      f64;
typedef i32         b32;

#define internal      static
#define global        static
#define local_persist static

#define Kilobytes(x) x*1024
#define Megabytes(x) x*1024*1024

#define ArraySize(s) sizeof(s) / sizeof(s[0])

#define AlignPow2(pos, align) (((pos) + (align) - 1) & ~((align) - 1))
#define IndexMask(index, capacity) ((index) & ((capacity) - 1))
#define Min(A,B) (((A)<(B))?(A):(B))
#define Max(A,B) (((A)>(B))?(A):(B))
#define ClampTop(A,X) Min(A,X)
#define ClampBot(X,B) Max(X,B)
#define Clamp(A,X,B) (((X)<(A))?(A):((X)>(B))?(B):(X))



#endif //COREUTIL_H
