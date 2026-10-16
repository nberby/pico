#define WIN32_LEAN_AND_MEAN

/* TODO(nb): 

2. Fallback font
3. MsgWaitForMultipleObjects

*/

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h> // custom border

#pragma comment(lib, "user32")
#pragma comment(lib, "ole32")
#pragma comment(lib, "dwmapi")

////////////////////////////////
//~ nb: Includes
#include "util/coreutil.h"
#include "util/mathutil.h"
#include "util/arenautil.c"
#include "util/stringutil.c"


global int test_mode = 0;
global u64 glyph_counter = 0;
global u64 draw_call_counter = 0;
#define CUSTOM_TITLE_BAR 0


////////////////////////////////
//~ nb: Scratch functions
// TODO(nb): make thread local and use for multithreading?
#define SCRATCH_POOL_SIZE 2
global Arena *scratch_pool[SCRATCH_POOL_SIZE]; 
global u64 scratch_used;
// Pass a conflict arena
internal Temp
scratch_begin_conflict(Arena *conflict_arena)
{
  Arena *selected_arena = NULL;
  
  for(u32 idx = 0; idx < SCRATCH_POOL_SIZE; idx += 1)
  {
    Arena *candidate = scratch_pool[idx];
    if(candidate == NULL)
    {
      
      // nb: allocate thread local arena
      scratch_pool[idx] = arena_alloc(); 
      candidate = scratch_pool[idx];
    }
    
    // nb: if no conflict
    if(candidate != conflict_arena)
    {
      selected_arena = candidate;
      break;
    }
  }
  
  // nb: fallback in case all arenas are busy (shouldn't happen)
  if(selected_arena == NULL)
  {
    __debugbreak();
    selected_arena = scratch_pool[0];
  }
  return temp_begin(selected_arena);
}

internal Temp
scratch_begin()
{
  return scratch_begin_conflict(NULL);
}

internal void
scratch_end(Temp temp)
{
  scratch_used += temp.arena->pos;
  temp_end(temp);
}

////////////////////////////////
//~ nb: Module includes
#include "render.c"
#include "font.c"
#include "view.c"

// TODO(nb): Get rid of this, or streamline it
internal void
debug_draw_arena_stat(Arena *arena, F_FontInstance *instance, Arena *arena_to_see, char *label, f32 x, f32 y, u32 color)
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
    f_draw_string(arena, instance, (String8){ buffer, (u64)len }, x, y, color);
  }
}

// nb: resize the swapchain, and re-fit the image and strip to the new window size
internal void
window_size_changed(u32 width, u32 height)
{
  if(r_window_size_changed(width, height))
  {
    view_reset_image();
    view_strip_center_on_current();
  }
}

