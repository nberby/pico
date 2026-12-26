#include "ui.h"

#include <stdarg.h>

internal void
ui_init(Arena *arena)
{
  ui_state = arena_push_zero(arena, sizeof(UI_State));
  ui_state->arena = arena;
  ui_state->font  = f_get_or_load_font_instance(arena, f_state->fallback_font_face, UI_INFO_FONT_SIZE);
  ui_state->strip.last_image_idx = (u32)-1; // nb: center on the first update

  //- nb: debug fonts
  F_FontFace *consolas = f_get_or_load_font_face(arena, String("Consolas"), DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL);
  F_FontFace *meiryo   = f_get_or_load_font_face(arena, String("Meiryo"), 0, 0);
  ui_state->debug_font_small = f_get_or_load_font_instance(arena, consolas, 12);
  ui_state->debug_font_large = f_get_or_load_font_instance(arena, consolas, 20);
  ui_state->debug_font_cjk   = f_get_or_load_font_instance(arena, meiryo, 20);

  // nb: images fit above the strip
  view_state->bottom_inset = UI_STRIP_HEIGHT;
}

internal void
ui_update(f64 dt)
{
  UI_Strip *strip = &ui_state->strip;

  //- nb: follow the view
  if(view_state->dir_serial != strip->last_dir_serial)
  {
    // nb: new folder, start from the left like the old list was never there
    strip->current_scroll  = 0.0f;
    strip->last_dir_serial = view_state->dir_serial;
    strip->last_image_idx  = (u32)-1;
  }
  if(view_state->image_idx != strip->last_image_idx)
  {
    strip->last_image_idx = view_state->image_idx;
    ui_strip_center_on_current();
  }

  //- nb: animate
  if(strip->is_animating)
  {
    f32 blend = 1.0f - expf(-15.0f * (f32)dt);
    f32 err   = strip->target_scroll - strip->current_scroll;
    strip->current_scroll += err * blend;
    if(fabsf(err) < 0.5f)
    {
      strip->current_scroll = strip->target_scroll;
      strip->is_animating   = 0;
    }
  }

  //- nb: request visible thumbnails. Done here rather than while drawing, so loading
  // continues as results arrive without needing frames in between.
  {
    u32 first, last;
    ui_strip_visible_range(&first, &last);
    for(u32 idx = first; idx < last; idx += 1)
    {
      ui_strip_request_thumb(idx);
    }
  }

  // nb: after scrolling, so hover matches what the next frame shows
  ui_update_hover(dt);
}

////////////////////////////////
//~ nb: Mouse and hover

internal void
ui_mouse_move(iVec2 pos)
{
  ui_state->mouse        = pos;
  ui_state->mouse_inside = 1;
}

internal void
ui_mouse_leave(void)
{
  ui_state->mouse_inside = 0;
}

// nb: takes the position rather than using hot_key, since WM_SETCURSOR arrives before
// the WM_MOUSEMOVE that would update it
internal b32
ui_wants_hand_cursor(iVec2 pos)
{
  return UI_HOT_KIND(ui_hot_key_at(pos)) == UI_HotKind_StripThumb;
}

internal u64
ui_hot_key_at(iVec2 pos)
{
  u64 result = 0;
  u32 thumb_idx = ui_strip_idx_at(pos);
  if(thumb_idx != (u32)-1)
  {
    result = UI_HOT_KEY(UI_HotKind_StripThumb, thumb_idx);
  }
  return result;
}

