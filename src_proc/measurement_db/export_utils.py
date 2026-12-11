"""Export, mosaic, heatmap and clipboard utilities."""

from __future__ import annotations

import math
import os
import shutil
from typing import Any, Dict, List, Optional, Sequence

import imageio.v2 as imageio
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from PIL import Image

from PyQt6.QtGui import QImage, QPixmap
from PyQt6.QtWidgets import QApplication

from .asc_parser import asc_stem, extract_timestamp_stem, is_timestamp_stem
from .category_utils import effective_category
from .models import AscRecord, MeasCategory
from .pshg_pipeline import pshg_output_dir, pshg_results_csv_path


def copy_image_to_clipboard(path: str) -> None:
    img = QImage(path)
    QApplication.clipboard().setPixmap(QPixmap.fromImage(img))


def export_images(paths: Sequence[str], dest_folder: str) -> List[str]:
    os.makedirs(dest_folder, exist_ok=True)
    out = []
    for p in paths:
        if not os.path.isfile(p):
            continue
        dst = os.path.join(dest_folder, os.path.basename(p))
        shutil.copy2(p, dst)
        out.append(dst)
    return out


def _png_belongs_to_stem(filename: str, stem: str) -> bool:
    lower = filename.lower()
    if not lower.endswith(".png"):
        return False
    if filename.startswith(f"{stem}_"):
        return True
    if is_timestamp_stem(stem) and filename.startswith(stem):
        return True
    base = os.path.splitext(filename)[0]
    if base == stem:
        return True
    if base == f"{stem}_heatmap":
        return True
    if base == f"{stem}_shg_heatmap":
        return True
    if base.endswith("_heatmap") and base.replace("__", os.sep).endswith(stem):
        return True
    if stem in base and ("heatmap" in lower or "roi" in lower or "shg" in lower):
        return True
    return False


def path_is_under(path: str, prefix: str) -> bool:
    if not path or not prefix:
        return False
    p = os.path.normcase(os.path.normpath(path))
    root = os.path.normcase(os.path.normpath(prefix))
    if not root.endswith(os.sep):
        root = root + os.sep
    return p == root.rstrip(os.sep) or p.startswith(root)


def _legacy_pshg_pngs_for_asc(asc_path: str) -> List[str]:
    """Match legacy bs_output N_*.png / combo_N_*.png to a P##A## .asc file."""
    folder = os.path.dirname(os.path.abspath(asc_path))
    bs_out = os.path.join(folder, "bs_output")
    if not os.path.isdir(bs_out):
        return []
    try:
        from pshg_processing import group_files
    except ImportError:
        return []

    asc_abs = os.path.abspath(asc_path)
    for key, files in group_files(folder).items():
        if not any(os.path.abspath(f) == asc_abs for f in files):
            continue
        n_val = key[2]
        candidates = [
            os.path.join(bs_out, f"combo_N_{n_val}_roi.png"),
            os.path.join(bs_out, f"combo_N_{n_val}.png"),
            os.path.join(bs_out, f"N_{n_val}_roi.png"),
            os.path.join(bs_out, f"N_{n_val}.png"),
            os.path.join(bs_out, f"pedal_N_{n_val}.png"),
        ]
        return [p for p in candidates if os.path.isfile(p)]
    return []


def find_result_pngs(
    asc_path: str,
    stem: Optional[str] = None,
    category: Optional[MeasCategory] = None,
) -> List[str]:
    """
    PNGs belonging to one .asc file.
    Checks output/, bs_output/, SHG_Imaging/ under asc folder and method folder.
    """
    asc_path = os.path.abspath(asc_path)
    if not os.path.isfile(asc_path):
        return []

    asc_dir = os.path.dirname(asc_path)
    stem = stem or asc_stem(asc_path)
    found: List[str] = []

    scan_roots = {asc_dir}
    parent = os.path.dirname(asc_dir)
    if parent:
        scan_roots.add(parent)
    grandparent = os.path.dirname(parent) if parent else ""
    if grandparent:
        scan_roots.add(grandparent)

    subdirs = ("output", "bs_output", "SHG_Imaging", "single_output")
    for root in scan_roots:
        for sub in subdirs:
            _scan_dir(os.path.join(root, sub), stem, found)

    found = sorted(set(found))
    if not found and category == MeasCategory.PSHG:
        found = _legacy_pshg_pngs_for_asc(asc_path)
    return found


def result_pngs_for_record(record: AscRecord) -> List[str]:
    """Result PNG paths for one cache record."""
    cat = effective_category(record)
    if cat == MeasCategory.PSHG:
        return []
    stem = asc_stem(record.asc_path)
    return find_result_pngs(record.asc_path, stem=stem, category=cat)


def pick_primary_result_png(paths: Sequence[str], category: Optional[MeasCategory] = None) -> Optional[str]:
    """Choose the most representative preview image for mosaic / MP4."""
    valid = [p for p in paths if os.path.isfile(p)]
    if not valid:
        return None
    if len(valid) == 1:
        return valid[0]

    def score(path: str) -> tuple:
        name = os.path.basename(path).lower()
        prefs: List[str] = []
        if category == MeasCategory.RASHG:
            prefs = ["combined", "annotated", "band"]
        elif category == MeasCategory.PSHG:
            prefs = ["_roi", "combo", "pedal", "n_"]
        elif category == MeasCategory.SHG_IMAGING:
            prefs = ["shg_heatmap", "heatmap"]
        else:
            prefs = ["combined", "heatmap", "roi", "annotated"]
        rank = len(prefs)
        for i, key in enumerate(prefs):
            if key in name:
                rank = i
                break
        return (rank, name)

    return sorted(valid, key=score)[0]


