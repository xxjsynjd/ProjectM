# projectm-python

Python (pybind11) bindings for **libprojectM 4.2.0** — the open-source
Milkdrop-reimplementation music visualizer.

## Requirements

- Python ≥ 3.9
- numpy
- A working OpenGL / OpenGL ES context. The core binding does **not** create
  one; for headless use the bundled :class:`~projectm.Renderer`, which opens a
  GLX context on an X server (e.g. Xvfb) and manages an offscreen framebuffer.

## Headless / offline rendering (recommended)

Start a virtual X server once, then use :class:`~projectm.Renderer`, which
creates the context + FBO, renders into it, and returns a numpy RGB image per
frame:

```bash
Xvfb :99 -screen 0 1024x768x24 &
```

```python
import numpy as np
import projectm

with projectm.Renderer(640, 480) as renderer:
    renderer.pm.load_preset_file("idle://")

    for block in audio_blocks:          # float32 PCM, mono or stereo
        image = renderer.render(block)  # (H, W, 3) uint8 RGB
        # save image / encode video ...
```

`renderer.pm` is the underlying :class:`~projectm.ProjectM` instance, so all
parameters and preset methods are available on it.

## Core binding (bring your own context)

If you already manage a GL context (windowing toolkit or custom EGL/OSMesa),
use the raw API directly:

```python
import numpy as np
import projectm

print(projectm.version_string())  # "4.2.0"

pm = projectm.ProjectM()
pm.set_window_size(640, 480)
pm.set_preset_duration(30.0)

# Feed mono or stereo float32 PCM, samples in [-1, 1].
mono = np.zeros(1024, dtype=np.float32)
pm.add_pcm_float(mono)

stereo = np.zeros((1024, 2), dtype=np.float32)
pm.add_pcm_float(stereo)

pm.render_frame()
```

To read the frame back in this mode, render into your own FBO with
`render_frame_fbo(fbo_id)` and `glReadPixels` from that FBO; reading the
default framebuffer after `render_frame()` disturbs GL state and crashes on
subsequent frames.

## PCM formats

| Method | dtype | Notes |
| --- | --- | --- |
| `add_pcm_float(arr, channels=0)` | float32, `[-1, 1]` | default |
| `add_pcm_int16(arr, channels=0)` | int16 | |
| `add_pcm_uint8(arr, channels=0)` | uint8 | |

1-D array = mono, 2-D `(frames, channels)` = stereo; `channels=0` auto-detects.

## Layout

- `projectm/_core.cpp` — pybind11 wrapper over the projectM-4 C ABI.
- `projectm/offscreen.py` — headless GLX context, offscreen FBO and `Renderer`.
- `projectm/__init__.py` — Python package re-exports.
- `CMakeLists.txt` — adds the upstream libprojectM tree and builds the extension.

The upstream C++ library lives one level up in the repository root.
