"""Unified .asc parsing: method and attributes from full path (new-format schema)."""

from __future__ import annotations

import os
import re
from typing import Dict, List, Optional, Tuple

from .models import MEAS_TYPE_TOKENS, PUMP_TOKEN_MAP, RA_POL_FOLDERS, MeasCategory, MethodInfo, PumpMode

# --- New-format attribute names (database.csv / GetSaveInfo) ---
ATTR_TIMESTAMP = "Timestamp"
ATTR_SPOT_INDEX = "Spot_Index"
ATTR_TEMPERATURE = "Temperature"
ATTR_PROBE_POWER = "Probe_power"
ATTR_PROBE_RA_POL = "Probe_RA_Polarizer"
ATTR_PROBE_RA_ANA = "Probe_RA_Analyzer"
ATTR_ACQUISITION = "Acquisition_time"

SESSION_RE = re.compile(r"^(\d{8})_(.+)$")
TIMESTAMP_STEM_RE = re.compile(r"^\d{8}_\d{6}$", re.IGNORECASE)
TIMESTAMP_PREFIX_RE = re.compile(r"^(\d{8}_\d{6})(?:_|\.|$)", re.IGNORECASE)
TIMESTAMP_ASC_RE = re.compile(r"^\d{8}_\d{6}(?:_[^.]*)?\.asc$", re.IGNORECASE)

# spot_1_60s, spot_2.2_60s, spot_A_12.5s
SPOT_FOLDER_RE = re.compile(
    r"^spot[_-](?P<spot>[A-Za-z0-9.]+)[_-](?P<exposure>\d+(?:\.\d+)?)s$",
    re.IGNORECASE,
)

PROBE_POWER_RE = re.compile(r"(?P<val>[\d.]+)\s*mW", re.IGNORECASE)
# 100p5K -> 100.5 K (p is decimal point in folder names)
TEMPERATURE_P_DECIMAL_RE = re.compile(
    r"(?P<int>\d+)p(?P<frac>\d+)\s*K",
    re.IGNORECASE,
)
TEMPERATURE_STANDARD_RE = re.compile(r"(?P<val>[\d.]+)\s*K", re.IGNORECASE)

# PP, PP_1, PP1, PS_extra — RA polarization filenames (suffix → label/note)
RA_POL_FILE_RE = re.compile(
    r"^(?P<pol>PP|PS|SP|SS)(?:_(?P<suffix>[^.]+)|(?P<trail>\d+))?$",
    re.IGNORECASE,
)
PSHG_STEM_RE = re.compile(
    rf"^(?:\d{{8}}_\d{{6}}_)?P(\d{{1,3}})A(\d{{1,3}})",
    re.IGNORECASE,
)


def extract_timestamp_stem(text: str) -> str:
    """Return YYYYMMDD_HHMMSS prefix; ignore extra underscore-separated suffixes."""
    text = str(text or "").strip()
    if not text:
        return ""
    if TIMESTAMP_STEM_RE.match(text):
        return text
    m = TIMESTAMP_PREFIX_RE.match(text)
    return m.group(1) if m else ""


def is_timestamp_stem(stem: str) -> bool:
    return bool(extract_timestamp_stem(stem))


def is_timestamp_asc(name: str) -> bool:
    return bool(TIMESTAMP_ASC_RE.match(name) or extract_timestamp_stem(os.path.splitext(name)[0]))


def asc_stem(asc_path: str) -> str:
    return os.path.splitext(os.path.basename(asc_path))[0]


def record_timestamp(asc_path: str) -> str:
    return extract_timestamp_stem(asc_stem(asc_path))


def timestamp_sort_key(ts: str) -> tuple:
    norm = extract_timestamp_stem(ts)
    if norm:
        return (0, norm.replace("_", ""), norm)
    return (1, "", str(ts).lower())


def parse_session_folder(name: str) -> Optional[Tuple[str, str]]:
    m = SESSION_RE.match(name)
    if not m:
        return None
    return m.group(1), m.group(2)


def is_spot_folder_name(name: str) -> bool:
    return bool(SPOT_FOLDER_RE.match(name))


def is_method_folder_name(name: str) -> bool:
    if is_spot_folder_name(name):
        return False
    tokens = [t for t in name.split("_") if t]
    if not tokens:
        return False
    first = tokens[0].rstrip("_")
    for key in MEAS_TYPE_TOKENS:
        if first.upper() == key.upper():
            return True
    return False


def _parse_pump_mode(tokens: List[str]) -> PumpMode:
    for tok in tokens:
        if tok in PUMP_TOKEN_MAP:
            return PUMP_TOKEN_MAP[tok]
    return PumpMode.UNDEFINED


