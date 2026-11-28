"""Offscreen OpenGL context helpers for headless rendering.

The :mod:`projectm` binding does not create an OpenGL context on its own. This
module provides a small, dependency-light helper that opens a headless GLX
context on an X server (e.g. Xvfb), creates an offscreen framebuffer, renders
projectM into it, and reads the frame back as a numpy array.

Why a custom FBO
----------------
projectM renders into its own internal surfaces. Reading the default frame
buffer right after ``render_frame()`` disturbs the GL state and crashes on the
second frame. The stable headless path is: create our own FBO + color texture,
render into it with ``render_frame_fbo()``, then ``glReadPixels`` from that FBO.

Example
-------
::

    import numpy as np
    import projectm

    with projectm.Renderer(640, 480) as renderer:
        renderer.pm.load_preset_file("idle://")
        for block in audio_blocks:
            image = renderer.render(block)   # H x W x 3 uint8 RGB

Notes
-----
- The GLX backend needs a running X server (set ``DISPLAY`` or pass
  ``display=``). On a headless Linux box, start Xvfb first::

      Xvfb :99 -screen 0 1024x768x24 &

- EGL / surfaceless and OSMesa backends are not implemented yet; this is the
  first headless path verified against the Mesa llvmpipe software renderer.
"""

from __future__ import annotations

import ctypes
import os
from typing import Optional

import numpy as np

from ._core import ProjectM

# GL constants
_GL_RGB = 0x1907
_GL_RGBA = 0x1908
_GL_UNSIGNED_BYTE = 0x1401
_GL_TEXTURE_2D = 0x0DE1
_GL_FRAMEBUFFER = 0x8D40
_GL_COLOR_ATTACHMENT0 = 0x8CE0
_GL_TEXTURE_MIN_FILTER = 0x2801
_GL_TEXTURE_MAG_FILTER = 0x2800
_GL_LINEAR = 0x2600
_GL_FRAMEBUFFER_COMPLETE = 0x8CD5
_GLX_RGBA = 4


