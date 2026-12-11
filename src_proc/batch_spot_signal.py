#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Batch-extract spot signals from nested measurement folders.

Folder layout (example):
  <root>/1.5mW_300K_532nm/spot_3_4s/data.asc

Interactive ROI (OpenCV, on the first .asc found):
  1) Drag bounding box -> ellipse signal mask
  2) Drag rectangle -> background reference

Signal = sum(ellipse) - mean(background_rect) * n_ellipse_pixels * BACKGROUND_MODIFICATION_FACTOR
"""

from __future__ import annotations

import json
import math
import os
import re
import subprocess
import sys
from collections import deque
from dataclasses import dataclass
from typing import Callable, List, Optional, Sequence, Tuple

LogCallback = Optional[Callable[[str], None]]

import cv2
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from tkinter import Tk, filedialog

# =========================
# Settings (defaults for CLI; GUI edits SpotSignalSettings)
# =========================
ROI_PREVIEW_FILENAME = "roi_preview.png"
MOSAIC_FILENAME = "all_images_roi_mosaic.png"
_NEIGHBORS_8 = (
    (-1, -1),
    (-1, 0),
    (-1, 1),
    (0, -1),
    (0, 1),
    (1, -1),
    (1, 0),
    (1, 1),
)
_DEFAULT_ROI_CONFIG = os.path.join(
    os.path.dirname(os.path.abspath(__file__)),
    "batch_spot_roi.json",
)


@dataclass
class SpotSignalSettings:
    background_modification_factor: float = 1.0
    hotspot_threshold: float = 0.0
    reselect_roi: bool = True
    roi_window_width: int = 800
    roi_window_height: int = 800
    preview_window_width: int = 800
    preview_window_height: int = 800
    roi_line_thickness: int = 1
    roi_config_path: str = _DEFAULT_ROI_CONFIG
    auto_open_output_folder: bool = True
    auto_open_preview: bool = True
    mosaic_thumb_size: int = 220


DEFAULT_SETTINGS = SpotSignalSettings()

# CLI backward-compatible module-level names
BACKGROUND_MODIFICATION_FACTOR = DEFAULT_SETTINGS.background_modification_factor
RESELECT_ROI = DEFAULT_SETTINGS.reselect_roi
ROI_WINDOW_WIDTH = DEFAULT_SETTINGS.roi_window_width
ROI_WINDOW_HEIGHT = DEFAULT_SETTINGS.roi_window_height
PREVIEW_WINDOW_WIDTH = DEFAULT_SETTINGS.preview_window_width
PREVIEW_WINDOW_HEIGHT = DEFAULT_SETTINGS.preview_window_height
ROI_LINE_THICKNESS = DEFAULT_SETTINGS.roi_line_thickness
ROI_CONFIG_PATH = DEFAULT_SETTINGS.roi_config_path

CONDITION_RE = re.compile(
    r"(?P<power>[\d.]+)\s*mW.*?(?P<temp>[\d.]+)\s*K.*?(?P<wavelength>[\d.]+)\s*nm",
    re.IGNORECASE,
)
# spot folder: spot_<name>_<time>s  (English only), e.g. spot_3_4s, spot_A_12.5s
SPOT_RE = re.compile(
    r"^spot_(?P<spot>[A-Za-z0-9._-]+)_(?P<acq>[\d.]+)s$",
    re.IGNORECASE,
)


@dataclass(frozen=True)
class ConditionLabels:
    power_mw: float
    temperature_k: float
    wavelength_nm: float
    folder_name: str


@dataclass(frozen=True)
class SpotLabels:
    spot_name: str
    acquisition_time: float
    folder_name: str


@dataclass
class MeasurementRecord:
    power_mw: float
    temperature_k: float
    wavelength_nm: float
    spot_name: str
    acquisition_time: float
    signal: float
    asc_path: str
    condition_folder: str
    spot_folder: str


def parse_condition_folder(name: str) -> Optional[ConditionLabels]:
    m = CONDITION_RE.search(name)
    if not m:
        return None
    return ConditionLabels(
        power_mw=float(m.group("power")),
        temperature_k=float(m.group("temp")),
        wavelength_nm=float(m.group("wavelength")),
        folder_name=name,
    )


def parse_spot_folder(name: str) -> Optional[SpotLabels]:
    m = SPOT_RE.match(name)
    if not m:
        return None
    return SpotLabels(
        spot_name=m.group("spot"),
        acquisition_time=float(m.group("acq")),
        folder_name=name,
    )


def load_asc_as_image(path: str) -> np.ndarray:
    """Load .asc image; first column is row index and is dropped."""
    arr = np.loadtxt(path, delimiter="\t")
    arr = np.asarray(arr, dtype=np.float64)
    if arr.ndim == 2 and arr.shape[1] > 1:
        arr = arr[:, 1:]
    if arr.ndim == 1:
        n = int(np.sqrt(arr.size))
        if n * n == arr.size:
            arr = arr.reshape(n, n)
        else:
            raise ValueError(f"Cannot reshape 1D ASC ({arr.size} elements): {path}")
    return arr


def _nearest_nonhot_value(
    img: np.ndarray, hot_mask: np.ndarray, y: int, x: int
) -> float:
    """BFS: value of the closest pixel that is not a hot spot."""
    h, w = img.shape
    q: deque = deque([(y, x)])
    visited = {(y, x)}
    while q:
        cy, cx = q.popleft()
        for dy, dx in _NEIGHBORS_8:
            ny, nx = cy + dy, cx + dx
            if ny < 0 or ny >= h or nx < 0 or nx >= w:
                continue
            if (ny, nx) in visited:
                continue
            visited.add((ny, nx))
            if not hot_mask[ny, nx]:
                return float(img[ny, nx])
            q.append((ny, nx))
    nonhot = img[~hot_mask]
    if nonhot.size:
        return float(np.median(nonhot))
    return 0.0


def repair_hotspots(img: np.ndarray, threshold: float) -> np.ndarray:
    """
    Replace pixels above threshold using neighbor median (non-hot neighbors only).
    If all neighbors are hot, use the closest non-hot pixel value.
    The hot-spot mask is fixed from the original image.
    """
    if threshold <= 0:
        return np.asarray(img, dtype=np.float64)

    original = np.asarray(img, dtype=np.float64)
    out = original.copy()
    hot_mask = original > threshold
    if not np.any(hot_mask):
        return out

    for y, x in zip(*np.nonzero(hot_mask)):
        vals: List[float] = []
        for dy, dx in _NEIGHBORS_8:
            ny, nx = y + dy, x + dx
            if 0 <= ny < original.shape[0] and 0 <= nx < original.shape[1]:
                if not hot_mask[ny, nx]:
                    vals.append(float(original[ny, nx]))
        if vals:
            out[y, x] = float(np.median(vals))
        else:
            out[y, x] = _nearest_nonhot_value(original, hot_mask, y, x)
    return out


def preprocess_image(img: np.ndarray, settings: SpotSignalSettings) -> np.ndarray:
    return repair_hotspots(img, settings.hotspot_threshold)


def _to_display_u8(img: np.ndarray) -> np.ndarray:
    img = np.asarray(img, dtype=np.float64)
    finite = img[np.isfinite(img)]
    if finite.size == 0:
        return np.zeros(img.shape, dtype=np.uint8)
    vmin, vmax = float(np.min(finite)), float(np.max(finite))
    if vmax <= vmin:
        return np.zeros(img.shape, dtype=np.uint8)
    norm = (img - vmin) / (vmax - vmin)
    norm = np.clip(norm, 0.0, 1.0)
    return (norm * 255.0).astype(np.uint8)


def _scale_image_to_window(
    bgr: np.ndarray, win_w: int, win_h: int
) -> Tuple[np.ndarray, float]:
    """Scale image to fit window; return (scaled_bgr, scale) where orig = display / scale."""
    h, w = bgr.shape[:2]
    scale = min(win_w / max(w, 1), win_h / max(h, 1))
    new_w = max(1, int(round(w * scale)))
    new_h = max(1, int(round(h * scale)))
    scaled = cv2.resize(bgr, (new_w, new_h), interpolation=cv2.INTER_AREA)
    return scaled, scale


def _open_fixed_window(name: str, width: int, height: int) -> None:
    cv2.namedWindow(name, cv2.WINDOW_NORMAL)
    cv2.resizeWindow(name, width, height)


def _log(msg: str, log_callback: LogCallback = None) -> None:
    if log_callback:
        log_callback(msg)
    else:
        print(msg)


def output_dir_for(root: str) -> str:
    return os.path.join(root, "spot_signal_output")


def _select_roi_drag(
    bgr: np.ndarray,
    window_title: str,
    settings: SpotSignalSettings,
) -> Tuple[int, int, int, int]:
    """
    Drag a rectangle on a fixed-size window (thin line, no on-image text).
    Returns (x, y, w, h) in original image coordinates.
    """
    win_w = settings.roi_window_width
    win_h = settings.roi_window_height
    thick = settings.roi_line_thickness
    img_h, img_w = bgr.shape[:2]
    scaled, scale = _scale_image_to_window(bgr, win_w, win_h)
    _open_fixed_window(window_title, win_w, win_h)

    pt1: Optional[Tuple[int, int]] = None
    pt2: Optional[Tuple[int, int]] = None
    dragging = False

    def on_mouse(event: int, x: int, y: int, flags: int, param: object) -> None:
        nonlocal pt1, pt2, dragging
        if event == cv2.EVENT_LBUTTONDOWN:
            pt1 = (x, y)
            pt2 = (x, y)
            dragging = True
        elif event == cv2.EVENT_MOUSEMOVE and dragging and pt1 is not None:
            pt2 = (x, y)
        elif event == cv2.EVENT_LBUTTONUP and pt1 is not None:
            pt2 = (x, y)
            dragging = False

    cv2.setMouseCallback(window_title, on_mouse)

    roi: Optional[Tuple[int, int, int, int]] = None
    while True:
        canvas = scaled.copy()
        if pt1 is not None and pt2 is not None:
            cv2.rectangle(canvas, pt1, pt2, (0, 255, 255), thick, cv2.LINE_AA)
        cv2.imshow(window_title, canvas)
        key = cv2.waitKey(20) & 0xFF
        if key in (13, 10) and pt1 is not None and pt2 is not None:
            dx0 = int(round(min(pt1[0], pt2[0]) / scale))
            dy0 = int(round(min(pt1[1], pt2[1]) / scale))
            dx1 = int(round(max(pt1[0], pt2[0]) / scale))
            dy1 = int(round(max(pt1[1], pt2[1]) / scale))
            dx0 = max(0, min(dx0, img_w - 1))
            dy0 = max(0, min(dy0, img_h - 1))
            dx1 = max(dx0 + 1, min(dx1, img_w))
            dy1 = max(dy0 + 1, min(dy1, img_h))
            w = dx1 - dx0
            h = dy1 - dy0
            if w > 0 and h > 0:
                roi = (dx0, dy0, w, h)
                break
        elif key == 27:
            cv2.destroyWindow(window_title)
            raise RuntimeError(f"ROI selection cancelled: {window_title}")

    cv2.destroyWindow(window_title)
    assert roi is not None
    return roi


def _roi_rect_to_mask(
    shape: Tuple[int, int], oval: Tuple[int, int, int, int]
) -> np.ndarray:
    h, w = shape
    ellipse_mask = np.zeros((h, w), dtype=bool)
    ox, oy, ow, oh = oval
    cx, cy = ox + ow / 2.0, oy + oh / 2.0
    rx_axis = max(ow / 2.0, 1e-6)
    ry_axis = max(oh / 2.0, 1e-6)
    yy, xx = np.ogrid[:h, :w]
    inside = ((xx - cx) / rx_axis) ** 2 + ((yy - cy) / ry_axis) ** 2 <= 1.0
    ellipse_mask[inside] = True
    return ellipse_mask


def _roi_rect_to_slice(
    shape: Tuple[int, int], rect: Tuple[int, int, int, int]
) -> Tuple[int, int, int, int]:
    h, w = shape
    rx, ry, rw, rh = rect
    r0, r1 = ry, ry + rh
    c0, c1 = rx, rx + rw
    r0 = max(0, min(r0, h))
    r1 = max(0, min(r1, h))
    c0 = max(0, min(c0, w))
    c1 = max(0, min(c1, w))
    if r1 <= r0 or c1 <= c0:
        raise RuntimeError("Invalid background rectangle after clipping.")
    return (r0, r1, c0, c1)


def _save_roi_config(
    path: str,
    oval: Tuple[int, int, int, int],
    rect: Tuple[int, int, int, int],
    shape: Tuple[int, int],
) -> None:
    data = {
        "image_height": shape[0],
        "image_width": shape[1],
        "oval": {"x": oval[0], "y": oval[1], "w": oval[2], "h": oval[3]},
        "rect": {"x": rect[0], "y": rect[1], "w": rect[2], "h": rect[3]},
    }
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2)


def _load_roi_config(path: str) -> Optional[dict]:
    if not os.path.isfile(path):
        return None
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except (OSError, json.JSONDecodeError) as exc:
        print(f"[WARN] Cannot read ROI config {path}: {exc}", file=sys.stderr)
        return None


def _roi_from_config(
    cfg: dict, shape: Tuple[int, int]
) -> Tuple[Tuple[int, int, int, int], Tuple[int, int, int, int]]:
    h, w = shape
    if cfg.get("image_height") != h or cfg.get("image_width") != w:
        raise ValueError(
            f"Saved ROI image size {cfg.get('image_width')}x{cfg.get('image_height')} "
            f"!= current {w}x{h}"
        )
    oval = cfg["oval"]
    rect = cfg["rect"]
    return (
        (int(oval["x"]), int(oval["y"]), int(oval["w"]), int(oval["h"])),
        (int(rect["x"]), int(rect["y"]), int(rect["w"]), int(rect["h"])),
    )


def _draw_preview(
    display_bgr: np.ndarray,
    oval: Tuple[int, int, int, int],
    rect: Tuple[int, int, int, int],
    line_thickness: int,
) -> np.ndarray:
    ox, oy, ow, oh = oval
    rx, ry, rw, rh = rect
    out = display_bgr.copy()
    cv2.ellipse(
        out,
        (ox + ow // 2, oy + oh // 2),
        (max(ow // 2, 1), max(oh // 2, 1)),
        0,
        0,
        360,
        (0, 255, 0),
        line_thickness,
        cv2.LINE_AA,
    )
    cv2.rectangle(
        out,
        (rx, ry),
        (rx + rw, ry + rh),
        (255, 128, 0),
        line_thickness,
        cv2.LINE_AA,
    )
    return out


def _show_preview_window(
    bgr: np.ndarray,
    oval: Tuple[int, int, int, int],
    rect: Tuple[int, int, int, int],
    settings: SpotSignalSettings,
    save_path: Optional[str] = None,
    log_callback: LogCallback = None,
) -> Optional[str]:
    preview = _draw_preview(bgr, oval, rect, settings.roi_line_thickness)
    if save_path:
        os.makedirs(os.path.dirname(os.path.abspath(save_path)), exist_ok=True)
        if not cv2.imwrite(save_path, preview):
            raise RuntimeError(f"Failed to write ROI preview: {save_path}")
        _log(f"[INFO] ROI preview saved: {save_path}", log_callback)
    scaled, _ = _scale_image_to_window(
        preview, settings.preview_window_width, settings.preview_window_height
    )
    win = "ROI preview"
    _open_fixed_window(win, settings.preview_window_width, settings.preview_window_height)
    cv2.imshow(win, scaled)
    cv2.waitKey(0)
    cv2.destroyWindow(win)
    return save_path


def open_folder_in_os(path: str) -> None:
    path = os.path.abspath(path)
    if not os.path.isdir(path):
        return
    try:
        if sys.platform == "win32":
            os.startfile(path)  # noqa: S606
        elif sys.platform == "darwin":
            subprocess.run(["open", path], check=False)
        else:
            subprocess.run(["xdg-open", path], check=False)
    except OSError as exc:
        print(f"[WARN] Cannot open folder {path}: {exc}", file=sys.stderr)


def open_file_in_os(path: str) -> None:
    path = os.path.abspath(path)
    if not os.path.isfile(path):
        print(f"[WARN] File not found: {path}", file=sys.stderr)
        return
    try:
        if sys.platform == "win32":
            os.startfile(path)  # noqa: S606
        elif sys.platform == "darwin":
            subprocess.run(["open", path], check=False)
        else:
            subprocess.run(["xdg-open", path], check=False)
    except OSError as exc:
        print(f"[WARN] Cannot open file {path}: {exc}", file=sys.stderr)


def load_roi_rects_from_config(
    first_asc: str,
    settings: SpotSignalSettings,
) -> Tuple[
    Tuple[int, int, int, int],
    Tuple[int, int, int, int],
    Tuple[int, int],
]:
    img = load_asc_as_image(first_asc)
    shape = img.shape[:2]
    cfg = _load_roi_config(settings.roi_config_path)
    if cfg is None:
        raise FileNotFoundError(
            f"ROI config not found: {settings.roi_config_path}\n"
            "Run background (ROI) processing first."
        )
    oval, rect = _roi_from_config(cfg, shape)
    return oval, rect, shape


def load_rois_from_config(
    first_asc: str,
    settings: SpotSignalSettings,
) -> Tuple[np.ndarray, Tuple[int, int, int, int]]:
    """Build ellipse mask and background slice from saved ROI config."""
    oval, rect, shape = load_roi_rects_from_config(first_asc, settings)
    return _roi_rect_to_mask(shape, oval), _roi_rect_to_slice(shape, rect)


def _mosaic_grid_shape(n: int) -> Tuple[int, int]:
    if n <= 0:
        return 0, 0
    cols = int(math.ceil(math.sqrt(n)))
    rows = int(math.ceil(n / cols))
    return rows, cols


def _short_panel_title(cond: ConditionLabels, spot: SpotLabels) -> str:
    return (
        f"{cond.power_mw:g}mW {cond.temperature_k:g}K\n"
        f"spot_{spot.spot_name} {spot.acquisition_time:g}s"
    )


def build_roi_mosaic(
    panels: Sequence[Tuple[np.ndarray, str]],
    thumb_size: int,
    line_thickness: int,
) -> np.ndarray:
    """Assemble annotated thumbnails into a near-square mosaic."""
    n = len(panels)
    if n == 0:
        raise ValueError("No panels for mosaic.")

    rows, cols = _mosaic_grid_shape(n)
    label_h = 36
    cell = max(thumb_size, 64)
    mosaic_h = rows * (cell + label_h)
    mosaic_w = cols * cell
    mosaic = np.zeros((mosaic_h, mosaic_w, 3), dtype=np.uint8)

    for idx, (bgr, title) in enumerate(panels):
        r, c = divmod(idx, cols)
        y0 = r * (cell + label_h)
        x0 = c * cell
        thumb = cv2.resize(bgr, (cell, cell), interpolation=cv2.INTER_AREA)
        mosaic[y0 : y0 + cell, x0 : x0 + cell] = thumb
        cv2.rectangle(mosaic, (x0, y0), (x0 + cell - 1, y0 + cell - 1), (80, 80, 80), 1)
        for i, line in enumerate(title.split("\n")[:2]):
            cv2.putText(
                mosaic,
                line,
                (x0 + 4, y0 + cell + 14 + i * 14),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.38,
                (220, 220, 220),
                1,
                cv2.LINE_AA,
            )
    return mosaic


def save_roi_mosaic(
    panels: Sequence[Tuple[np.ndarray, str]],
    out_path: str,
    settings: SpotSignalSettings,
) -> None:
    mosaic = build_roi_mosaic(panels, settings.mosaic_thumb_size, settings.roi_line_thickness)
    if not cv2.imwrite(out_path, mosaic):
        raise RuntimeError(f"Failed to write mosaic: {out_path}")


def calibrate_rois(
    first_asc: str,
    settings: SpotSignalSettings,
    preview_save_path: Optional[str] = None,
    log_callback: LogCallback = None,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    Load or interactively select oval + background rectangle ROIs.
    Returns (ellipse_mask, rect_slice) where rect_slice is (r0, r1, c0, c1).
    """
    img = load_asc_as_image(first_asc)
    shape = img.shape[:2]
    display = cv2.cvtColor(_to_display_u8(img), cv2.COLOR_GRAY2BGR)

    oval: Optional[Tuple[int, int, int, int]] = None
    rect: Optional[Tuple[int, int, int, int]] = None

    if not settings.reselect_roi:
        cfg = _load_roi_config(settings.roi_config_path)
        if cfg is not None:
            try:
                oval, rect = _roi_from_config(cfg, shape)
                _log(f"[INFO] Loaded ROI from {settings.roi_config_path}", log_callback)
            except (KeyError, ValueError, TypeError) as exc:
                _log(
                    f"[WARN] Saved ROI unusable ({exc}); re-selecting interactively.",
                    log_callback,
                )
                oval = None
                rect = None
        else:
            _log(
                f"[WARN] reselect_roi=False but no config at {settings.roi_config_path}; "
                "re-selecting interactively.",
                log_callback,
            )

    if oval is None or rect is None:
        oval = _select_roi_drag(
            display,
            "Signal ROI (oval bounding box) - drag, Enter",
            settings,
        )
        rect = _select_roi_drag(
            display,
            "Background ROI (rectangle) - drag, Enter",
            settings,
        )
        _save_roi_config(settings.roi_config_path, oval, rect, shape)
        _log(f"[INFO] Saved ROI to {settings.roi_config_path}", log_callback)
        cv2.destroyAllWindows()

    _show_preview_window(
        display, oval, rect, settings, save_path=preview_save_path, log_callback=log_callback
    )

    ellipse_mask = _roi_rect_to_mask(shape, oval)
    rect_slice = _roi_rect_to_slice(shape, rect)
    return ellipse_mask, rect_slice


