"""Pedal-plot CSV discovery, generation, and polarization-sweep helpers."""

from __future__ import annotations

import csv
import os
from typing import Any, List, Optional, Sequence, Set, Tuple

import numpy as np

from .asc_io import load_asc_1d
from .asc_parser import (
    ATTR_PROBE_RA_ANA,
    ATTR_PROBE_RA_POL,
    RA_POL_FILE_RE,
    asc_stem,
    is_timestamp_stem,
)
from .models import AscRecord, MeasCategory

RectRC = Tuple[int, int, int, int]

PEDAL_SUFFIX = "_pedal_plot_data.csv"

POLARIZER_KEYS = (
    "Probe_RA_Polarizer",
    "Probe_P_Polarizer",
    "Pump_Polarizer",
    "Pump_Pol",
)

ANALYZER_KEYS = (
    "Probe_RA_Analyzer",
    "Probe_P_Analyzer",
    "Pump_Analyzer",
)

POL_RELATED_KEYS = frozenset(POLARIZER_KEYS + ANALYZER_KEYS)

NON_SWEEP_KEYS = frozenset(
    {
        "Timestamp",
        "asc_filename",
        "Spot_Index",
        "Acquisition_time",
        "Magnetism",
        "Result",
        "ASC_File",
        "N",
    }
)


def save_pedal_plot_csv(
    angles: Sequence[float],
    energy: Sequence[float],
    path: str,
) -> str:
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["angle_deg", "energy"])
        for a, e in zip(angles, energy):
            w.writerow([f"{float(a):.6f}", f"{float(e):.10e}"])
    return path


def save_pedal_from_energy_only(energy: np.ndarray, path: str) -> str:
    n = len(energy)
    angles = [i * 360.0 / n for i in range(n)]
    return save_pedal_plot_csv(angles, energy, path)


def pedal_name_bases(record: AscRecord) -> List[str]:
    """Filename stems used by legacy / new pedal CSV outputs."""
    stem = asc_stem(record.asc_path)
    bases: List[str] = []

    def add(name: str) -> None:
        name = (name or "").strip()
        if name and name not in bases:
            bases.append(name)

    add(stem)
    if is_timestamp_stem(stem):
        add(record.timestamp or stem)

    m = RA_POL_FILE_RE.match(stem)
    if m:
        add(m.group("pol").upper())

    pol = (record.metadata.get(ATTR_PROBE_RA_POL) or record.metadata.get("Probe_P_Polarizer") or "").strip()
    ana = (record.metadata.get(ATTR_PROBE_RA_ANA) or record.metadata.get("Probe_P_Analyzer") or "").strip()
    if pol and ana:
        add(f"{pol}{ana}")
    elif pol:
        add(pol)
    elif ana:
        add(ana)

    return bases


def _legacy_pol_base(record: AscRecord) -> Optional[str]:
    """PP / PS / SP / SS style base name for legacy pedal CSV."""
    stem = asc_stem(record.asc_path)
    m = RA_POL_FILE_RE.match(stem)
    if m:
        return m.group("pol").upper()
    pol = (record.metadata.get(ATTR_PROBE_RA_POL) or "").strip()
    ana = (record.metadata.get(ATTR_PROBE_RA_ANA) or "").strip()
    if pol and ana:
        return f"{pol}{ana}"
    return None


def _scan_roots_priority(record: AscRecord) -> List[str]:
    """Prefer the .asc directory; parent only when .asc lives in a subfolder."""
    asc_dir = os.path.dirname(os.path.abspath(record.asc_path))
    parent = os.path.dirname(asc_dir)
    roots = [asc_dir]
    if parent and os.path.normcase(parent) != os.path.normcase(asc_dir):
        roots.append(parent)
    return roots


def _score_pedal_candidate(path: str, base: str, root: str, record: AscRecord) -> int:
    asc_dir = os.path.dirname(os.path.abspath(record.asc_path))
    stem = asc_stem(record.asc_path)
    legacy = _legacy_pol_base(record)
    score = 0

    if os.path.normcase(root) == os.path.normcase(asc_dir):
        score += 2000
    else:
        score += 200

    if base == stem:
        score += 1500
    elif is_timestamp_stem(stem) and base == (record.timestamp or stem):
        score += 1400
    elif legacy and base == legacy:
        score += 800
    else:
        score += 100

    norm = path.replace("\\", "/").lower()
    if "/output/" in norm:
        score += 80
    elif "/bs_output/" in norm:
        score += 20

    # Exact stem in filename is better than partial / legacy-only names.
    score -= abs(len(base) - len(stem))
    return score


