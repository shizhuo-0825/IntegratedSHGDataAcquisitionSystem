"""ASC file I/O utilities."""

from __future__ import annotations

import os
from typing import Tuple

import numpy as np


def load_asc_image(path: str) -> np.ndarray:
    """
    Load 2D image from .asc (row index in first column, tab-separated).
    Falls back to comma delimiter if tab parse fails.
    """
    try:
        raw = np.loadtxt(path, delimiter="\t")
    except ValueError:
        raw = np.genfromtxt(path, delimiter="\t", dtype=float, missing_values="", filling_values=np.nan)

    arr = np.asarray(raw, dtype=np.float64)
    if arr.ndim == 1:
        return arr.reshape(1, -1)
    if arr.shape[1] > 1:
        return arr[:, 1:]
    return arr


def load_asc_1d(path: str) -> Tuple[np.ndarray, np.ndarray]:
    """Load 1D sweep data: angle column + signal matrix."""
    try:
        data = np.loadtxt(path, delimiter="\t")
    except ValueError:
        data = np.genfromtxt(path, delimiter="\t", dtype=float, missing_values="", filling_values=np.nan)
    if data.ndim == 1:
        data = data.reshape(1, -1)
    return data[:, 0], data[:, 1:]


def infer_vmin_vmax(img: np.ndarray, lo_pct: float = 2.0, hi_pct: float = 98.0) -> Tuple[float, float]:
    finite = img[np.isfinite(img)]
    if finite.size == 0:
        return 0.0, 1.0
    vmin, vmax = np.percentile(finite, [lo_pct, hi_pct])
    if vmax <= vmin:
        vmax = vmin + 1.0
    return float(vmin), float(vmax)


def apply_display_range(img: np.ndarray, vmin: float, vmax: float) -> np.ndarray:
    out = np.clip(img.astype(np.float64), vmin, vmax)
    out = (out - vmin) / max(vmax - vmin, 1e-12)
    return np.clip(out, 0.0, 1.0)