def compute_signal(
    img: np.ndarray,
    ellipse_mask: np.ndarray,
    rect_slice: Tuple[int, int, int, int],
    settings: SpotSignalSettings,
) -> float:
    r0, r1, c0, c1 = rect_slice
    oval_vals = img[ellipse_mask]
    bg_vals = img[r0:r1, c0:c1]
    bg_vals = bg_vals[np.isfinite(bg_vals)]
    if oval_vals.size == 0:
        return float("nan")
    signal_sum = float(np.nansum(oval_vals))
    n_oval = int(np.count_nonzero(ellipse_mask))
    if bg_vals.size == 0:
        bg_sub = 0.0
    else:
        bg_mean = float(np.nanmean(bg_vals))
        bg_sub = bg_mean * n_oval * settings.background_modification_factor
    return signal_sum - bg_sub


def run_background_calibration(
    root: str,
    settings: SpotSignalSettings,
    log_callback: LogCallback = None,
) -> str:
    """Interactive oval + background ROI; saves config and preview image."""
    measurements = discover_measurements(root)
    if not measurements:
        diag = format_scan_diagnostics(root)
        raise RuntimeError(f"No matching folders found.\n{diag}")

    out_dir = output_dir_for(root)
    os.makedirs(out_dir, exist_ok=True)
    preview_path = os.path.join(out_dir, ROI_PREVIEW_FILENAME)
    first_asc = measurements[0][2]
    _log(f"[INFO] Calibrating on: {first_asc}", log_callback)
    calibrate_rois(first_asc, settings, preview_save_path=preview_path, log_callback=log_callback)
    return preview_path


