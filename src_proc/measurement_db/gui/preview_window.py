"""OpenCV magma preview with vmin/vmax trackbars (absolute image range)."""

from __future__ import annotations

import math
import threading
from typing import ClassVar, Optional

import cv2
import numpy as np

from ..asc_io import apply_display_range
from ..preset_utils import load_asc_image_oriented
from ..models import ScanCache

_active_lock = threading.Lock()
_active_session: Optional["AscPreviewSession"] = None


def _trackbar_precision(span: float) -> float:
    if span <= 0:
        return 1.0
    if span <= 1e-4:
        return 1e8
    if span <= 1e-2:
        return 1e6
    if span <= 1:
        return 1e4
    if span <= 100:
        return 100.0
    if span <= 10000:
        return 1.0
    return max(1.0, span / 10000.0)


class AscPreviewSession:
    """Non-blocking OpenCV preview in a background thread (one window at a time)."""

    _counter: ClassVar[int] = 0

    def __init__(self, asc_path: str, cache: Optional[ScanCache] = None) -> None:
        AscPreviewSession._counter += 1
        self.asc_path = asc_path
        self.cache = cache
        self._img: Optional[np.ndarray] = None
        self._win = f"ASC_Preview_{AscPreviewSession._counter}"
        self._thread: Optional[threading.Thread] = None
        self._stop = threading.Event()
        self._precision = 1.0
        self._img_min = 0.0
        self._img_max = 1.0

    def _load(self) -> None:
        self._img = load_asc_image_oriented(self.asc_path, cache=self.cache)

    def _on_trackbar(self, _val: int) -> None:
        pass

    def _pos_to_value(self, pos: int) -> float:
        return self._img_min + pos / self._precision

    def _window_alive(self) -> bool:
        try:
            return cv2.getWindowProperty(self._win, cv2.WND_PROP_VISIBLE) >= 1
        except cv2.error:
            return False

    def _render_loop(self) -> None:
        if self._img is None:
            return
        raw = self._img.astype(np.float64)
        finite = raw[np.isfinite(raw)]
        if finite.size == 0:
            img_min, img_max = 0.0, 1.0
        else:
            img_min = float(np.min(finite))
            img_max = float(np.max(finite))
        if img_max <= img_min:
            img_max = img_min + 1.0
        span = img_max - img_min
        precision = _trackbar_precision(span)
        tb_max = max(1, int(math.ceil(span * precision)))

        self._precision = precision
        self._img_min = img_min
        self._img_max = img_max

        try:
            cv2.namedWindow(self._win, cv2.WINDOW_NORMAL)
            cv2.createTrackbar("vmin", self._win, 0, tb_max, self._on_trackbar)
            cv2.createTrackbar("vmax", self._win, tb_max, tb_max, self._on_trackbar)
        except cv2.error:
            return

        while not self._stop.is_set():
            if not self._window_alive():
                break
            try:
                vmin_pos = cv2.getTrackbarPos("vmin", self._win)
                vmax_pos = cv2.getTrackbarPos("vmax", self._win)
            except cv2.error:
                break
            vmax_pos = max(vmax_pos, vmin_pos + 1)
            vmin = self._pos_to_value(vmin_pos)
            vmax = self._pos_to_value(vmax_pos)
            norm = apply_display_range(raw, vmin, vmax)
            disp = (norm * 255).astype(np.uint8)
            colored = cv2.applyColorMap(disp, cv2.COLORMAP_MAGMA)
            try:
                cv2.imshow(self._win, colored)
            except cv2.error:
                break
            key = cv2.waitKey(30) & 0xFF
            if key in (ord("q"), ord("Q"), 27):
                break
        self._destroy_window()

    def _destroy_window(self) -> None:
        try:
            cv2.destroyWindow(self._win)
        except cv2.error:
            pass

    def show(self) -> None:
        global _active_session
        with _active_lock:
            if _active_session is not None and _active_session is not self:
                _active_session.close(wait=True)
            _active_session = self
        self._load()
        self._stop.clear()
        self._thread = threading.Thread(target=self._render_loop, daemon=True)
        self._thread.start()

    def close(self, wait: bool = False) -> None:
        global _active_session
        self._stop.set()
        self._destroy_window()
        if wait and self._thread and self._thread.is_alive():
            self._thread.join(timeout=2.0)
        with _active_lock:
            if _active_session is self:
                _active_session = None
