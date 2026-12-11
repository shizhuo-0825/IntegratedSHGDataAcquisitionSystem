"""SHG Imaging processing — inferno heatmap, ROI scale, despike, background subtraction."""

from __future__ import annotations

import os
import sys
from typing import Any, Callable, Dict, Optional, Tuple

import cv2
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib import colors

_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

from pshg_heatmap_viewer_cv import despike_by_threshold_neighbor_median_3x3  # noqa: E402

from .asc_io import load_asc_image
from .preset_utils import apply_rotation, effective_shg_orientation, load_asc_image_oriented
from .pedal_plot_utils import asc_has_angular_sweep, integrate_roi_pedal, save_pedal_plot_csv
from .opencv_utils import CV_SHG_ROI_WIN

LogFn = Optional[Callable[[str], None]]
DEFAULT_ROI_CONFIG = os.path.join(_ROOT, "config", "shg_imaging_roi.json")


def _cmap_inferno_black_min(n: int = 256):
    base = plt.get_cmap("inferno")
    arr = base(np.linspace(0, 1, n))
    arr[0] = np.array([0.0, 0.0, 0.0, 1.0])
    return colors.ListedColormap(arr)


def default_params() -> Dict[str, Any]:
    return {
        "threshold": 5000.0,
        "despike_n": 3,
        "use_roi_scale": True,
        "background_asc": "",
        "orientation": "flip_ud",
        "roi_config": DEFAULT_ROI_CONFIG,
    }


def save_roi_json(rect: Tuple[int, int, int, int], path: str = DEFAULT_ROI_CONFIG) -> None:
    import json

    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump({"x": rect[0], "y": rect[1], "w": rect[2], "h": rect[3]}, f)


def load_roi_json(path: str = DEFAULT_ROI_CONFIG) -> Optional[Tuple[int, int, int, int]]:
    import json

    if not os.path.isfile(path):
        return None
    with open(path, "r", encoding="utf-8") as f:
        d = json.load(f)
    return int(d["x"]), int(d["y"]), int(d["w"]), int(d["h"])


def _load_shg_plane(asc_path: str, orientation: str) -> np.ndarray:
    if orientation == "flip_ud":
        return np.flipud(load_asc_image(asc_path)).astype(np.float64)
    return load_asc_image_oriented(asc_path, rotation=orientation).astype(np.float64)


def pick_roi_opencv(asc_path: str, *, rotation: Optional[str] = None) -> Tuple[int, int, int, int]:
    orient = rotation if rotation is not None else "flip_ud"
    img = _load_shg_plane(asc_path, orient)
    disp = cv2.normalize(img, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
    disp = cv2.applyColorMap(disp, cv2.COLORMAP_MAGMA)
    cv2.namedWindow(CV_SHG_ROI_WIN, cv2.WINDOW_NORMAL)
    roi = cv2.selectROI(CV_SHG_ROI_WIN, disp, fromCenter=False, showCrosshair=True)
    try:
        cv2.destroyWindow(CV_SHG_ROI_WIN)
    except cv2.error:
        cv2.destroyAllWindows()
    if roi[2] <= 0:
        raise RuntimeError("ROI cancelled")
    save_roi_json(tuple(int(v) for v in roi))
    return tuple(int(v) for v in roi)


def _orient(img: np.ndarray, mode: str) -> np.ndarray:
    if mode in ("rot90_cw", "rot90_ccw", "none"):
        return apply_rotation(img, mode)
    if mode == "flip_ud":
        return np.flipud(img)
    return img


def _roi_vmin_vmax(img: np.ndarray, roi: Optional[Tuple[int, int, int, int]]) -> Tuple[float, float]:
    if roi is None:
        finite = img[np.isfinite(img)]
        return float(np.percentile(finite, 2)), float(np.percentile(finite, 98))
    x, y, w, h = roi
    patch = img[y : y + h, x : x + w]
    finite = patch[np.isfinite(patch)]
    if finite.size == 0:
        finite = img[np.isfinite(img)]
    return float(np.percentile(finite, 2)), float(np.percentile(finite, 98))


def process_shg_imaging(
    asc_path: str,
    *,
    params: Optional[Dict[str, Any]] = None,
    reselect_roi: bool = False,
    output_dir: Optional[str] = None,
    log_fn: LogFn = None,
) -> Dict[str, Any]:
    p = default_params()
    if params:
        p.update(params)

    orient = effective_shg_orientation(None, p)
    img = _load_shg_plane(asc_path, orient)

    thr = float(p.get("threshold", 5000.0))
    n = int(p.get("despike_n", 3))
    for _ in range(max(1, n)):
        img = despike_by_threshold_neighbor_median_3x3(img, thr)

    bg_path = p.get("background_asc", "")
    if bg_path and os.path.isfile(bg_path):
        bg = _load_shg_plane(bg_path, orient)
        if bg.shape == img.shape:
            img = np.subtract(img, bg)
        elif log_fn:
            log_fn(f"SHG background shape mismatch: {img.shape} vs {bg.shape}")

    roi_cfg = p.get("roi_config", DEFAULT_ROI_CONFIG)
    roi = None
    if p.get("use_roi_scale", True):
        if reselect_roi:
            pick_roi_opencv(asc_path, rotation=orient)
        roi = load_roi_json(roi_cfg)

    vmin, vmax = _roi_vmin_vmax(img, roi if p.get("use_roi_scale") else None)

    out_dir = output_dir or os.path.join(os.path.dirname(asc_path), "output")
    os.makedirs(out_dir, exist_ok=True)
    stem = os.path.splitext(os.path.basename(asc_path))[0]
    out_png = os.path.join(out_dir, f"{stem}_shg_heatmap.png")

    cmap = _cmap_inferno_black_min()
    fig, ax = plt.subplots(figsize=(6, 6), dpi=200)
    im = ax.imshow(img, cmap=cmap, vmin=vmin, vmax=vmax, origin="upper")
    ax.axis("off")
    plt.colorbar(im, ax=ax, fraction=0.046, pad=0.04)
    fig.savefig(out_png, bbox_inches="tight", facecolor="black")
    plt.close(fig)

    if log_fn:
        log_fn(f"SHG Imaging saved: {out_png}")

    pedal_csv = ""
    if asc_has_angular_sweep(asc_path):
        roi_rect = None
        if roi is not None:
            x, y, w, h = roi
            roi_rect = (int(y), int(x), int(y + h - 1), int(x + w - 1))
        angles, pedal_energy = integrate_roi_pedal(asc_path, roi_rect)
        pedal_csv = os.path.join(out_dir, f"{stem}_pedal_plot_data.csv")
        save_pedal_plot_csv(angles, pedal_energy, pedal_csv)
        if log_fn:
            log_fn(f"Pedal plot saved: {pedal_csv}")

    result = {
        "output_dir": out_dir,
        "heatmap": out_png,
        "vmin": vmin,
        "vmax": vmax,
        "params": p,
    }
    if pedal_csv:
        result["paths"] = {"pedal_csv": pedal_csv, "heatmap": out_png}
    return result
