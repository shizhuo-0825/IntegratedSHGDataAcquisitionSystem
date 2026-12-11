"""RA SHG data processing pipeline (Python port of DataProcessingModule + process_data)."""

from __future__ import annotations

import os
import sys
from typing import Any, Callable, Dict, List, Optional, Tuple

import numpy as np
from scipy.ndimage import gaussian_filter

# Reuse parent project modules
_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

from plot_results import (  # noqa: E402
    save_annotated_image,
    save_band_image,
    save_combined_plot,
)

from .pedal_plot_utils import save_pedal_from_energy_only

LogFn = Optional[Callable[[str], None]]

DEFAULT_ROI_CONFIG = os.path.join(_ROOT, "config", "dataproc_roi.txt")


def _log(fn: LogFn, msg: str) -> None:
    if fn:
        fn(msg)


def load_asc(path: str) -> np.ndarray:
    raw = np.loadtxt(path)
    if raw.ndim == 2 and raw.shape[1] > 1:
        return raw[:, 1:].astype(np.float64)
    return raw.astype(np.float64)


def fix_hot_pixel(img: np.ndarray, n: float = 3.0) -> np.ndarray:
    out = img.copy()
    h, w = img.shape
    for i in range(1, h - 1):
        for j in range(1, w - 1):
            block = img[i - 1 : i + 2, j - 1 : j + 2]
            c = block[1, 1]
            b = np.delete(block.flatten(), 4)
            if c > b.mean() * n:
                out[i, j] = np.median(b)
    return out


def preprocess(img: np.ndarray, hot_n: float = 3.0, blur_sigma: float = 1.2) -> np.ndarray:
    img2 = fix_hot_pixel(img, hot_n)
    if blur_sigma and blur_sigma > 0:
        img2 = gaussian_filter(img2, blur_sigma)
    return img2


def save_roi_points(p1: Tuple[int, int], p2: Tuple[int, int], path: str = DEFAULT_ROI_CONFIG) -> None:
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"{int(p1[0])},{int(p1[1])}\n")
        f.write(f"{int(p2[0])},{int(p2[1])}\n")


def load_roi_points(path: str = DEFAULT_ROI_CONFIG) -> Tuple[Tuple[int, int], Tuple[int, int]]:
    with open(path, "r", encoding="utf-8") as f:
        x1, y1 = map(int, f.readline().split(","))
        x2, y2 = map(int, f.readline().split(","))
    return (x1, y1), (x2, y2)


from .opencv_utils import CV_ROI_WIN