internal void
ui_update_hover(f64 dt)
{
  //- nb: find the hot element. Re-checked every update, not just on mouse moves, since
  // things also move under a still cursor (strip scrolling, resizing, folder changes).
  u64 hot = ui_state->mouse_inside ? ui_hot_key_at(ui_state->mouse) : 0;
  if(hot != ui_state->hot_key)
  {
    ui_state->hot_key = hot;
    r_request_frame();
  }

  //- nb: retarget, the hot element eases in, everything else out
  b32 hot_has_slot = (hot == 0);
  for(u32 i = 0; i < UI_HOVER_ANIM_COUNT; i += 1)
  {
    UI_HoverAnim *anim = &ui_state->hover_anims[i];
    if(anim->key != 0)
    {
      anim->target = (anim->key == hot) ? 1.0f : 0.0f;
      hot_has_slot |= (anim->key == hot);
    }
  }
  if(!hot_has_slot)
  {
    // nb: when the pool is full the element just doesn't animate
    for(u32 i = 0; i < UI_HOVER_ANIM_COUNT; i += 1)
    {
      UI_HoverAnim *anim = &ui_state->hover_anims[i];
      if(anim->key == 0)
      {
        *anim = (UI_HoverAnim){hot, 0.0f, 1.0f};
        break;
      }
    }
  }

  //- nb: animate
  f32 blend = 1.0f - expf(-15.0f * (f32)dt);
  for(u32 i = 0; i < UI_HOVER_ANIM_COUNT; i += 1)
  {
    UI_HoverAnim *anim = &ui_state->hover_anims[i];
    if(anim->key == 0)
    {
      continue;
    }
    if(anim->t != anim->target)
    {
      anim->t += (anim->target - anim->t) * blend;
      if(fabsf(anim->target - anim->t) < 0.01f)
      {
        anim->t = anim->target;
      }
    }
    if(anim->t == 0.0f && anim->target == 0.0f)
    {
      anim->key = 0; // nb: faded out, free the slot
    }
  }
}

internal f32
ui_hover_t(u64 key)
{
  for(u32 i = 0; i < UI_HOVER_ANIM_COUNT; i += 1)
  {
    if(ui_state->hover_anims[i].key == key)
    {
      return ui_state->hover_anims[i].t;
    }
  }
  return 0.0f;
}

internal void
ui_draw(void)
{
  ui_strip_draw();
  if(ui_state->show_info)
  {
    ui_draw_info();
  }
  if(view_state->image_count == 0)
  {
    f_draw_string_fallback(ui_state->arena, String("No images found in directory"), 0, 0, 0xffffffff);
  }
  if(ui_state->show_debug)
  {
    ui_draw_debug();
  }
}

internal b32
ui_is_animating(void)
{
  b32 result = ui_state->strip.is_animating;
  for(u32 i = 0; i < UI_HOVER_ANIM_COUNT; i += 1)
  {
    UI_HoverAnim *anim = &ui_state->hover_anims[i];
    result |= (anim->key != 0 && anim->t != anim->target);
  }
  return result;
}

internal void
ui_set_debug_stats(f64 frame_time, f64 fps, Arena *frame_arena)
{
  ui_state->debug_stats.frame_time  = frame_time;
  ui_state->debug_stats.fps         = fps;
  ui_state->debug_stats.frame_arena = frame_arena;
}

////////////////////////////////
//~ nb: Thumbnail strip

internal f32
ui_strip_max_scroll(void)
{
  f32 content_w = (f32)(view_state->image_count * UI_STRIP_THUMB_CELL + UI_STRIP_THUMB_PAD);
  return Max(content_w - (f32)r_state->width, 0.0f);
}

internal void
ui_strip_request_thumb(u32 idx)
{
#if THREADING_ENABLED
  View_Image *img = &view_state->images[idx];
  if(img->thumb_loaded || img->thumb_processing || loader_state->thumbs_in_flight >= UI_STRIP_MAX_THUMBS_IN_FLIGHT)
  {
    return;
  }
  // nb: if the push fails the queue is full, ui_update() retries next time around
  if(loader_push_thumb(idx, img->filename, UI_STRIP_THUMB_SIZE))
  {
    img->thumb_processing = 1;
  }
#else
  UNREFERENCED_PARAMETER(idx); // TODO(nb): thumbnails are only loaded with threading enabled
#endif
}

//- nb: layout, shared by drawing and hit testing so hover matches what is on screen

