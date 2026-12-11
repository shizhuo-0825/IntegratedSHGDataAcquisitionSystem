#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Batch SHG heatmap export with per-image ROI-based color scale.

Workflow:
  1. Select a root folder (dialog).
  2. Recursively find all .asc files under it.
  3. Pick one sample .asc (dialog) and drag a ROI rectangle on it.
  4. Batch process every .asc:
     - orient signal matrix (see SIGNAL_ORIENTATION)
     - despike hotspots
     - vmin/vmax from that file's ROI pixels
     - full image rendered; values above vmax clip to max color
     - save heatmap + colorbar to <root>/SHG_Imaging/
     - assemble annotated frames into SHG_Imaging.mp4 (sorted by P-angle)
     - save angle mosaic grid SHG_angle_mosaic.png (0-180 deg, red XX labels)
"""

from __future__ import annotations

import math
import os
import re
import sys
from typing import Iterable, Optional

import cv2
import matplotlib.pyplot as plt
import numpy as np
from matplotlib import colors
from PIL import Image, ImageDraw, ImageFont

from pshg_heatmap_viewer_cv import (
    THRESHOLD,
    despike_by_threshold_neighbor_median_3x3,
    read_asc,
)

OUTPUT_SUBDIR = "SHG_Imaging"
ROI_WINDOW_WIDTH = 900
ROI_WINDOW_HEIGHT = 900
ROI_LINE_THICKNESS = 1
CMAP_NAME = "inferno"
SAVE_DPI = 200
VIDEO_FPS = 2.0
VIDEO_FILENAME = "SHG_Imaging.mp4"
MOSAIC_FILENAME = "SHG_angle_mosaic.png"
ANGLE_LABEL_FONT_SIZE = 28
MOSAIC_THUMB_SIZE = 240
MOSAIC_LABEL_FONT_SIZE = 22
MOSAIC_CELL_GAP = 2
ANGLE_MIN_DEG = 0
ANGLE_MAX_DEG = 180

# Signal orientation applied after hotspot removal, before ROI / heatmap.
#   "rot90_ccw" - rotate 90 deg counter-clockwise
#   "flip_ud"   - flip up-down (vertical mirror)
# SIGNAL_ORIENTATION = "rot90_ccw"
SIGNAL_ORIENTATION = "flip_ud"


def _cmap_with_black_min(name: str = CMAP_NAME, n: int = 256) -> colors.ListedColormap:
    """Match pshg_processing.py inferno colormap with pure black at minimum."""
    base = plt.get_cmap(name)
    arr = base(np.linspace(0, 1, n))
    arr[0] = np.array([0.0, 0.0, 0.0, 1.0])
    return colors.ListedColormap(arr)


def _pick_folder_dialog(initial_dir: str | None = None) -> str | None:
    import tkinter as tk
    from tkinter import filedialog

    root = tk.Tk()
    root.withdraw()
    root.attributes("-topmost", True)
    try:
        path = filedialog.askdirectory(
            title="Select folder containing .asc files",
            initialdir=initial_dir or os.getcwd(),
        )
        return path or None
    finally:
        try:
            root.destroy()
        except Exception:
            pass


def _pick_file_dialog(initial_dir: str) -> str | None:
    import tkinter as tk
    from tkinter import filedialog

    root = tk.Tk()
    root.withdraw()
    root.attributes("-topmost", True)
    try:
        path = filedialog.askopenfilename(
            title="Select sample .asc for ROI",
            initialdir=initial_dir,
            filetypes=[("ASC", "*.asc"), ("All files", "*.*")],
        )
        return path or None
    finally:
        try:
            root.destroy()
        except Exception:
            pass


def find_asc_files(root: str) -> list[str]:
    found: list[str] = []
    for dirpath, _dirnames, filenames in os.walk(root):
        for name in filenames:
            if name.lower().endswith(".asc"):
                found.append(os.path.join(dirpath, name))
    found.sort()
    return found


def _scale_image_to_window(
    bgr: np.ndarray, win_w: int, win_h: int
) -> tuple[np.ndarray, float]:
    h, w = bgr.shape[:2]
    scale = min(win_w / max(w, 1), win_h / max(h, 1))
    new_w = max(1, int(round(w * scale)))
    new_h = max(1, int(round(h * scale)))
    scaled = cv2.resize(bgr, (new_w, new_h), interpolation=cv2.INTER_AREA)
    return scaled, scale


def _signal_to_preview_bgr(sig: np.ndarray) -> np.ndarray:
    finite = sig[np.isfinite(sig)]
    if finite.size == 0:
        u8 = np.zeros(sig.shape, dtype=np.uint8)
    else:
        vmin = float(np.min(finite))
        vmax = float(np.max(finite))
        if not np.isfinite(vmin) or not np.isfinite(vmax) or vmax <= vmin:
            vmin, vmax = 0.0, 1.0
        scaled = (sig - vmin) / (vmax - vmin)
        scaled = np.nan_to_num(scaled, nan=0.0, posinf=1.0, neginf=0.0)
        scaled = np.clip(scaled, 0.0, 1.0)
        u8 = (scaled * 255.0).astype(np.uint8)

    cmap = _cmap_with_black_min(CMAP_NAME)
    rgba = cmap(u8 / 255.0)
    rgb = np.clip(rgba[:, :, :3] * 255.0, 0, 255).astype(np.uint8)
    return rgb[:, :, ::-1]


def select_roi_rect(
    sig: np.ndarray,
    window_title: str = "Select ROI (drag, Enter to confirm, Esc to cancel)",
) -> tuple[int, int, int, int]:
    """
    Drag a rectangle on heatmap preview.
    Returns (row0, col0, row1, col1) inclusive matrix indices.
    """
    preview = _signal_to_preview_bgr(sig)
    img_h, img_w = preview.shape[:2]
    scaled, scale = _scale_image_to_window(preview, ROI_WINDOW_WIDTH, ROI_WINDOW_HEIGHT)

    cv2.namedWindow(window_title, cv2.WINDOW_NORMAL)
    cv2.resizeWindow(window_title, ROI_WINDOW_WIDTH, ROI_WINDOW_HEIGHT)

    pt1: Optional[tuple[int, int]] = None
    pt2: Optional[tuple[int, int]] = None
    dragging = False

    def on_mouse(event: int, x: int, y: int, _flags: int, _param: object) -> None:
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

    roi: Optional[tuple[int, int, int, int]] = None
    while True:
        canvas = scaled.copy()
        if pt1 is not None and pt2 is not None:
            cv2.rectangle(canvas, pt1, pt2, (0, 255, 255), ROI_LINE_THICKNESS, cv2.LINE_AA)
        cv2.imshow(window_title, canvas)
        key = cv2.waitKey(20) & 0xFF
        if key in (13, 10) and pt1 is not None and pt2 is not None:
            cx0 = int(round(min(pt1[0], pt2[0]) / scale))
            cy0 = int(round(min(pt1[1], pt2[1]) / scale))
            cx1 = int(round(max(pt1[0], pt2[0]) / scale))
            cy1 = int(round(max(pt1[1], pt2[1]) / scale))
            cx0 = max(0, min(cx0, img_w - 1))
            cy0 = max(0, min(cy0, img_h - 1))
            cx1 = max(cx0, min(cx1, img_w - 1))
            cy1 = max(cy0, min(cy1, img_h - 1))
            if cx1 > cx0 and cy1 > cy0:
                roi = (cy0, cx0, cy1, cx1)
                break
        elif key == 27:
            cv2.destroyWindow(window_title)
            raise RuntimeError("ROI selection cancelled.")

    cv2.destroyWindow(window_title)
    assert roi is not None
    return roi


def _clip_roi(
    roi: tuple[int, int, int, int], shape: tuple[int, int]
) -> tuple[int, int, int, int]:
    r0, c0, r1, c1 = roi
    h, w = shape
    r0 = int(np.clip(r0, 0, h - 1))
    r1 = int(np.clip(r1, 0, h - 1))
    c0 = int(np.clip(c0, 0, w - 1))
    c1 = int(np.clip(c1, 0, w - 1))
    if r1 < r0:
        r0, r1 = r1, r0
    if c1 < c0:
        c0, c1 = c1, c0
    return r0, c0, r1, c1


def roi_scale_limits(
    sig: np.ndarray, roi: tuple[int, int, int, int]
) -> tuple[float, float]:
    r0, c0, r1, c1 = _clip_roi(roi, sig.shape)
    patch = sig[r0 : r1 + 1, c0 : c1 + 1]
    finite = patch[np.isfinite(patch)]
    if finite.size == 0:
        return 0.0, 1.0
    vmin = float(np.min(finite))
    vmax = float(np.max(finite))
    if not np.isfinite(vmin) or not np.isfinite(vmax) or vmax <= vmin:
        return 0.0, 1.0
    return vmin, vmax


def preprocess_signal(sig: np.ndarray, threshold: float = THRESHOLD) -> np.ndarray:
    return despike_by_threshold_neighbor_median_3x3(sig, threshold)


def orient_signal_matrix(
    sig: np.ndarray,
    mode: str | None = None,
) -> np.ndarray:
    """Apply SIGNAL_ORIENTATION to the 2D signal matrix."""
    arr = np.asarray(sig, dtype=np.float32)
    if arr.ndim != 2:
        return arr

    orient = (mode if mode is not None else SIGNAL_ORIENTATION).strip().lower()
    if orient == "rot90_ccw":
        return np.rot90(arr, k=1)
    if orient in ("flip_ud", "flipud", "flip_y"):
        return np.flipud(arr)
    raise ValueError(
        f"Unknown SIGNAL_ORIENTATION={orient!r}; use 'rot90_ccw' or 'flip_ud'."
    )


def save_heatmap_with_colorbar(
    sig: np.ndarray,
    vmin: float,
    vmax: float,
    save_path: str,
) -> None:
    cmap = _cmap_with_black_min(CMAP_NAME)
    norm = colors.Normalize(vmin=vmin, vmax=vmax)

    h, w = sig.shape
    fig_w = max(4.0, w / 80.0)
    fig_h = max(3.0, h / 80.0)
    fig, ax = plt.subplots(figsize=(fig_w + 1.0, fig_h))
    im = ax.imshow(sig, cmap=cmap, norm=norm, aspect="equal", interpolation="nearest")
    ax.set_axis_off()
    cbar = fig.colorbar(im, ax=ax, fraction=0.046, pad=0.04)
    cbar.ax.tick_params(labelsize=8)
    fig.patch.set_facecolor("white")
    fig.savefig(save_path, dpi=SAVE_DPI, bbox_inches="tight", facecolor="white")
    plt.close(fig)


def _output_name(root: str, asc_path: str) -> str:
    rel = os.path.relpath(asc_path, root)
    base = rel.replace(os.sep, "__")
    if base.lower().endswith(".asc"):
        base = base[:-4]
    return f"{base}_heatmap.png"


def parse_p_angle(name: str) -> int | None:
    """Extract XX (degrees) from PXXAYY filename stem."""
    m = re.search(r"P(\d+)A(\d+)", name, re.IGNORECASE)
    if not m:
        return None
    return int(m.group(1))


def _load_times_font(size: int) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = [
        r"C:\Windows\Fonts\times.ttf",
        r"C:\Windows\Fonts\timesbd.ttf",
        r"C:\Windows\Fonts\timesi.ttf",
        "/usr/share/fonts/truetype/msttcorefonts/Times_New_Roman.ttf",
        "/Library/Fonts/Times New Roman.ttf",
    ]
    for path in candidates:
        if os.path.isfile(path):
            try:
                return ImageFont.truetype(path, size=size)
            except OSError:
                continue
    try:
        return ImageFont.truetype("times.ttf", size=size)
    except OSError:
        return ImageFont.load_default()


def _annotate_frame_bgr(bgr: np.ndarray, angle_deg: int) -> np.ndarray:
    """Draw white Times New Roman angle label at top-left (video frames)."""
    rgb = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
    pil = Image.fromarray(rgb)
    draw = ImageDraw.Draw(pil)
    font = _load_times_font(ANGLE_LABEL_FONT_SIZE)
    draw.text((12, 8), f"{angle_deg}\u00b0", font=font, fill=(255, 255, 255))
    return cv2.cvtColor(np.asarray(pil), cv2.COLOR_RGB2BGR)


def _annotate_thumb_red_xx(bgr: np.ndarray, angle_deg: int) -> np.ndarray:
    """Draw red (255,0,0) XX label at top-left of mosaic thumbnail."""
    rgb = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
    pil = Image.fromarray(rgb)
    draw = ImageDraw.Draw(pil)
    font = _load_times_font(MOSAIC_LABEL_FONT_SIZE)
    draw.text((6, 4), str(angle_deg), font=font, fill=(255, 0, 0))
    return cv2.cvtColor(np.asarray(pil), cv2.COLOR_RGB2BGR)


def _records_in_angle_range(
    records: list[tuple[str, str, int | None]],
) -> list[tuple[str, str, int]]:
    usable: list[tuple[str, str, int]] = []
    for asc, png, ang in records:
        if ang is None or not (ANGLE_MIN_DEG <= ang <= ANGLE_MAX_DEG):
            continue
        if not os.path.isfile(png):
            continue
        usable.append((asc, png, ang))
    usable.sort(key=lambda item: (item[2], item[0]))
    return usable


def _dedupe_by_angle(
    records: list[tuple[str, str, int]],
) -> list[tuple[str, str, int]]:
    seen: set[int] = set()
    out: list[tuple[str, str, int]] = []
    for item in records:
        ang = item[2]
        if ang in seen:
            continue
        seen.add(ang)
        out.append(item)
    return out


def _mosaic_grid_shape(n: int) -> tuple[int, int]:
    if n <= 0:
        return 0, 0
    cols = int(math.ceil(math.sqrt(n)))
    rows = int(math.ceil(n / cols))
    return rows, cols


def _fit_frame_bgr(bgr: np.ndarray, width: int, height: int) -> np.ndarray:
    if bgr.shape[1] == width and bgr.shape[0] == height:
        return bgr
    return cv2.resize(bgr, (width, height), interpolation=cv2.INTER_AREA)


def build_mp4(
    records: list[tuple[str, str, int | None]],
    out_path: str,
    fps: float = VIDEO_FPS,
) -> int:
    """
    Build MP4 from heatmap PNGs.
    records: list of (asc_path, png_path, angle_deg_or_none)
    """
    usable = _dedupe_by_angle(_records_in_angle_range(records))
    skipped = [
        asc
        for asc, _png, ang in records
        if ang is None or not (ANGLE_MIN_DEG <= (ang or -1) <= ANGLE_MAX_DEG)
    ]
    for asc in skipped:
        print(f"[WARN] Skip video frame (no P-angle in 0-180): {asc}", file=sys.stderr)

    if not usable:
        print("[WARN] No frames with valid P-angle; skip MP4.", file=sys.stderr)
        return 0

    frames: list[np.ndarray] = []
    for _asc, png, angle in usable:
        bgr = cv2.imread(png, cv2.IMREAD_COLOR)
        if bgr is None:
            print(f"[WARN] Cannot read image for video: {png}", file=sys.stderr)
            continue
        frames.append(_annotate_frame_bgr(bgr, angle))

    if not frames:
        print("[WARN] No readable frames; skip MP4.", file=sys.stderr)
        return 0

    height = max(f.shape[0] for f in frames)
    width = max(f.shape[1] for f in frames)
    norm_frames = [_fit_frame_bgr(f, width, height) for f in frames]

    fourcc = cv2.VideoWriter_fourcc(*"mp4v")
    writer = cv2.VideoWriter(out_path, fourcc, float(fps), (width, height))
    if not writer.isOpened():
        raise RuntimeError(f"Failed to open video writer: {out_path}")

    try:
        for frame in norm_frames:
            writer.write(frame)
    finally:
        writer.release()

    print(f"[INFO] Wrote video ({len(norm_frames)} frames, {fps:g} fps): {out_path}")
    return len(norm_frames)


def build_angle_mosaic(
    records: list[tuple[str, str, int | None]],
    out_path: str,
    thumb_size: int = MOSAIC_THUMB_SIZE,
) -> int:
    """
    Square mosaic of heatmaps sorted by P-angle (0-180 deg).
    Each panel: red (255,0,0) XX label at top-left.
    """
    panels_data = _dedupe_by_angle(_records_in_angle_range(records))
    if not panels_data:
        print("[WARN] No panels for angle mosaic.", file=sys.stderr)
        return 0

    thumbs: list[np.ndarray] = []
    for _asc, png, angle in panels_data:
        bgr = cv2.imread(png, cv2.IMREAD_COLOR)
        if bgr is None:
            print(f"[WARN] Cannot read image for mosaic: {png}", file=sys.stderr)
            continue
        thumb = cv2.resize(bgr, (thumb_size, thumb_size), interpolation=cv2.INTER_AREA)
        thumbs.append(_annotate_thumb_red_xx(thumb, angle))

    if not thumbs:
        print("[WARN] No readable panels; skip mosaic.", file=sys.stderr)
        return 0

    n = len(thumbs)
    rows, cols = _mosaic_grid_shape(n)
    gap = MOSAIC_CELL_GAP
    mosaic_h = rows * thumb_size + max(0, rows - 1) * gap
    mosaic_w = cols * thumb_size + max(0, cols - 1) * gap
    mosaic = np.full((mosaic_h, mosaic_w, 3), 255, dtype=np.uint8)

    for idx, thumb in enumerate(thumbs):
        r, c = divmod(idx, cols)
        y0 = r * (thumb_size + gap)
        x0 = c * (thumb_size + gap)
        mosaic[y0 : y0 + thumb_size, x0 : x0 + thumb_size] = thumb

    if not cv2.imwrite(out_path, mosaic):
        raise RuntimeError(f"Failed to write mosaic: {out_path}")

    print(f"[INFO] Wrote angle mosaic ({n} panels, {rows}x{cols}): {out_path}")
    return n


def batch_process(
    root: str,
    asc_files: Iterable[str],
    roi: tuple[int, int, int, int],
    threshold: float = THRESHOLD,
) -> tuple[int, int, list[tuple[str, str, int | None]]]:
    out_dir = os.path.join(root, OUTPUT_SUBDIR)
    os.makedirs(out_dir, exist_ok=True)

    ok = 0
    fail = 0
    records: list[tuple[str, str, int | None]] = []
    for path in asc_files:
        try:
            _angle, signal = read_asc(path)
            sig = orient_signal_matrix(
                preprocess_signal(np.asarray(signal, dtype=np.float32), threshold)
            )
            if sig.ndim != 2 or sig.size == 0:
                raise ValueError(f"Invalid signal shape: {getattr(sig, 'shape', None)}")

            vmin, vmax = roi_scale_limits(sig, roi)
            out_path = os.path.join(out_dir, _output_name(root, path))
            save_heatmap_with_colorbar(sig, vmin, vmax, out_path)
            stem = os.path.splitext(os.path.basename(path))[0]
            angle = parse_p_angle(stem)
            records.append((path, out_path, angle))
            print(f"[OK] {path} -> {out_path}  (vmin={vmin:.2f}, vmax={vmax:.2f})")
            ok += 1
        except Exception as exc:
            print(f"[FAIL] {path}: {exc}", file=sys.stderr)
            fail += 1

    return ok, fail, records


def main() -> None:
    root = _pick_folder_dialog()
    if not root:
        print("[INFO] No folder selected.")
        return

    asc_files = find_asc_files(root)
    if not asc_files:
        print(f"[ERROR] No .asc files found under: {root}")
        return

    print(f"[INFO] Found {len(asc_files)} .asc file(s) under: {root}")
    print(f"[INFO] Signal orientation: {SIGNAL_ORIENTATION}")

    sample = _pick_file_dialog(root)
    if not sample:
        print("[INFO] No sample .asc selected.")
        return
    if sample not in asc_files:
        print(f"[WARN] Sample file is outside search list; ROI still applies to all {len(asc_files)} files.")

    _angle, signal = read_asc(sample)
    sig_preview = orient_signal_matrix(
        preprocess_signal(np.asarray(signal, dtype=np.float32), THRESHOLD)
    )
    if sig_preview.ndim != 2 or sig_preview.size == 0:
        print(f"[ERROR] Cannot display sample: invalid matrix shape {getattr(sig_preview, 'shape', None)}")
        return

    print(f"[INFO] Select ROI on: {sample}")
    roi = select_roi_rect(sig_preview)
    print(f"[INFO] ROI (row0,col0,row1,col1): {roi}")

    ok, fail, records = batch_process(root, asc_files, roi, threshold=THRESHOLD)
    out_dir = os.path.join(root, OUTPUT_SUBDIR)
    video_path = os.path.join(out_dir, VIDEO_FILENAME)
    try:
        build_mp4(records, video_path, fps=VIDEO_FPS)
    except Exception as exc:
        print(f"[WARN] MP4 export failed: {exc}", file=sys.stderr)
    mosaic_path = os.path.join(out_dir, MOSAIC_FILENAME)
    try:
        build_angle_mosaic(records, mosaic_path)
    except Exception as exc:
        print(f"[WARN] Angle mosaic export failed: {exc}", file=sys.stderr)
    print(f"[DONE] Success={ok}, Failed={fail}, Output={out_dir}")


if __name__ == "__main__":
    main()
