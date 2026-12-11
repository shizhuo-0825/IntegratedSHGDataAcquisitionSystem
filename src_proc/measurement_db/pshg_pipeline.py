"""PSHG processing — per-.asc-folder output, single background ROI, database.csv rows."""

from __future__ import annotations

import os
import sys
from typing import TYPE_CHECKING, Any, Callable, Dict, List, Optional, Tuple

import numpy as np
import pandas as pd

_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

from pshg_processing import (  # noqa: E402
    DEFAULT_PREPROCESS_THRESHOLD,
    _compute_pshg_result,
    _despike_hotspots_by_boundary_median,
    _load_roi_and_config,
    _replace_threshold_marked_with_neighbor_median,
    parse_name,
    process_folder,
    read_asc,
)

from .asc_parser import asc_stem, extract_timestamp_stem
from .database_utils import database_row_for_asc
from .number_utils import round_to_decimals
from .opencv_utils import CV_PSHG_ROI_WIN
from .pedal_plot_utils import ANALYZER_KEYS, POLARIZER_KEYS
from .preset_utils import apply_rotation, load_asc_image_oriented

if TYPE_CHECKING:
    from .models import ScanCache

LogFn = Optional[Callable[[str], None]]
RectRC = Tuple[int, int, int, int]

PSHG_RESULTS_CSV = "pshg_results.csv"
POL_DIFF_COL = "polarization_difference"

_POL_DECIMAL_ALIASES = {
    "pol": ("P",) + POLARIZER_KEYS,
    "ana": ("A",) + ANALYZER_KEYS,
}


def _lookup_decimal_override(
    key: Optional[str],
    role: str,
    decimal_overrides: Dict[str, int],
) -> Optional[int]:
    if key and key in decimal_overrides:
        return decimal_overrides[key]
    for alias in _POL_DECIMAL_ALIASES.get(role, ()):
        if alias in decimal_overrides:
            return decimal_overrides[alias]
    return None


def _parse_formatted_number(val: Any) -> Optional[float]:
    if val is None or val == "":
        return None
    try:
        return float(val)
    except (TypeError, ValueError):
        return None


def polarization_difference_deg(
    metadata: Dict[str, Any],
    decimal_overrides: Optional[Dict[str, int]] = None,
    formatted_row: Optional[Dict[str, str]] = None,
) -> Optional[int]:
    """Round polarizer/analyzer first, then abs difference as integer."""
    decimal_overrides = decimal_overrides or {}
    pol_r: Optional[float] = None
    ana_r: Optional[float] = None

    if formatted_row:
        for key in POLARIZER_KEYS:
            if key in formatted_row and str(formatted_row[key]).strip():
                pol_r = _parse_formatted_number(formatted_row[key])
                if pol_r is not None:
                    break
        for key in ANALYZER_KEYS:
            if key in formatted_row and str(formatted_row[key]).strip():
                ana_r = _parse_formatted_number(formatted_row[key])
                if ana_r is not None:
                    break

    if pol_r is None or ana_r is None:
        pol = None
        pol_key = None
        ana = None
        ana_key = None
        for key in POLARIZER_KEYS + ("probe_P_polarizer", "Probe_P_pol"):
            if metadata.get(key) not in (None, ""):
                pol = metadata.get(key)
                pol_key = key
                break
        for key in ANALYZER_KEYS + ("probe_P_analyzer", "Probe_P_ana"):
            if metadata.get(key) not in (None, ""):
                ana = metadata.get(key)
                ana_key = key
                break
        if pol is None or ana is None:
            stem = str(metadata.get("asc_filename") or metadata.get("Timestamp") or "")
            parsed = parse_name(stem) if stem else None
            if parsed:
                p_val, a_val, _n, _rep = parsed
                if pol is None:
                    pol = p_val
                    pol_key = pol_key or "P"
                if ana is None:
                    ana = a_val
                    ana_key = ana_key or "A"
        if pol_r is None:
            pol_r = round_to_decimals(
                pol,
                _lookup_decimal_override(pol_key, "pol", decimal_overrides),
            )
        if ana_r is None:
            ana_r = round_to_decimals(
                ana,
                _lookup_decimal_override(ana_key, "ana", decimal_overrides),
            )

    if pol_r is None or ana_r is None:
        return None
    diff = abs(ana_r - pol_r)
    return int(diff + 0.5)


