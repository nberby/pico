#define WIN32_LEAN_AND_MEAN

/* TODO(nb): 

1. F_FontInstance
2. Fallback font
3. MsgWaitForMultipleObjects

*/

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h> // custom border

#pragma comment(lib, "user32")
#pragma comment(lib, "ole32")
#pragma comment(lib, "dwmapi")

#include <intrin.h>
#define Assert(cond) do{ if(!(cond)) __debugbreak(); } while(0)
#define AssertPow2(x) Assert(x > 0 && ( x & (x - 1)) == 0)
#define Alert(message) MessageBox(0, message, "Alert", MB_OK)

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


global int test_mode = 0;
#define CUSTOM_TITLE_BAR 0

////////////////////////////////
//~ nb: Includes
#include "util/mathutil.h"
#include "util/arenautil.c"
#include "util/stringutil.c"

////////////////////////////////
//~ nb: Scratch functions
// TODO(nb): make thread local and use for multithreading?
#define SCRATCH_POOL_SIZE 2
global Arena *scratch_pool[SCRATCH_POOL_SIZE]; 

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
  temp_end(temp);
}

////////////////////////////////
//~ nb: Module includes
#include "render.c"
#include "font.c"
#include "view.c"

// TODO(nb): Get rid of this, or streamline it
internal void
debug_draw_arena_stat(Arena *arena, char *label, f32 x, f32 y, u32 color)
{
  ArenaStats stats = arena_get_stats(arena);
  
  char buffer[256];
  int len = 0;
  if (stats.blocks > 1)
  {
    len = sprintf_s(buffer, sizeof(buffer), "%s: %llu MB (%llu bytes) / %llu MB (%u blocks)", 
                    label, stats.used / 1024/1024, stats.used, stats.reserved / 1024/1024, stats.blocks);
  }
  else
  {
    len = sprintf_s(buffer, sizeof(buffer), "%s: %llu MB (%llu bytes) / %llu MB", 
                    label, stats.used / 1024/1024, stats.used, stats.reserved / 1024/1024);
  }
  
  if (len > 0)
  {
    f_draw_string_fallback((String8){ buffer, (u64)len }, x, y, color);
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
        view_reset();
      }
      else if(wParam == 'L')
      {
        r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &r_state->linear_sampler);
      }
      else if(wParam == 'P')
      {
        r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &r_state->point_sampler);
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
      view_zoom(delta, pos);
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
        r_window_size_changed(LOWORD(lParam), HIWORD(lParam));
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
      r_window_size_changed(rc.right - rc.left, rc.bottom - rc.top);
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
    r_init();
    f_init();
    view_init();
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
  
  view_get_images_in_directory();
  // TODO(nb): set to the image opened by the program
  view_set_image(4);
  
  //- nb: font stuff
  F_FontFace *consolas = f_get_or_load_font_face(String("Consolas"), DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL);
  F_FontFace *meiryo = f_get_or_load_font_face(String("Meiryo"), 0, 0);
  
  F_FontInstance *consolas14 = f_get_or_load_font_instance(consolas, 14);
  F_FontInstance *consolas20 = f_get_or_load_font_instance(consolas, 20);
  F_FontInstance *meiryo20 = f_get_or_load_font_instance(meiryo, 20);
  ////////////////////////////////
  
  InstanceData box_data =
  {
    {20, 20},
    {500, 100},
    {127, 127, 127, 127},
    0xff202020,
    20.0
  };
  
  ////////////////////////////////
  //- nb: message loop
  MSG msg = {0};
  while(msg.message != WM_QUIT)
  {
    if(PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
    {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    else
    {
      
      QueryPerformanceCounter(&p_frame_start);
      ////////////////////////////////
      //- nb: clear screen
      float colors[4] = {0.078f, 0.078f, 0.078f, 1.0f};
      r_clear(colors);
      ////////////////////////////////
      
      f_frame();
      view_animate(p_delta);
      view_draw();
      
      
      r_submit_batch(&box_data, 1, f_state->atlas->texture);
      
      
#if THREADING_ENABLED
      view_poll_result(view_state->thread_context->result_queue);
#endif
      if(view_state->image_count == 0)
      {
        f_draw_string_fallback(String("No images found in directory"), 0, 0, 0xffffffff);
      }
      
      //- nb: Debug/test mode
      if(test_mode)
      {
        f_draw_string(consolas14, String("actually caching different fonts now"), 400, 300, 0xffffffff);
        f_draw_string(consolas20, String("actually caching different fonts now"), 400, 340, 0xffffffff);
        
        
        //- nb: draw strings of images in folder
        {
          u32 ih = 140;;
          for(u32 idx = 0; idx < view_state->image_count; idx++)
          {
            View_Image img = view_state->images[idx];
            f_draw_string_fallback(img.filename, 0, (f32)ih, 0xffffffff);
            
            if(img.is_loaded != 0)
            {
              f_draw_string_fallback(String("Loaded"), 100, (f32)ih, 0xff2f5fff);
            }
            ih+=20;
          }
          f_draw_string_fallback(String("CURRENT"), 160, (f32)view_state->image_idx * 20 + 140, 0xff2f5fff);
        }
        
        //- nb: draw font atlases
        F_Atlas *atlas = f_state->atlas;
        for(u32 idx = 0; atlas != NULL; idx++)
        {
          r_draw_texture(atlas->texture, (f32)(400 + idx * F_ATLAS_SIZE), 400);
          atlas = atlas->next;
        }
        
        //- nb: draw frame time
        {
          if(view_state->is_animating)
          {
            f_draw_string_fallback(String("Animating"), 700, 40, 0xff0000FF);
          }
          
          char buff[128];
          u32 len = sprintf_s(buff, 128, "frame time: %f", p_delta);
          f_draw_string_fallback(((String8){buff, len}), 700, 60, 0xffffffff);
          
          len = sprintf_s(buff, 128, "fps: %.3f", current_fps);
          f_draw_string_fallback(((String8){buff, len}), 700, 80, 0xffffffff);
        }
        
        //- nb: draw arenas
        {
          f32 y = 20.0f;
          f32 line_height = 20.0f;
          u32 text_color = 0xffffffff;
          debug_draw_arena_stat(r_state->arena,        "r_state->arena",        0, y, text_color); y += line_height;
          debug_draw_arena_stat(f_state->arena,        "f_state->arena",        0, y, text_color); y += line_height;
          debug_draw_arena_stat(f_state->frame_arena,  "f_state->frame_arena",  0, y, text_color); y += line_height;
          debug_draw_arena_stat(view_state->arena,      "view_state->arena",      0, y, text_color); y += line_height;
          
          debug_draw_arena_stat(scratch_pool[0],      "scratch_pool[0]",      0, y, text_color); y += line_height;
          debug_draw_arena_stat(scratch_pool[1],      "scratch_pool[1]",      0, y, text_color); y += line_height;
        }
        
        {
          char buff[64];
          u32 len = sprintf_s(buff, 64, "glyphs: %llu", counter);
          f_draw_string_fallback((String8){buff, len}, 700, 100, 0xffffffff);
        }
      }
      
      ////////////////////////////////
      
      r_present();
      ////////////////////////////////
      
      //- nb: calculate frame time
      if(!view_state->is_animating)
      {
        WaitMessage();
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
  return 0;
}
