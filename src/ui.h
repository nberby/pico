/* date = October 16th 2026 */

#ifndef UI_H
#define UI_H

////////////////////////////////
//~ nb: UI
// Everything drawn on top of the image:
// - the thumbnail strip along the bottom, which follows the view's current image
// - the info panel in the top-right corner, facts about the current image ('I')
// - the debug overlay, development stats (Space)
// The view doesn't know any of this exists.

//- nb: thumbnail strip
#define UI_STRIP_THUMB_SIZE           72  // nb: thumbnails are decoded to fit this, drawn 1:1
#define UI_STRIP_THUMB_PAD            8
#define UI_STRIP_THUMB_CELL           (UI_STRIP_THUMB_SIZE + UI_STRIP_THUMB_PAD)
#define UI_STRIP_HEIGHT               (UI_STRIP_THUMB_SIZE + UI_STRIP_THUMB_PAD * 2)
#define UI_STRIP_MAX_THUMBS_IN_FLIGHT 8   // nb: keeps scrolling past thumbnails from flooding the queue

//- nb: info panel
#define UI_INFO_FONT_SIZE      10  // nb: points
#define UI_INFO_MARGIN         12  // nb: distance from the window edges
#define UI_INFO_PAD            10  // nb: inside the panel
#define UI_INFO_COLUMN_GAP     16  // nb: between labels and values
#define UI_INFO_RADIUS         6.0f
#define UI_INFO_MAX_NAME_BYTES 48  // nb: longer file names are cut off with "..."
#define UI_INFO_MAX_ROWS       8

#define UI_INFO_BG_COLOR       0xc0101010 // nb: 0xAABBGGRR, mostly opaque so text stays readable
#define UI_INFO_LABEL_COLOR    0xff9a9a9a
#define UI_INFO_VALUE_COLOR    0xffffffff

//- nb: hover
// The element under the cursor is "hot". Each hot element gets a value t that eases
// towards 1 while hovered and back to 0 after, for hover effects. Only the hot element
// and the ones still fading out need a slot.
#define UI_HOVER_ANIM_COUNT 16

typedef enum UI_HotKind
{
  UI_HotKind_None,
  UI_HotKind_StripThumb,
} UI_HotKind;

#define UI_HOT_KEY(kind, idx) (((u64)(kind) << 32) | (u32)(idx)) // nb: 0 means nothing
#define UI_HOT_KIND(key)      ((UI_HotKind)((key) >> 32))

typedef struct UI_HoverAnim UI_HoverAnim;
struct UI_HoverAnim
{
  u64 key; // nb: 0 = free slot
  f32 t;
  f32 target;
};

typedef struct UI_InfoRow UI_InfoRow;
struct UI_InfoRow
{
  String8 label;
  String8 value;
};

typedef struct UI_Strip UI_Strip;
struct UI_Strip
{
  f32 current_scroll; // nb: horizontal, in pixels
  f32 target_scroll;
  b32 is_animating;

  //- nb: what the strip last saw, to follow the view
  u32 last_image_idx;
  u32 last_dir_serial;
};

// nb: numbers only the main loop knows, handed over every frame for the debug overlay
typedef struct UI_DebugStats UI_DebugStats;
struct UI_DebugStats
{
  f64    frame_time;
  f64    fps;
  Arena *frame_arena;
};

typedef struct UI_State UI_State;
struct UI_State
{
  Arena          *arena; // nb: permanent, glyphs get cached into it
  F_FontInstance *font;
  b32             show_info;
  b32             show_debug;

  UI_Strip        strip;

  //- nb: mouse and hover
  iVec2           mouse;        // nb: client coordinates
  b32             mouse_inside;
  u64             hot_key;
  UI_HoverAnim    hover_anims[UI_HOVER_ANIM_COUNT];

  //- nb: debug overlay
  UI_DebugStats   debug_stats;
  F_FontInstance *debug_font_small;
  F_FontInstance *debug_font_large;
  F_FontInstance *debug_font_cjk;
};

internal void ui_init(Arena *arena);
internal void ui_update(f64 dt);  // nb: every loop iteration, follows the view, tracks hover and animates. Requests frames when needed.
internal void ui_draw(void);
internal b32  ui_is_animating(void);
internal void ui_set_debug_stats(f64 frame_time, f64 fps, Arena *frame_arena);

////////////////////////////////
//~ nb: Mouse and hover
internal void ui_mouse_move(iVec2 pos); // nb: only stores the position, ui_update() reacts to it
internal void ui_mouse_leave(void);
internal b32  ui_wants_hand_cursor(iVec2 pos);
internal u64  ui_hot_key_at(iVec2 pos);
internal void ui_update_hover(f64 dt);
internal f32  ui_hover_t(u64 key);

////////////////////////////////
//~ nb: Thumbnail strip
internal void ui_strip_draw(void);
internal void ui_strip_visible_range(u32 *out_first, u32 *out_last); // nb: [first, last)
internal f32  ui_strip_cell_x(u32 idx);
internal f32  ui_strip_cell_y(void);
internal u32  ui_strip_idx_at(iVec2 pos); // nb: thumbnail under pos, (u32)-1 if none
internal b32  ui_strip_contains(iVec2 pos);
internal void ui_strip_scroll(i16 delta);
internal void ui_strip_click(iVec2 pos);
internal void ui_strip_center_on_current(void);
internal f32  ui_strip_max_scroll(void);
internal void ui_strip_request_thumb(u32 idx);

////////////////////////////////
//~ nb: Panels
internal void ui_draw_info(void);
internal void ui_draw_debug(void);
internal void ui_draw_debug_arena_stat(Arena *arena_to_see, char *label, f32 x, f32 y, u32 color);

////////////////////////////////
//~ nb: Helpers
internal String8 ui_fmt(Arena *arena, char *fmt, ...);
internal String8 ui_fmt_bytes(Arena *arena, u64 bytes);
internal String8 ui_file_name(String8 path);
internal String8 ui_truncate(Arena *arena, String8 str, u64 max_bytes);

global UI_State *ui_state = 0;

#endif //UI_H