def run_data_processing(
    root: str,
    settings: SpotSignalSettings,
    log_callback: LogCallback = None,
) -> Tuple[str, str, int]:
    """
    Process all .asc files using saved ROI.
    Returns (output_dir, preview_path, num_records).
    """
    measurements = discover_measurements(root)
    if not measurements:
        diag = format_scan_diagnostics(root)
        raise RuntimeError(f"No matching folders found.\n{diag}")

    out_dir = output_dir_for(root)
    os.makedirs(out_dir, exist_ok=True)
    preview_path = os.path.join(out_dir, ROI_PREVIEW_FILENAME)
    first_asc = measurements[0][2]
    _log(f"[INFO] Loading ROI from: {settings.roi_config_path}", log_callback)
    oval, rect, shape = load_roi_rects_from_config(first_asc, settings)
    ellipse_mask = _roi_rect_to_mask(shape, oval)
    rect_slice = _roi_rect_to_slice(shape, rect)
    if settings.hotspot_threshold > 0:
        _log(f"[INFO] Hotspot threshold: {settings.hotspot_threshold}", log_callback)

    records: List[MeasurementRecord] = []
    mosaic_panels: List[Tuple[np.ndarray, str]] = []
    for cond, spot, asc_path in measurements:
        img = load_asc_as_image(asc_path)
        if img.shape != ellipse_mask.shape:
            _log(
                f"[WARN] Skip (shape mismatch {img.shape} vs {ellipse_mask.shape}): {asc_path}",
                log_callback,
            )
            continue
        img = preprocess_image(img, settings)
        display = cv2.cvtColor(_to_display_u8(img), cv2.COLOR_GRAY2BGR)
        annotated = _draw_preview(display, oval, rect, settings.roi_line_thickness)
        mosaic_panels.append((annotated, _short_panel_title(cond, spot)))

        sig = compute_signal(img, ellipse_mask, rect_slice, settings)
        records.append(
            MeasurementRecord(
                power_mw=cond.power_mw,
                temperature_k=cond.temperature_k,
                wavelength_nm=cond.wavelength_nm,
                spot_name=spot.spot_name,
                acquisition_time=spot.acquisition_time,
                signal=sig,
                asc_path=asc_path,
                condition_folder=cond.folder_name,
                spot_folder=spot.folder_name,
            )
        )
        _log(
            f"[OK] {cond.folder_name}/{spot.folder_name} signal={sig:.6g}",
            log_callback,
        )

    if not records:
        raise RuntimeError("No records processed (check ROI config and file shapes).")

    df = records_to_dataframe(records)
    out_csv = os.path.join(out_dir, "spot_signals.csv")
    df.to_csv(out_csv, index=False)
    _log(f"[INFO] Wrote {out_csv}", log_callback)

    plot_path = os.path.join(out_dir, "signal_vs_temperature.png")
    plot_signal_vs_temperature(df, plot_path)
    _log(f"[INFO] Wrote {plot_path}", log_callback)

    mosaic_path = os.path.join(out_dir, MOSAIC_FILENAME)
    save_roi_mosaic(mosaic_panels, mosaic_path, settings)
    _log(f"[INFO] Wrote {mosaic_path}", log_callback)

    return out_dir, preview_path, len(records)


