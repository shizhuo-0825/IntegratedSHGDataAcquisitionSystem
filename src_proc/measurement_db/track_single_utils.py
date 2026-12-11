"""Track a single swept variable across time-ordered PSHG records."""

from __future__ import annotations

import os
import re
from typing import Any, Dict, List, Optional, Sequence, Tuple

from .asc_parser import extract_timestamp_stem, timestamp_sort_key
from .method_utils import effective_pump_mode, effective_time_resolve
from .models import AscRecord, MethodFolderEntry, PumpMode
from .number_utils import round_to_decimals
from .pshg_pipeline import POL_DIFF_COL, pshg_output_dir, polarization_difference_deg

PROBE_P_POL_KEYS = (
    "probe_P_polarizer",
    "Probe_P_Polarizer",
    "Probe_P_pol",
)

_FILENAME_SAFE_RE = re.compile(r"[^\w.\-]+", re.ASCII)


def _norm_key(name: str) -> str:
    return str(name).strip().lower().replace(" ", "_")


def _find_column(keys: Sequence[str], candidates: Sequence[str]) -> Optional[str]:
    norm_map = {_norm_key(k): k for k in keys}
    for cand in candidates:
        hit = norm_map.get(_norm_key(cand))
        if hit:
            return hit
    return None


def pick_track_variable(
    method: Optional[MethodFolderEntry],
    records: Sequence[AscRecord],
    extra_keys: Optional[Sequence[str]] = None,
) -> Optional[str]:
    keys: List[str] = list(extra_keys or [])
    for rec in records:
        keys.extend(rec.metadata.keys())
    keys = list(dict.fromkeys(keys))

    if method and effective_time_resolve(method):
        return _find_column(keys, ("Time_delay", "Time_delay(ps)", "time_delay"))

    pump = effective_pump_mode(method) if method else PumpMode.UNDEFINED
    if pump == PumpMode.POW_DEP:
        return _find_column(keys, ("Pump_power", "Pump_Power", "pump_power"))
    if pump == PumpMode.POL_DEP:
        return _find_column(keys, ("Pump_Pol", "Pump_Polarizer", "pump_pol"))

    return _find_column(
        keys,
        (
            "probe_P_polarizer",
            "Probe_P_Polarizer",
            "Probe_P_pol",
            "Probe_RA_Polarizer",
        ),
    )


def _rounded_int(val: Any, decimals: Optional[int]) -> Optional[int]:
    rounded = round_to_decimals(val, decimals)
    if rounded is None:
        return None
    return int(rounded + 0.5)


def _record_var_value(rec: AscRecord, col: str) -> Any:
    if col == "value":
        return rec.metadata.get("value", "")
    if col == POL_DIFF_COL or _norm_key(col) == "polarization_difference":
        return polarization_difference_deg(rec.metadata, rec.decimal_overrides)
    return rec.metadata.get(col, "")


def _pol_diff_key(rec: AscRecord) -> Optional[int]:
    return polarization_difference_deg(rec.metadata, rec.decimal_overrides)


def _step_matches(expected: int, diff: int, tol: float = 0.10) -> bool:
    if diff == 0:
        return False
    if expected <= 0:
        return diff > 0
    return abs(diff - expected) / expected <= tol


def track_record_groups(
    records: Sequence[AscRecord],
    var_col: str,
    *,
    distinguish_pol_diff: bool = False,
) -> List[List[AscRecord]]:
    ordered = sorted(
        records,
        key=lambda r: timestamp_sort_key(r.timestamp or r.metadata.get("Timestamp", "")),
        reverse=True,
    )
    if not ordered:
        return []

    states: List[Dict[str, Any]] = []
    for rec in ordered:
        dec = rec.decimal_overrides.get(var_col)
        states.append(
            {
                "rec": rec,
                "var_int": _rounded_int(_record_var_value(rec, var_col), dec),
                "pol": _pol_diff_key(rec) if distinguish_pol_diff else None,
            }
        )

    groups: List[List[AscRecord]] = []
    current: List[AscRecord] = [states[0]["rec"]]
    step: Optional[int] = None
    pol_ref = states[0]["pol"] if distinguish_pol_diff else None
    prev_var_int = states[0]["var_int"]

    for state in states[1:]:
        rec = state["rec"]
        if distinguish_pol_diff:
            pd = state["pol"]
            if pd != pol_ref:
                groups.append(current)
                current = [rec]
                step = None
                pol_ref = pd
                prev_var_int = state["var_int"]
                continue

        v_curr = state["var_int"]
        v_prev = prev_var_int
        if v_curr is None or v_prev is None:
            groups.append(current)
            current = [rec]
            step = None
            prev_var_int = v_curr
            continue

        diff = abs(v_curr - v_prev)
        if diff == 0:
            groups.append(current)
            current = [rec]
            step = None
            prev_var_int = v_curr
            continue

        if step is None:
            step = diff
            current.append(rec)
            prev_var_int = v_curr
        elif _step_matches(step, diff):
            current.append(rec)
            prev_var_int = v_curr
        else:
            groups.append(current)
            current = [rec]
            step = None
            prev_var_int = v_curr

    groups.append(current)
    return groups


