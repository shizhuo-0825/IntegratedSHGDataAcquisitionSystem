"""Pump-labeled sessions (date+material) and analyzer-matched background subtraction."""

from __future__ import annotations

import os
from typing import Any, Dict, List, Optional, Sequence

import numpy as np

from .asc_parser import extract_timestamp_stem, timestamp_sort_key
from .category_utils import effective_category
from .models import AscRecord, MethodFolderEntry, ScanCache, MeasCategory, SessionEntry
from .number_utils import round_to_decimals
from .scope_utils import primary_session, session_for_record

PUMP_LABEL = "pump"
ANALYZER_MATCH_TOL = 2

PROBE_P_ANALYZER_KEYS = (
    "probe_P_analyzer",
    "Probe_P_Analyzer",
    "Probe_P_ana",
    "Probe_P_ANA",
)


def _is_pump_label(value: Optional[str]) -> bool:
    return str(value or "").strip().lower() == PUMP_LABEL


def is_pump_labeled_session(session: SessionEntry) -> bool:
    return _is_pump_label(session.label)


def session_match_key(session: SessionEntry) -> tuple:
    """Identity for session-to-session pump matching (date + material)."""
    date = str(session.date_str or "").strip()
    material = str(session.material or "").strip()
    if date and material:
        return ("dm", date, material)
    base = os.path.basename(str(session.folder_path or "").rstrip(os.sep))
    return ("folder", base)


def session_display_name(session: SessionEntry) -> str:
    date = str(session.date_str or "").strip()
    material = str(session.material or "").strip()
    if date and material:
        return f"{date}_{material}"
    return os.path.basename(str(session.folder_path or "").rstrip(os.sep)) or session.id


def is_pump_background_record(cache: ScanCache, rec: AscRecord) -> bool:
    """Pump pool membership: only records under a session whose Label is pump."""
    session = session_for_record(cache, rec)
    if session is None:
        return False
    return is_pump_labeled_session(primary_session(cache, session))


def list_pump_pshg_records(cache: ScanCache) -> List[AscRecord]:
    """All PSHG .asc files under pump-labeled sessions."""
    out: List[AscRecord] = []
    for rec in cache.asc_records:
        if effective_category(rec) != MeasCategory.PSHG:
            continue
        if not rec.asc_path.lower().endswith(".asc"):
            continue
        if not os.path.isfile(rec.asc_path):
            continue
        if is_pump_background_record(cache, rec):
            out.append(rec)
    out.sort(
        key=lambda r: timestamp_sort_key(r.timestamp or r.metadata.get("Timestamp", "")),
        reverse=True,
    )
    return out


def pump_labeled_sessions_for_signal(
    cache: ScanCache,
    signal_rec: AscRecord,
) -> List[SessionEntry]:
    """Pump-labeled sessions sharing the same date+material as the signal session."""
    sig_session = session_for_record(cache, signal_rec)
    if sig_session is None:
        return []
    sig_key = session_match_key(primary_session(cache, sig_session))
    out: List[SessionEntry] = []
    seen: set = set()
    for session in cache.sessions:
        primary = primary_session(cache, session)
        if not is_pump_labeled_session(primary):
            continue
        if session_match_key(primary) != sig_key:
            continue
        if primary.id in seen:
            continue
        seen.add(primary.id)
        out.append(primary)
    return out


def pump_records_for_signal_session(
    cache: ScanCache,
    signal_rec: AscRecord,
) -> List[AscRecord]:
    """Pump PSHG records from pump-labeled sessions matching signal date+material."""
    pump_sessions = pump_labeled_sessions_for_signal(cache, signal_rec)
    if not pump_sessions:
        return []
    roots = {os.path.normpath(s.folder_path) for s in pump_sessions}
    out: List[AscRecord] = []
    for rec in cache.asc_records:
        if effective_category(rec) != MeasCategory.PSHG:
            continue
        if not rec.asc_path.lower().endswith(".asc"):
            continue
        if not os.path.isfile(rec.asc_path):
            continue
        asc = os.path.normpath(rec.asc_path)
        for root in roots:
            if asc == root or asc.startswith(root + os.sep):
                out.append(rec)
                break
    out.sort(
        key=lambda r: timestamp_sort_key(r.timestamp or r.metadata.get("Timestamp", "")),
        reverse=True,
    )
    return out


def _parse_analyzer_from_stem(stem: str) -> Optional[int]:
    if not stem:
        return None
    ts = extract_timestamp_stem(stem) or stem
    try:
        from pshg_processing import parse_name

        parsed = parse_name(ts)
        if parsed:
            return int(parsed[1])
    except ImportError:
        pass
    return None


