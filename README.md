# Pico
A blazingly fast image viewer.

This is a hobby project and not meant for production use.

![Screenshot of the UI](showcase.png)

Features include nearest, linear and a mipmap sampler, a multithreaded image loader, with fast and snappy zooming and panning

## Technical
This is a program primarily built to further my D3D11 and Win32 understanding. As such, it most likely suffers from several great programming sins.

When the program gets launched, the working directory is scanned for images [WIC](https://learn.microsoft.com/en-us/Windows/win32/wic/native-wic-codecs) is capable of decoding. The images get sorted using whichever sorting method `FindNextFileW` has as its default.

Separate loader threads get created at launch. The main thread provides these threads with the path of something I call _neighboring images_: i.e. images that are adjacent to the currently displayed image. The only job of these threads is to decode neighboring images using their own WIC instances, and provide the shared `ID3D11Device` with the data required to create a GPU texture. 

The text rendering is implemented using [DirectWrite](https://learn.microsoft.com/en-us/windows/win32/directwrite/direct-write-portal). Glyphs get cached to a ring buffer, with the hashing courtesy of [xxHash](https://github.com/cyan4973/xxhash).

I have found that 4 threads set to load 10 neighboring images provides a solid user experience. The result of this approach is that, on my machine, loading is never stalled, and scrolling through a folder with large images, several megabytes in size, is instantaneous. 

## Using
Default keymaps:
- `L`: linear sampler
- `P`: point sampler (nearest)
- `M`: mipmap sampler (default)
- `I`: information box
- `Space`: debug menu (ugly!)
- `WASD`: pan
- `Left/Right arrow`: change image
- `Mouse wheel`: zoom

## Building

You need the Windows SDK. 

``cl ..\src\main.c `` should produce the binary files. Alternatively, run the provided `build.bat` file with the MSVC environment variables set.

Build shaders with ``.\build_shaders.bat``, as this does program does not ship with dxcompiler.