internal void
ui_strip_visible_range(u32 *out_first, u32 *out_last)
{
  f32 scroll = ui_state->strip.current_scroll;
  u32 first  = (u32)(Max(scroll - UI_STRIP_THUMB_PAD, 0.0f) / UI_STRIP_THUMB_CELL);
  u32 last   = (u32)((scroll + (f32)r_state->width) / UI_STRIP_THUMB_CELL) + 1;
  *out_first = Min(first, view_state->image_count);
  *out_last  = Min(last,  view_state->image_count);
}

internal f32
ui_strip_cell_x(u32 idx)
{
  return floorf(UI_STRIP_THUMB_PAD + (f32)(idx * UI_STRIP_THUMB_CELL) - ui_state->strip.current_scroll);
}

internal f32
ui_strip_cell_y(void)
{
  return (f32)r_state->height - UI_STRIP_HEIGHT + UI_STRIP_THUMB_PAD;
}

internal u32
ui_strip_idx_at(iVec2 pos)
{
  u32 first, last;
  ui_strip_visible_range(&first, &last);
  f32 cell_y = ui_strip_cell_y();
  if((f32)pos.y < cell_y || (f32)pos.y >= cell_y + UI_STRIP_THUMB_SIZE)
  {
    return (u32)-1;
  }
  for(u32 idx = first; idx < last; idx += 1)
  {
    f32 cell_x = ui_strip_cell_x(idx);
    if((f32)pos.x >= cell_x && (f32)pos.x < cell_x + UI_STRIP_THUMB_SIZE)
    {
      return idx;
    }
  }
  return (u32)-1;
}

internal void
ui_strip_draw(void)
{
  if(view_state->image_count == 0)
  {
    return;
  }

  f32 strip_y = (f32)r_state->height - UI_STRIP_HEIGHT;
  f32 cell_y  = ui_strip_cell_y();
  u32 first, last;
  ui_strip_visible_range(&first, &last);

  //- nb: background, outlines and placeholders. Drawn in one pass so they share a batch.
  r_draw_rect(0, strip_y, (f32)r_state->width, UI_STRIP_HEIGHT, 0.0f, 0xf0141414);
  for(u32 idx = first; idx < last; idx += 1)
  {
    f32 cell_x = ui_strip_cell_x(idx);
    f32 hover  = ui_hover_t(UI_HOT_KEY(UI_HotKind_StripThumb, idx));
    if(idx == view_state->image_idx)
    {
      r_draw_rect(cell_x - 2, cell_y - 2, UI_STRIP_THUMB_SIZE + 4, UI_STRIP_THUMB_SIZE + 4, 0.0f, 0xffffffff);
    }
    else if(hover > 0.0f)
    {
      // nb: faint outline fading in on hover
      u32 alpha = (u32)(hover * 0x60);
      r_draw_rect(cell_x - 2, cell_y - 2, UI_STRIP_THUMB_SIZE + 4, UI_STRIP_THUMB_SIZE + 4, 0.0f, (alpha << 24) | 0x00ffffff);
    }
    r_draw_rect(cell_x, cell_y, UI_STRIP_THUMB_SIZE, UI_STRIP_THUMB_SIZE, 0.0f, 0xff2a2a2a);
  }

  //- nb: thumbnails, centered in their cell at 1:1 so point sampling stays crisp
  for(u32 idx = first; idx < last; idx += 1)
  {
    View_Image *img = &view_state->images[idx];
    if(!img->thumb_loaded)
    {
      continue;
    }
    f32 cell_x = ui_strip_cell_x(idx);
    f32 x = cell_x + floorf((UI_STRIP_THUMB_SIZE - img->thumb_size.x) * 0.5f);
    f32 y = cell_y + floorf((UI_STRIP_THUMB_SIZE - img->thumb_size.y) * 0.5f);

    // nb: dim everything but the current image, hovering brightens
    u32 color = 0xffffffff;
    if(idx != view_state->image_idx)
    {
      f32 hover = ui_hover_t(UI_HOT_KEY(UI_HotKind_StripThumb, idx));
      u32 v = (u32)(0xa0 + (0xff - 0xa0) * hover);
      color = 0xff000000 | (v << 16) | (v << 8) | v;
    }
    r_draw_quad(x, y, img->thumb_size.x, img->thumb_size.y, 0, 0, 65535, 65535, color, img->thumb);
  }
}

