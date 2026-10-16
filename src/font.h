/* date = July 9th 2026 11:05 am */

#ifndef FONT_H
#define FONT_H

//#include <dwrite_3.h>
#include <combaseapi.h>
#include <dcommon.h>
#include <initguid.h>

// (courtesy of mmozeiko, Martins Mozeiko, https://github.com/mmozeiko/c_d2d_dwrite)
//
// This is free and unencumbered software released into the public domain.
//
// Anyone is free to copy, modify, publish, use, compile, sell, or
// distribute this software, either in source code form or as a compiled
// binary, for any purpose, commercial or non-commercial, and by any
// means.
//
// In jurisdictions that recognize copyright laws, the author or authors
// of this software dedicate any and all copyright interest in the
// software to the public domain. We make this dedication for the benefit
// of the public at large and to the detriment of our heirs and
// successors. We intend this dedication to be an overt act of
// relinquishment in perpetuity of all present and future rights to this
// software under copyright law.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
// IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
// OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
// ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
// OTHER DEALINGS IN THE SOFTWARE.
//
// For more information, please refer to <https://unlicense.org>

////////////////////////////////
//- nb: enums

typedef enum DWRITE_FACTORY_TYPE {
  DWRITE_FACTORY_TYPE_SHARED   = 0,
  DWRITE_FACTORY_TYPE_ISOLATED = 1,
} DWRITE_FACTORY_TYPE;

typedef enum DWRITE_PIXEL_GEOMETRY {
  DWRITE_PIXEL_GEOMETRY_FLAT = 0,
  DWRITE_PIXEL_GEOMETRY_RGB  = 1,
  DWRITE_PIXEL_GEOMETRY_BGR  = 2,
} DWRITE_PIXEL_GEOMETRY;

typedef enum DWRITE_FONT_STRETCH {
  DWRITE_FONT_STRETCH_UNDEFINED       = 0,
  DWRITE_FONT_STRETCH_ULTRA_CONDENSED = 1,
  DWRITE_FONT_STRETCH_EXTRA_CONDENSED = 2,
  DWRITE_FONT_STRETCH_CONDENSED       = 3,
  DWRITE_FONT_STRETCH_SEMI_CONDENSED  = 4,
  DWRITE_FONT_STRETCH_NORMAL          = 5,
  DWRITE_FONT_STRETCH_MEDIUM          = 5,
  DWRITE_FONT_STRETCH_SEMI_EXPANDED   = 6,
  DWRITE_FONT_STRETCH_EXPANDED        = 7,
  DWRITE_FONT_STRETCH_EXTRA_EXPANDED  = 8,
  DWRITE_FONT_STRETCH_ULTRA_EXPANDED  = 9,
} DWRITE_FONT_STRETCH;

typedef enum DWRITE_FONT_STYLE {
  DWRITE_FONT_STYLE_NORMAL  = 0,
  DWRITE_FONT_STYLE_OBLIQUE = 1,
  DWRITE_FONT_STYLE_ITALIC  = 2,
} DWRITE_FONT_STYLE;

typedef enum DWRITE_FONT_WEIGHT {
  DWRITE_FONT_WEIGHT_THIN        = 100,
  DWRITE_FONT_WEIGHT_EXTRA_LIGHT = 200,
  DWRITE_FONT_WEIGHT_ULTRA_LIGHT = 200,
  DWRITE_FONT_WEIGHT_LIGHT       = 300,
  DWRITE_FONT_WEIGHT_SEMI_LIGHT  = 350,
  DWRITE_FONT_WEIGHT_NORMAL      = 400,
  DWRITE_FONT_WEIGHT_REGULAR     = 400,
  DWRITE_FONT_WEIGHT_MEDIUM      = 500,
  DWRITE_FONT_WEIGHT_DEMI_BOLD   = 600,
  DWRITE_FONT_WEIGHT_SEMI_BOLD   = 600,
  DWRITE_FONT_WEIGHT_BOLD        = 700,
  DWRITE_FONT_WEIGHT_EXTRA_BOLD  = 800,
  DWRITE_FONT_WEIGHT_ULTRA_BOLD  = 800,
  DWRITE_FONT_WEIGHT_BLACK       = 900,
  DWRITE_FONT_WEIGHT_HEAVY       = 900,
  DWRITE_FONT_WEIGHT_EXTRA_BLACK = 950,
  DWRITE_FONT_WEIGHT_ULTRA_BLACK = 950,
} DWRITE_FONT_WEIGHT;