////////////////////////////////
//~ nb: Message callback
LRESULT CALLBACK WndProc(HWND hwnd,
                         UINT message,
                         WPARAM wParam,
                         LPARAM lParam)
{
  static u8 in_sizemove = 0;
  static u8 minimized = 0;
  static u8 in_suspend = 0;
  
  switch(message)
  {
    
    //- nb: paint
    case WM_PAINT:
    {
      //ValidateRect(hwnd, NULL);
      PAINTSTRUCT ps;
      BeginPaint(hwnd, &ps);
      EndPaint(hwnd, &ps);
    }
    break;
    
    //- nb: key down
    case WM_KEYDOWN:
    {
      if(wParam == VK_ESCAPE)
      {
        PostQuitMessage(0);
      }
      else if(wParam == VK_SPACE)
      {
        test_mode = !test_mode;
      }
      else if(wParam == VK_RIGHT)
      {
        view_image_next();
      }
      else if(wParam == VK_LEFT)
      {
        view_image_previous();
      }
      else if(wParam == VK_PRIOR)
      { 
        POINT mouse_pt;
        GetCursorPos(&mouse_pt);
        ScreenToClient(hwnd, &mouse_pt);
        iVec2 pos = 
        {
          mouse_pt.x,
          mouse_pt.y
        };
        view_zoom(1, pos);
      }
      else if(wParam == VK_NEXT)
      {
        POINT mouse_pt;
        GetCursorPos(&mouse_pt);
        ScreenToClient(hwnd, &mouse_pt);
        iVec2 pos = 
        {
          mouse_pt.x,
          mouse_pt.y
        };
        view_zoom(-1, pos);
      }
      else if(wParam == 'R')
      {
        view_reset_image();
      }
      
#if 0    
      else if(wParam == '1')
      {
        view_get_images_in_directory(view_state->dir_arena, String("dir1/"));
        view_set_image(0);
      }
      else if(wParam == '2')
      {
        view_get_images_in_directory(view_state->dir_arena, String("dir2/"));
        view_set_image(0);
      }
#endif
      
      else if(wParam == 'L')
      {
        r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &r_state->linear_sampler);
      }
      else if(wParam == 'P')
      {
        r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &r_state->point_sampler);
      }
      else if(wParam == 'M')
      {
        // nb: the default, mipmapped
        r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &r_state->mip_sampler);
      }
      else if(wParam == 'W')
      {
        view_pan((Vec2){0, 100.0});
      }
      else if(wParam == 'A')
      {
        view_pan((Vec2){100.0, 0});
      }
      else if(wParam == 'S')
      {
        view_pan((Vec2){0, -100.0});
      }
      else if(wParam == 'D')
      {
        view_pan((Vec2){-100.0, 0});
      }
      
    }
    break;
    
    //- nb: left mouse button down
    local_persist b32 is_panning = 0;
    local_persist iVec2 pan_pos = {0};
    case WM_LBUTTONDOWN:
    {
      pan_pos = (iVec2)
      {
        GET_X_LPARAM(lParam),
        GET_Y_LPARAM(lParam)
      };
      if(view_strip_contains(pan_pos))
      {
        view_strip_click(pan_pos);
        break;
      }
      is_panning = 1;
      SetCapture(hwnd);
    }
    break;
    
    //- nb: left mouse button up
    case WM_LBUTTONUP:
    {
      is_panning = 0;
      ReleaseCapture();
    }
    break;
    
    //- nb: mouse wheel
    case WM_MOUSEWHEEL:
    {
      i16 delta = GET_WHEEL_DELTA_WPARAM(wParam);
      POINT mouse_pt;
      GetCursorPos(&mouse_pt);
      ScreenToClient(hwnd, &mouse_pt);
      iVec2 pos = 
      {
        mouse_pt.x,
        mouse_pt.y
      };
      if(view_strip_contains(pos))
      {
        view_strip_scroll(delta);
      }
      else
      {
        view_zoom(delta, pos);
      }
    }
    break;
    
    //- nb: mouse move
    case WM_MOUSEMOVE:
    {
      if (is_panning)
      {
        iVec2 current_pos =
        {
          GET_X_LPARAM(lParam),
          GET_Y_LPARAM(lParam)
        };
        
        iVec2 delta = 
        {
          current_pos.x - pan_pos.x,
          current_pos.y - pan_pos.y
        };
        
        view_state->current_offset.x += (f32)delta.x;
        view_state->current_offset.y += (f32)delta.y;
        view_state->target_offset.x += (f32)delta.x;
        view_state->target_offset.y += (f32)delta.y;
        
        
        pan_pos = current_pos;
      }
    }
    break;
    
    //- nb: resize
    case WM_SIZE:
    {
      if(wParam == SIZE_MINIMIZED)
      {
        if(!minimized)
        {
          minimized = 1;
          in_suspend = 1;
        }
      }
      else if(minimized)
      {
        minimized = 0;
        in_suspend = 0;
      }
      else if(!in_sizemove)
      {
        window_size_changed(LOWORD(lParam), HIWORD(lParam));
      }
    }
    break;
    
    //- nb: sizemove 
    case WM_ENTERSIZEMOVE:
    {
      in_sizemove = 1;
    }
    break;
    
    //-
    case WM_EXITSIZEMOVE:
    {
      in_sizemove = 0;
      RECT rc;
      GetClientRect(hwnd, &rc);
      window_size_changed(rc.right - rc.left, rc.bottom - rc.top);
    }
    break;
    
    //- nb: suspend
    case WM_POWERBROADCAST:
    {
      switch(wParam)
      {
        case PBT_APMQUERYSUSPEND:
        in_suspend = 1;
        return TRUE;
        
        case PBT_APMRESUMESUSPEND:
        if(!minimized)
        {
          in_suspend = 0;
        }
        return TRUE;
      }
    }
    break;
    
