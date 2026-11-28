"""Python bindings for libprojectM 4.2.0 (Milkdrop reimplementation).

Quick start
-----------
A current OpenGL (or OpenGL ES) context must be made current *before* creating
a :class:`ProjectM` instance::

    import projectm

    pm = projectm.ProjectM()
    pm.set_window_size(640, 480)
    pm.add_pcm_float(samples)      # numpy float32 array, mono or stereo
    pm.render_frame()

The binding does not create an OpenGL context for you; pair it with a context
backend such as EGL/OSMesa offscreen rendering or a windowing toolkit.
"""

from ._core import (  # noqa: F401
    ProjectM,
    MONO,
    STEREO,
    LOG_NOTSET,
    LOG_TRACE,
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL,
    version_string,
    vcs_version_string,
    version_components,
    set_log_level,
)
from .offscreen import OffscreenContext, Renderer  # noqa: F401

__all__ = [
    "ProjectM",
    "OffscreenContext",
    "Renderer",
    "MONO",
    "STEREO",
    "LOG_NOTSET",
    "LOG_TRACE",
    "LOG_DEBUG",
    "LOG_INFO",
    "LOG_WARN",
    "LOG_ERROR",
    "LOG_FATAL",
    "version_string",
    "vcs_version_string",
    "version_components",
    "set_log_level",
]

try:
    __version__ = version_string()
except Exception:  # pragma: no cover - fallback if the native lib is missing
    __version__ = "0.0.0"