typedef enum DWRITE_RENDERING_MODE {
  DWRITE_RENDERING_MODE_DEFAULT                     = 0,
  DWRITE_RENDERING_MODE_ALIASED                     = 1,
  DWRITE_RENDERING_MODE_GDI_CLASSIC                 = 2,
  DWRITE_RENDERING_MODE_GDI_NATURAL                 = 3,
  DWRITE_RENDERING_MODE_NATURAL                     = 4,
  DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC           = 5,
  DWRITE_RENDERING_MODE_OUTLINE                     = 6,
  DWRITE_RENDERING_MODE_CLEARTYPE_GDI_CLASSIC       = 2,
  DWRITE_RENDERING_MODE_CLEARTYPE_GDI_NATURAL       = 3,
  DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL           = 4,
  DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC = 5,
} DWRITE_RENDERING_MODE;

typedef enum DWRITE_FONT_SIMULATIONS {
  DWRITE_FONT_SIMULATIONS_NONE    = 0,
  DWRITE_FONT_SIMULATIONS_BOLD    = 1,
  DWRITE_FONT_SIMULATIONS_OBLIQUE = 2,
} DWRITE_FONT_SIMULATIONS;

typedef enum DWRITE_FONT_FACE_TYPE {
  DWRITE_FONT_FACE_TYPE_CFF                 = 0,
  DWRITE_FONT_FACE_TYPE_TRUETYPE            = 1,
  DWRITE_FONT_FACE_TYPE_OPENTYPE_COLLECTION = 2,
  DWRITE_FONT_FACE_TYPE_TYPE1               = 3,
  DWRITE_FONT_FACE_TYPE_VECTOR              = 4,
  DWRITE_FONT_FACE_TYPE_BITMAP              = 5,
  DWRITE_FONT_FACE_TYPE_UNKNOWN             = 6,
  DWRITE_FONT_FACE_TYPE_RAW_CFF             = 7,
  DWRITE_FONT_FACE_TYPE_TRUETYPE_COLLECTION = 2,
} DWRITE_FONT_FACE_TYPE;

typedef enum DWRITE_GRID_FIT_MODE {
  DWRITE_GRID_FIT_MODE_DEFAULT  = 0,
  DWRITE_GRID_FIT_MODE_DISABLED = 1,
  DWRITE_GRID_FIT_MODE_ENABLED  = 2,
} DWRITE_GRID_FIT_MODE;

//- nb: interfaces

typedef struct IDWriteFactory                  { struct { void* tbl[]; }* v; } IDWriteFactory;
typedef struct IDWriteFactory1                 { struct { void* tbl[]; }* v; } IDWriteFactory1;
typedef struct IDWriteFactory2                 { struct { void* tbl[]; }* v; } IDWriteFactory2;
typedef struct IDWriteFont                     { struct { void* tbl[]; }* v; } IDWriteFont;
typedef struct IDWriteRenderingParams          { struct { void* tbl[]; }* v; } IDWriteRenderingParams;
typedef struct IDWriteRenderingParams1         { struct { void* tbl[]; }* v; } IDWriteRenderingParams1;
typedef struct IDWriteRenderingParams2         { struct { void* tbl[]; }* v; } IDWriteRenderingParams2;
typedef struct IDWriteFontFileLoader           { struct { void* tbl[]; }* v; } IDWriteFontFileLoader;
typedef struct IDWriteFontFileStream           { struct { void* tbl[]; }* v; } IDWriteFontFileStream;
typedef struct IDWriteFontFile                 { struct { void* tbl[]; }* v; } IDWriteFontFile;
typedef struct IDWriteFontFace                 { struct { void* tbl[]; }* v; } IDWriteFontFace;
typedef struct IDWriteFontFace1                { struct { void* tbl[]; }* v; } IDWriteFontFace1;
typedef struct IDWriteFontFace2                { struct { void* tbl[]; }* v; } IDWriteFontFace2;
typedef struct IDWriteGdiInterop               { struct { void* tbl[]; }* v; } IDWriteGdiInterop;
typedef struct IDWriteBitmapRenderTarget       { struct { void* tbl[]; }* v; } IDWriteBitmapRenderTarget;
typedef struct IDWriteBitmapRenderTarget1      { struct { void* tbl[]; }* v; } IDWriteBitmapRenderTarget1;
typedef struct IDWriteFontCollection           { struct { void* tbl[]; }* v; } IDWriteFontCollection;
typedef struct IDWriteFontFamily               { struct { void* tbl[]; }* v; } IDWriteFontFamily;