def _scan_dir(directory: str, stem: str, found: List[str]) -> None:
    if not os.path.isdir(directory):
        return
    for fn in os.listdir(directory):
        if _png_belongs_to_stem(fn, stem):
            found.append(os.path.join(directory, fn))


def collect_result_paths(
    result: Optional[Dict[str, Any]],
    asc_path: str = "",
    category: Optional[MeasCategory] = None,
) -> List[str]:
    """Gather image paths from a processing result dict + per-file output folder."""
    paths: List[str] = []
    if result:
        block = result.get("paths")
        if isinstance(block, dict):
            for v in block.values():
                if isinstance(v, str) and os.path.isfile(v):
                    if v.lower().endswith((".png", ".jpg", ".jpeg")):
                        paths.append(os.path.abspath(v))
        for key in ("heatmap",):
            v = result.get(key)
            if isinstance(v, str) and os.path.isfile(v):
                paths.append(os.path.abspath(v))
        for p in result.get("pngs") or []:
            if isinstance(p, str) and os.path.isfile(p) and p.lower().endswith(".png"):
                paths.append(os.path.abspath(p))

    if asc_path:
        paths.extend(find_result_pngs(asc_path, stem=asc_stem(asc_path), category=category))

    return sorted(set(os.path.abspath(p) for p in paths if os.path.isfile(p)))


def pshg_results_csv_for_asc(asc_path: str) -> str:
    return pshg_results_csv_path(asc_path)


def make_square_mosaic(
    image_paths: Sequence[str],
    labels: Optional[Sequence[str]] = None,
    thumb: int = 240,
    gap: int = 4,
    out_path: str = "mosaic.png",
) -> str:
    paths = [p for p in image_paths if os.path.isfile(p)]
    if not paths:
        raise ValueError("No images for mosaic")
    n = len(paths)
    cols = math.ceil(math.sqrt(n))
    rows = math.ceil(n / cols)
    cell = thumb + gap
    canvas = Image.new("RGB", (cols * cell, rows * cell), (30, 30, 30))
    from PIL import ImageDraw, ImageFont

    try:
        font = ImageFont.truetype("arial.ttf", 14)
    except OSError:
        font = ImageFont.load_default()

    draw = ImageDraw.Draw(canvas)
    for i, p in enumerate(paths):
        r, c = divmod(i, cols)
        im = Image.open(p).convert("RGB")
        im.thumbnail((thumb, thumb), Image.Resampling.LANCZOS)
        ox = c * cell + (thumb - im.width) // 2
        oy = r * cell + (thumb - im.height) // 2
        canvas.paste(im, (ox, oy))
        if labels and i < len(labels) and labels[i]:
            draw.text((c * cell + 4, r * cell + 4), labels[i], fill=(255, 80, 80), font=font)

    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
    canvas.save(out_path)
    return out_path


def images_to_mp4(image_paths: Sequence[str], out_path: str, fps: float = 2.0) -> str:
    paths = [p for p in image_paths if os.path.isfile(p)]
    if not paths:
        raise ValueError("No images for video")
    frames = [imageio.imread(p) for p in paths]
    imageio.mimsave(out_path, frames, fps=fps)
    return out_path


def pedal_heatmap_from_csv(
    csv_path: str,
    x_column: str,
    out_path: str,
    angle: Optional[float] = None,
    aspect: float = 0.618,
) -> str:
    df = pd.read_csv(csv_path)
    if angle is not None and "angle_deg" in df.columns:
        tol = 2.0
        df = df[np.abs(df["angle_deg"].astype(float) - angle) < tol]
        if df.empty:
            raise ValueError(f"No rows near angle {angle}")

    if x_column not in df.columns:
        raise KeyError(x_column)

    x_vals = pd.to_numeric(df[x_column], errors="coerce").values
    y_vals = df["energy"].astype(float).values if "energy" in df.columns else np.arange(len(df))
    if y_vals.ndim == 1 and len(x_vals) == len(y_vals):
        Z = y_vals.reshape(1, -1)
    else:
        Z = y_vals.reshape(-1, 1)

    fig_w = 8
    fig_h = fig_w * aspect
    fig, ax = plt.subplots(figsize=(fig_w, fig_h), dpi=150)
    im = ax.imshow(Z, aspect="auto", cmap="inferno", origin="lower")
    ax.set_xticks(range(len(x_vals)))
    ax.set_xticklabels([str(v) for v in x_vals], rotation=45, ha="right")
    ax.set_xlabel(x_column)
    ax.set_ylabel("angle / index")
    if angle is not None:
        ax.set_title(f"Pedal heatmap @ {angle} deg")
    plt.colorbar(im, ax=ax)
    fig.tight_layout()
    fig.savefig(out_path, bbox_inches="tight")
    plt.close(fig)
    return out_path


def format_metadata_value(val: Any, decimals: Optional[int] = None) -> str:
    if decimals is None:
        return str(val)
    try:
        f = float(val)
        return f"{f:.{decimals}f}"
    except (TypeError, ValueError):
        return str(val)