#if CUSTOM_TITLE_BAR
    case WM_NCCALCSIZE:
    {
      if(wParam == TRUE)
      {
        // nb: suppress non-client area calculation to extend client area into frame
        return 0;
      }
    }
    break;
    
    //- nb: custom title bar
    case WM_NCHITTEST:
    {
      POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
      
      RECT rect;
      GetWindowRect(hwnd, &rect);
      
      // nb: tweak these?
      const i32 border_width    = 6;
      const i32 titlebar_height = 32; 
      
      // nb: check border
      b32 check_top    = pt.y >= rect.top   && pt.y < rect.top + border_width;
      b32 check_bottom = pt.y < rect.bottom && pt.y >= rect.bottom - border_width;
      b32 check_left   = pt.x >= rect.left  && pt.x < rect.left + border_width;
      b32 check_right  = pt.x < rect.right  && pt.x >= rect.right - border_width;
      if(check_top && check_left)     return HTTOPLEFT;
      if(check_top && check_right)    return HTTOPRIGHT;
      if(check_bottom && check_left)  return HTBOTTOMLEFT;
      if(check_bottom && check_right) return HTBOTTOMRIGHT;
      if(check_top)                   return HTTOP;
      if(check_bottom)                return HTBOTTOM;
      if(check_left)                  return HTLEFT;
      if(check_right)                 return HTRIGHT;
      
      // nb: get client coordinates
      ScreenToClient(hwnd, &pt);
      
      if(pt.y < titlebar_height)
      {
        
#if 0
        // nb: If hovering over custom title bar buttons, send the inputs through
        if(check_for_ui_buttons(pt)) 
        {
          return HTCLIENT;
        }
#endif
        // nb: title bar areas
        return HTCAPTION;
      }
      
      // nb: standard client area
      return HTCLIENT;
    }
    break;
#endif
    
    //- nb: destroy
    case WM_DESTROY:
    {
      PostQuitMessage(0);
      return 0;
    }
    break;
    
    default:
    return DefWindowProc(hwnd, message, wParam, lParam);
  }
  return 0;
}