//- nb: structs

typedef struct DWRITE_GLYPH_METRICS {
  INT32  leftSideBearing;
  UINT32 advanceWidth;
  INT32  rightSideBearing;
  INT32  topSideBearing;
  UINT32 advanceHeight;
  INT32  bottomSideBearing;
  INT32  verticalOriginY;
} DWRITE_GLYPH_METRICS;

typedef struct DWRITE_GLYPH_OFFSET {
  FLOAT advanceOffset;
  FLOAT ascenderOffset;
} DWRITE_GLYPH_OFFSET;

typedef struct DWRITE_GLYPH_RUN {
  IDWriteFontFace*     fontFace;
  FLOAT                fontEmSize;
  UINT32               glyphCount;
  UINT16*              glyphIndices;
  FLOAT*               glyphAdvances;
  DWRITE_GLYPH_OFFSET* glyphOffsets;
  BOOL                 isSideways;
  UINT32               bidiLevel;
} DWRITE_GLYPH_RUN;

typedef struct DWRITE_FONT_METRICS {
  UINT16 designUnitsPerEm;
  UINT16 ascent;
  UINT16 descent;
  INT16  lineGap;
  UINT16 capHeight;
  UINT16 xHeight;
  INT16  underlinePosition;
  UINT16 underlineThickness;
  INT16  strikethroughPosition;
  UINT16 strikethroughThickness;
} DWRITE_FONT_METRICS;

typedef struct DWRITE_MATRIX {
  FLOAT m11;
  FLOAT m12;
  FLOAT m21;
  FLOAT m22;
  FLOAT dx;
  FLOAT dy;
} DWRITE_MATRIX;

//- nb: GUIDs

DEFINE_GUID(IID_IDWriteFactory,                  0xb859ee5a, 0xd838, 0x4b5b, 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48);
DEFINE_GUID(IID_IDWriteFactory1,                 0x30572f99, 0xdac6, 0x41db, 0xa1, 0x6e, 0x04, 0x86, 0x30, 0x7e, 0x60, 0x6a);
DEFINE_GUID(IID_IDWriteFactory2,                 0x0439fc60, 0xca44, 0x4994, 0x8d, 0xee, 0x3a, 0x9a, 0xf7, 0xb7, 0x32, 0xec);

//- nb: functions

EXTERN_C HRESULT DECLSPEC_IMPORT WINAPI DWriteCreateFactory (DWRITE_FACTORY_TYPE factoryType, const GUID* iid, void** factory);

//- nb: methods

