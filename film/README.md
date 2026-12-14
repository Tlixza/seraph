# Seraph / portrait cut

<img src="portrait.png" width="270" align="right" alt="A luminous black hole above the winged figure in the vertical cut">

The 12-second vertical edition adds a tilted accretion disk, a drifting star field and a small signature. The output is a silent 1080 × 1920 H.264 video at 60 FPS.

[portrait.cpp](portrait.cpp) rotates the camera by 18 degrees and measures every pose before choosing a fixed crop. It writes 720 frames of ASCII cells. [render.py](render.py) traces light paths around the black hole, animates the disk through that lens and composites the layers with a short shutter.

## Render on Windows

Use Zig 0.13.0, Python 3.12 and FFmpeg with libx264. Make sure `zig`, `python` and `ffmpeg` are on PATH. Run these commands in PowerShell from the repository root.

```powershell
.\film\Build.bat
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r film\requirements.txt
.\.venv\Scripts\python.exe film\render.py
```

The result is `build\Seraph.mp4`. Each run replaces the previous output. The audio from the social post is separate.

To experiment, change the camera angle in `portrait.cpp` and run the build again. The position, radius, tilt, elevation and brightness of the black hole are the six arguments to `Hole` in `main()` in `render.py`. Changes to the lighting only require running the last command.

