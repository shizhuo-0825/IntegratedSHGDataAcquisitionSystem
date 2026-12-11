"""PSHG ROI — single global store under data root/.measurement_db/pshg_roi_store/."""

from __future__ import annotations

import json
import os
from typing import Any, Dict, List, Optional, Tuple

from .asc_parser import extract_timestamp_stem, timestamp_sort_key

ROI_CACHE_FILENAME = ".pshg_roi_cache.json"
RectRC = Tuple[int, int, int, int]


def pshg_global_roi_store_dir(cache) -> str:
    """Canonical directory for ALL PSHG ROI read/write/select/clear."""
    root = os.path.abspath(getattr(cache, "root_path", "") or "")
    return os.path.join(root, ".measurement_db", "pshg_roi_store")


def pshg_roi_cache_path(base_folder: str) -> str:
    return os.path.join(os.path.abspath(base_folder), ROI_CACHE_FILENAME)


def _empty_cache() -> Dict[str, Any]:
    return {
        "entries": [],
        "selected_timestamp": None,
        "selection_cleared": False,
        "entries_cleared": False,
    }


def load_pshg_roi_cache(base_folder: str) -> Dict[str, Any]:
    path = pshg_roi_cache_path(base_folder)
    if not os.path.isfile(path):
        return _empty_cache()
    try:
        with open(path, "r", encoding="utf-8") as f:
            data = json.load(f)
    except (OSError, json.JSONDecodeError, TypeError, ValueError):
        return _empty_cache()
    if not isinstance(data, dict):
        return _empty_cache()
    data.setdefault("entries", [])
    data.setdefault("selected_timestamp", None)
    data.setdefault("selection_cleared", False)
    data.setdefault("entries_cleared", False)
    return data


def save_pshg_roi_cache(base_folder: str, data: Dict[str, Any]) -> str:
    path = pshg_roi_cache_path(base_folder)
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
    return path


def list_pshg_roi_entries(base_folder: str) -> List[Dict[str, Any]]:
    entries = []
    for item in load_pshg_roi_cache(base_folder).get("entries", []):
        if not isinstance(item, dict):
            continue
        ts = extract_timestamp_stem(str(item.get("timestamp", "")).strip())
        roi = item.get("roi_rect")
        if not ts or not isinstance(roi, (list, tuple)) or len(roi) != 4:
            continue
        entries.append(
            {
                "timestamp": ts,
                "roi_rect": tuple(int(v) for v in roi),
                "source_folder": str(item.get("source_folder", "")).strip(),
            }
        )
    return entries


def register_pshg_roi(
    base_folder: str,
    timestamp: str,
    roi_rect: RectRC,
    *,
    source_folder: str = "",
) -> Dict[str, Any]:
    ts = extract_timestamp_stem(timestamp)
    if not ts:
        return _empty_cache()
    data = load_pshg_roi_cache(base_folder)
    entry = {
        "timestamp": ts,
        "roi_rect": [int(v) for v in roi_rect],
        "source_folder": source_folder,
    }
    entries = [
        e
        for e in data.get("entries", [])
        if extract_timestamp_stem(str(e.get("timestamp", ""))) != ts
    ]
    entries.insert(0, entry)
    data["entries"] = entries
    data["selection_cleared"] = False
    data["entries_cleared"] = False
    save_pshg_roi_cache(base_folder, data)
    return data


def set_selected_pshg_roi(base_folder: str, timestamp: Optional[str]) -> None:
    data = load_pshg_roi_cache(base_folder)
    data["selected_timestamp"] = extract_timestamp_stem(timestamp or "") or None
    if timestamp:
        data["selection_cleared"] = False
    save_pshg_roi_cache(base_folder, data)


def clear_selected_pshg_roi(base_folder: str) -> None:
    data = load_pshg_roi_cache(base_folder)
    data["selected_timestamp"] = None
    data["selection_cleared"] = True
    save_pshg_roi_cache(base_folder, data)


def clear_all_pshg_roi_store(cache, *, delete_legacy: bool = True) -> str:
    """
    Remove every ROI entry from the global store and optionally delete legacy
    per-folder .pshg_roi_cache.json files under the data root.
    """
    if not getattr(cache, "root_path", ""):
        return ""
    primary = pshg_global_roi_store_dir(cache)
    os.makedirs(primary, exist_ok=True)
    data = _empty_cache()
    data["selection_cleared"] = True
    data["entries_cleared"] = True
    save_pshg_roi_cache(primary, data)
    if delete_legacy:
        for dirpath in discover_all_roi_cache_dirs(cache.root_path, exclude_dir=primary):
            path = pshg_roi_cache_path(dirpath)
            try:
                if os.path.isfile(path):
                    os.remove(path)
            except OSError:
                pass
    return primary