def find_pedal_csv(record: AscRecord) -> Optional[str]:
    """
    Locate pedal plot CSV for one record.

    Priority: asc_dir + exact stem > asc_dir + legacy pol (PP/PS/…) >
    parent folder fallbacks. Never pick a shorter unrelated legacy name
    over the per-file stem CSV (fixes ~90° PP/PS mix-ups on heatmaps).
    """
    bases = pedal_name_bases(record)
    candidates: List[Tuple[int, str]] = []

    for root in _scan_roots_priority(record):
        for sub in ("output", "bs_output"):
            directory = os.path.join(root, sub)
            if not os.path.isdir(directory):
                continue
            seen_bases: set = set()
            for base in bases:
                if base in seen_bases:
                    continue
                seen_bases.add(base)
                path = os.path.join(directory, f"{base}{PEDAL_SUFFIX}")
                if os.path.isfile(path):
                    score = _score_pedal_candidate(path, base, root, record)
                    candidates.append((score, os.path.abspath(path)))

    if not candidates:
        return None

    candidates.sort(key=lambda item: (-item[0], item[1]))
    return candidates[0][1]


def read_pedal_csv(path: str) -> Tuple[np.ndarray, np.ndarray]:
    import pandas as pd

    df = pd.read_csv(path)
    if "energy" not in df.columns:
        raise ValueError(f"No energy column in {path}")
    if "angle_deg" in df.columns:
        angles = pd.to_numeric(df["angle_deg"], errors="coerce").values
    else:
        n = len(df)
        angles = np.arange(n, dtype=float) * (360.0 / max(n, 1))
    energy = pd.to_numeric(df["energy"], errors="coerce").values
    mask = np.isfinite(angles) & np.isfinite(energy)
    angles, energy = angles[mask], energy[mask]
    order = np.argsort(angles)
    return angles[order], energy[order]


def is_uniform_degree_grid(angles: np.ndarray, n_expected: int = 360) -> bool:
    """True when angles are 0,1,…,N-1 (pedal CSV convention)."""
    if angles.size < 8:
        return False
    if angles.size != n_expected:
        return False
    diffs = np.diff(angles)
    return bool(np.allclose(diffs, 1.0, atol=0.05) and np.allclose(angles[0] % 360.0, 0.0, atol=0.1))


def sample_energy_at_angle(angles: np.ndarray, energy: np.ndarray, target: float) -> float:
    """Sample pedal energy at an angle; exact index for uniform 0..359 grids."""
    if angles.size == 0:
        return float("nan")
    if angles.size == 1:
        return float(energy[0])
    if is_uniform_degree_grid(angles, int(angles.size)):
        idx = int(round(float(target))) % int(angles.size)
        return float(energy[idx])
    target = float(target) % 360.0
    if target <= float(angles[0]):
        return float(energy[0])
    if target >= float(angles[-1]):
        return float(energy[-1])
    return float(np.interp(target, angles, energy))


def asc_has_angular_sweep(asc_path: str, min_rows: int = 16) -> bool:
    try:
        angles, sig = load_asc_1d(asc_path)
    except (OSError, ValueError):
        return False
    if angles.size < min_rows:
        return False
    if sig.ndim == 1:
        return True
    ang = angles.astype(float)
    if np.nanmax(ang) <= 360.0 and np.nanmin(ang) >= -5.0:
        return True
    return sig.shape[0] >= min_rows


def integrate_roi_pedal(
    asc_path: str,
    roi_rect: Optional[RectRC] = None,
) -> Tuple[np.ndarray, np.ndarray]:
    """Integrate signal inside ROI for each angle row → pedal (angle, energy)."""
    angles, signal = load_asc_1d(asc_path)
    if signal.ndim == 1:
        signal = signal.reshape(-1, 1)

    if roi_rect is None:
        energy = np.nansum(signal, axis=1)
        return angles.astype(float), energy.astype(float)

    r0, c0, r1, c1 = (int(v) for v in roi_rect)
    r0, r1 = sorted((r0, r1))
    c0, c1 = sorted((c0, c1))
    h, w = signal.shape
    r0 = max(0, min(r0, h - 1))
    r1 = max(0, min(r1, h - 1))
    c0 = max(0, min(c0, w - 1))
    c1 = max(0, min(c1, w - 1))
    patch = signal[r0 : r1 + 1, c0 : c1 + 1]
    energy = np.nansum(patch, axis=1)
    return angles.astype(float), energy.astype(float)