internal b32
ui_strip_contains(iVec2 pos)
{
  return view_state->image_count > 0 && pos.y >= (i32)r_state->height - UI_STRIP_HEIGHT;
}

internal void
ui_strip_scroll(i16 delta)
{
  // nb: one wheel notch scrolls three thumbnails, wheel up scrolls left
  UI_Strip *strip = &ui_state->strip;
  f32 target = strip->target_scroll - ((f32)delta / WHEEL_DELTA) * UI_STRIP_THUMB_CELL * 3;
  strip->target_scroll = Clamp(0.0f, target, ui_strip_max_scroll());
  strip->is_animating  = 1;
}

internal void
ui_strip_click(iVec2 pos)
{
  // nb: clicks between thumbnails hit nothing
  u32 idx = ui_strip_idx_at(pos);
  if(idx != (u32)-1 && idx != view_state->image_idx)
  {
    view_set_image(idx);
  }
}

internal void
ui_strip_center_on_current(void)
{
  UI_Strip *strip = &ui_state->strip;
  f32 thumb_center = UI_STRIP_THUMB_PAD + (f32)(view_state->image_idx * UI_STRIP_THUMB_CELL) + UI_STRIP_THUMB_SIZE * 0.5f;
  strip->target_scroll = Clamp(0.0f, thumb_center - (f32)r_state->width * 0.5f, ui_strip_max_scroll());
  strip->is_animating  = 1;
}

////////////////////////////////
//~ nb: Info panel

