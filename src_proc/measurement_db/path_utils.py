"""Normalize stored paths to absolute form."""

from __future__ import annotations

import os
from typing import Optional

from .models import AscRecord, MethodFolderEntry, ScanCache, SessionEntry


def abspath(path: str) -> str:
    if not path or not str(path).strip():
        return ""
    return os.path.normpath(os.path.abspath(path))


def normalize_scan_cache(cache: ScanCache, root: Optional[str] = None) -> ScanCache:
    """Ensure all persisted folder paths are absolute."""
    if root:
        cache.root_path = abspath(root)
    elif cache.root_path:
        cache.root_path = abspath(cache.root_path)

    for session in cache.sessions:
        session.folder_path = abspath(session.folder_path)

    for method in cache.method_folders:
        method.folder_path = abspath(method.folder_path)

    for record in cache.asc_records:
        record.asc_path = abspath(record.asc_path)
        record.folder_path = abspath(record.folder_path)

    return cache
