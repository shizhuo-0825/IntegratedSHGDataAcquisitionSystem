#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Multi-condition PSHG sweep: discover subfolders (300K, 5mW, ...),
batch-process each leaf, consolidate copolar / cross matrices, heatmaps.
"""

from __future__ import annotations

import os
import re
from dataclasses import dataclass
from typing import Callable, Dict, List, Optional, Sequence, Tuple

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib import colors

from pshg_processing import process_folder

LogFn = Callable[[str], None]

CONDITION_UNITS = ("K", "MW", "W", "C", "DEGC", "DEG")
CONDITION_RE = re.compile(
    r"(?P<val>[\d.]+)\s*(?P<unit>K|mW|W|°C|℃|C|degC|deg)\b",
    re.IGNORECASE,
)


@dataclass
class LeafMeasurement:
    path: str
    condition_value: Optional[float]
    condition_unit: Optional[str]
    pol_type: Optional[str]  # "copolar" | "cross" | None

    @property
    def tag(self) -> str:
        parts: List[str] = []
        if self.condition_value is not None and self.condition_unit:
            u = self.condition_unit
            if u.upper() == "MW":
                parts.append(f"{self.condition_value:g}mW")
            elif u.upper() == "W":
                parts.append(f"{self.condition_value:g}W")
            else:
                parts.append(f"{self.condition_value:g}{u}")
        else:
            parts.append(os.path.basename(self.path.rstrip(os.sep)) or "data")
        if self.pol_type:
            parts.append(self.pol_type)
        return "_".join(parts)


def _normalize_unit(raw: str) -> str:
    u = raw.strip().upper().replace("℃", "C").replace("°", "")
    if u == "MW":
        return "mW"
    if u in ("DEGC", "DEG"):
        return "C"
    return u


def parse_condition_from_name(name: str) -> Optional[Tuple[float, str]]:
    m = CONDITION_RE.search(name)
    if not m:
        return None
    return float(m.group("val")), _normalize_unit(m.group("unit"))


def parse_pol_type_from_name(name: str) -> Optional[str]:
    low = name.lower().replace("-", "_")
    if "cross" in low or "xpol" in low or "x_pol" in low:
        return "cross"
    if "copolar" in low or "copol" in low or "co_pol" in low:
        return "copolar"
    return None


def folder_has_asc(folder: str) -> bool:
    try:
        for name in os.listdir(folder):
            if name.lower().endswith(".asc"):
                return True
    except OSError:
        return False
    return False


def _infer_pol_from_path(leaf_path: str, root: str) -> Optional[str]:
    rel = os.path.relpath(leaf_path, root)
    for part in rel.split(os.sep):
        pt = parse_pol_type_from_name(part)
        if pt:
            return pt
    return None


def _infer_condition_from_path(leaf_path: str, root: str) -> Tuple[Optional[float], Optional[str]]:
    rel = os.path.relpath(leaf_path, root)
    for part in rel.split(os.sep):
        c = parse_condition_from_name(part)
        if c:
            return c
    return None, None


def discover_leaf_measurements(root: str) -> List[LeafMeasurement]:
    """Find folders that contain .asc files; parse condition / pol from path."""
    root = os.path.abspath(root)
    if folder_has_asc(root):
        cond = parse_condition_from_name(os.path.basename(root))
        pol = parse_pol_type_from_name(os.path.basename(root))
        if cond:
            return [LeafMeasurement(root, cond[0], cond[1], pol)]
        return [LeafMeasurement(root, None, None, pol)]

    leaves: List[LeafMeasurement] = []
    seen: set[str] = set()
    for dirpath, _dirnames, filenames in os.walk(root):
        if not any(f.lower().endswith(".asc") for f in filenames):
            continue
        dirpath = os.path.abspath(dirpath)
        if dirpath in seen:
            continue
        seen.add(dirpath)

        cv, cu = _infer_condition_from_path(dirpath, root)
        pol = _infer_pol_from_path(dirpath, root)
        if cv is None:
            c = parse_condition_from_name(os.path.basename(dirpath))
            if c:
                cv, cu = c
        if pol is None:
            pol = parse_pol_type_from_name(os.path.basename(dirpath))

        leaves.append(LeafMeasurement(dirpath, cv, cu, pol))

    leaves.sort(key=lambda x: (x.condition_unit or "", x.condition_value or 0, x.pol_type or "", x.path))
    return leaves


def infer_pol_type_from_n(n: int) -> Optional[str]:
    if n == 0:
        return "copolar"
    if n == 90:
        return "cross"
    return None


def pick_pshg_csv(bs_output: str, pol_type: Optional[str] = None) -> Optional[str]:
    if not os.path.isdir(bs_output):
        return None
    files = [
        f
        for f in os.listdir(bs_output)
        if f.startswith("PSHG_") and f.endswith(".csv")
    ]
    if not files:
        return None
    by_n: Dict[int, str] = {}
    for f in files:
        try:
            n = int(f.replace("PSHG_", "").replace(".csv", ""))
        except ValueError:
            continue
        by_n[n] = os.path.join(bs_output, f)

    if not by_n:
        return None

    if pol_type == "copolar":
        if 0 in by_n:
            return by_n[0]
        return by_n[min(by_n)]
    if pol_type == "cross":
        if 90 in by_n:
            return by_n[90]
        return by_n[min(by_n, key=lambda n: abs(n - 90))]
    return by_n[min(by_n)]


def pedal_dict_from_csv(csv_path: str) -> Dict[float, float]:
    df = pd.read_csv(csv_path)
    if "P" not in df.columns or "result" not in df.columns:
        raise ValueError(f"CSV missing P/result columns: {csv_path}")
    g = df.groupby("P", as_index=False)["result"].mean()
    return {float(p): float(r) for p, r in zip(g["P"], g["result"])}


def build_sweep_matrix(
    rows: Sequence[Tuple[float, str, str, Dict[float, float]]],
) -> pd.DataFrame:
    """
    rows: (condition_value, unit, pol_type, {P: result})
    Returns wide DataFrame: condition column + one column per polarization angle.
    """
    if not rows:
        return pd.DataFrame()

    all_angles = sorted({p for _cv, _u, _pt, d in rows for p in d})
    records = []
    for cv, unit, pol_type, pedal in rows:
        rec = {
            "condition": cv,
            "unit": unit,
            "pol_type": pol_type,
        }
        for ang in all_angles:
            rec[f"P{int(ang) if ang == int(ang) else ang:g}"] = pedal.get(ang, np.nan)
        records.append(rec)
    return pd.DataFrame(records)


def _cmap_heatmap():
    base = plt.get_cmap("inferno")
    arr = base(np.linspace(0, 1, 256))
    arr[0] = np.array([0.0, 0.0, 0.0, 1.0])
    return colors.ListedColormap(arr)


def _heatmap_figsize(
    n_rows: int,
    n_cols: int,
    y_vals: np.ndarray,
    x_angles: Sequence[float],
) -> Tuple[float, float]:
    """
    Figure size scales with grid size and physical spans (temperature / angle).
    Cells stay square (aspect='equal'); canvas elongates when appropriate.
    """
    cell_in = 0.52
    margin_w, margin_h = 1.7, 1.4
    min_side, max_side = 5.0, 14.0

    fig_w = n_cols * cell_in + margin_w
    fig_h = n_rows * cell_in + margin_h

    yv = np.asarray(y_vals, dtype=float)
    if yv.size >= 2:
        y_span = abs(float(np.max(yv)) - float(np.min(yv)))
        y_step = y_span / max(int(yv.size) - 1, 1)
        fig_h *= float(np.clip(y_step / 25.0, 0.85, 1.6))

    if len(x_angles) >= 2:
        x_span = abs(float(max(x_angles)) - float(min(x_angles)))
        x_step = x_span / max(len(x_angles) - 1, 1)
        fig_w *= float(np.clip(x_step / 15.0, 0.85, 1.6))

    # When one axis dominates, allow clearer elongation (up to ~1.8:1).
    if n_rows > n_cols:
        fig_h *= float(np.clip(n_rows / max(n_cols, 1), 1.0, 1.35))
    elif n_cols > n_rows:
        fig_w *= float(np.clip(n_cols / max(n_rows, 1), 1.0, 1.35))

    fig_w = float(np.clip(fig_w, min_side, max_side))
    fig_h = float(np.clip(fig_h, min_side, max_side))
    return fig_w, fig_h


def save_sweep_heatmap(
    matrix: pd.DataFrame,
    save_path: str,
    *,
    title: str,
    y_label: str,
    normalize: bool = False,
) -> None:
    if matrix.empty:
        return

    angle_cols = [c for c in matrix.columns if str(c).startswith("P")]
    data = matrix[angle_cols].to_numpy(dtype=float)
    if normalize and np.any(np.isfinite(data)):
        mx = float(np.nanmax(data))
        if mx > 0:
            data = data / mx

    x_labels = [c[1:] if str(c).startswith("P") else str(c) for c in angle_cols]
    y_vals = matrix["condition"].to_numpy(dtype=float)
    x_angles: List[float] = []
    for lbl in x_labels:
        try:
            x_angles.append(float(lbl))
        except ValueError:
            x_angles.append(float(len(x_angles)))

    n_rows, n_cols = data.shape
    fig_w, fig_h = _heatmap_figsize(n_rows, n_cols, y_vals, x_angles)

    fig, ax = plt.subplots(figsize=(fig_w, fig_h))
    finite = data[np.isfinite(data)]
    vmin = float(np.nanmin(finite)) if finite.size else 0.0
    vmax = float(np.nanmax(finite)) if finite.size else 1.0
    if not np.isfinite(vmin) or not np.isfinite(vmax) or vmin == vmax:
        vmin, vmax = 0.0, 1.0

    im = ax.imshow(
        data,
        aspect="equal",
        origin="lower",
        cmap=_cmap_heatmap(),
        norm=colors.Normalize(vmin=vmin, vmax=vmax),
        extent=[-0.5, n_cols - 0.5, -0.5, n_rows - 0.5],
    )

    ax.set_xticks(range(n_cols))
    ax.set_xticklabels(x_labels, rotation=45, ha="right")
    ax.set_yticks(range(n_rows))
    ax.set_yticklabels([f"{v:g}" for v in y_vals])
    ax.set_xlabel("Polarization (deg)")
    ax.set_ylabel(y_label)
    ax.set_title(title)
    fig.colorbar(im, ax=ax, fraction=0.046, pad=0.04)
    fig.savefig(save_path, dpi=200, bbox_inches="tight", pad_inches=0.08)
    plt.close(fig)


def consolidate_sweeps(
    processed: Sequence[Tuple[LeafMeasurement, str]],
    summary_dir: str,
    log: LogFn,
) -> Dict[str, str]:
    """
    processed: list of (leaf, bs_output_path)
    Groups by (unit, pol_type), builds CSV + heatmap per group.
    """
    os.makedirs(summary_dir, exist_ok=True)
    buckets: Dict[Tuple[str, str], List[Tuple[float, str, str, Dict[float, float]]]] = {}

    for leaf, bs_out in processed:
        if leaf.condition_value is None or not leaf.condition_unit:
            log(f"[WARN] Skip sweep consolidate (no condition): {leaf.path}")
            continue

        pol = leaf.pol_type
        csv_path = pick_pshg_csv(bs_out, pol)
        if not csv_path:
            log(f"[WARN] No PSHG csv in {bs_out}")
            continue

        if pol is None:
            # infer from csv filename N
            try:
                n = int(os.path.basename(csv_path).replace("PSHG_", "").replace(".csv", ""))
                pol = infer_pol_type_from_n(n) or "unknown"
            except ValueError:
                pol = "unknown"

        pedal = pedal_dict_from_csv(csv_path)
        key = (leaf.condition_unit, pol)
        buckets.setdefault(key, []).append(
            (leaf.condition_value, leaf.condition_unit, pol, pedal)
        )
        log(
            f"[INFO] Sweep row: {leaf.condition_value:g}{leaf.condition_unit} "
            f"{pol} ({len(pedal)} angles) <- {csv_path}"
        )

    outputs: Dict[str, str] = {}
    for (unit, pol_type), rows in buckets.items():
        if len(rows) < 1:
            continue

        rows_sorted = sorted(rows, key=lambda r: r[0])
        matrix = build_sweep_matrix(rows_sorted)
        base = f"{pol_type}_{unit}_sweep"
        csv_out = os.path.join(summary_dir, f"{base}.csv")
        png_out = os.path.join(summary_dir, f"{base}_heatmap.png")
        matrix.to_csv(csv_out, index=False)
        outputs[base] = csv_out
        log(f"[INFO] Wrote sweep matrix: {csv_out}")
        if len(rows) >= 2:
            y_label = f"Temperature ({unit})" if unit.upper() in ("K", "C") else f"Power ({unit})"
            save_sweep_heatmap(
                matrix,
                png_out,
                title=f"{pol_type.replace('_', ' ').title()} — vs polarization",
                y_label=y_label,
            )
            outputs[f"{base}_heatmap"] = png_out
            log(f"[INFO] Wrote sweep heatmap: {png_out}")

    return outputs


def process_multi_condition_sweep(
    root: str,
    process_kwargs: dict,
    log_fn: Optional[LogFn] = None,
) -> str:
    """
    Discover subfolders, process each, consolidate same-unit sweeps.
    Returns main output directory (root/bs_output).
    """
    log = log_fn or print
    root = os.path.abspath(root)
    leaves = discover_leaf_measurements(root)
    if not leaves:
        raise ValueError(f"No .asc data found under: {root}")

    main_out = os.path.join(root, "bs_output")
    by_cond_dir = os.path.join(main_out, "by_condition")
    summary_dir = os.path.join(main_out, "summary")
    os.makedirs(by_cond_dir, exist_ok=True)
    os.makedirs(summary_dir, exist_ok=True)

    log(f"[INFO] Discovered {len(leaves)} measurement folder(s)")

    processed: List[Tuple[LeafMeasurement, str]] = []

    if len(leaves) == 1 and leaves[0].path == root:
        log("[INFO] Single-folder mode ( .asc in root )")
        out = process_folder(root, log_fn=log, **process_kwargs)
        return out

    for leaf in leaves:
        log(f"[INFO] Processing leaf: {leaf.path}  tag={leaf.tag}")
        out_dir = os.path.join(by_cond_dir, leaf.tag)
        bs_out = process_folder(
            leaf.path,
            log_fn=log,
            output_dir=out_dir,
            **process_kwargs,
        )
        processed.append((leaf, bs_out))

    consolidate_sweeps(processed, summary_dir, log)
    log(f"[DONE] Multi-condition output: {main_out}")
    return main_out


def load_sweep_matrix_csv(path: str) -> Tuple[pd.DataFrame, List[float], np.ndarray]:
    """Load wide sweep CSV; return df, angle list, 2d data array."""
    df = pd.read_csv(path)
    angle_cols = [c for c in df.columns if str(c).startswith("P")]
    angles: List[float] = []
    for c in angle_cols:
        s = str(c)[1:]
        try:
            angles.append(float(s))
        except ValueError:
            angles.append(float(c))
    data = df[angle_cols].to_numpy(dtype=float)
    return df, angles, data


def nearest_angle_columns(
    target_angles: Sequence[float], available: Sequence[float]
) -> List[Tuple[float, float, int]]:
    """For each target, return (target, matched_angle, column_index)."""
    avail = list(available)
    picks = []
    for t in target_angles:
        idx = int(np.argmin([abs(a - t) for a in avail]))
        picks.append((float(t), float(avail[idx]), idx))
    return picks


def plot_angles_vs_condition(
    csv_path: str,
    target_angles: Sequence[float],
    save_path: Optional[str] = None,
    *,
    normalize: bool = False,
    title: Optional[str] = None,
) -> str:
    df, angles, data = load_sweep_matrix_csv(csv_path)
    picks = nearest_angle_columns(target_angles, angles)
    conditions = df["condition"].to_numpy(dtype=float)
    unit = str(df["unit"].iloc[0]) if "unit" in df.columns and len(df) else ""
    pol = str(df["pol_type"].iloc[0]) if "pol_type" in df.columns and len(df) else ""

    fig, ax = plt.subplots(figsize=(7, 4.5))
    for target, matched, col_idx in picks:
        y = data[:, col_idx].copy()
        if normalize and np.any(np.isfinite(y)):
            mx = float(np.nanmax(y))
            if mx > 0:
                y = y / mx
        ax.plot(conditions, y, "o-", label=f"{target:g}° → {matched:g}°", markersize=5)

    yl = f"Temperature ({unit})" if unit.upper() in ("K", "C") else f"Condition ({unit})"
    ax.set_xlabel(yl)
    ax.set_ylabel("Normalized signal" if normalize else "Signal")
    ax.set_title(title or f"{pol} — signal vs {unit}")
    ax.legend()
    ax.grid(True, alpha=0.3)
    fig.tight_layout()

    if not save_path:
        base = os.path.splitext(os.path.basename(csv_path))[0]
        save_path = os.path.join(os.path.dirname(csv_path), f"{base}_angles_plot.png")
    fig.savefig(save_path, dpi=200)
    plt.close(fig)
    return save_path