internal void
ui_draw_info(void)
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

    // nb: the size is known from the thumbnail before the full image is loaded
    if(img->size.x > 0.0f)
    {
      rows[row_count++] = (UI_InfoRow){String("Dimensions"), ui_fmt(temp.arena, "%u x %u", (u32)img->size.x, (u32)img->size.y)};
      rows[row_count++] = (UI_InfoRow){String("Zoom"), ui_fmt(temp.arena, "%.0f%%", view_state->current_size.x / img->size.x * 100.0f)};
    }
    else
    {
      rows[row_count++] = (UI_InfoRow){String("Dimensions"), img->is_loaded ? String("Unknown") : String("Loading...")};
    }
    if(!view_image_is_ready(img))
    {
      String8 status = img->is_loaded ? String("Failed to load") : String("Loading...");
      if(img->thumb_loaded)
      {
        status = img->is_loaded ? String("Failed, showing thumbnail") : String("Loading, showing thumbnail");
      }
      rows[row_count++] = (UI_InfoRow){String("Status"), status};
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
//~ nb: Debug overlay

// TODO(nb): Get rid of this, or streamline it
internal void
ui_draw_debug_arena_stat(Arena *arena_to_see, char *label, f32 x, f32 y, u32 color)
{
  ArenaStats stats = arena_get_stats(arena_to_see);

  char buffer[256];
  int len = 0;
  if (stats.blocks > 1)
  {
    len = sprintf_s(buffer, sizeof(buffer), "%s: %.1f MB (%llu bytes) / %llu MB (%u blocks)",
                    label, (f32)stats.used / 1024/1024, stats.used, stats.reserved / 1024/1024, stats.blocks);
  }
  else
  {
    len = sprintf_s(buffer, sizeof(buffer), "%s: %.1f MB (%llu bytes) / %llu MB",
                    label, (f32)stats.used / 1024/1024, stats.used, stats.reserved / 1024/1024);
  }

  if (len > 0)
  {
    f_draw_string(ui_state->arena, ui_state->debug_font_small, (String8){ buffer, (u64)len }, x, y, color);
  }
}

internal void
ui_draw_debug(void)
{
  Arena *arena = ui_state->arena;
  UI_DebugStats *stats = &ui_state->debug_stats;

  f_draw_string(arena, ui_state->debug_font_cjk,   String("日本語テストテキスト"), 400, 260, 0xffffffff);
  f_draw_string(arena, ui_state->debug_font_small, String("actually caching different fonts now"), 400, 300, 0xffffffff);
  f_draw_string(arena, ui_state->debug_font_large, String("actually caching different fonts now"), 400, 340, 0xffffffff);

  //- nb: draw strings of images in folder
  {
    u32 ih = 200; // nb: below the stats column on the right
    for(u32 idx = 0; idx < view_state->image_count; idx++)
    {
      View_Image img = view_state->images[idx];
      f_draw_string_fallback(arena, img.filename, 0, (f32)ih, 0xffffffff);

      if(img.is_loaded != 0)
      {
        f_draw_string_fallback(arena, String("Loaded"), 100, (f32)ih, 0xff2f5fff);
      }
      ih+=20;
    }
    f_draw_string_fallback(arena, String("CURRENT"), 160, (f32)view_state->image_idx * 20 + 200, 0xff2f5fff);
  }

  //- nb: draw font atlases
  F_Atlas *atlas = f_state->atlas;
  for(u32 idx = 0; atlas != NULL; idx++)
  {
    r_draw_quad((f32)(400 + idx * F_ATLAS_SIZE), 400, F_ATLAS_SIZE, F_ATLAS_SIZE, 0, 0, 65535, 65535, 0xffffffff, atlas->texture);
    atlas = atlas->next;
  }

  //- nb: draw frame time
  {
    if(view_state->is_animating || ui_is_animating())
    {
      f_draw_string_fallback(arena, String("Animating"), 700, 40, 0xff0000FF);
    }

    char buff[128];
    u32 len = sprintf_s(buff, 128, "frame time: %f", stats->frame_time);
    f_draw_string_fallback(arena, ((String8){buff, len}), 700, 60, 0xffffffff);

    len = sprintf_s(buff, 128, "fps: %.3f", stats->fps);
    f_draw_string_fallback(arena, ((String8){buff, len}), 700, 80, 0xffffffff);
  }

  //- nb: draw arenas
  {
    f32 y = 20.0f;
    f32 line_height = 20.0f;
    u32 text_color = 0xffffffff;
    ui_draw_debug_arena_stat(arena,                 "arena",                 0, y, text_color); y += line_height;
    ui_draw_debug_arena_stat(stats->frame_arena,    "frame_arena",           0, y, text_color); y += line_height;
    ui_draw_debug_arena_stat(view_state->dir_arena, "view_state->dir_arena", 0, y, text_color); y += line_height;
    ui_draw_debug_arena_stat(scratch_pool[0],       "scratch_pool[0]",       0, y, text_color); y += line_height;
    ui_draw_debug_arena_stat(scratch_pool[1],       "scratch_pool[1]",       0, y, text_color); y += line_height;
  }

  {
    char buff[64];
    u32 len = sprintf_s(buff, 64, "glyphs: %llu", glyph_counter);
    f_draw_string_fallback(arena, (String8){buff, len}, 700, 100, 0xffffffff);
    len = sprintf_s(buff, 64, "instances: %u", r_state->instance_count);
    f_draw_string_fallback(arena, (String8){buff, len}, 700, 120, 0xffffffff);
    len = sprintf_s(buff, 64, "draw calls: %llu (last frame)", draw_calls_last_frame);
    f_draw_string_fallback(arena, (String8){buff, len}, 700, 140, 0xffffffff);
    // nb: +1, this frame is about to be presented
    len = sprintf_s(buff, 64, "presents: %llu", present_counter + 1);
    f_draw_string_fallback(arena, (String8){buff, len}, 700, 20, 0xffffffff);
    len = sprintf_s(buff, 64, "total scratch used: %llu (%.1f MB)",scratch_used, (f32)scratch_used/1024/1024);
    f_draw_string_fallback(arena, (String8){buff, len}, 700, 160, 0xffffffff);
  }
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