static inline HRESULT                           IDWriteFactory_RegisterFontFileLoader                        (IDWriteFactory* this_, IDWriteFontFileLoader* fontFileLoader) { return ((HRESULT (WINAPI*)(IDWriteFactory*, IDWriteFontFileLoader*))this_->v->tbl[13])(this_, fontFileLoader); }
static inline HRESULT                           IDWriteFactory_CreateRenderingParams                         (IDWriteFactory* this_, IDWriteRenderingParams** renderingParams) { return ((HRESULT (WINAPI*)(IDWriteFactory*, IDWriteRenderingParams**))this_->v->tbl[10])(this_, renderingParams); }
static inline HRESULT                           IDWriteFactory_CreateCustomRenderingParams                   (IDWriteFactory* this_, FLOAT gamma, FLOAT enhancedContrast, FLOAT clearTypeLevel, DWRITE_PIXEL_GEOMETRY pixelGeometry, DWRITE_RENDERING_MODE renderingMode, IDWriteRenderingParams** renderingParams) { return ((HRESULT (WINAPI*)(IDWriteFactory*, FLOAT, FLOAT, FLOAT, DWRITE_PIXEL_GEOMETRY, DWRITE_RENDERING_MODE, IDWriteRenderingParams**))this_->v->tbl[12])(this_, gamma, enhancedContrast, clearTypeLevel, pixelGeometry, renderingMode, renderingParams); }
static inline HRESULT                           IDWriteFactory_GetGdiInterop                                 (IDWriteFactory* this_, IDWriteGdiInterop** gdiInterop) { return ((HRESULT (WINAPI*)(IDWriteFactory*, IDWriteGdiInterop**))this_->v->tbl[17])(this_, gdiInterop); }
static inline HRESULT                           IDWriteFactory_CreateCustomFontFileReference                 (IDWriteFactory* this_, const void* fontFileReferenceKey, UINT32 fontFileReferenceKeySize, IDWriteFontFileLoader* fontFileLoader, IDWriteFontFile** fontFile) { return ((HRESULT (WINAPI*)(IDWriteFactory*, const void*, UINT32, IDWriteFontFileLoader*, IDWriteFontFile**))this_->v->tbl[8])(this_, fontFileReferenceKey, fontFileReferenceKeySize, fontFileLoader, fontFile); }
static inline HRESULT                           IDWriteFactory_CreateFontFileReference                       (IDWriteFactory* this_, const WCHAR* filePath, const FILETIME* lastWriteTime, IDWriteFontFile** fontFile) { return ((HRESULT (WINAPI*)(IDWriteFactory*, const WCHAR*, const FILETIME*, IDWriteFontFile**))this_->v->tbl[7])(this_, filePath, lastWriteTime, fontFile); }
static inline HRESULT                           IDWriteFactory_CreateFontFace                                (IDWriteFactory* this_, DWRITE_FONT_FACE_TYPE fontFaceType, UINT32 numberOfFiles, IDWriteFontFile** fontFiles, UINT32 faceIndex, DWRITE_FONT_SIMULATIONS fontFaceSimulationFlags, IDWriteFontFace** fontFace) { return ((HRESULT (WINAPI*)(IDWriteFactory*, DWRITE_FONT_FACE_TYPE, UINT32, IDWriteFontFile**, UINT32, DWRITE_FONT_SIMULATIONS, IDWriteFontFace**))this_->v->tbl[9])(this_, fontFaceType, numberOfFiles, fontFiles, faceIndex, fontFaceSimulationFlags, fontFace); }
static inline HRESULT                           IDWriteFactory_GetSystemFontCollection                       (IDWriteFactory* this, IDWriteFontCollection** fontCollection, BOOL checkForUpdates) { return ((HRESULT (WINAPI*)(IDWriteFactory*, IDWriteFontCollection**, BOOL))this->v->tbl[3])(this, fontCollection, checkForUpdates); }
static inline UINT32                            IDWriteFactory_Release                                       (IDWriteFactory* this) { return ((UINT32 (WINAPI*)(IDWriteFactory*))this->v->tbl[2])(this); }
static inline HRESULT                           IDWriteFactory2_CreateCustomRenderingParams2                 (IDWriteFactory2* this, FLOAT gamma, FLOAT enhancedContrast, FLOAT grayscaleEnhancedContrast, FLOAT clearTypeLevel, DWRITE_PIXEL_GEOMETRY pixelGeometry, DWRITE_RENDERING_MODE renderingMode, DWRITE_GRID_FIT_MODE gridFitMode, IDWriteRenderingParams2** renderingParams) { return ((HRESULT (WINAPI*)(IDWriteFactory2*, FLOAT, FLOAT, FLOAT, FLOAT, DWRITE_PIXEL_GEOMETRY, DWRITE_RENDERING_MODE, DWRITE_GRID_FIT_MODE, IDWriteRenderingParams2**))this->v->tbl[29])(this, gamma, enhancedContrast, grayscaleEnhancedContrast, clearTypeLevel, pixelGeometry, renderingMode, gridFitMode, renderingParams); }
static inline FLOAT                             IDWriteRenderingParams_GetEnhancedContrast                   (IDWriteRenderingParams* this_) { return ((FLOAT (WINAPI*)(IDWriteRenderingParams*))this_->v->tbl[4])(this_); }
static inline FLOAT                             IDWriteRenderingParams_GetGamma                              (IDWriteRenderingParams* this_) { return ((FLOAT (WINAPI*)(IDWriteRenderingParams*))this_->v->tbl[3])(this_); }
static inline UINT32                            IDWriteRenderingParams_Release                               (IDWriteRenderingParams* this) { return ((UINT32 (WINAPI*)(IDWriteRenderingParams*))this->v->tbl[2])(this); }
static inline HRESULT                           IDWriteBitmapRenderTarget_SetPixelsPerDip                    (IDWriteBitmapRenderTarget* this_, FLOAT pixelsPerDip) { return ((HRESULT (WINAPI*)(IDWriteBitmapRenderTarget*, FLOAT))this_->v->tbl[6])(this_, pixelsPerDip); }
static inline HDC                               IDWriteBitmapRenderTarget_GetMemoryDC                        (IDWriteBitmapRenderTarget* this_) { return ((HDC (WINAPI*)(IDWriteBitmapRenderTarget*))this_->v->tbl[4])(this_); }
static inline HRESULT                           IDWriteBitmapRenderTarget_DrawGlyphRun                       (IDWriteBitmapRenderTarget* this_, FLOAT baselineOriginX, FLOAT baselineOriginY, DWRITE_MEASURING_MODE measuringMode, const DWRITE_GLYPH_RUN* glyphRun, IDWriteRenderingParams* renderingParams, COLORREF textColor, RECT* blackBoxRect) { return ((HRESULT (WINAPI*)(IDWriteBitmapRenderTarget*, FLOAT, FLOAT, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN*, IDWriteRenderingParams*, COLORREF, RECT*))this_->v->tbl[3])(this_, baselineOriginX, baselineOriginY, measuringMode, glyphRun, renderingParams, textColor, blackBoxRect); }
static inline UINT32                            IDWriteBitmapRenderTarget_Release                            (IDWriteBitmapRenderTarget* this_) { return ((UINT32 (WINAPI*)(IDWriteBitmapRenderTarget*))this_->v->tbl[2])(this_); }
static inline HRESULT                           IDWriteGdiInterop_CreateBitmapRenderTarget                   (IDWriteGdiInterop* this_, HDC hdc, UINT32 width, UINT32 height, IDWriteBitmapRenderTarget** renderTarget) { return ((HRESULT (WINAPI*)(IDWriteGdiInterop*, HDC, UINT32, UINT32, IDWriteBitmapRenderTarget**))this_->v->tbl[7])(this_, hdc, width, height, renderTarget); }
static inline UINT32                            IDWriteGdiInterop_Release                                    (IDWriteGdiInterop* this) { return ((UINT32 (WINAPI*)(IDWriteGdiInterop*))this->v->tbl[2])(this); }
static inline void                              IDWriteFontFace_GetMetrics                                   (IDWriteFontFace* this_, DWRITE_FONT_METRICS* fontFaceMetrics) { ((void (WINAPI*)(IDWriteFontFace*, DWRITE_FONT_METRICS*))this_->v->tbl[8])(this_, fontFaceMetrics); }
static inline HRESULT                           IDWriteFontFace_GetGlyphIndices                              (IDWriteFontFace* this_, const UINT32* codePoints, UINT32 codePointCount, UINT16* glyphIndices) { return ((HRESULT (WINAPI*)(IDWriteFontFace*, const UINT32*, UINT32, UINT16*))this_->v->tbl[11])(this_, codePoints, codePointCount, glyphIndices); }
static inline HRESULT                           IDWriteFontFace_GetGdiCompatibleGlyphMetrics                 (IDWriteFontFace* this_, FLOAT emSize, FLOAT pixelsPerDip, const DWRITE_MATRIX* transform, BOOL useGdiNatural, const UINT16* glyphIndices, UINT32 glyphCount, DWRITE_GLYPH_METRICS* glyphMetrics, BOOL isSideways) { return ((HRESULT (WINAPI*)(IDWriteFontFace*, FLOAT, FLOAT, const DWRITE_MATRIX*, BOOL, const UINT16*, UINT32, DWRITE_GLYPH_METRICS*, BOOL))this_->v->tbl[17])(this_, emSize, pixelsPerDip, transform, useGdiNatural, glyphIndices, glyphCount, glyphMetrics, isSideways); }
static inline HRESULT                           IDWriteFontFace_GetDesignGlyphMetrics                        (IDWriteFontFace* this, const UINT16* glyphIndices, UINT32 glyphCount, DWRITE_GLYPH_METRICS* glyphMetrics, BOOL isSideways) { return ((HRESULT (WINAPI*)(IDWriteFontFace*, const UINT16*, UINT32, DWRITE_GLYPH_METRICS*, BOOL))this->v->tbl[10])(this, glyphIndices, glyphCount, glyphMetrics, isSideways); }
static inline UINT32                            IDWriteFontFace_Release                                      (IDWriteFontFace* this_) { return ((UINT32 (WINAPI*)(IDWriteFontFace*))this_->v->tbl[2])(this_); }
static inline HRESULT                           IDWriteFontFamily_GetFirstMatchingFont                       (IDWriteFontFamily* this, DWRITE_FONT_WEIGHT weight, DWRITE_FONT_STRETCH stretch, DWRITE_FONT_STYLE style, IDWriteFont** matchingFont) { return ((HRESULT (WINAPI*)(IDWriteFontFamily*, DWRITE_FONT_WEIGHT, DWRITE_FONT_STRETCH, DWRITE_FONT_STYLE, IDWriteFont**))this->v->tbl[7])(this, weight, stretch, style, matchingFont); }
static inline UINT32                            IDWriteFontFamily_Release                                    (IDWriteFontFamily* this) { return ((UINT32 (WINAPI*)(IDWriteFontFamily*))this->v->tbl[2])(this); }
static inline UINT32                            IDWriteFontFile_Release                                      (IDWriteFontFile* this_) { return ((UINT32 (WINAPI*)(IDWriteFontFile*))this_->v->tbl[2])(this_); }
static inline HRESULT                           IDWriteFontCollection_FindFamilyName                         (IDWriteFontCollection* this, const WCHAR* familyName, UINT32* index, BOOL* exists) { return ((HRESULT (WINAPI*)(IDWriteFontCollection*, const WCHAR*, UINT32*, BOOL*))this->v->tbl[5])(this, familyName, index, exists); }
static inline HRESULT                           IDWriteFontCollection_GetFontFamily                          (IDWriteFontCollection* this, UINT32 index, IDWriteFontFamily** fontFamily) { return ((HRESULT (WINAPI*)(IDWriteFontCollection*, UINT32, IDWriteFontFamily**))this->v->tbl[4])(this, index, fontFamily); }
static inline UINT32                            IDWriteFontCollection_Release                                (IDWriteFontCollection* this) { return ((UINT32 (WINAPI*)(IDWriteFontCollection*))this->v->tbl[2])(this); }
static inline HRESULT                           IDWriteFont_CreateFontFace                                   (IDWriteFont* this, IDWriteFontFace** fontFace) { return ((HRESULT (WINAPI*)(IDWriteFont*, IDWriteFontFace**))this->v->tbl[13])(this, fontFace); }
static inline UINT32                            IDWriteFont_Release                                          (IDWriteFont* this) { return ((UINT32 (WINAPI*)(IDWriteFont*))this->v->tbl[2])(this); }