def discover_measurements(root: str) -> List[Tuple[ConditionLabels, SpotLabels, str]]:
    """
    Return list of (condition, spot, asc_path) sorted for stable processing order.
    """
    found: List[Tuple[ConditionLabels, SpotLabels, str]] = []
    for dirpath, dirnames, filenames in os.walk(root):
        ascs = sorted(f for f in filenames if f.lower().endswith(".asc"))
        if not ascs:
            continue
        spot_dir = os.path.basename(dirpath)
        spot_labels = parse_spot_folder(spot_dir)
        if spot_labels is None:
            continue
        parent = os.path.basename(os.path.dirname(dirpath))
        cond_labels = parse_condition_folder(parent)
        if cond_labels is None:
            continue
        for asc_name in ascs:
            found.append((cond_labels, spot_labels, os.path.join(dirpath, asc_name)))

    found.sort(
        key=lambda t: (
            t[0].power_mw,
            t[0].temperature_k,
            t[0].wavelength_nm,
            t[1].spot_name,
            t[1].acquisition_time,
            t[2],
        )
    )
    return found


def format_scan_diagnostics(root: str) -> str:
    """Build a human-readable report when no measurements match."""
    abs_root = os.path.abspath(root)
    lines = [
        f"Selected folder: {root}",
        f"Absolute path:   {abs_root}",
        f"Exists:          {os.path.isdir(abs_root)}",
        "",
        "Expected layout:",
        "  <root>/<power>mW_<temp>K_<wavelength>nm/spot_<name>_<time>s/*.asc",
        "",
    ]

    if not os.path.isdir(abs_root):
        lines.append("[WARN] Path is not a directory or does not exist.")
        return "\n".join(lines)

    try:
        top_entries = sorted(os.listdir(abs_root))
    except OSError as exc:
        lines.append(f"[WARN] Cannot list folder: {exc}")
        return "\n".join(lines)

    lines.append(f"Top-level entries ({len(top_entries)}):")
    if not top_entries:
        lines.append("  (empty)")
    else:
        for name in top_entries:
            full = os.path.join(abs_root, name)
            kind = "dir" if os.path.isdir(full) else "file"
            lines.append(f"  [{kind}] {name}")

    lines.extend(["", "Scan details (folders that contain .asc):"])
    asc_dirs: List[str] = []
    for dirpath, _dirnames, filenames in os.walk(abs_root):
        ascs = [f for f in filenames if f.lower().endswith(".asc")]
        if ascs:
            asc_dirs.append(dirpath)

    if not asc_dirs:
        lines.append("  (no .asc files found under this folder)")
        return "\n".join(lines)

    for dirpath in sorted(asc_dirs):
        rel = os.path.relpath(dirpath, abs_root)
        spot_name = os.path.basename(dirpath)
        parent_name = os.path.basename(os.path.dirname(dirpath))
        ascs = sorted(f for f in os.listdir(dirpath) if f.lower().endswith(".asc"))
        spot_ok = parse_spot_folder(spot_name)
        cond_ok = parse_condition_folder(parent_name)

        lines.append(f"  --- {rel} ---")
        lines.append(f"      ASC: {', '.join(ascs)}")
        lines.append(f"      Parent folder: {parent_name!r}")
        if cond_ok:
            lines.append(
                f"      Condition parse: OK "
                f"({cond_ok.power_mw} mW, {cond_ok.temperature_k} K, {cond_ok.wavelength_nm} nm)"
            )
        else:
            lines.append(
                f"      Condition parse: FAIL (need *mW*K*nm in parent name, e.g. 1.5mW_300K_532nm)"
            )
        lines.append(f"      Spot folder: {spot_name!r}")
        if spot_ok:
            lines.append(
                f"      Spot parse: OK (spot={spot_ok.spot_name!r}, times={spot_ok.acquisition_time})"
            )
        else:
            lines.append(
                f"      Spot parse: FAIL (need spot_<name>_<time>s, e.g. spot_3_4s)"
            )
        if spot_ok and cond_ok:
            lines.append("      => Would be processed")
        else:
            lines.append("      => Skipped")

    return "\n".join(lines)


