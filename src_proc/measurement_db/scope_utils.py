"""Session / method scope helpers for PSHG ROI, collapse, and merge."""

from __future__ import annotations

import hashlib
import os
import re
from typing import Dict, List, Optional, Set, Sequence

from .category_utils import effective_category
from .models import AscRecord, DataFormat, MeasCategory, MethodFolderEntry, ScanCache, SessionEntry


def primary_session(cache: ScanCache, session: SessionEntry) -> SessionEntry:
    cur = session
    while cur.merged_into:
        parent = next((s for s in cache.sessions if s.id == cur.merged_into), None)
        if parent is None:
            break
        cur = parent
    return cur


def merged_session_entries(cache: ScanCache, session: SessionEntry) -> List[SessionEntry]:
    primary = primary_session(cache, session)
    out = [primary]
    for s in cache.sessions:
        if s.merged_into == primary.id and not s.hidden:
            out.append(s)
    return out


def merged_session_ids(cache: ScanCache, session: SessionEntry) -> Set[str]:
    return {s.id for s in merged_session_entries(cache, session)}


def session_for_asc_path(cache: ScanCache, asc_path: str) -> Optional[SessionEntry]:
    asc = os.path.normpath(os.path.abspath(asc_path))
    best: Optional[SessionEntry] = None
    best_len = -1
    for s in cache.sessions:
        root = os.path.normpath(s.folder_path)
        if asc == root or asc.startswith(root + os.sep):
            if len(root) > best_len:
                best = s
                best_len = len(root)
    return best


def session_for_record(cache: ScanCache, record: AscRecord) -> Optional[SessionEntry]:
    return session_for_asc_path(cache, record.asc_path)


def method_match_key(method: MethodFolderEntry) -> str:
    if method.method_info and method.method_info.raw_name:
        return method.method_info.raw_name
    return f"{effective_category(method).value}|{os.path.basename(method.folder_path)}"


def group_methods_by_key(
    methods: List[MethodFolderEntry],
) -> Dict[str, List[MethodFolderEntry]]:
    groups: Dict[str, List[MethodFolderEntry]] = {}
    for m in methods:
        key = method_match_key(m)
        groups.setdefault(key, []).append(m)
    return groups


def method_folder_for_asc_path(cache: ScanCache, asc_path: str) -> Optional[MethodFolderEntry]:
    asc = os.path.normpath(os.path.abspath(asc_path))
    best: Optional[MethodFolderEntry] = None
    best_len = -1
    for m in cache.method_folders:
        folder = os.path.normpath(m.folder_path)
        if asc == folder or asc.startswith(folder + os.sep):
            if len(folder) > best_len:
                best = m
                best_len = len(folder)
    return best