def parse_method_folder(name: str) -> Optional[MethodInfo]:
    if not is_method_folder_name(name):
        return None
    tokens = [t for t in name.split("_") if t]
    if not tokens:
        return None
    first = tokens[0].rstrip("_")
    category = MeasCategory.UNKNOWN
    for key, cat in MEAS_TYPE_TOKENS.items():
        if first.upper() == key.upper():
            category = cat
            break
    return MethodInfo(
        raw_name=name,
        tokens=tokens,
        category=category,
        pump_mode=_parse_pump_mode(tokens),
        time_resolve=any(t == "Tr" for t in tokens),
        temp_dep=any(t == "TempDep" for t in tokens),
        mag_dep=any(t == "MagDep" for t in tokens),
    )


def is_legacy_condition_folder(name: str) -> bool:
    """Folder name contains probe power (mW) and temperature (K or XpYK)."""
    return bool(PROBE_POWER_RE.search(name) and parse_temperature_k(name) is not None)


def parse_temperature_k(text: str) -> Optional[str]:
    """
    Parse temperature from a path segment.
    Supports 100K, 4.2K, and legacy 100p5K (p = decimal point).
    """
    m = TEMPERATURE_P_DECIMAL_RE.search(text)
    if m:
        return f"{m.group('int')}.{m.group('frac')}"
    # Standard K values — skip fractional tails of XpYK (e.g. 88p5K must not → 5K).
    for m2 in TEMPERATURE_STANDARD_RE.finditer(text):
        start = m2.start()
        prefix = text[:start]
        if re.search(r"\d+p$", prefix, re.IGNORECASE):
            continue
        return m2.group("val")
    return None


def segment_has_temperature(segment: str) -> bool:
    return parse_temperature_k(segment) is not None


def _set_if_empty(meta: Dict[str, str], key: str, value: Optional[str]) -> None:
    if value is None:
        return
    s = str(value).strip()
    if s and key not in meta:
        meta[key] = s


def _parse_path_segments(asc_path: str, meta: Dict[str, str]) -> None:
    """Fill attributes from folder names along the full path."""
    parts = os.path.normpath(asc_path).split(os.sep)
    for part in parts:
        sm = SPOT_FOLDER_RE.match(part)
        if sm:
            _set_if_empty(meta, ATTR_SPOT_INDEX, sm.group("spot"))
            _set_if_empty(meta, ATTR_ACQUISITION, sm.group("exposure"))
            continue

        pm = PROBE_POWER_RE.search(part)
        if pm:
            _set_if_empty(meta, ATTR_PROBE_POWER, pm.group("val"))

        temp = parse_temperature_k(part)
        if temp is not None:
            _set_if_empty(meta, ATTR_TEMPERATURE, temp)


def _parse_filename(asc_path: str, meta: Dict[str, str]) -> Tuple[str, str]:
    """Return (label_hint, note_hint) from the .asc filename stem."""
    stem = asc_stem(asc_path)
    meta["asc_filename"] = stem

    ts = extract_timestamp_stem(stem)
    if ts:
        meta[ATTR_TIMESTAMP] = ts
        return "", ""

    m_ra = RA_POL_FILE_RE.match(stem)
    if m_ra:
        pol = m_ra.group("pol").upper()
        meta[ATTR_PROBE_RA_POL] = pol[0]
        meta[ATTR_PROBE_RA_ANA] = pol[1]
        suffix = m_ra.group("suffix") or m_ra.group("trail")
        return (suffix or "", "")

    if PSHG_STEM_RE.match(stem):
        return "", ""

    return "", ""


def method_folder_in_path(asc_path: str) -> Optional[Tuple[str, MethodInfo]]:
    """Return (absolute method folder path, MethodInfo) if path contains new-format method dir."""
    dirparts = os.path.normpath(asc_path).split(os.sep)[:-1]
    found: Optional[Tuple[str, MethodInfo]] = None
    for i, part in enumerate(dirparts):
        mi = parse_method_folder(part)
        if mi:
            found = (os.path.join(*dirparts[: i + 1]), mi)
    return found


def category_from_method_path(asc_path: str) -> MeasCategory:
    """Category from method folder name in path (GetSaveMeas tokens)."""
    mf = method_folder_in_path(asc_path)
    if mf and mf[1].category != MeasCategory.UNKNOWN:
        return mf[1].category

    for part in os.path.normpath(asc_path).split(os.sep):
        mi = parse_method_folder(part)
        if mi and mi.category != MeasCategory.UNKNOWN:
            return mi.category

    lower = asc_path.lower().replace("\\", "/")
    if "whitelightimage" in lower or "whitelight" in lower or "white_light" in lower:
        return MeasCategory.WHITE_LIGHT
    if "rashg" in lower:
        return MeasCategory.RASHG
    if "pshg" in lower:
        return MeasCategory.PSHG
    if "shgimage" in lower:
        return MeasCategory.SHG_IMAGING
    if "/drr" in lower or lower.endswith("drr"):
        return MeasCategory.DRR
    return MeasCategory.UNKNOWN