def records_to_dataframe(records: Sequence[MeasurementRecord]) -> pd.DataFrame:
    return pd.DataFrame(
        [
            {
                "power_mW": r.power_mw,
                "temperature_K": r.temperature_k,
                "wavelength_nm": r.wavelength_nm,
                "spot_name": r.spot_name,
                "acquisition_time": r.acquisition_time,
                "signal": r.signal,
                "condition_folder": r.condition_folder,
                "spot_folder": r.spot_folder,
                "asc_path": r.asc_path,
            }
            for r in records
        ]
    )


def _series_label(power: float, spot: str, wavelength: float) -> str:
    return f"{power:g} mW, spot{spot}, {wavelength:g} nm"


def plot_signal_vs_temperature(df: pd.DataFrame, out_png: str) -> None:
    """Plot signal vs temperature; one curve per (power, spot, wavelength)."""
    if df.empty:
        return

    fig, ax = plt.subplots(figsize=(8, 5))
    group_cols = ["power_mW", "spot_name", "wavelength_nm"]
    for key, grp in df.groupby(group_cols, sort=True):
        power, spot, wl = key
        grp = grp.sort_values("temperature_K")
        ax.plot(
            grp["temperature_K"],
            grp["signal"],
            marker="o",
            linewidth=1.5,
            label=_series_label(power, spot, wl),
        )

    ax.set_xlabel("Temperature (K)")
    ax.set_ylabel("Signal (background subtracted)")
    ax.set_title("Signal vs temperature")
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.legend(loc="best", fontsize=8)
    fig.tight_layout()
    fig.savefig(out_png, dpi=200, bbox_inches="tight")
    plt.close(fig)


