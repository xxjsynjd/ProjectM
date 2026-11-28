# projectm-python

Python (pybind11) bindings for **libprojectM 4.2.0** — the open-source
Milkdrop-reimplementation music visualizer.

## Requirements

- Python ≥ 3.9
- numpy
- A working OpenGL / OpenGL ES context. The binding does **not** create a
  context for you; make one current (windowing toolkit or offscreen EGL/OSMesa)
  before constructing `ProjectM`.

## Usage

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

## Layout

- `projectm/_core.cpp` — pybind11 wrapper over the projectM-4 C ABI.
- `projectm/__init__.py` — Python package re-exports.
- `CMakeLists.txt` — adds the upstream libprojectM tree and builds the extension.

The upstream C++ library lives one level up in the repository root.