class OffscreenContext:
    """A headless GLX context with its own offscreen framebuffer.

    Parameters
    ----------
    width, height:
        Framebuffer size in pixels.
    display:
        X display name. Defaults to the ``DISPLAY`` environment variable,
        falling back to ``:99.0``.
    """

    def __init__(self, width: int, height: int, display: Optional[str] = None):
        self.width = int(width)
        self.height = int(height)
        self.fbo = 0
        self._texture = 0
        self._dpy = None
        self._ctx = None
        self._win = None
        self._xlib = None
        self._gl = None

        display_name = display or os.environ.get("DISPLAY") or ":99.0"
        self._open_glx(display_name)
        self._create_fbo()

    # -- setup ------------------------------------------------------------

    def _open_glx(self, display_name: str) -> None:
        xlib = ctypes.CDLL("libX11.so.6")
        gl = ctypes.CDLL("libGL.so.1")

        xlib.XOpenDisplay.restype = ctypes.c_void_p
        xlib.XDefaultScreen.restype = ctypes.c_int
        xlib.XDefaultRootWindow.restype = ctypes.c_ulong
        gl.glXChooseVisual.restype = ctypes.c_void_p
        gl.glXCreateContext.restype = ctypes.c_void_p
        gl.glXMakeCurrent.restype = ctypes.c_int
        gl.glXDestroyContext.restype = None

        dpy = xlib.XOpenDisplay(display_name.encode())
        if not dpy:
            raise RuntimeError(
                f"Cannot open X display {display_name!r}. Start Xvfb or set DISPLAY."
            )
        screen = xlib.XDefaultScreen(dpy)
        root = xlib.XDefaultRootWindow(dpy, screen)

        attribs = (ctypes.c_int * 2)(_GLX_RGBA, 0)
        visual = gl.glXChooseVisual(dpy, screen, attribs)
        if not visual:
            raise RuntimeError("No RGBA GLX visual available on the display.")

        ctx = gl.glXCreateContext(dpy, visual, None, True)
        if not ctx:
            raise RuntimeError("Cannot create a GLX context.")
        if not gl.glXMakeCurrent(dpy, root, ctx):
            raise RuntimeError("Cannot make the GLX context current.")

        self._xlib = xlib
        self._gl = gl
        self._dpy = dpy
        self._ctx = ctx
        self._win = root

    def _create_fbo(self) -> None:
        gl = self._gl
        gl.glGenFramebuffers.restype = None
        gl.glGenFramebuffers.argtypes = [ctypes.c_int, ctypes.POINTER(ctypes.c_uint)]
        gl.glBindFramebuffer.argtypes = [ctypes.c_uint, ctypes.c_uint]
        gl.glGenTextures.restype = None
        gl.glGenTextures.argtypes = [ctypes.c_int, ctypes.POINTER(ctypes.c_uint)]
        gl.glBindTexture.argtypes = [ctypes.c_uint, ctypes.c_uint]
        gl.glTexImage2D.argtypes = [
            ctypes.c_uint, ctypes.c_int, ctypes.c_int,
            ctypes.c_int, ctypes.c_int, ctypes.c_int,
            ctypes.c_uint, ctypes.c_uint, ctypes.c_void_p,
        ]
        gl.glTexParameteri.argtypes = [ctypes.c_uint, ctypes.c_uint, ctypes.c_int]
        gl.glFramebufferTexture2D.argtypes = [
            ctypes.c_uint, ctypes.c_uint, ctypes.c_uint,
            ctypes.c_uint, ctypes.c_int,
        ]
        gl.glCheckFramebufferStatus.restype = ctypes.c_uint
        gl.glCheckFramebufferStatus.argtypes = [ctypes.c_uint]

        fbo = ctypes.c_uint(0)
        tex = ctypes.c_uint(0)
        gl.glGenFramebuffers(1, ctypes.byref(fbo))
        gl.glGenTextures(1, ctypes.byref(tex))
        self.fbo = fbo.value
        self._texture = tex.value

        gl.glBindFramebuffer(_GL_FRAMEBUFFER, self.fbo)
        gl.glBindTexture(_GL_TEXTURE_2D, self._texture)
        gl.glTexParameteri(_GL_TEXTURE_2D, _GL_TEXTURE_MIN_FILTER, _GL_LINEAR)
        gl.glTexParameteri(_GL_TEXTURE_2D, _GL_TEXTURE_MAG_FILTER, _GL_LINEAR)
        gl.glTexImage2D(
            _GL_TEXTURE_2D, 0, _GL_RGBA, self.width, self.height, 0,
            _GL_RGBA, _GL_UNSIGNED_BYTE, None,
        )
        gl.glFramebufferTexture2D(
            _GL_FRAMEBUFFER, _GL_COLOR_ATTACHMENT0, _GL_TEXTURE_2D, self._texture, 0
        )
        status = gl.glCheckFramebufferStatus(_GL_FRAMEBUFFER)
        gl.glBindFramebuffer(_GL_FRAMEBUFFER, 0)

        if status != _GL_FRAMEBUFFER_COMPLETE:
            raise RuntimeError(f"Offscreen FBO incomplete (status {status}).")

    # -- render target -----------------------------------------------------

    def bind_target(self) -> None:
        """Bind the offscreen FBO as the current draw framebuffer."""
        self._gl.glBindFramebuffer(_GL_FRAMEBUFFER, self.fbo)

    def release_target(self) -> None:
        """Unbind the FBO, returning to the default framebuffer."""
        self._gl.glBindFramebuffer(_GL_FRAMEBUFFER, 0)

    def read_frame(self, width: Optional[int] = None,
                   height: Optional[int] = None) -> np.ndarray:
        """Read the bound FBO back as an ``(H, W, 3)`` uint8 RGB array.

        The FBO must be bound (see :meth:`bind_target`). The image is flipped
        so its origin is the top-left, like a normal image array.
        """
        w = int(width or self.width)
        h = int(height or self.height)
        buf = np.zeros((h, w, 3), dtype=np.uint8)
        self._gl.glReadPixels.restype = None
        self._gl.glReadPixels.argtypes = [
            ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
            ctypes.c_uint, ctypes.c_uint, ctypes.c_void_p,
        ]
        self._gl.glReadPixels(
            0, 0, w, h, _GL_RGB, _GL_UNSIGNED_BYTE, buf.ctypes.data
        )
        return np.flipud(buf).copy()

    # -- teardown ----------------------------------------------------------

    def close(self) -> None:
        if self._gl and self._ctx:
            self._gl.glXMakeCurrent(self._dpy, 0, None)
            self._gl.glXDestroyContext(self._dpy, self._ctx)
            self._ctx = None
        if self._xlib and self._dpy:
            self._xlib.XCloseDisplay(self._dpy)
            self._dpy = None

    def __enter__(self) -> "OffscreenContext":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()


class Renderer:
    """High-level headless renderer combining an offscreen context and ProjectM.

    Parameters
    ----------
    width, height:
        Viewport / framebuffer size in pixels.
    display:
        X display name for the GLX backend (see :class:`OffscreenContext`).
    """

    def __init__(self, width: int, height: int, display: Optional[str] = None):
        self.width = int(width)
        self.height = int(height)
        self.context = OffscreenContext(self.width, self.height, display=display)
        self.pm = ProjectM()
        self.pm.set_window_size(self.width, self.height)

    def render(self, samples: np.ndarray, channels: int = 0) -> np.ndarray:
        """Feed one PCM block, render a frame into the offscreen FBO, and
        return the image as ``(H, W, 3)`` uint8 RGB.

        Parameters
        ----------
        samples:
            float32 PCM array. 1-D mono, 2-D ``(frames, channels)`` stereo.
        channels:
            0 to auto-detect, otherwise :data:`MONO` / :data:`STEREO`.
        """
        self.pm.add_pcm_float(samples, channels)
        self.context.bind_target()
        self.pm.render_frame_fbo(self.context.fbo)
        image = self.context.read_frame(self.width, self.height)
        self.context.release_target()
        return image

    def close(self) -> None:
        self.pm.close()
        self.context.close()

    def __enter__(self) -> "Renderer":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()