def choose_root_folder() -> str:
    root = Tk()
    root.withdraw()
    root.attributes("-topmost", True)
    folder = filedialog.askdirectory(title="Select measurement root folder")
    root.destroy()
    if not folder:
        raise SystemExit("No folder selected.")
    return folder


def main() -> None:
    settings = DEFAULT_SETTINGS
    root = choose_root_folder()
    measurements = discover_measurements(root)
    if not measurements:
        print("[ERROR] No matching folders found.", file=sys.stderr)
        print(format_scan_diagnostics(root), file=sys.stderr)
        sys.exit(1)

    print(f"[INFO] Root: {root}")
    print(f"[INFO] Found {len(measurements)} .asc file(s).")
    print(f"[INFO] Background factor: {settings.background_modification_factor}")
    print(f"[INFO] Reselect ROI: {settings.reselect_roi}")

    preview_path = run_background_calibration(root, settings)
    out_dir, _, n = run_data_processing(root, settings)
    print(f"[INFO] Processed {n} file(s).")

    if settings.auto_open_output_folder:
        open_folder_in_os(out_dir)
        print(f"[INFO] Opened output folder: {out_dir}")
    if settings.auto_open_preview:
        open_file_in_os(preview_path)
        print(f"[INFO] Opened ROI preview: {preview_path}")


if __name__ == "__main__":
    main()
