#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#pragma comment(lib, "user32")
#pragma comment(lib, "ole32")


#include <intrin.h>
#define Assert(cond) do{ if(!(cond)) __debugbreak(); } while(0)
#define AssertPow2(x) Assert(x > 0 && ( x & (x - 1)) == 0)

#include <stdint.h>
typedef int8_t      s8;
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
#include "resource.c"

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
    case WM_PAINT:
    //ValidateRect(hwnd, NULL);
    PAINTSTRUCT ps;
    BeginPaint(hwnd, &ps);
    EndPaint(hwnd, &ps);
    break;
    
    case WM_KEYDOWN:
    if(wParam == VK_ESCAPE)
    {
      PostQuitMessage(0);
    }
    if(wParam == VK_SPACE)
    {
      test_mode = !test_mode;
    }
    break;
    
    case WM_SIZE:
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
    break;
    
    case WM_ENTERSIZEMOVE:
    in_sizemove = 1;
    break;
    
    case WM_EXITSIZEMOVE:
    in_sizemove = 0;
    RECT rc;
    GetClientRect(hwnd, &rc);
    r_window_size_changed(rc.right - rc.left, rc.bottom - rc.top);
    break;
    
    case WM_POWERBROADCAST:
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
    break;
    
    case WM_DESTROY:
    PostQuitMessage(0);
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
    res_init();
    ////////////////////////////////
    r_set_window(hwnd, 976, 680);
    // NOTE(nb): ShowWindow() issues a WM_SIZE event, which will create size dependant resources for us 
    ShowWindow(hwnd, nCmdShow);
  }
  ////////////////////////////////
  
  R_Handle texture = res_load_image_from_file(res_state->arena, L"image.png");
  R_Handle baked_texture = f_bake_string(String("Watch Pins"));
  
  //- nb: Magenta texture
  unsigned char data[] = {
    0x00, 0x00, 0x00, 0xff,
    0xff, 0x00, 0xff, 0xff,
    0xff, 0x00, 0xff, 0xff,
    0x00, 0x00, 0x00, 0xff
  };
  R_Handle magenta_texture = r_tex2d_alloc(r_state->arena, 2, 2, data);
  InstanceData idata = 
  {
    {0, 0},
    {100, 100},
    R_UV_FULL,
    {0xffffffff},
  };
  
#if 0
  // -----------------------------------------------------------------------------
  // STARTS_WITH TESTS
  // -----------------------------------------------------------------------------
  
  // Basic usage
  b32 sw_01 = str8_starts_with(str8_lit("hello"), str8_lit("hel"), 0);      // Expected: 1
  b32 sw_02 = str8_starts_with(str8_lit("hello"), str8_lit("world"), 0);    // Expected: 0
  
  // The bug case from earlier (prefix longer than input)
  b32 sw_03 = str8_starts_with(str8_lit("hel"),   str8_lit("hello"), 0);    // Expected: 0
  
  // Exact match
  b32 sw_04 = str8_starts_with(str8_lit("hello"), str8_lit("hello"), 0);    // Expected: 1
  
  // Case sensitivity
  b32 sw_05 = str8_starts_with(str8_lit("Hello"), str8_lit("hel"), 0);      // Expected: 0
  b32 sw_06 = str8_starts_with(str8_lit("Hello"), str8_lit("hel"), 1);      // Expected: 1
  
  // Empty string edge cases
  b32 sw_07 = str8_starts_with(str8_lit("hello"), str8_lit(""), 0);         // Expected: 1
  b32 sw_08 = str8_starts_with(str8_lit(""),      str8_lit("hello"), 0);    // Expected: 0
  b32 sw_09 = str8_starts_with(str8_lit(""),      str8_lit(""), 0);         // Expected: 1
  
  // NULL pointer safety with zero size
  String8 null_str = {0};
  b32 sw_10 = str8_starts_with(null_str,          str8_lit(""), 0);         // Expected: 1
  b32 sw_11 = str8_starts_with(str8_lit("hello"), null_str, 0);             // Expected: 1
  b32 sw_12 = str8_starts_with(null_str,          str8_lit("a"), 0);        // Expected: 0
  
  
  // -----------------------------------------------------------------------------
  // ENDS_WITH TESTS
  // -----------------------------------------------------------------------------
  
  // Basic usage
  b32 ew_01 = str8_ends_with(str8_lit("test"),  str8_lit("st"), 0);         // Expected: 1
  b32 ew_02 = str8_ends_with(str8_lit("test"),  str8_lit("hello"), 0);      // Expected: 0
  
  // Suffix longer than input
  b32 ew_03 = str8_ends_with(str8_lit("st"),    str8_lit("test"), 0);       // Expected: 0
  
  // Exact match
  b32 ew_04 = str8_ends_with(str8_lit("test"),  str8_lit("test"), 0);       // Expected: 1
  
  // Case sensitivity
  b32 ew_05 = str8_ends_with(str8_lit("Test"),  str8_lit("ST"), 0);         // Expected: 0
  b32 ew_06 = str8_ends_with(str8_lit("Test"),  str8_lit("ST"), 1);         // Expected: 1
  
  // Single character match
  b32 ew_07 = str8_ends_with(str8_lit("hello"), str8_lit("o"), 0);          // Expected: 1
  b32 ew_08 = str8_ends_with(str8_lit("hello"), str8_lit("x"), 0);          // Expected: 0
  
  // Empty string edge cases
  b32 ew_09 = str8_ends_with(str8_lit("test"),  str8_lit(""), 0);          // Expected: 1
  b32 ew_10 = str8_ends_with(str8_lit(""),      str8_lit("test"), 0);       // Expected: 0
  b32 ew_11 = str8_ends_with(str8_lit(""),      str8_lit(""), 0);          // Expected: 1
  
  // NULL pointer safety
  b32 ew_12 = str8_ends_with(null_str,          null_str, 0);              // Expected: 1
  b32 ew_13 = str8_ends_with(null_str,          str8_lit("a"), 0);         // Expected: 0
#endif
  
  String8List list = res_get_images_in_directory(res_state->arena);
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
      float colors[4] = {0.0f, 0.0f, 0.0f, 1.0f};
      r_clear(colors);
      ////////////////////////////////
      r_draw_texture_centered(texture);
      r_draw_texture(baked_texture, 0, 200);
      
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
      
      WaitMessage();
    }
  }
  r_tex2d_release(texture);
  r_tex2d_release(baked_texture);
  r_tex2d_release(magenta_texture);
  res_destroy();
  f_destroy();
  r_destroy();
  return 0;
}