def _probe_p_analyzer_value(
    metadata: Dict[str, Any],
    decimal_overrides: Optional[Dict[str, int]] = None,
    *,
    asc_path: Optional[str] = None,
) -> Optional[float]:
    """PSHG pump matching: probe_P_analyzer only (not RA / Pump analyzer columns)."""
    decimal_overrides = decimal_overrides or {}
    for key in PROBE_P_ANALYZER_KEYS:
        val = metadata.get(key)
        if val in (None, ""):
            continue
        dec = decimal_overrides.get(key)
        for alias in PROBE_P_ANALYZER_KEYS:
            if alias in decimal_overrides:
                dec = decimal_overrides[alias]
                break
        rounded = round_to_decimals(val, dec)
        if rounded is not None:
            return rounded

    stem = str(metadata.get("asc_filename") or metadata.get("Timestamp") or "").strip()
    if not stem and asc_path:
        stem = os.path.splitext(os.path.basename(asc_path))[0]
    parsed = _parse_analyzer_from_stem(stem)
    if parsed is not None:
        return float(parsed)
    return None


def _rounded_probe_p_analyzer_int(
    metadata: Dict[str, Any],
    decimal_overrides: Optional[Dict[str, int]] = None,
    *,
    asc_path: Optional[str] = None,
) -> Optional[int]:
    val = _probe_p_analyzer_value(metadata, decimal_overrides, asc_path=asc_path)
    if val is None:
        return None
    return int(round(val))


def _analyzer_periodic_diff_deg(a: int, b: int) -> int:
    """Smallest separation on a 360° circle."""
    d = abs(int(a) - int(b)) % 360
    return min(d, 360 - d)


def _analyzers_within_tol(signal_ana: int, bg_ana: int, tol: int) -> bool:
    """Match signal probe_P_analyzer to background probe_P_analyzer (±360° equivalent)."""
    if _analyzer_periodic_diff_deg(signal_ana, bg_ana) <= tol:
        return True
    if abs(signal_ana - (bg_ana + 360)) <= tol:
        return True
    if abs(signal_ana - (bg_ana - 360)) <= tol:
        return True
    return False


def analyzers_match(
    meta_a: Dict[str, Any],
    meta_b: Dict[str, Any],
    *,
    decimal_overrides_a: Optional[Dict[str, int]] = None,
    decimal_overrides_b: Optional[Dict[str, int]] = None,
    asc_path_a: Optional[str] = None,
    asc_path_b: Optional[str] = None,
    tol: int = ANALYZER_MATCH_TOL,
) -> bool:
    signal_ana = _rounded_probe_p_analyzer_int(
        meta_a, decimal_overrides_a, asc_path=asc_path_a
    )
    bg_ana = _rounded_probe_p_analyzer_int(
        meta_b, decimal_overrides_b, asc_path=asc_path_b
    )
    if signal_ana is None or bg_ana is None:
        return False
    return _analyzers_within_tol(signal_ana, bg_ana, tol)


def records_analyzers_match(
    signal_rec: AscRecord,
    bg_rec: AscRecord,
    *,
    tol: int = ANALYZER_MATCH_TOL,
) -> bool:
    return analyzers_match(
        signal_rec.metadata,
        bg_rec.metadata,
        decimal_overrides_a=signal_rec.decimal_overrides,
        decimal_overrides_b=bg_rec.decimal_overrides,
        asc_path_a=signal_rec.asc_path,
        asc_path_b=bg_rec.asc_path,
        tol=tol,
    )