def default_params() -> Dict[str, Any]:
    return {
        "threshold": DEFAULT_PREPROCESS_THRESHOLD,
        "hot_spot_size": 5,
        "hot_spot_ratio": 5.0,
        "noise_level": None,
        "mad_k": 3.0,
        "mad_max_iter": 10,
        "use_config": True,
        "roi_rect": None,
    }


def pshg_asc_dir(asc_path: str) -> str:
    return os.path.dirname(os.path.abspath(asc_path))


def pshg_output_dir(asc_path: str) -> str:
    """Output next to the .asc file: <asc_dir>/output/."""
    return os.path.join(pshg_asc_dir(asc_path), "output")


def pshg_results_csv_path(asc_path: str) -> str:
    return os.path.join(pshg_output_dir(asc_path), PSHG_RESULTS_CSV)


def _read_signal(asc_path: str, params: Optional[Dict[str, Any]] = None) -> Tuple[Any, np.ndarray]:
    """Load full 2D ASC image for pixel-wise processing and background subtraction."""
    rot = (params or {}).get("preset_rotation", "none")
    sig = np.asarray(load_asc_image_oriented(asc_path, rotation=rot), dtype=np.float64)
    if sig.ndim == 1:
        sig = sig.reshape(-1, 1)
    return None, sig


def pick_pshg_roi_from_asc(asc_path: str, *, rotation: str = "none") -> RectRC:
    from pshg_cv_tools import select_rect_roi

    _angle, sig = read_asc(asc_path)
    sig = apply_rotation(np.asarray(sig), rotation)
    return select_rect_roi(sig, CV_PSHG_ROI_WIN)


def pick_pshg_roi_from_folder(folder: str, *, rotation: str = "none") -> RectRC:
    asc_files = sorted(f for f in os.listdir(folder) if f.lower().endswith(".asc"))
    if not asc_files:
        raise FileNotFoundError(f"No .asc in {folder}")
    return pick_pshg_roi_from_asc(os.path.join(folder, asc_files[0]), rotation=rotation)


def _roi_config_search_roots(
    asc_path: str,
    cache: Optional["ScanCache"] = None,
) -> List[str]:
    if cache is not None:
        from .scope_utils import pshg_roi_config_search_roots

        return pshg_roi_config_search_roots(cache, asc_path)
    asc_dir = pshg_asc_dir(asc_path)
    roots: List[str] = [asc_dir]
    parent = os.path.dirname(asc_dir)
    if parent and os.path.normcase(parent) != os.path.normcase(asc_dir):
        roots.append(parent)
    return roots


def _load_roi_from_roots(
    roots: List[str],
) -> Tuple[Optional[RectRC], str, Optional[float], Optional[int], Optional[float]]:
    for folder in roots:
        roi_rect, roi_source, noise_level, hot_spot_size, threshold = _load_roi_and_config(folder)
        if roi_rect is not None:
            return roi_rect, roi_source or folder, noise_level, hot_spot_size, threshold
    return None, "(not found)", None, None, None


def _resolve_roi(
    asc_path: str,
    params: Dict[str, Any],
    reselect_roi: bool,
    cache: Optional["ScanCache"] = None,
) -> Tuple[Optional[RectRC], str]:
    if reselect_roi:
        rot = params.get("preset_rotation", "none")
        roi = pick_pshg_roi_from_asc(asc_path, rotation=rot)
        params["roi_rect"] = roi
        return roi, "(interactive)"

    manual = params.get("roi_rect")
    if manual is not None:
        return tuple(manual), "(manual)"

    if cache is not None:
        from .pshg_roi_cache import pshg_global_roi_store_dir, resolve_active_pshg_roi_rect

        primary = pshg_global_roi_store_dir(cache)
        stored = resolve_active_pshg_roi_rect(primary)
        if stored is not None:
            params["roi_rect"] = stored
            return stored, "(global ROI store)"

    if params.get("use_config", True):
        roots = _roi_config_search_roots(asc_path, cache)
        roi_rect, roi_source, *_ = _load_roi_from_roots(roots)
        if roi_rect is not None:
            params["roi_rect"] = roi_rect
            return roi_rect, roi_source
    return None, "(not found)"


