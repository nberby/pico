#include "ui.h"

#include <stdarg.h>

internal void
ui_init(Arena *arena)
{
  ui_state = arena_push_zero(arena, sizeof(UI_State));
  ui_state->arena = arena;
  ui_state->font  = f_get_or_load_font_instance(arena, f_state->fallback_font_face, UI_INFO_FONT_SIZE);
}

internal void
ui_draw()
{
  if(ui_state->show_info)
  {
    ui_draw_info();
  }
}

internal void
ui_draw_info()
{
  View_Image *img = view_get_current_image();
  if(!img)
  {
    return;
  }

  Temp temp = scratch_begin();
  UI_InfoRow rows[UI_INFO_MAX_ROWS];
  u32 row_count = 0;

  //- nb: gather rows
  {
    String8 name = ui_truncate(temp.arena, ui_file_name(img->filename), UI_INFO_MAX_NAME_BYTES);
    rows[row_count++] = (UI_InfoRow){String("File"), name};
    rows[row_count++] = (UI_InfoRow){String("Image"), ui_fmt(temp.arena, "%u / %u", view_state->image_idx + 1, view_state->image_count)};

    if(img->is_loaded && img->size.x > 0.0f)
    {
      rows[row_count++] = (UI_InfoRow){String("Dimensions"), ui_fmt(temp.arena, "%u x %u", (u32)img->size.x, (u32)img->size.y)};
      rows[row_count++] = (UI_InfoRow){String("Zoom"), ui_fmt(temp.arena, "%.0f%%", view_state->current_size.x / img->size.x * 100.0f)};
    }
    else
    {
      String8 status = img->is_loaded ? String("Failed to load") : String("Loading...");
      rows[row_count++] = (UI_InfoRow){String("Dimensions"), status};
    }

    // nb: query once, then cached on the image
    if(img->file_size == 0)
    {
      String16 path16 = str16_from_8(temp.arena, img->filename);
      WIN32_FILE_ATTRIBUTE_DATA data;
      if(GetFileAttributesExW(path16.str, GetFileExInfoStandard, &data))
      {
        img->file_size = ((u64)data.nFileSizeHigh << 32) | data.nFileSizeLow;
      }
    }
    rows[row_count++] = (UI_InfoRow){String("File size"), ui_fmt_bytes(temp.arena, img->file_size)};

    if(img->anim)
    {
      u32 frame = view_anim_frame(img->anim, NULL);
      rows[row_count++] = (UI_InfoRow){String("Frame"), ui_fmt(temp.arena, "%u / %u", frame + 1, img->anim->frame_count)};
    }

    rows[row_count++] = (UI_InfoRow){String("Sampler"), r_sampler_kind_names[r_state->sampler_kind]};
  }

  //- nb: layout, two columns sized to their widest entry
  f32 label_w = 0.0f;
  f32 value_w = 0.0f;
  for(u32 i = 0; i < row_count; i += 1)
  {
    label_w = Max(label_w, f_measure_string(ui_state->arena, ui_state->font, rows[i].label));
    value_w = Max(value_w, f_measure_string(ui_state->arena, ui_state->font, rows[i].value));
  }
  f32 line_h  = f_line_height(ui_state->font);
  f32 panel_w = UI_INFO_PAD * 2 + label_w + UI_INFO_COLUMN_GAP + value_w;
  f32 panel_h = UI_INFO_PAD * 2 + line_h * row_count;
  f32 panel_x = floorf((f32)r_state->width - UI_INFO_MARGIN - panel_w);
  f32 panel_y = UI_INFO_MARGIN;

  //- nb: draw
  r_draw_rect(panel_x, panel_y, panel_w, panel_h, UI_INFO_RADIUS, UI_INFO_BG_COLOR);
  f32 label_x = panel_x + UI_INFO_PAD;
  f32 value_x = floorf(label_x + label_w + UI_INFO_COLUMN_GAP);
  for(u32 i = 0; i < row_count; i += 1)
  {
    f32 y = panel_y + UI_INFO_PAD + line_h * i;
    f_draw_string(ui_state->arena, ui_state->font, rows[i].label, label_x, y, UI_INFO_LABEL_COLOR);
    f_draw_string(ui_state->arena, ui_state->font, rows[i].value, value_x, y, UI_INFO_VALUE_COLOR);
  }

  scratch_end(temp);
}

////////////////////////////////
//~ nb: Helpers

internal String8
ui_fmt(Arena *arena, char *fmt, ...)
{
  va_list args;
  va_start(args, fmt);
  int len = vsnprintf(NULL, 0, fmt, args);
  va_end(args);

  String8 result = {0};
  if(len > 0)
  {
    result.str  = arena_push(arena, len + 1);
    result.size = (u64)len;
    va_start(args, fmt);
    vsnprintf(result.str, len + 1, fmt, args);
    va_end(args);
  }
  return result;
}

internal String8
ui_fmt_bytes(Arena *arena, u64 bytes)
{
  if(bytes == 0)          return String("Unknown");
  if(bytes < 1024)        return ui_fmt(arena, "%llu B", bytes);
  if(bytes < 1024 * 1024) return ui_fmt(arena, "%.1f KB", (f64)bytes / 1024.0);
  if(bytes < 1024ull * 1024 * 1024) return ui_fmt(arena, "%.1f MB", (f64)bytes / (1024.0 * 1024.0));
  return ui_fmt(arena, "%.2f GB", (f64)bytes / (1024.0 * 1024.0 * 1024.0));
}

// nb: "C:/dir/image.png" -> "image.png"
internal String8
ui_file_name(String8 path)
{
  for(u64 i = path.size; i > 0; i -= 1)
  {
    if(path.str[i - 1] == '/' || path.str[i - 1] == '\\')
    {
      return (String8){path.str + i, path.size - i};
    }
  }
  return path;
}

// nb: cuts to max_bytes (including the "..."), without splitting a UTF-8 sequence
internal String8
ui_truncate(Arena *arena, String8 str, u64 max_bytes)
{
  if(str.size <= max_bytes)
  {
    return str;
  }
  u64 cut = max_bytes - 3;
  while(cut > 0 && ((u8)str.str[cut] & 0xC0) == 0x80)
  {
    cut -= 1;
  }
  return str8_cat(arena, (String8){str.str, cut}, String("..."));
}
