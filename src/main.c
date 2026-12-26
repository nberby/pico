#define WIN32_LEAN_AND_MEAN

/* TODO(nb):

2. Fallback font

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


global u64 glyph_counter = 0;
global u64 draw_call_counter = 0;    // nb: DrawInstanced calls in the frame being built, reset every frame
global u64 draw_calls_last_frame = 0; // nb: draw_call_counter of the last presented frame, for display
global u64 present_counter = 0; // nb: total frames presented, to check on-demand rendering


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
#include "decode.c"
#include "loader.c"
#include "view.c"
#include "ui.c"

// nb: anything still moving that needs another frame right away
internal b32
app_is_animating(void)
{
  return view_state->is_animating || ui_is_animating();
}

// nb: resize the swapchain, and re-fit the image and strip to the new window size
internal void
window_size_changed(u32 width, u32 height)
{
  if(r_window_size_changed(width, height))
  {
    view_reset_image();
    ui_strip_center_on_current();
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
  static b32 tracking_mouse_leave = 0;

  //- nb: these (may) change what is on screen, so draw one frame. Mouse moves don't: they
  // only update the hover state, and ui_update() decides whether that needs a frame.
  switch(message)
  {
    case WM_PAINT:
    case WM_KEYDOWN:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_MOUSEWHEEL:
    case WM_SIZE:
    case WM_EXITSIZEMOVE:
    {
      if(r_state)
      {
        r_request_frame();
      }
    }
    break;
  }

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
        ui_state->show_debug = !ui_state->show_debug;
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
        r_set_sampler(R_SamplerKind_Linear);
      }
      else if(wParam == 'P')
      {
        r_set_sampler(R_SamplerKind_Point);
      }
      else if(wParam == 'M')
      {
        // nb: the default, mipmapped
        r_set_sampler(R_SamplerKind_Mip);
      }
      else if(wParam == 'I')
      {
        ui_state->show_info = !ui_state->show_info;
      }
      else if(wParam == 'W')
      {
        view_pan((Vec2){0, 100.0}, 1);
      }
      else if(wParam == 'A')
      {
        view_pan((Vec2){100.0, 0}, 1);
      }
      else if(wParam == 'S')
      {
        view_pan((Vec2){0, -100.0}, 1);
      }
      else if(wParam == 'D')
      {
        view_pan((Vec2){-100.0, 0}, 1);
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
      if(ui_strip_contains(pan_pos))
      {
        ui_strip_click(pan_pos);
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
      if(ui_strip_contains(pos))
      {
        ui_strip_scroll(delta);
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
      iVec2 current_pos =
      {
        GET_X_LPARAM(lParam),
        GET_Y_LPARAM(lParam)
      };
      ui_mouse_move(current_pos);

      // nb: ask for a WM_MOUSELEAVE, so hover clears when the cursor leaves the window
      if(!tracking_mouse_leave)
      {
        TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
        tracking_mouse_leave = TrackMouseEvent(&tme);
      }

      if (is_panning)
      {
        Vec2 delta =
        {
          (f32)(current_pos.x - pan_pos.x),
          (f32)(current_pos.y - pan_pos.y)
        };
        view_pan(delta, 0); // nb: requests a frame
        pan_pos = current_pos;
      }
    }
    break;

    case WM_MOUSELEAVE:
    {
      tracking_mouse_leave = 0;
      ui_mouse_leave();
    }
    break;

    case WM_SETCURSOR:
    {
      if(LOWORD(lParam) == HTCLIENT)
      {
        POINT mouse_pt;
        GetCursorPos(&mouse_pt);
        ScreenToClient(hwnd, &mouse_pt);
        b32 hand = ui_wants_hand_cursor((iVec2){mouse_pt.x, mouse_pt.y});
        SetCursor(LoadCursor(NULL, hand ? IDC_HAND : IDC_ARROW));
        return TRUE;
      }
      return DefWindowProc(hwnd, message, wParam, lParam);
    }
    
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
    
    // nb: dwmapi custom border color
    COLORREF border_color = RGB(20, 20, 20);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &border_color, sizeof(border_color));
    ////////////////////////////////
    
    //- nb: subsystem inits
    r_init(arena);
    f_init(arena);
    view_init(arena);
    ui_init(arena);
    ////////////////////////////////
    r_set_window(hwnd, 976, 680);
    
    // NOTE(nb): ShowWindow() issues a WM_SIZE event, which will create size dependant resources for us.
    // The 976x680 passed above is the outer window size, so the client area is smaller and
    // r_window_size_changed() always sees a difference here.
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
      //- nb: update. Cheap CPU work that runs every time around, and requests a frame
      // (r_request_frame()) only when something visible changed.
      // nb: an animation that settles this update still needs its last frame drawn
      b32 was_animating = app_is_animating();
#if THREADING_ENABLED
      // nb: apply finished loads, before ui_update() so it can queue more thumbnails
      // as soon as slots free up
      view_poll_results();
#endif
      view_animate(p_delta);
      ui_update(p_delta);
      if(view_frame_due())
      {
        r_request_frame();
      }

      //- nb: draw, only when needed
      if(r_state->frame_requested || was_animating || app_is_animating())
      {
        arena_clear(frame_arena);
        r_begin_frame(frame_arena);
        f_frame();
        view_draw();
        ui_set_debug_stats(p_delta, current_fps, frame_arena);
        ui_draw();
        scratch_used = 0;
        r_end_frame();
      }
      ////////////////////////////////

      //- nb: sleep until there is something to do: input, a finished load, or the next GIF frame
      if(!app_is_animating())
      {
        u32 wait_ms = view_ms_until_redraw(); // nb: INFINITE without a playing GIF
#if THREADING_ENABLED
        HANDLE loader_event = loader_wait_handle();
        MsgWaitForMultipleObjects(1, &loader_event, FALSE, wait_ms, QS_ALLINPUT);
#else
        MsgWaitForMultipleObjects(0, NULL, FALSE, wait_ms, QS_ALLINPUT);
#endif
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
      if(app_is_animating())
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