def _build_results_row(
    metadata: Dict[str, Any],
    asc_path: str,
    value: float,
) -> Dict[str, str]:
    row = database_row_for_asc(asc_path, metadata)
    row["ASC_File"] = os.path.basename(asc_path)
    row.setdefault("Timestamp", extract_timestamp_stem(metadata.get("Timestamp", asc_stem(asc_path))))
    row["value"] = f"{value:.8g}"
    return row


def _upsert_results_csv(csv_path: str, row: Dict[str, str]) -> None:
    os.makedirs(os.path.dirname(csv_path) or ".", exist_ok=True)
    if os.path.isfile(csv_path):
        df = pd.read_csv(csv_path, dtype=str, keep_default_na=False)
    else:
        df = pd.DataFrame()

    key = extract_timestamp_stem(row.get("Timestamp") or row.get("ASC_File", ""))
    if not df.empty and key:
        for col in ("Timestamp", "ASC_File"):
            if col in df.columns:
                df = df[df[col].astype(str) != str(key)]
                break

    new_df = pd.DataFrame([row])
    if df.empty:
        out = new_df
    else:
        for col in new_df.columns:
            if col not in df.columns:
                df[col] = ""
        for col in df.columns:
            if col not in new_df.columns:
                new_df[col] = ""
        out = pd.concat([df, new_df], ignore_index=True)

    preferred = [
        "Timestamp",
        "ASC_File",
        "value",
        POL_DIFF_COL,
        "P",
        "A",
        "N",
        "Spot_Index",
        "Temperature",
        "Magnetism",
        "Probe_power",
        "Pump_power",
        "Probe_P_Polarizer",
        "Probe_P_Analyzer",
        "Pump_Pol",
    ]
    cols = [c for c in preferred if c in out.columns]
    cols.extend(c for c in out.columns if c not in cols)
    out[cols].to_csv(csv_path, index=False)