////////////////////////////////
//~ nb: Entry point
int WINAPI wWinMain(HINSTANCE hInstance, 
                    HINSTANCE hPrevInstance, 
                    PWSTR pCmdLine, 
                    int nCmdShow)
{
  UNREFERENCED_PARAMETER(hPrevInstance);
  UNREFERENCED_PARAMETER(pCmdLine);
  const char *class_name = "pico";
  
  Arena *arena       = arena_alloc();
  Arena *frame_arena = arena_alloc();
  ////////////////////////////////
  {
    
    //- nb window class registration
    WNDCLASSEX wc = {0};
    {
      wc.cbSize = sizeof(WNDCLASSEX);
      wc.style = CS_HREDRAW | CS_VREDRAW;
      wc.lpfnWndProc = WndProc;
      wc.hInstance = hInstance;
      wc.hCursor = LoadCursor(NULL, IDC_ARROW);
      wc.lpszClassName = class_name;
      
      wc.hIconSm = LoadIcon(hInstance, MAKEINTRESOURCE(101));
      wc.hIcon   = LoadIcon(hInstance, MAKEINTRESOURCE(101));
    }
    
    
    RegisterClassEx(&wc);
    
    //SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    //SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    
    //- nb: window creation
    HWND hwnd = CreateWindowEx(WS_EX_NOREDIRECTIONBITMAP, // fix ugly resizing
                               class_name,
                               class_name,
                               WS_OVERLAPPEDWINDOW, //^ WS_THICKFRAME ^ WS_MAXIMIZEBOX,
                               CW_USEDEFAULT, CW_USEDEFAULT,
                               976, 680,
                               NULL,
                               NULL,
                               hInstance,
                               NULL);
    
#if !CUSTOM_TITLE_BAR
    // nb: dwmapi custom border color
    COLORREF border_color = RGB(20, 20, 20); 
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &border_color, sizeof(border_color));
#endif
    ////////////////////////////////
    
    //- nb: subsystem inits
    r_init(arena);
    f_init(arena);
    view_init(arena);
    ////////////////////////////////
    r_set_window(hwnd, 976, 680);
    
    // NOTE(nb): ShowWindow() issues a WM_SIZE event, which will create size dependant resources for us.
    // NOTE(nb): The r_window_size_changed() function will check if the new area is equal to the old area.
    // When Windows adds the title bar and its border, it needs to re-calculate the client area to exclude
    // the added borders. When intercepting the WM_NCCALCSIZE event, this re-calculation does not take place.
    // Because of this, the initial call to r_window_size_changed() will _not_ create size dependent resources,
    // so we need to do this manually.
#if CUSTOM_TITLE_BAR
    r_create_window_size_dependent_resources();
#endif
    ShowWindow(hwnd, nCmdShow);
  }
  ////////////////////////////////
  
  
  //- nb: Timing/performance info
  LARGE_INTEGER p_frequency;
  LARGE_INTEGER p_frame_start;
  LARGE_INTEGER p_frame_end;
  f64           p_delta = 0.0f;
  
  QueryPerformanceFrequency(&p_frequency);
  QueryPerformanceCounter(&p_frame_start);
  
  f64 fps_counter_timer = 0.0;
  i32 fps_frame_count   = 0;
  f64 current_fps       = 0.0;
  ////////////////////////////////
  
  // TODO(nb): make this better
  String8 directory = String("*");
  u32 image_idx     = 0;
  if(__argc > 1)
  {
    // TODO(nb): proper argument parsing
    size_t length = wcslen(__wargv[1]);
    String16 filename16 = {__wargv[1], length};
    String8  filename8  = str8_from_16(arena, filename16);
    directory = filename8;
    view_parse_argv(view_state->dir_arena, directory);
  }
  else
  {
    view_get_images_in_directory(view_state->dir_arena, directory);
    view_set_image(0);
  }
  
  //- nb: font stuff
  F_FontFace *consolas = f_get_or_load_font_face(arena, String("Consolas"), DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL);
  F_FontFace *meiryo = f_get_or_load_font_face(arena, String("Meiryo"), 0, 0);
  
  F_FontInstance *consolas12 = f_get_or_load_font_instance(arena, consolas, 12);
  F_FontInstance *consolas20 = f_get_or_load_font_instance(arena, consolas, 20);
  F_FontInstance *meiryo20 = f_get_or_load_font_instance(arena, meiryo, 20);
  
  
  b32 should_quit = 0;
  ////////////////////////////////
  //- nb: message loop
  MSG msg = {0};
  while(!should_quit)
  {
    while(PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
    {
      if (msg.message == WM_QUIT)
      {
        should_quit = 1;
        break;
      }
      
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    {
      
      if(should_quit)
      {
        break;
      }
      
      QueryPerformanceCounter(&p_frame_start);
      ////////////////////////////////
      arena_clear(frame_arena);
      r_begin_frame(frame_arena);
      f_frame();
#if THREADING_ENABLED
      // nb: poll before drawing so finished loads show this frame, and so
      // view_draw() can queue more thumbnails as soon as slots free up
      view_poll_result(view_state->thread_context->result_queue);
#endif
      view_animate(p_delta);
      view_draw();

      if(view_state->image_count == 0)
      {
        f_draw_string_fallback(arena, String("No images found in directory"), 0, 0, 0xffffffff);
      }
      
      //- nb: Debug/test mode
      if(test_mode)
      {
        f_draw_string(arena, meiryo20, String("日本語テストテキスト"), 400, 260, 0xffffffff);
        f_draw_string(arena, consolas12, String("actually caching different fonts now"), 400, 300, 0xffffffff);
        f_draw_string(arena, consolas20, String("actually caching different fonts now"), 400, 340, 0xffffffff);
        
        //- nb: draw strings of images in folder
        {
          u32 ih = 140;;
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
          f_draw_string_fallback(arena, String("CURRENT"), 160, (f32)view_state->image_idx * 20 + 140, 0xff2f5fff);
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
          if(view_state->is_animating)
          {
            f_draw_string_fallback(arena, String("Animating"), 700, 40, 0xff0000FF);
          }
          
          char buff[128];
          u32 len = sprintf_s(buff, 128, "frame time: %f", p_delta);
          f_draw_string_fallback(arena, ((String8){buff, len}), 700, 60, 0xffffffff);
          
          len = sprintf_s(buff, 128, "fps: %.3f", current_fps);
          f_draw_string_fallback(arena, ((String8){buff, len}), 700, 80, 0xffffffff);
        }
        
        //- nb: draw arenas
        {
          f32 y = 20.0f;
          f32 line_height = 20.0f;
          u32 text_color = 0xffffffff;
          debug_draw_arena_stat(arena, consolas12, arena,                "arena",  0, y, text_color); y += line_height;
          debug_draw_arena_stat(arena, consolas12, frame_arena,          "frame_arena",  0, y, text_color); y += line_height;
          debug_draw_arena_stat(arena, consolas12, view_state->dir_arena,"view_state->dir_arena",  0, y, text_color); y += line_height;
          debug_draw_arena_stat(arena, consolas12, scratch_pool[0],      "scratch_pool[0]",        0, y, text_color); y += line_height;
          debug_draw_arena_stat(arena, consolas12, scratch_pool[1],      "scratch_pool[1]",        0, y, text_color); y += line_height;}
        
        {
          char buff[64];
          u32 len = sprintf_s(buff, 64, "glyphs: %llu", glyph_counter);
          f_draw_string_fallback(arena, (String8){buff, len}, 700, 100, 0xffffffff);
          len = sprintf_s(buff, 64, "instances: %u", r_state->instance_count);
          f_draw_string_fallback(arena, (String8){buff, len}, 700, 120, 0xffffffff);
          len = sprintf_s(buff, 64, "draw calls: %llu", draw_call_counter);
          f_draw_string_fallback(arena, (String8){buff, len}, 700, 140, 0xffffffff);
          len = sprintf_s(buff, 64, "scratch used: %llu (%.1f MB)",scratch_used, (f32)scratch_used/1024/1024);
          f_draw_string_fallback(arena, (String8){buff, len}, 700, 160, 0xffffffff);
        }
      }
      
      scratch_used = 0;
      ////////////////////////////////
      r_end_frame();
      ////////////////////////////////
      
      //- nb: calculate frame time
      // nb: keep rendering while loads are in flight so results show up without input
      if(!view_state->is_animating && view_state->work_in_flight == 0)
      {
        // nb: a playing GIF wakes us for its next frame, otherwise wait for input
        u32 wait_ms = view_ms_until_redraw();
        if(wait_ms == INFINITE)
        {
          WaitMessage();
        }
        else
        {
          MsgWaitForMultipleObjects(0, NULL, FALSE, wait_ms, QS_ALLINPUT);
        }
        QueryPerformanceCounter(&p_frame_start);
        fps_frame_count   = 0;
        fps_counter_timer = 0.0;
      }
      QueryPerformanceCounter(&p_frame_end);
      p_delta = (f64)(p_frame_end.QuadPart - p_frame_start.QuadPart) / (f64)p_frequency.QuadPart;
      p_frame_start = p_frame_end;
      if(p_delta > 0.1)
      {
        p_delta = 1.0 / 60.0;
      }
      if(view_state->is_animating)
      {
        fps_frame_count++;
        fps_counter_timer += p_delta;
        if(fps_counter_timer >= 0.1)
        {
          current_fps = (f64)fps_frame_count / fps_counter_timer;
          fps_frame_count   = 0;
          fps_counter_timer = 0.0;
        }
      }
    }
  }
  arena_release(scratch_pool[0]);
  arena_release(scratch_pool[1]);
  
  view_destroy();
  f_destroy();
  r_destroy();
  
  arena_release(frame_arena);
  arena_release(arena);
  return 0;
}

