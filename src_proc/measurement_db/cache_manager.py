"""JSON cache read/write for scan results."""

from __future__ import annotations

import fnmatch
import json
import os
from typing import List, Optional, Set

from .models import ScanCache
from .path_utils import abspath, normalize_scan_cache

CACHE_FILENAME = ".measurement_db_cache.json"
LOCAL_CACHE_GLOBS = (
    ".proc_params_*.json",
    "dataproc_roi.txt",
    "shg_imaging_roi.json",
    ".pshg_roi_cache.json",
)


def cache_path_for_root(root: str) -> str:
    return os.path.join(root, CACHE_FILENAME)


def is_cache_file(name: str) -> bool:
    if name == CACHE_FILENAME:
        return True
    return any(fnmatch.fnmatch(name, pattern) for pattern in LOCAL_CACHE_GLOBS)


def clear_caches_under(folder: str, *, include_db_cache: bool = True) -> List[str]:
    """
    Delete cache / sidecar files under folder and all subfolders.
    Returns list of deleted file paths.
    """
    folder = os.path.normpath(folder)
    deleted: List[str] = []
    if not os.path.isdir(folder):
        return deleted

    for dirpath, _dirnames, filenames in os.walk(folder):
        for name in filenames:
            if not include_db_cache and name == CACHE_FILENAME:
                continue
            if is_cache_file(name):
                path = os.path.join(dirpath, name)
                try:
                    os.remove(path)
                    deleted.append(path)
                except OSError:
                    pass
    return deleted


def collect_selected_folders(
    cache: ScanCache,
    selected: List[tuple],
) -> Set[str]:
    """Map GUI selection payloads to folder paths to clear."""
    folders: Set[str] = set()
    for kind, eid in selected:
        if kind == "session":
            s = next((x for x in cache.sessions if x.id == eid), None)
            if s:
                folders.add(os.path.normpath(s.folder_path))
        elif kind == "method":
            m = next((x for x in cache.method_folders if x.id == eid), None)
            if m:
                folders.add(os.path.normpath(m.folder_path))
        elif kind == "record":
            r = next((x for x in cache.asc_records if x.id == eid), None)
            if r:
                folders.add(os.path.normpath(os.path.dirname(r.asc_path)))
    return folders


def load_cache(root: str) -> Optional[ScanCache]:
    root = abspath(root)
    path = cache_path_for_root(root)
    if not os.path.isfile(path):
        return None
    try:
        with open(path, "r", encoding="utf-8") as f:
            data = json.load(f)
        cache = ScanCache.from_dict(data)
        if os.path.normcase(cache.root_path) != os.path.normcase(root):
            return None
        return normalize_scan_cache(cache, root)
    except (json.JSONDecodeError, OSError, KeyError, ValueError):
        return None


def save_cache(cache: ScanCache) -> str:
    cache = normalize_scan_cache(cache)
    path = cache_path_for_root(cache.root_path)
    os.makedirs(cache.root_path, exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(cache.to_dict(), f, indent=2, ensure_ascii=False)
    return path


def processing_params_path(asc_or_folder: str, category: str) -> str:
    """Per-data processing parameter JSON next to the data."""
    if os.path.isdir(asc_or_folder):
        base = asc_or_folder
    else:
        base = os.path.dirname(asc_or_folder)
    return os.path.join(base, f".proc_params_{category.replace(' ', '_')}.json")


def load_processing_params(path: str) -> dict:
    if not os.path.isfile(path):
        return {}
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except (json.JSONDecodeError, OSError):
        return {}


def save_processing_params(path: str, params: dict) -> None:
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(params, f, indent=2)
