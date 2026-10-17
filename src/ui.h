/* date = October 16th 2026 */

#ifndef UI_H
#define UI_H

////////////////////////////////
//~ nb: Info panel
// A small read-only overlay in the top-right corner with facts about the current
// image. Toggled with 'I'. Separate from the debug overlay (Space), which is for
// development stats.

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

typedef struct UI_InfoRow UI_InfoRow;
struct UI_InfoRow
{
  String8 label;
  String8 value;
};

typedef struct UI_State UI_State;
struct UI_State
{
  Arena          *arena; // nb: permanent, glyphs get cached into it
  F_FontInstance *font;
  b32             show_info;
};

internal void ui_init(Arena *arena);
internal void ui_draw(void);
internal void ui_draw_info(void);

////////////////////////////////
//~ nb: Helpers
internal String8 ui_fmt(Arena *arena, char *fmt, ...);
internal String8 ui_fmt_bytes(Arena *arena, u64 bytes);
internal String8 ui_file_name(String8 path);
internal String8 ui_truncate(Arena *arena, String8 str, u64 max_bytes);

global UI_State *ui_state = 0;

#endif //UI_H