////////////////////////////////
//~

/*
// TODO(nb):
1. Need to implement proper fallback font, so that when a glyph is being rasterized
-  and DWrite can't find the glyph corresponding to a codepoint, look for them in
-  other font faces.

2. Glyph eviction (LRU?). This is currently difficult because of the way the
-  caches are structured. If there only was one large cache, it would be way
-  easier. This is not that feasible as long as 'codepoint' remains the key.
*/


//- nb: constants
//#define F_FONT_SIZE              16 * 96.0f / 72.0f
#define F_ATLAS_SIZE             512
#define F_GLYPH_MAP_SIZE         128
#define F_FONT_FACE_MAP_SIZE     16
#define F_FONT_INSTANCE_MAP_SIZE 32

typedef struct F_GlyphMetrics F_GlyphMetrics;
struct F_GlyphMetrics
{
  //f32 u0, v0, u1, v1; // uv
  u16 u0, v0, u1, v1;
  u32 width;
  u32 height;
  i32 left_bearing;
  i32 top_bearing;
  i32 offset_x;
  i32 offset_y;
  i32 advance;
};

typedef struct F_GlyphNode F_GlyphNode;
struct F_GlyphNode
{
  F_GlyphNode       *next;
  F_GlyphMetrics    glyph_metrics;
  u32               codepoint;     // NOTE(nb): hash map key
  
