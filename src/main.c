#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#pragma comment(lib, "user32")
#pragma comment(lib, "ole32")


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

#define RESERVE_SIZE Megabytes(64)
#define COMMIT_SIZE  Kilobytes(64)
#define PAGE_SIZE    4096

#define ArraySize(s) sizeof(s) / sizeof(s[0])

#define AlignPow2(pos, align) (((pos) + (align) - 1) & ~((align) - 1))
#define Min(A,B) (((A)<(B))?(A):(B))
#define Max(A,B) (((A)>(B))?(A):(B))
#define ClampTop(A,X) Min(A,X)
#define ClampBot(X,B) Max(X,B)
#define Clamp(A,X,B) (((X)<(A))?(A):((X)>(B))?(B):(X))


global int test_mode = 0;

////////////////////////////////
//~ nb: Includes
#include "util/mathutil.h"
#include "util/arenautil.c"
#include "util/stringutil.c"

#include "render.c"
#include "font.c"
#include "gallery.c"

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
        gal_image_next();
      }
      else if(wParam == VK_LEFT)
      {
        gal_image_previous();
      }
      else if(wParam == 'R')
      {
        gal_reset();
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
      gal_zoom(delta, pos);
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
        
        gal_state->current_offset.x += (f32)delta.x;
        gal_state->current_offset.y += (f32)delta.y;
        gal_state->target_offset.x += (f32)delta.x;
        gal_state->target_offset.y += (f32)delta.y;
        
        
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
    
    ////////////////////////////////
    
    //- nb: subsystem inits
    r_init();
    f_init();
    gal_init();
    ////////////////////////////////
    r_set_window(hwnd, 976, 680);
    // NOTE(nb): ShowWindow() issues a WM_SIZE event, which will create size dependant resources for us 
    ShowWindow(hwnd, nCmdShow);
  }
  ////////////////////////////////
  
  GAL_Image *img = gal_image_from_file(gal_state->arena, String("1765512107513893.png"));
  
  gal_image_set(img);
  
  String8List list = gal_get_images_in_directory(gal_state->arena);
  String8Node *node = list.first;
  ////////////////////////////////
  //- nb: message loop
  MSG msg = {0};
  while(msg.message != WM_QUIT)
  {
    if(PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
    {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }else
    {
      ////////////////////////////////
      float colors[4] = {0.078f, 0.078f, 0.078f, 1.0f};
      //float colors[4] = {0.13f, 0.13f, 0.13f, 1.0f};
      r_clear(colors);
      ////////////////////////////////
      
      gal_animate(0.016);
      gal_draw();
      
      //- nb: draw strings of images in folder
      {
        int ih = 120;
        while(node)
        {
          f_draw_string(node->string, 0, ih, 0xffffffff);
          ih+=20;
          node = node->next;
        }
        node = list.first;
      }
      
      //- nb: draw font atlases
      F_Atlas *atlas = f_state->atlas;
      for(u32 idx = 0; atlas != NULL; idx++)
      {
        r_draw_texture(atlas->texture, idx * F_ATLAS_SIZE, 0);
        atlas = atlas->next;
      }
      if(test_mode)
      {
        f_draw_string(String("just a random string to test12305"), 
                      0, 
                      50,
                      0xffffffff);
      }
      
      ////////////////////////////////
      r_present();
      f_frame();
      ////////////////////////////////
      
      if(!gal_state->is_animating)
      {
        WaitMessage();
      }
    }
  }
  gal_destroy();
  f_destroy();
  r_destroy();
  return 0;
}