def _anchor_method_folder(
    cache: ScanCache,
    *,
    record: Optional[AscRecord] = None,
    asc_path: Optional[str] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> Optional[MethodFolderEntry]:
    if method_group:
        return method_group[0]
    if record is not None:
        return method_folder_for_asc_path(cache, record.asc_path)
    if asc_path:
        return method_folder_for_asc_path(cache, asc_path)
    return None


def pshg_method_scope_key(
    cache: ScanCache,
    *,
    record: Optional[AscRecord] = None,
    asc_path: Optional[str] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> str:
    """
    Logical PSHG scope shared across sessions.

    - New-format method dirs (e.g. PSHG_Probe_static): share by raw method name.
    - Legacy / condition folders: share all PSHG under the data root.
    """
    m = _anchor_method_folder(
        cache, record=record, asc_path=asc_path, method_group=method_group
    )
    if m is None:
        if record is not None:
            return effective_category(record).value
        return "unknown"
    cat = effective_category(m)
    if cat == MeasCategory.PSHG:
        from .asc_parser import is_method_folder_name

        raw = m.method_info.raw_name if m.method_info else ""
        if raw and is_method_folder_name(raw):
            return f"{cat.value}|{raw}"
        return cat.value
    return f"{cat.value}|{method_match_key(m)}"


def _safe_scope_dir_name(scope_key: str) -> str:
    safe = re.sub(r"[^\w.\-+]+", "_", scope_key)
    if len(safe) > 120:
        digest = hashlib.sha256(scope_key.encode("utf-8")).hexdigest()[:12]
        safe = f"{safe[:80]}_{digest}"
    return safe


def pshg_cross_session_cache_dir(cache: ScanCache, scope_key: str) -> str:
    """Directory under data root for cross-session PSHG ROI / pump caches."""
    return os.path.join(
        os.path.abspath(cache.root_path),
        ".measurement_db",
        "pshg_scope",
        _safe_scope_dir_name(scope_key),
    )


def pshg_cross_session_base_for_record(
    cache: ScanCache,
    record: AscRecord,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> str:
    key = pshg_method_scope_key(cache, record=record, method_group=method_group)
    return pshg_cross_session_cache_dir(cache, key)


def pshg_cross_session_base_for_asc_path(
    cache: ScanCache,
    asc_path: str,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> str:
    key = pshg_method_scope_key(cache, asc_path=asc_path, method_group=method_group)
    return pshg_cross_session_cache_dir(cache, key)


def method_folders_in_cross_session_scope(
    cache: ScanCache,
    *,
    record: Optional[AscRecord] = None,
    asc_path: Optional[str] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[MethodFolderEntry]:
    """All method folders in the cache that share the same cross-session method scope."""
    scope_key = pshg_method_scope_key(
        cache, record=record, asc_path=asc_path, method_group=method_group
    )
    if "|" in scope_key:
        cat_str, raw_name = scope_key.split("|", 1)
        return [
            m
            for m in cache.method_folders
            if effective_category(m).value == cat_str
            and m.method_info
            and m.method_info.raw_name == raw_name
        ]
    return [
        m for m in cache.method_folders if effective_category(m).value == scope_key
    ]


def method_folder_for_record(cache: ScanCache, record: AscRecord) -> Optional[MethodFolderEntry]:
    return method_folder_for_asc_path(cache, record.asc_path)


def pshg_roi_cache_bases_for_scope(
    cache: ScanCache,
    *,
    record: Optional[AscRecord] = None,
    asc_path: Optional[str] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[str]:
    """Cross-session cache dir plus legacy per-folder ROI cache locations."""
    bases: List[str] = []
    seen: set = set()

    def add(path: str) -> None:
        key = os.path.normcase(os.path.abspath(path))
        if key not in seen:
            seen.add(key)
            bases.append(os.path.abspath(path))

    if record is not None:
        add(pshg_cross_session_base_for_record(cache, record, method_group=method_group))
    elif asc_path:
        add(pshg_cross_session_base_for_asc_path(cache, asc_path, method_group=method_group))
    elif method_group:
        add(
            pshg_cross_session_cache_dir(
                cache,
                pshg_method_scope_key(cache, method_group=method_group),
            )
        )

    for m in method_folders_in_cross_session_scope(
        cache, record=record, asc_path=asc_path, method_group=method_group
    ):
        recs = [
            r
            for r in cache.asc_records
            if os.path.normcase(r.folder_path) == os.path.normcase(m.folder_path)
        ]
        if recs:
            add(pshg_params_base_for_record(cache, recs[0]))
    return bases


def records_in_cross_session_scope(
    cache: ScanCache,
    *,
    record: Optional[AscRecord] = None,
    records: Optional[Sequence[AscRecord]] = None,
    asc_path: Optional[str] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> List[AscRecord]:
    anchor = record or (records[0] if records else None)
    folders = {
        os.path.normcase(m.folder_path)
        for m in method_folders_in_cross_session_scope(
            cache,
            record=anchor,
            asc_path=asc_path,
            method_group=method_group,
        )
    }
    if method_group:
        cat = effective_category(method_group[0])
    elif anchor is not None:
        cat = effective_category(anchor)
    elif asc_path:
        m = method_folder_for_asc_path(cache, asc_path)
        cat = effective_category(m) if m else MeasCategory.UNKNOWN
    else:
        return []
    return [
        r
        for r in cache.asc_records
        if os.path.normcase(r.folder_path) in folders and effective_category(r) == cat
    ]


def pshg_roi_scope_key(
    record: AscRecord,
    session: Optional[SessionEntry],
    *,
    cache: Optional[ScanCache] = None,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> str:
    """
    ROI sharing scope for PSHG batch processing (cross-session method scope).
    """
    if cache is not None:
        return pshg_method_scope_key(cache, record=record, method_group=method_group)
    if session is not None and session.data_format == DataFormat.LEGACY:
        return os.path.normcase(os.path.abspath(session.folder_path))
    return os.path.normcase(os.path.abspath(record.folder_path))


def pshg_roi_scope_key_for_record(
    cache: ScanCache,
    record: AscRecord,
    method_group: Optional[Sequence[MethodFolderEntry]] = None,
) -> str:
    return pshg_method_scope_key(cache, record=record, method_group=method_group)


def pshg_params_base_for_asc_path(cache: ScanCache, asc_path: str) -> str:
    from .asc_parser import method_group_folder

    session = session_for_asc_path(cache, asc_path)
    if session is not None:
        session = primary_session(cache, session)
    if session is not None and session.data_format == DataFormat.LEGACY:
        return os.path.abspath(session.folder_path)
    if session is not None:
        return os.path.abspath(method_group_folder(asc_path, session.folder_path))
    return os.path.dirname(os.path.abspath(asc_path))


def pshg_params_base_for_record(cache: ScanCache, record: AscRecord) -> str:
    return pshg_params_base_for_asc_path(cache, record.asc_path)


def pshg_roi_config_search_roots(cache: ScanCache, asc_path: str) -> List[str]:
    """Search roots for PSHGConfig / saved ROI (session-wide for legacy)."""
    seen: set = set()
    roots: List[str] = []

    def add(path: str) -> None:
        p = os.path.abspath(path)
        key = os.path.normcase(p)
        if key not in seen:
            seen.add(key)
            roots.append(p)

    add(pshg_params_base_for_asc_path(cache, asc_path))
    asc_dir = os.path.dirname(os.path.abspath(asc_path))
    add(asc_dir)
    parent = os.path.dirname(asc_dir)
    if parent:
        add(parent)
    return roots


def _record_under_session_roots(record: AscRecord, session_roots: List[str]) -> bool:
    asc = os.path.normpath(record.asc_path)
    for root in session_roots:
        r = os.path.normpath(root)
        if asc == r or asc.startswith(r + os.sep):
            return True
    return False


def records_for_collapse_scope(
    cache: ScanCache,
    anchor: AscRecord,
    visible_records: List[AscRecord],
    *,
    current_session: Optional[SessionEntry],
    current_method: Optional[MethodFolderEntry],
    method_group: Optional[List[MethodFolderEntry]],
    flat_records_mode: bool,
) -> List[AscRecord]:
    """
    Collapse scope: legacy → whole session (incl. merged);
    new format → current method group within session.
    """
    cat = effective_category(anchor)
    if current_method:
        cat = effective_category(current_method)

    if flat_records_mode and current_session:
        roots = [
            os.path.abspath(s.folder_path)
            for s in merged_session_entries(cache, current_session)
        ]
        return [
            r
            for r in visible_records
            if effective_category(r) == cat
            and _record_under_session_roots(r, roots)
        ]

    if method_group:
        folders = {os.path.normcase(m.folder_path) for m in method_group}
        rep_cat = effective_category(method_group[0])
        return [
            r
            for r in visible_records
            if os.path.normcase(r.folder_path) in folders
            and effective_category(r) == rep_cat
        ]

    if current_method:
        folder_key = os.path.normcase(current_method.folder_path)
        rep_cat = effective_category(current_method)
        return [
            r
            for r in visible_records
            if os.path.normcase(r.folder_path) == folder_key
            and effective_category(r) == rep_cat
        ]

    if current_session:
        roots = [
            os.path.abspath(s.folder_path)
            for s in merged_session_entries(cache, current_session)
        ]
        return [
            r
            for r in visible_records
            if effective_category(r) == cat
            and _record_under_session_roots(r, roots)
        ]

    asc_dir = os.path.dirname(os.path.abspath(anchor.asc_path))
    return [
        r
        for r in visible_records
        if os.path.dirname(os.path.abspath(r.asc_path)) == asc_dir
    ]