def pick_roi_opencv(
    asc_path: str,
    hot_n: float = 3.0,
    blur_sigma: float = 1.2,
    orientation: str = "none",
    horizontal_flip: bool = False,
) -> Tuple[Tuple[int, int], Tuple[int, int]]:
    import cv2

    img = apply_orientation(load_asc(asc_path), orientation, horizontal_flip)
    img = preprocess(img, hot_n, blur_sigma)
    disp = cv2.normalize(img, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
    disp = cv2.applyColorMap(disp, cv2.COLORMAP_MAGMA)
    cv2.namedWindow(CV_ROI_WIN, cv2.WINDOW_NORMAL)
    roi = cv2.selectROI(CV_ROI_WIN, disp, fromCenter=False, showCrosshair=True)
    try:
        cv2.destroyWindow(CV_ROI_WIN)
    except cv2.error:
        cv2.destroyAllWindows()
    if roi[2] <= 0 or roi[3] <= 0:
        raise RuntimeError("ROI selection cancelled")
    x, y, w, h = roi
    p1, p2 = (x, y), (x + w, y + h)
    save_roi_points(p1, p2)
    return p1, p2


def find_first_radial_peak(vals: np.ndarray, smooth_sigma: float = 1.0):
    if len(vals) < 10:
        return None, None
    v = gaussian_filter(vals, smooth_sigma)
    dv = np.diff(v)
    for i in range(1, len(dv)):
        if dv[i - 1] > 0 and dv[i] <= 0:
            return i, v[i]
    p = int(np.argmax(v))
    return p, v[p]


def radial_profile(img: np.ndarray, cx: float, cy: float, theta: float, max_r: int):
    h, w = img.shape
    vals, coords = [], []
    for r in range(1, max_r):
        x = int(round(cx + r * np.cos(theta)))
        y = int(round(cy + r * np.sin(theta)))
        if x < 0 or x >= w or y < 0 or y >= h:
            break
        vals.append(img[y, x])
        coords.append((x, y, r))
    return np.array(vals), coords


def find_best_center(peak_points: List[Tuple[float, float]], roi, step: int = 2):
    if not peak_points:
        raise ValueError("No peak points")
    pts = np.array(peak_points)
    (x1, y1), (x2, y2) = roi
    xs, ys = sorted([x1, x2]), sorted([y1, y2])
    best_var, best_c = np.inf, None
    for y in range(ys[0], ys[1], step):
        for x in range(xs[0], xs[1], step):
            rs = np.sqrt((pts[:, 0] - x) ** 2 + (pts[:, 1] - y) ** 2)
            v = float(np.var(rs))
            if v < best_var:
                best_var, best_c = v, (x, y)
    return best_c


def integrate_global_band(
    img: np.ndarray,
    cx: float,
    cy: float,
    roi,
    angle_bins: int = 360,
    peak_ratio: float = 0.5,
    dr: int = 5,
    thr_n: float = 1.0,
    noise_level: float = 1.1,
):
    h, w = img.shape
    max_r = int(min(h, w) * 0.5)
    (x1, y1), (x2, y2) = roi
    xs, ys = sorted([x1, x2]), sorted([y1, y2])
    roi_img = img[ys[0] : ys[1] + 1, xs[0] : xs[1] + 1]
    mu, sigma = float(np.mean(roi_img)), float(np.std(roi_img))
    thr = mu + thr_n * sigma
    bg_value = mu * noise_level
    img_f = img.copy()
    img_f[img_f < thr] = 0.0

    thetas = np.linspace(0, 2 * np.pi, angle_bins, endpoint=False)
    peak_rs, peak_vs, peak_points = [], [], []

    for theta in thetas:
        vals, coords = radial_profile(img_f, cx, cy, theta, max_r)
        p, v = find_first_radial_peak(vals)
        if p is not None:
            peak_rs.append(coords[p][2])
            peak_vs.append(v)
            peak_points.append(coords[p][:2])

    if not peak_vs:
        raise RuntimeError("No valid peaks found")

    vmax = np.max(peak_vs)
    valid = [(r, v, pt) for r, v, pt in zip(peak_rs, peak_vs, peak_points) if v >= vmax * peak_ratio]
    if not valid:
        raise RuntimeError("All peaks filtered by ratio")

    peak_rs, peak_vs, peak_points = zip(*valid)
    r_mean = int(np.mean(peak_rs))
    r_left = max(1, r_mean - dr)
    r_right = r_mean + dr

    energy = np.zeros(angle_bins)
    band_points = []
    for i, theta in enumerate(thetas):
        for r in range(r_left, r_right + 1):
            x = int(round(cx + r * np.cos(theta)))
            y = int(round(cy + r * np.sin(theta)))
            if 0 <= x < w and 0 <= y < h:
                v = float(img[y, x]) - bg_value
                if v < 0.0:
                    v = 0.0
                energy[i] += v
                band_points.append((x, y))

    return energy, list(peak_points), band_points, (r_left, r_right)


def _read_polarization_from_database(asc_path: str) -> Tuple[str, str]:
    folder = os.path.dirname(asc_path)
    db_path = os.path.join(folder, "database.csv")
    stem = os.path.splitext(os.path.basename(asc_path))[0]
    if not os.path.isfile(db_path):
        return stem, ""
    from .database_utils import read_database_csv

    df = read_database_csv(db_path)
    row = df[df["Timestamp"].astype(str) == stem]
    if row.empty:
        return stem, ""
    pol = str(row.iloc[0].get("Probe_RA_Polarizer", ""))
    ana = str(row.iloc[0].get("Probe_RA_Analyzer", ""))
    return pol, ana


def apply_orientation(
    img: np.ndarray,
    orientation: str = "none",
    horizontal_flip: bool = False,
) -> np.ndarray:
    from .preset_utils import apply_rotation

    out = apply_rotation(img, orientation)
    if horizontal_flip:
        out = np.fliplr(out)
    return out


def default_params() -> Dict[str, Any]:
    return {
        "hot_n": 3.0,
        "blur_sigma": 1.2,
        "peak_ratio": 0.5,
        "dr": 5,
        "thr_n": 3.0,
        "noise_level": 1.1,
        "angle_bins": 360,
        "orientation": "none",
        "horizontal_flip": False,
        "enable_subpixel": True,
        "roi_config": DEFAULT_ROI_CONFIG,
    }


def process_rashg(
    asc_path: str,
    *,
    params: Optional[Dict[str, Any]] = None,
    reselect_roi: bool = False,
    output_dir: Optional[str] = None,
    log_fn: LogFn = None,
) -> Dict[str, Any]:
    """
    Process one RA SHG .asc file. Saves annotated, band, combined PNG and pedal CSV.
    Returns dict with paths and processing results.
    """
    p = default_params()
    if params:
        p.update(params)

    if not os.path.isfile(asc_path):
        raise FileNotFoundError(asc_path)

    roi_cfg = p.get("roi_config", DEFAULT_ROI_CONFIG)
    if reselect_roi:
        pick_roi_opencv(asc_path, p["hot_n"], p["blur_sigma"])
    roi = load_roi_points(roi_cfg)

    img_raw = load_asc(asc_path)
    img_raw = apply_orientation(
        img_raw,
        p.get("orientation", "none"),
        bool(p.get("horizontal_flip")),
    )

    img = preprocess(img_raw, p["hot_n"], p["blur_sigma"])
    h, w = img.shape

    (x1, y1), (x2, y2) = roi
    cx0 = 0.5 * (x1 + x2)
    cy0 = 0.5 * (y1 + y2)

    energy0, peak_points0, _, _ = integrate_global_band(
        img, cx0, cy0, roi,
        angle_bins=int(p["angle_bins"]),
        peak_ratio=p["peak_ratio"],
        dr=int(p["dr"]),
        thr_n=p["thr_n"],
        noise_level=float(p.get("noise_level", 1.1)),
    )
    cx, cy = find_best_center(peak_points0, roi)
    energy, peak_points, _, band = integrate_global_band(
        img, cx, cy, roi,
        angle_bins=int(p["angle_bins"]),
        peak_ratio=p["peak_ratio"],
        dr=int(p["dr"]),
        thr_n=p["thr_n"],
        noise_level=float(p.get("noise_level", 1.1)),
    )

    out_dir = output_dir or os.path.join(os.path.dirname(asc_path), "output")
    os.makedirs(out_dir, exist_ok=True)

    pol, ana = _read_polarization_from_database(asc_path)
    stem = os.path.splitext(os.path.basename(asc_path))[0]
    base = f"{pol}{ana}" if pol and ana else stem

    flat = img.flatten()
    paths = {}
    ann = os.path.join(out_dir, f"{stem}_{base}_annotated.png")
    save_annotated_image(flat, w, h, peak_points, (cx, cy), ann)
    paths["annotated"] = ann

    band_p = os.path.join(out_dir, f"{stem}_{base}_band.png")
    save_band_image(flat, w, h, (cx, cy), band[0], band[1], band_p)
    paths["band"] = band_p

    comb = os.path.join(out_dir, f"{stem}_{base}_combined.png")
    save_combined_plot(flat, w, h, energy, f"{base} - Original & Pedal Plot", comb)
    paths["combined"] = comb

    pedal = os.path.join(out_dir, f"{stem}_pedal_plot_data.csv")
    save_pedal_from_energy_only(energy, pedal)
    paths["pedal_csv"] = pedal
    if base != stem:
        legacy_pedal = os.path.join(out_dir, f"{base}_pedal_plot_data.csv")
        save_pedal_from_energy_only(energy, legacy_pedal)

    _log(log_fn, f"RA SHG done: {asc_path}")
    return {
        "center": (cx, cy),
        "energy": energy,
        "band": band,
        "output_dir": out_dir,
        "paths": paths,
        "params": p,
    }