def process_pshg_single(
    asc_path: str,
    metadata: Optional[Dict[str, Any]] = None,
    *,
    params: Optional[Dict[str, Any]] = None,
    reselect_roi: bool = False,
    log_fn: LogFn = None,
    cache: Optional["ScanCache"] = None,
) -> Dict[str, Any]:
    """
    Process one PSHG .asc: one background ROI per folder, ROI-integrated value.
    Writes <asc_dir>/output/pshg_results.csv (database columns + value).
    """
    asc_path = os.path.abspath(asc_path)
    if not os.path.isfile(asc_path):
        raise FileNotFoundError(asc_path)

    p = default_params()
    if params:
        p.update(params)

    out_dir = pshg_output_dir(asc_path)
    os.makedirs(out_dir, exist_ok=True)

    roi_rect, roi_source = _resolve_roi(asc_path, p, reselect_roi, cache)
    if roi_rect is None:
        raise RuntimeError(
            "No background ROI — enable 'Reselect ROI' once per folder or add PSHGConfig."
        )

    if reselect_roi and cache is not None:
        from .pshg_roi_cache import register_pshg_roi, sync_unified_pshg_roi_cache

        primary = sync_unified_pshg_roi_cache(cache)
        if primary:
            meta = dict(metadata or {})
            ts = extract_timestamp_stem(meta.get("Timestamp") or asc_stem(asc_path))
            if ts:
                register_pshg_roi(
                    primary,
                    ts,
                    roi_rect,
                    source_folder=pshg_asc_dir(asc_path),
                )
                from .pshg_roi_cache import set_selected_pshg_roi

                set_selected_pshg_roi(primary, ts)

    cfg_noise = cfg_hot = cfg_thr = None
    if p.get("use_config", True):
        _, _, cfg_noise, cfg_hot, cfg_thr = _load_roi_from_roots(
            _roi_config_search_roots(asc_path, cache)
        )

    threshold = p.get("threshold")
    if threshold is None:
        threshold = cfg_thr if cfg_thr is not None else DEFAULT_PREPROCESS_THRESHOLD
    hot_spot_size = p.get("hot_spot_size")
    if hot_spot_size is None and p.get("use_config", True):
        hot_spot_size = cfg_hot
    noise_level = p.get("noise_level")
    if noise_level is None and p.get("use_config", True):
        noise_level = cfg_noise

    _angle, sig = _read_signal(asc_path, p)
    from .pshg_pump_background import average_asc_signals, subtract_asc_background

    bg_paths: List[str] = list(p.get("pump_background_asc_paths") or [])
    legacy_bg = p.get("pump_background_asc")
    if not bg_paths and legacy_bg and os.path.isfile(str(legacy_bg)):
        bg_paths = [str(legacy_bg)]
    if bg_paths:
        bg_signals = []
        for bg_path in bg_paths:
            _, bg_sig = _read_signal(str(bg_path), p)
            bg_signals.append(bg_sig)
        bg_avg = average_asc_signals(bg_signals)
        sig = subtract_asc_background(sig, bg_avg)
        if log_fn:
            if len(bg_paths) == 1:
                log_fn(
                    f"PSHG pixel-wise background subtracted: {os.path.basename(bg_paths[0])} "
                    f"({sig.shape[0]}x{sig.shape[1]})"
                )
            else:
                names = ", ".join(os.path.basename(x) for x in bg_paths[:3])
                if len(bg_paths) > 3:
                    names += f", … (+{len(bg_paths) - 3})"
                log_fn(
                    f"PSHG pixel-wise background: averaged {len(bg_paths)} file(s) "
                    f"({names}) ({sig.shape[0]}x{sig.shape[1]})"
                )
    elif log_fn and p.get("use_pump_background"):
        log_fn("PSHG pump background enabled but no matching background file resolved")
    computed = _compute_pshg_result(
        sig,
        roi_rect,
        noise_level,
        hot_spot_size=hot_spot_size,
        hot_spot_ratio=float(p.get("hot_spot_ratio", 5.0)),
        mad_k=float(p.get("mad_k", 3.0)),
        mad_max_iter=int(p.get("mad_max_iter", 10)),
        threshold=threshold,
    )
    if computed is None:
        raise RuntimeError("PSHG computation failed for this file.")
    result, bg_after_mad, bg_scaled = computed

    stem = asc_stem(asc_path)

    meta = dict(metadata or {})
    meta.setdefault("asc_filename", stem)
    row = _build_results_row(meta, asc_path, float(result))
    csv_path = pshg_results_csv_path(asc_path)
    _upsert_results_csv(csv_path, row)

    if log_fn:
        log_fn(
            f"PSHG {stem}: value={result:.6g}, bg_MAD={bg_after_mad:.6g}, "
            f"ROI={roi_source} -> {out_dir}"
        )

    return {
        "output_dir": out_dir,
        "asc_dir": pshg_asc_dir(asc_path),
        "paths": {
            "results_csv": csv_path,
        },
        "pngs": [],
        "value": float(result),
        "result": float(result),
        "bg_after_mad": bg_after_mad,
        "bg_scaled": bg_scaled,
        "roi_rect": roi_rect,
        "params": p,
    }


def process_pshg_folder(
    folder: str,
    *,
    params: Optional[Dict[str, Any]] = None,
    reselect_roi: bool = False,
    output_dir: Optional[str] = None,
    log_fn: LogFn = None,
) -> Dict[str, Any]:
    """Legacy batch PSHG (P##A## filenames) — writes to bs_output."""
    p = default_params()
    if params:
        p.update(params)

    roi_rect = p.get("roi_rect")
    if reselect_roi:
        rot = p.get("preset_rotation", "none")
        roi_rect = pick_pshg_roi_from_folder(folder, rotation=rot)
        p["roi_rect"] = roi_rect

    out = output_dir or os.path.join(folder, "bs_output")
    process_folder(
        folder,
        threshold=p.get("threshold"),
        hot_spot_size=p.get("hot_spot_size"),
        hot_spot_ratio=p.get("hot_spot_ratio", 5.0),
        noise_level=p.get("noise_level"),
        mad_k=p.get("mad_k", 3.0),
        mad_max_iter=p.get("mad_max_iter", 10),
        use_config=p.get("use_config", True),
        roi_rect=roi_rect,
        log_fn=log_fn or print,
        output_dir=out,
    )
    pngs: List[str] = []
    if os.path.isdir(out):
        pngs = sorted(
            os.path.join(out, f) for f in os.listdir(out) if f.lower().endswith(".png")
        )
    return {"output_dir": out, "pngs": pngs, "params": p}


resolve_pshg_method_folder = pshg_asc_dir
