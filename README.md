<h1 align="center">Seraph</h1>

<p align="center">
  A wing unfolds, one character at a time.<br>
  Real-time ASCII animation for Windows Terminal.
</p>

<p align="center">
  <a href="https://github.com/Tlixza/seraph/releases/download/v1.0.0/Seraph-Windows-x64.zip"><strong>Download for Windows 11 x64</strong></a>
  · <a href="film/">Black hole video</a>
  · <a href="#build-from-source">Build from source</a>
</p>

<p align="center">
  <img src="seraph.gif" width="800" alt="An angel floats in a black terminal. A single silver wing moves above a long, glinting sword.">
</p>

## Run it

Extract **Seraph-Windows-x64.zip** and double-click **Launch.bat**. The included portable Windows Terminal opens fullscreen with a small, bold font and a black background. Everything runs locally.

To use your own PowerShell window, run `.\Seraph.exe` from the extracted folder. Maximize the window and zoom out for finer detail.

| Key | Action |
| --- | --- |
| Space | Pause or resume |
| R | Replay the particle opening |
| Esc or Q | Exit |
| Alt + Enter | Toggle fullscreen |
| Ctrl + mouse wheel | Adjust character size |

## How it moves

The renderer reads [one image](art/original.jpg) and attaches the bright pixels to a flexible grid. Each feather follows its own curve with a slight delay. Small fragments from the image drift off the wing. A line of light travels along the blade.

After the opening, the motion repeats every 48 seconds. Each cell holds a printable ASCII character and one of 32 brightness levels. The renderer compares consecutive frames and sends only the changed runs to the terminal. It targets 60 FPS and follows elapsed time when the terminal falls behind.

```powershell
.\Seraph.exe --skip-intro
.\Seraph.exe --fps 30
.\Seraph.exe --seconds 15 --stats session.txt
```

The renderer adjusts to window size. If the image looks stretched, pass the width of one character divided by its height, for example `--aspect 0.5`.

## Build from source

Use [Zig 0.13.0 for Windows x64](https://ziglang.org/download/0.13.0/zig-windows-x86_64-0.13.0.zip) as the C++17 compiler. From the repository root with Zig on PATH, run

```powershell
.\src\Rebuild.bat
.\Seraph.exe
```

You can also pass the full path to `zig.exe` as the first argument to the build script. It runs [the tests](src/check.cpp) before building the executable. The tests reconstruct the screen from the ANSI stream, exercise resizes and verify the 48-second loop.

For a raw frame sequence, run

```powershell
.\Seraph.exe --frames 120 --width 216 --height 192 --aspect 0.5 --dump cells.bin
```

Each frame is a row-major sequence of two-byte cells. The first byte is the ASCII code and the second is brightness from 0 to 31.

## The portrait cut

The [film renderer](film/) uses the same C++ motion with a rotated camera. It adds the black hole, starlight and the `tlix.code` signature for the 12-second vertical video. The live terminal keeps the original composition.

## Third-party components

The Windows download includes [Windows Terminal 1.25.3131.0](https://github.com/microsoft/terminal/releases/tag/v1.25.3131.0), its license and notices, and the [portable profile](settings.json). [Cascadia Mono](film/Cascadia-LICENSE.txt) is distributed under the SIL Open Font License. The [libc++](src/libcxx-LICENSE.txt) and [MinGW](src/mingw-COPYING.txt) notices are included with the source.