def get_selected_pshg_roi(base_folder: str) -> Optional[Dict[str, Any]]:
    data = load_pshg_roi_cache(base_folder)
    if data.get("selection_cleared"):
        return None
    sel = extract_timestamp_stem(str(data.get("selected_timestamp") or ""))
    if not sel:
        return None
    for item in list_pshg_roi_entries(base_folder):
        if item["timestamp"] == sel:
            return item
    return None


def roi_entry_for_timestamp(
    base_folder: str, timestamp: Optional[str]
) -> Optional[Dict[str, Any]]:
    ts = extract_timestamp_stem(str(timestamp or ""))
    if not ts:
        return None
    for item in list_pshg_roi_entries(base_folder):
        if item["timestamp"] == ts:
            return item
    return None


def resolve_active_pshg_roi_rect(
    base_folder: str,
    *,
    preferred_timestamp: Optional[str] = None,
) -> Optional[RectRC]:
    """
    Return ROI rect from persisted selection, optional preferred timestamp, or
    the only entry when exactly one ROI exists.
    """
    if not base_folder:
        return None
    if preferred_timestamp:
        rect = roi_rect_from_entry(roi_entry_for_timestamp(base_folder, preferred_timestamp))
        if rect is not None:
            return rect
    rect = roi_rect_from_entry(get_selected_pshg_roi(base_folder))
    if rect is not None:
        return rect
    entries = list_pshg_roi_entries(base_folder)
    if len(entries) == 1:
        return roi_rect_from_entry(entries[0])
    return None


def roi_rect_from_entry(entry: Optional[Dict[str, Any]]) -> Optional[RectRC]:
    if not entry:
        return None
    roi = entry.get("roi_rect")
    if not isinstance(roi, (list, tuple)) or len(roi) != 4:
        return None
    return tuple(int(v) for v in roi)


def discover_all_roi_cache_dirs(root_path: str, exclude_dir: str) -> List[str]:
    """Find every legacy .pshg_roi_cache.json under the data root."""
    root = os.path.abspath(root_path)
    exclude = os.path.normcase(os.path.abspath(exclude_dir))
    found: List[str] = []
    seen: set = set()
    if not root or not os.path.isdir(root):
        return found
    for dirpath, _dirnames, filenames in os.walk(root):
        if ROI_CACHE_FILENAME not in filenames:
            continue
        key = os.path.normcase(os.path.abspath(dirpath))
        if key == exclude or key in seen:
            continue
        seen.add(key)
        found.append(dirpath)
    return found


def sync_unified_pshg_roi_cache(
    cache,
    *,
    record=None,
    asc_path: Optional[str] = None,
    method_group=None,
) -> str:
    """
    Merge every legacy ROI file into the single global store.
    record / asc_path / method_group are ignored (kept for call-site compatibility).
    """
    _ = (record, asc_path, method_group)
    if not getattr(cache, "root_path", ""):
        return ""
    primary = pshg_global_roi_store_dir(cache)
    os.makedirs(primary, exist_ok=True)

    data = load_pshg_roi_cache(primary)
    if data.get("entries_cleared"):
        return primary

    sources = discover_all_roi_cache_dirs(cache.root_path, exclude_dir=primary)
    selection_cleared = bool(data.get("selection_cleared"))
    selected_ts = (
        None
        if selection_cleared
        else extract_timestamp_stem(str(data.get("selected_timestamp") or ""))
    )

    by_ts: Dict[str, Dict[str, Any]] = {}
    for item in data.get("entries", []):
        if not isinstance(item, dict):
            continue
        ts = extract_timestamp_stem(str(item.get("timestamp", "")).strip())
        roi = item.get("roi_rect")
        if not ts or not isinstance(roi, (list, tuple)) or len(roi) != 4:
            continue
        by_ts[ts] = {
            "timestamp": ts,
            "roi_rect": [int(v) for v in roi],
            "source_folder": str(item.get("source_folder", "")).strip(),
        }

    for src_dir in sources:
        for entry in list_pshg_roi_entries(src_dir):
            ts = entry["timestamp"]
            if ts not in by_ts:
                by_ts[ts] = {
                    "timestamp": ts,
                    "roi_rect": [int(v) for v in entry["roi_rect"]],
                    "source_folder": entry.get("source_folder", ""),
                }

    if not selected_ts and not selection_cleared:
        for src_dir in sources:
            legacy = load_pshg_roi_cache(src_dir)
            if legacy.get("selection_cleared"):
                continue
            sel = extract_timestamp_stem(str(legacy.get("selected_timestamp") or ""))
            if sel and sel in by_ts:
                selected_ts = sel
                break

    data["entries"] = sorted(
        by_ts.values(),
        key=lambda e: timestamp_sort_key(str(e.get("timestamp", ""))),
        reverse=True,
    )
    data["selected_timestamp"] = selected_ts
    data["selection_cleared"] = selection_cleared
    save_pshg_roi_cache(primary, data)
    return primary