def write_pedal_for_record(
    record: AscRecord,
    angles: Sequence[float],
    energy: Sequence[float],
    *,
    extra_bases: Optional[Sequence[str]] = None,
) -> str:
    """Write pedal CSV under asc output/ using stem and legacy pol bases."""
    asc_dir = os.path.dirname(os.path.abspath(record.asc_path))
    out_dir = os.path.join(asc_dir, "output")
    os.makedirs(out_dir, exist_ok=True)

    bases = pedal_name_bases(record)
    if extra_bases:
        for b in extra_bases:
            if b and b not in bases:
                bases.append(b)

    primary = os.path.join(out_dir, f"{bases[0]}{PEDAL_SUFFIX}")
    save_pedal_plot_csv(angles, energy, primary)

    pol = (record.metadata.get(ATTR_PROBE_RA_POL) or "").strip()
    ana = (record.metadata.get(ATTR_PROBE_RA_ANA) or "").strip()
    if pol and ana:
        legacy = os.path.join(out_dir, f"{pol}{ana}{PEDAL_SUFFIX}")
        if legacy != primary:
            save_pedal_plot_csv(angles, energy, legacy)

    return primary


def _numeric_metadata_keys(record: AscRecord) -> Set[str]:
    keys: Set[str] = set()
    for k, v in record.metadata.items():
        if k in NON_SWEEP_KEYS or k in POL_RELATED_KEYS:
            continue
        if v is None or str(v).strip() == "":
            continue
        try:
            float(v)
            keys.add(k)
        except (TypeError, ValueError):
            pass
    return keys


def varying_metadata_keys(records: Sequence[AscRecord]) -> Set[str]:
    varying: Set[str] = set()
    for key in set().union(*(r.metadata.keys() for r in records)):
        if key in NON_SWEEP_KEYS:
            continue
        vals = {str(r.metadata.get(key, "")).strip() for r in records}
        vals.discard("")
        if len(vals) > 1:
            varying.add(key)
    return varying


def is_polarization_only_sweep(records: Sequence[AscRecord]) -> bool:
    """True when varying columns are only polarizer/analyzer related."""
    if not records:
        return False
    varying = varying_metadata_keys(records)
    if not varying:
        return any(RA_POL_FILE_RE.match(asc_stem(r.asc_path)) for r in records)
    if varying - POL_RELATED_KEYS:
        return False
    return bool(varying & POL_RELATED_KEYS)


def preferred_polarization_key(records: Sequence[AscRecord]) -> Optional[str]:
    """Polarizer field wins when both polarizer and analyzer are present."""
    for key in POLARIZER_KEYS:
        if any(str(r.metadata.get(key, "")).strip() for r in records):
            return key
    for key in ANALYZER_KEYS:
        if any(str(r.metadata.get(key, "")).strip() for r in records):
            return key
    return None


def uses_pedal_plot(record: AscRecord, category: Optional[MeasCategory] = None) -> bool:
    cat = category or record.category
    if cat in (MeasCategory.RASHG, MeasCategory.PSHG):
        return True
    if find_pedal_csv(record):
        return True
    if RA_POL_FILE_RE.match(asc_stem(record.asc_path)):
        return True
    if any(record.metadata.get(k) for k in POL_RELATED_KEYS):
        return True
    if cat == MeasCategory.SHG_IMAGING and asc_has_angular_sweep(record.asc_path):
        return True
    return False


def pshg_pedal_csv_candidates(record: AscRecord) -> List[str]:
    """PSHG: per-file pedal CSV or legacy group CSV."""
    paths: List[str] = []
    found = find_pedal_csv(record)
    if found:
        paths.append(found)

    stem = asc_stem(record.asc_path)
    try:
        from pshg_processing import parse_name

        parsed = parse_name(stem)
    except ImportError:
        parsed = None

    if parsed:
        _p, _a, n_val, _rep = parsed
        asc_dir = os.path.dirname(record.asc_path)
        for sub in ("bs_output", "output"):
            d = os.path.join(asc_dir, sub)
            if not os.path.isdir(d):
                d = os.path.join(os.path.dirname(asc_dir), sub)
            legacy = os.path.join(d, f"PSHG_{n_val}.csv")
            if os.path.isfile(legacy):
                paths.append(legacy)
    return paths