def category_from_parsed(meta: Dict[str, str], asc_path: str) -> MeasCategory:
    """
    Timestamp .asc = new format → category from method folder in path.
    Legacy .asc → filename (PP/PS/SP/SS, P##A##) then path fallback.
    """
    stem = asc_stem(asc_path)

    if meta.get(ATTR_PROBE_RA_POL) and meta.get(ATTR_PROBE_RA_ANA):
        return MeasCategory.RASHG

    # PXXXAXXX (optional YYYYMMDD_HHMMSS_ prefix) always means PSHG.
    if PSHG_STEM_RE.match(stem):
        return MeasCategory.PSHG

    ts = meta.get(ATTR_TIMESTAMP, "") or stem
    if is_timestamp_stem(ts):
        return category_from_method_path(asc_path)

    cat = category_from_method_path(asc_path)
    if cat != MeasCategory.UNKNOWN:
        return cat

    return MeasCategory.SHG_IMAGING


def method_group_folder(asc_path: str, session_path: str) -> str:
    """
    UI grouping folder for an .asc — never a spot_* leaf folder.
    Priority: new-format method dir > condition (mW+K) dir > parent of spot dir.
    """
    session_path = os.path.normpath(session_path)
    asc_path = os.path.normpath(asc_path)

    mf = method_folder_in_path(asc_path)
    if mf:
        return os.path.normpath(mf[0])

    dirpath = os.path.dirname(asc_path)
    if not dirpath.startswith(session_path):
        if is_spot_folder_name(os.path.basename(dirpath)):
            return os.path.dirname(dirpath)
        return dirpath

    best_condition: Optional[str] = None
    current = dirpath
    while current.startswith(session_path) or current == session_path:
        name = os.path.basename(current)
        if is_legacy_condition_folder(name) or (
            PROBE_POWER_RE.search(name) and segment_has_temperature(name)
        ):
            best_condition = current
            break
        parent = os.path.dirname(current)
        if parent == current:
            break
        current = parent

    if best_condition:
        return best_condition

    leaf = os.path.dirname(asc_path)
    if is_spot_folder_name(os.path.basename(leaf)):
        parent = os.path.dirname(leaf)
        if parent and len(parent) >= len(session_path):
            return parent
    return leaf


def unparsed_path_parts(asc_path: str, session_path: str) -> List[str]:
    """Path segments between session root and .asc that were not recognized as known folders."""
    session_path = os.path.normpath(session_path)
    asc_dir = os.path.dirname(os.path.normpath(asc_path))
    try:
        rel = os.path.relpath(asc_dir, session_path)
    except ValueError:
        return []
    if rel in (".", ""):
        return []
    unknown: List[str] = []
    for part in rel.split(os.sep):
        if is_method_folder_name(part):
            continue
        if is_legacy_condition_folder(part):
            continue
        if is_spot_folder_name(part):
            continue
        if parse_method_folder(part):
            continue
        unknown.append(part)
    return unknown


def parse_asc_file(
    asc_path: str, session_path: str
) -> Tuple[MeasCategory, Dict[str, str], str, str, str]:
    """
    Parse one .asc from its full path.

    Returns:
        category, metadata, method group folder path, label_hint, path_note.
    """
    meta: Dict[str, str] = {}
    _parse_path_segments(asc_path, meta)
    label_hint, note_hint = _parse_filename(asc_path, meta)
    category = category_from_parsed(meta, asc_path)
    group = method_group_folder(asc_path, session_path)
    clean = {k: v for k, v in meta.items() if v and str(v).strip()}

    note_parts: List[str] = []
    if note_hint:
        note_parts.append(note_hint)
    note_parts.extend(unparsed_path_parts(asc_path, session_path))
    path_note = " | ".join(note_parts) if note_parts else ""

    return category, clean, group, label_hint, path_note


def merge_db_metadata(path_meta: Dict[str, str], db_row: Dict[str, str]) -> Dict[str, str]:
    """database.csv values override path-derived where present."""
    out = dict(path_meta)
    for k, v in db_row.items():
        s = str(v).strip()
        if s:
            out[k] = s
    return out


def detect_data_format(session_path: str) -> "DataFormat":
    from .models import DataFormat

    session_path = os.path.normpath(session_path)
    try:
        for dirpath, dirnames, filenames in os.walk(session_path):
            rel_depth = dirpath[len(session_path) :].count(os.sep)
            if rel_depth > 2:
                dirnames.clear()
                continue
            if "database.csv" in filenames:
                return DataFormat.NEW
            if any(is_timestamp_asc(f) for f in filenames):
                return DataFormat.NEW
            for child in dirnames:
                if is_method_folder_name(child):
                    return DataFormat.NEW
    except OSError:
        return DataFormat.LEGACY
    return DataFormat.LEGACY
