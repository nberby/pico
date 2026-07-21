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

#define internal    static
#define global      static

#define Kilobytes(x) x*1024
#define Megabytes(x) x*1024*1024

#define RESERVE_SIZE Megabytes(64)
#define COMMIT_SIZE  Kilobytes(64)
#define PAGE_SIZE    4096

#define AlignPow2(pos, align) (((pos) + (align) - 1) & ~((align) - 1))
#define Min(A,B) (((A)<(B))?(A):(B))
#define Max(A,B) (((A)>(B))?(A):(B))
#define ClampTop(A,X) Min(A,X)
#define ClampBot(X,B) Max(X,B)
#define Clamp(A,X,B) (((X)<(A))?(A):((X)>(B))?(B):(X))


global int test_mode = 0;

////////////////////////////////
//~ nb: Arena
typedef struct Arena Arena;
struct Arena
{
  void   *base_ptr;
  u64    reserved;
  u64    committed;
  u64    pos;
  
  u64    base_pos;
  u64    reserve_size;
  u64    commit_size;
};
Arena *arena_alloc()
{
  void *ptr = VirtualAlloc(0, RESERVE_SIZE, MEM_RESERVE, PAGE_READWRITE);
  VirtualAlloc(ptr, COMMIT_SIZE, MEM_COMMIT, PAGE_READWRITE);
  Arena *arena = (Arena*)ptr;
  {
    arena->pos          = AlignPow2(sizeof(Arena), 16);
    arena->base_pos     = 0;
    arena->reserved     = RESERVE_SIZE;
    arena->reserve_size = RESERVE_SIZE;
    arena->committed    = COMMIT_SIZE;
    arena->commit_size  = COMMIT_SIZE;
  }
  return arena;
}
void arena_release(Arena *arena)
{
  VirtualFree(arena, 0, MEM_RELEASE);
}
void *arena_push(Arena *arena, u64 size)
{
  u64 pos_pre = AlignPow2(arena->pos, 16);
  u64 pos_pst = pos_pre + size;
  
  // TODO(nb): chain more arenas
  if(pos_pst > arena->reserved)
  {
    __debugbreak();
  }
  
  // nb: commit new pages
  if(arena->committed < pos_pst)
  {
    //__debugbreak();
    u64 cmt_pst_aligned = pos_pst + arena->commit_size - 1;
    cmt_pst_aligned -= cmt_pst_aligned % arena->commit_size;
    u64 cmt_pst_clamped = ClampTop(cmt_pst_aligned, arena->reserved);
    u64 cmt_size = cmt_pst_clamped - arena->committed;
    u8 *cmt_ptr = (u8 *)arena + arena->committed;
    VirtualAlloc(cmt_ptr, cmt_size, MEM_COMMIT, PAGE_READWRITE);
    arena->committed = cmt_pst_clamped;
  }
  
  // nb: return the start of the allocation, then update the cursor
  void *result = (u8*)arena + pos_pre;
  arena->pos = pos_pst;
  return result;
}
void *arena_push_zero(Arena *arena, u64 size)
{
  void *result = arena_push(arena, size);
  ZeroMemory(result, size);
  return result;
}
void arena_pop_to(Arena *arena, u64 pos)
{
  u64 big_pos = ClampBot(AlignPow2(sizeof(Arena), 16), pos);
  u64 new_pos = big_pos - arena->base_pos;
  Assert(new_pos <= arena->pos);
  arena->pos = new_pos;
}
void arena_clear(Arena *arena)
{
  arena_pop_to(arena, 0);
}
typedef struct Temp Temp;
struct Temp
{
  Arena *arena;
  u64 pos;
};
Temp temp_begin(Arena *arena)
{
  Temp temp = {0};
  temp.arena = arena;
  temp.pos = arena->pos;
  return temp;
}
void temp_end(Temp temp)
{
  arena_pop_to(temp.arena, temp.pos);
}

////////////////////////////////

//- nb: includes
#include "linmath.h"

#include "stringutil.c"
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
  
  R_Handle texture = res_load_image_from_file(L"image.png");
  R_Handle baked_texture = r_bake_string(String("Watch Pins"));
  
  //- nb: Magenta texture
  unsigned char data[] = {
    0x00, 0x00, 0x00, 0xff,
    0xff, 0x00, 0xff, 0xff,
    0xff, 0x00, 0xff, 0xff,
    0x00, 0x00, 0x00, 0xff
  };
  R_Handle magenta_texture = r_tex2d_alloc(2, 2, data);
  InstanceData idata = 
  {
    {0, 0},
    {100, 100},
    R_UV_FULL,
    {0xffffffff},
  };
  
  String8List list = res_get_files_in_directory();
  String8Node *node = list.first;
#if 0
  while(node)
  {
    OutputDebugString(node->string.str);
    OutputDebugString("\n");
    node = node->next;
  }
#endif
  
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
      int ih = 120;
      while(node)
      {
        f_draw_string(node->string, 0, ih, 0xffffffff);
        ih+=20;
        node = node->next;
      }
      node = list.first;
      //r_submit_batch(&idata, 1, magenta_texture);
      //r_draw_box(10, r_state->height - 70, 200, 60, 0x80ffff80);
      //f_draw_string(String("Test drawing"), 12, r_state->height - 70, 0xffffffff);
      
      F_Atlas *atlas = f_state->atlas;
      for(u32 idx = 0; atlas != NULL; idx++)
      {
        r_draw_texture(atlas->texture, idx * F_ATLAS_SIZE, 0);
        atlas = atlas->next;
      }
      if(test_mode)
      {
        f_draw_string(String("Watch Pins"), 
                      0, 
                      250,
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