def pump_records_in_cross_session_scope(
    cache: ScanCache,
    *,
    record: Optional[AscRecord] = None,
    records: Optional[Sequence[AscRecord]] = None,
    asc_path: Optional[str] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[AscRecord]:
    if record is not None:
        return pump_records_for_signal_session(cache, record)
    if records:
        return pump_records_for_signal_session(cache, records[0])
    if asc_path:
        return pump_records_for_signal_session(
            cache, AscRecord(asc_path=asc_path, metadata={})
        )
    return list_pump_pshg_records(cache)


def pump_records_for_asc(
    cache: ScanCache,
    asc_path: str,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[AscRecord]:
    return pump_records_for_signal_session(
        cache, AscRecord(asc_path=asc_path, metadata={})
    )


def pump_records_for_record(
    cache: ScanCache,
    record: AscRecord,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[AscRecord]:
    return pump_records_for_signal_session(cache, record)


def pump_records_for_view_records(
    cache: ScanCache,
    records: Sequence[AscRecord],
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[AscRecord]:
    if not records:
        return []
    return pump_records_for_signal_session(cache, records[0])


def probe_analyzer_int(
    metadata: Dict[str, Any],
    decimal_overrides: Optional[Dict[str, int]] = None,
    *,
    asc_path: Optional[str] = None,
) -> Optional[int]:
    return _rounded_probe_p_analyzer_int(metadata, decimal_overrides, asc_path=asc_path)


def pump_records_for_signal(
    cache: ScanCache,
    signal_rec: AscRecord,
) -> List[AscRecord]:
    """Pump records in matching session whose analyzer matches signal (±2°, ±360°)."""
    pool = pump_records_for_signal_session(cache, signal_rec)
    return matching_pump_background_records(signal_rec, pool)


def matching_pump_background_records(
    signal_rec: AscRecord,
    pump_records: Sequence[AscRecord],
    *,
    tol: int = ANALYZER_MATCH_TOL,
) -> List[AscRecord]:
    return [rec for rec in pump_records if records_analyzers_match(signal_rec, rec, tol=tol)]


def resolve_pump_background_asc_paths(
    signal_rec: AscRecord,
    pump_records: Sequence[AscRecord],
    *,
    tol: int = ANALYZER_MATCH_TOL,
) -> List[str]:
    """All matching pump backgrounds to average (same probe_P_analyzer within tolerance)."""
    paths: List[str] = []
    for rec in matching_pump_background_records(signal_rec, pump_records, tol=tol):
        path = str(rec.asc_path)
        if os.path.isfile(path):
            paths.append(path)
    return paths


def pump_background_match_log(
    signal_rec: AscRecord,
    pump_records: Sequence[AscRecord],
    *,
    asc_paths: Optional[Sequence[str]] = None,
    pump_sessions: Optional[Sequence[SessionEntry]] = None,
    tol: int = ANALYZER_MATCH_TOL,
) -> str:
    """Log analyzer-matched pump backgrounds; multiple files at same angle are averaged."""
    matched = matching_pump_background_records(signal_rec, pump_records, tol=tol)
    sig_ana = probe_analyzer_int(
        signal_rec.metadata,
        signal_rec.decimal_overrides,
        asc_path=signal_rec.asc_path,
    )
    by_angle: Dict[int, List[str]] = {}
    for rec in matched:
        ana = probe_analyzer_int(rec.metadata, rec.decimal_overrides, asc_path=rec.asc_path)
        ts = extract_timestamp_stem(rec.timestamp or rec.metadata.get("Timestamp", ""))
        if not ts:
            ts = os.path.splitext(os.path.basename(rec.asc_path))[0]
        key = ana if ana is not None else -1
        by_angle.setdefault(key, []).append(ts)

    angle_parts: List[str] = []
    for ana in sorted(k for k in by_angle if k >= 0):
        angle_parts.append(f"{ana}°×{len(by_angle[ana])}")
    angle_summary = ", ".join(angle_parts) if angle_parts else "none"

    session_txt = ""
    if pump_sessions:
        names = [session_display_name(s) for s in pump_sessions]
        session_txt = f" session=[{', '.join(names)}],"

    msg = (
        f"Pump BG match:{session_txt} signal probe_P_analyzer={sig_ana}, "
        f"{len(matched)} background file(s) at [{angle_summary}]"
    )
    use_paths = list(asc_paths) if asc_paths is not None else resolve_pump_background_asc_paths(
        signal_rec, pump_records, tol=tol
    )
    if use_paths:
        if len(use_paths) == 1:
            msg += f" → using 1 file ({os.path.basename(use_paths[0])})"
        else:
            names = ", ".join(os.path.basename(p) for p in use_paths[:4])
            if len(use_paths) > 4:
                names += f", … (+{len(use_paths) - 4})"
            msg += f" → averaging {len(use_paths)} file(s): {names}"
    elif matched:
        msg += " → no background subtracted (files missing)"
    else:
        msg += " → no background subtracted (no analyzer match)"
    return msg


def configure_pump_background_params(
    cache: ScanCache,
    signal_rec: AscRecord,
    params: Dict[str, Any],
    *,
    use: bool,
) -> str:
    """Inject pump background paths into params; return log line (may be empty)."""
    params.pop("use_pump_background", None)
    params.pop("pump_background_asc", None)
    params.pop("pump_background_asc_paths", None)
    params.pop("pump_background_timestamp", None)
    if not use:
        return ""
    pool = pump_records_for_signal_session(cache, signal_rec)
    sessions = pump_labeled_sessions_for_signal(cache, signal_rec)
    paths = resolve_pump_background_asc_paths(signal_rec, pool)
    if paths:
        params["use_pump_background"] = True
        params["pump_background_asc_paths"] = paths
    return pump_background_match_log(
        signal_rec, pool, asc_paths=paths, pump_sessions=sessions
    )


def subtract_asc_background(signal: np.ndarray, background: np.ndarray) -> np.ndarray:
    """Subtract background image pixel-by-pixel (same shape required)."""
    sig = np.asarray(signal, dtype=np.float64)
    bg = np.asarray(background, dtype=np.float64)
    if sig.ndim == 1:
        sig = sig.reshape(-1, 1)
    if bg.ndim == 1:
        bg = bg.reshape(-1, 1)
    if sig.shape != bg.shape:
        raise ValueError(f"ASC shape mismatch: signal {sig.shape} vs background {bg.shape}")
    return np.subtract(sig, bg)


def average_asc_signals(signals: Sequence[np.ndarray]) -> np.ndarray:
    """Pixel-wise mean of same-shaped ASC images."""
    if not signals:
        raise ValueError("No signals to average")
    arrays = [np.asarray(s, dtype=np.float64) for s in signals]
    if len(arrays) == 1:
        return arrays[0]
    shape = arrays[0].shape
    for arr in arrays[1:]:
        if arr.shape != shape:
            raise ValueError(
                f"ASC shape mismatch for averaging: {shape} vs {arr.shape}"
            )
    return np.mean(np.stack(arrays, axis=0), axis=0)