def build_track_plot_series(
    groups: Sequence[Sequence[AscRecord]],
    var_col: str,
    *,
    distinguish_by: Optional[str] = None,
) -> List[Tuple[Any, Any, str]]:
    series: List[Tuple[Any, Any, str]] = []
    for idx, group in enumerate(groups, start=1):
        xs: List[float] = []
        ys: List[float] = []
        for rec in sorted(
            group,
            key=lambda r: timestamp_sort_key(r.timestamp or r.metadata.get("Timestamp", "")),
        ):
            x_raw = _record_var_value(rec, var_col)
            y_raw = rec.metadata.get("value", "")
            if y_raw in (None, ""):
                continue
            try:
                xs.append(float(x_raw))
                ys.append(float(y_raw))
            except (TypeError, ValueError):
                continue
        if xs and ys:
            parts = [f"Track {idx}"]
            if distinguish_by and group:
                dist_val = _record_var_value(group[0], distinguish_by)
                if dist_val is not None and dist_val != "":
                    parts.append(f"{distinguish_by}={dist_val}")
            ts = extract_timestamp_stem(group[0].timestamp or "") if group else ""
            if ts:
                parts.append(ts)
            series.append((xs, ys, " — ".join(parts)))
    return series


def distinguish_polarization_for_var(var_col: Optional[str]) -> bool:
    if not var_col:
        return False
    return _norm_key(var_col) in {
        "probe_p_polarizer",
        "probe_p_pol",
        "probe_ra_polarizer",
    }


def polarization_track_kind(rec: AscRecord) -> str:
    """cross_polarization if |pol-analyzer| > 45 deg, else co_polarization."""
    pd = polarization_difference_deg(rec.metadata, rec.decimal_overrides)
    if pd is not None and pd > 45:
        return "cross_polarization"
    return "co_polarization"


def probe_p_polarizer_label(rec: AscRecord) -> str:
    for key in PROBE_P_POL_KEYS:
        raw = rec.metadata.get(key)
        if raw in (None, ""):
            continue
        dec = rec.decimal_overrides.get(key)
        rounded = round_to_decimals(raw, dec)
        if rounded is not None:
            return str(int(rounded + 0.5))
        text = str(raw).strip()
        if text:
            return text
    return "unknown"


def _safe_filename_part(text: str) -> str:
    return _FILENAME_SAFE_RE.sub("_", str(text).strip()).strip("_") or "unknown"


def track_plot_png_basename(group: Sequence[AscRecord], *, track_idx: int = 1) -> str:
    """PNG basename from first record: pol kind + probe_P_polarizer + track index."""
    if not group:
        return f"track_plot_track{track_idx}.png"
    first = group[0]
    pol_kind = polarization_track_kind(first)
    probe_p = _safe_filename_part(probe_p_polarizer_label(first))
    return f"{pol_kind}_probeP{probe_p}_track{track_idx}.png"


def track_plot_save_path(group: Sequence[AscRecord], *, track_idx: int = 1) -> str:
    if not group:
        raise ValueError("empty track group")
    out_dir = pshg_output_dir(group[0].asc_path)
    os.makedirs(out_dir, exist_ok=True)
    return os.path.join(out_dir, track_plot_png_basename(group, track_idx=track_idx))