  R_Handle          atlas_texture;
};

typedef struct F_FontFace F_FontFace;
struct F_FontFace
{
  IDWriteFontFace *dwrite_font_face; // NOTE(nb): DWrite object
  u32             index;             // NOTE(nb): index in the system collection
  String8         family_name;       // NOTE(nb): e.g. "Segoe UI Regular"
  u32             weight;            // NOTE(nb): DWRITE_FONT_WEIGHT (Regular=400, Bold=700)
  u32             style;             // NOTE(nb): DWRITE_FONT_STYLE (Normal, Italic, Oblique)
  
  F_FontFace      *next_to_free;     // NOTE(nb): Traverse the list to call ->Release() at shutdown 
};

typedef struct F_FontFaceNode F_FontFaceNode;
struct F_FontFaceNode
{
  F_FontFaceNode *next;
  F_FontFace      font_face;
  u64             key;            // NOTE(nb): hash of family name + weight + style
};

typedef struct F_FontInstance F_FontInstance;
struct F_FontInstance
{
  F_FontFace         *font_face;
  u32                 size;
  F_GlyphNode         **glyph_map; // NOTE(nb): hash map of all glyphs
};

typedef struct F_FontInstanceNode F_FontInstanceNode;
struct F_FontInstanceNode
{
  F_FontInstanceNode  *next;
  F_FontInstance      font_instance;
  u64                 key;        // NOTE(nb): e.g. "Segoe UI Regular" hashed
};

typedef struct F_Atlas F_Atlas;
struct F_Atlas
{
  F_Atlas  *next;
  R_Handle texture;
  u8       *cpu_buffer;
  u32      shelf_x;
  u32      shelf_y;
  u32      shelf_h;
};

typedef struct F_State F_State;
struct F_State
{
  IDWriteFactory            *factory;
  IDWriteFontCollection     *system_collection;
  
  //- nb: rendering params
  IDWriteRenderingParams    *base_rendering_params;
  IDWriteRenderingParams    *rendering_params_sharp_hinted;
  IDWriteRenderingParams    *rendering_params_sharp_unhinted;
  IDWriteRenderingParams    *rendering_params_smooth_hinted;
  IDWriteRenderingParams    *rendering_params_smooth_unhinted;
  
  IDWriteGdiInterop         *gdi_interop;
  IDWriteBitmapRenderTarget *bitmap_render_target;
  iVec2                     bitmap_render_target_dim;
  
  // TODO(nb): create a system to allow for more than one font face
  F_FontFace                *fallback_font_face;
  F_FontInstance            *fallback_font_instance;
  
  //- nb: atlas
  // TODO(nb): atlas eviction? probably not
  F_Atlas                   *atlas;
  u32                       atlas_count;  // current atlas count
  R_Handle                  ascii_atlas;
  
  //- nb: font face cache
  F_FontFaceNode            **font_face_map;
  F_FontInstanceNode        **font_instance_map; 
  u32                       font_face_map_count;
  u32                       font_instance_map_count;
  
  F_FontFace                *first_font_face_to_free;
  
  
};

internal void f_init();
internal void f_destroy();
internal void f_frame();

internal void f_draw_string(Arena *arena, F_FontInstance *instance, String8 string, f32 x, f32 y, u32 color);
internal void f_draw_string_fallback(Arena *arena, String8 string, f32 x, f32 y, u32 color);
internal f32  f_measure_string(Arena *arena, F_FontInstance *instance, String8 string);
internal f32  f_line_height(F_FontInstance *instance);

internal F_Atlas *f_atlas_alloc(Arena *arena);
internal void f_raster_glyph(Arena *arena, F_FontInstance *instance, F_GlyphNode *node);
internal void f_raster_glyphs(Arena *arena, F_FontInstance *instance, String8 str);
// TODO(nb): Some writing systems (e.g. arabic) need extra care, so simply rasterizing
// individual glyphs isn't always a feasible option. This should return a texture with
// a properly rasterized string, letting DWrite handle the text format.
// Store strings in cache?
internal R_Handle f_raster_string(F_FontInstance *instance, String8 str); 


internal F_FontInstance *f_get_or_load_font_instance(Arena *arena, F_FontFace *face, u32 size);
internal F_FontFace *f_get_or_load_font_face(Arena *arena, String8 family_name, u32 weight, u32 style);
internal F_GlyphNode *f_get_or_insert_glyph(Arena *arena, F_FontInstance *instance, u32 codepoint, BOOL *inserted);


global F_State *f_state = 0;
global F_GlyphNode f_glyph_node_nil = {&f_glyph_node_nil};

#endif //FONT_H
