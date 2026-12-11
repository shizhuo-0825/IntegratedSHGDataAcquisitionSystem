"""Folder scanner — unified per-.asc path parsing."""

from __future__ import annotations

import os
from typing import Callable, Dict, List, Optional, Set, Tuple

from .database_utils import load_database_rows
from .asc_parser import (
    ATTR_TIMESTAMP,
    asc_stem,
    category_from_method_path,
    category_from_parsed,
    detect_data_format,
    extract_timestamp_stem,
    is_legacy_condition_folder,
    is_method_folder_name,
    is_timestamp_stem,
    merge_db_metadata,
    method_folder_in_path,
    parse_asc_file,
    parse_method_folder,
    parse_session_folder,
    record_timestamp,
)
from .path_utils import abspath, normalize_scan_cache
from .models import (
    AscRecord,
    DataFormat,
    MeasCategory,
    MethodFolderEntry,
    ScanCache,
    SessionEntry,
)

LogFn = Optional[Callable[[str], None]]


def _log(fn: LogFn, msg: str) -> None:
    if fn:
        fn(msg)


def _load_database_rows(folder: str) -> Dict[str, Dict[str, str]]:
    """timestamp -> row dict"""
    return load_database_rows(folder)


def _scan_session(session: SessionEntry, log_fn: LogFn) -> Tuple[List[MethodFolderEntry], List[AscRecord]]:
    """
    Walk every .asc under session; parse path for attributes and method.
    Group into method folders by (group_path, category).
    """
    method_map: Dict[Tuple[str, str], MethodFolderEntry] = {}
    asc_records: List[AscRecord] = []
    db_cache: Dict[str, Dict[str, Dict[str, str]]] = {}

    for dirpath, dirnames, filenames in os.walk(session.folder_path):
        folder_key = os.path.normpath(dirpath)
        if folder_key not in db_cache:
            db_cache[folder_key] = _load_database_rows(dirpath)

        mi_here = parse_method_folder(os.path.basename(dirpath))
        if mi_here and mi_here.category == MeasCategory.DRR and "database.csv" in filenames:
            group_folder = abspath(dirpath)
            key = (group_folder, MeasCategory.DRR.value)
            db_rows = db_cache.get(folder_key, {})
            separated_ts = {
                os.path.splitext(name)[0]
                for name in filenames
                if name.lower().endswith(".csv")
                and name.lower() != "database.csv"
                and os.path.splitext(name)[0] in db_rows
            }
            raw_ts = [ts for ts in db_rows if ts not in separated_ts]
            if key not in method_map:
                method_map[key] = MethodFolderEntry(
                    session_id=session.id,
                    folder_path=group_folder,
                    method_info=mi_here,
                    category=MeasCategory.DRR,
                    asc_count=0,
                    has_database_csv=True,
                )
            method_map[key].asc_count = len(separated_ts) + 1
            first_meta = dict(db_rows[raw_ts[0]]) if raw_ts else {}
            first_meta[ATTR_TIMESTAMP] = "raw data"
            first_meta["_drr_kind"] = "raw_group"
            first_meta["_drr_members"] = "|".join(raw_ts)
            first_meta["Count"] = str(len(raw_ts))
            asc_records.append(
                AscRecord(
                    asc_path=os.path.join(group_folder, "raw data"),
                    timestamp="raw data",
                    folder_path=group_folder,
                    category=MeasCategory.DRR,
                    metadata=first_meta,
                    label="raw data",
                )
            )
            for ts in raw_ts:
                meta = dict(db_rows[ts])
                meta.setdefault(ATTR_TIMESTAMP, ts)
                meta["_drr_kind"] = "raw_item"
                meta["_drr_parent"] = "raw data"
                asc_records.append(
                    AscRecord(
                        asc_path=os.path.join(group_folder, f"{ts}.asc"),
                        timestamp=ts,
                        folder_path=group_folder,
                        category=MeasCategory.DRR,
                        metadata=meta,
                    )
                )
            for ts in db_rows:
                if ts not in separated_ts:
                    continue
                meta = dict(db_rows[ts])
                meta.setdefault(ATTR_TIMESTAMP, ts)
                meta["_drr_kind"] = "separated"
                meta["_drr_csv"] = os.path.join(group_folder, f"{ts}.csv")
                asc_records.append(
                    AscRecord(
                        asc_path=os.path.join(group_folder, f"{ts}.csv"),
                        timestamp=ts,
                        folder_path=group_folder,
                        category=MeasCategory.DRR,
                        metadata=meta,
                        label="separated data",
                    )
                )
            # DRR is database-only in the GUI; do not inspect .asc files here.
            dirnames.clear()
            continue

        for fn in filenames:
            if not fn.lower().endswith(".asc"):
                continue
            asc_path = abspath(os.path.join(dirpath, fn))

            category, path_meta, group_folder, label_hint, path_note = parse_asc_file(
                asc_path, session.folder_path
            )

            meta = dict(path_meta)
            ts = extract_timestamp_stem(meta.get(ATTR_TIMESTAMP) or record_timestamp(asc_path))
            if ts:
                meta[ATTR_TIMESTAMP] = ts
                for db_rows in db_cache.values():
                    if ts in db_rows:
                        meta = merge_db_metadata(path_meta, db_rows[ts])
                        break
                if ts in db_cache.get(folder_key, {}):
                    meta = merge_db_metadata(path_meta, db_cache[folder_key][ts])
                category_db = category_from_meta_after_merge(meta, asc_path, category)
                category = category_db

            if category == MeasCategory.UNKNOWN:
                ts_check = meta.get(ATTR_TIMESTAMP) or record_timestamp(asc_path)
                if ts_check and is_timestamp_stem(ts_check):
                    category = category_from_method_path(asc_path)
                if category == MeasCategory.UNKNOWN:
                    continue

            key = (group_folder, category.value)
            if key not in method_map:
                mi = parse_method_folder(os.path.basename(group_folder))
                if mi is None:
                    mf_in_path = method_folder_in_path(asc_path)
                    mi = mf_in_path[1] if mf_in_path else None
                method_map[key] = MethodFolderEntry(
                    session_id=session.id,
                    folder_path=abspath(group_folder),
                    method_info=mi,
                    category=category,
                    asc_count=0,
                    has_database_csv=os.path.isfile(os.path.join(group_folder, "database.csv")),
                )
            method_map[key].asc_count += 1

            asc_records.append(
                AscRecord(
                    asc_path=asc_path,
                    timestamp=extract_timestamp_stem(meta.get(ATTR_TIMESTAMP, "")),
                    folder_path=abspath(group_folder),
                    category=category,
                    metadata=meta,
                    label=label_hint or "",
                    note=path_note or "",
                )
            )

    _log(log_fn, f"Session {session.material}: {len(method_map)} groups, {len(asc_records)} .asc")
    return list(method_map.values()), asc_records


def category_from_meta_after_merge(
    meta: Dict[str, str], asc_path: str, fallback: MeasCategory
) -> MeasCategory:
    ts = meta.get(ATTR_TIMESTAMP, "") or asc_stem(asc_path)
    if is_timestamp_stem(ts):
        cat = category_from_method_path(asc_path)
        return cat if cat != MeasCategory.UNKNOWN else fallback
    cat = category_from_parsed(meta, asc_path)
    return cat if cat != MeasCategory.UNKNOWN else fallback


def _build_session_entry(session_path: str) -> SessionEntry:
    name = os.path.basename(session_path)
    date_str, material = parse_session_folder(name) or ("", name)
    fmt = detect_data_format(session_path)
    session = SessionEntry(
        date_str=date_str,
        material=material,
        folder_path=abspath(session_path),
        data_format=fmt,
    )
    if fmt == DataFormat.NEW:
        try:
            for child in os.listdir(session_path):
                sub = os.path.join(session_path, child)
                if os.path.isdir(sub):
                    mi = parse_method_folder(child)
                    if mi:
                        session.methods.append(mi)
        except OSError:
            pass
    return session


def _root_is_session_folder(root: str) -> bool:
    return parse_session_folder(os.path.basename(root)) is not None


def scan_root(root: str, log_fn: LogFn = None, use_cache: bool = True) -> ScanCache:
    from .cache_manager import load_cache

    root = abspath(root)

    if use_cache:
        cached = load_cache(root)
        if cached is not None and getattr(cached, "version", 1) >= 10:
            _log(log_fn, f"Loaded cache: {len(cached.sessions)} sessions")
            return cached

    sessions: List[SessionEntry] = []
    all_methods: List[MethodFolderEntry] = []
    all_asc: List[AscRecord] = []

    _log(log_fn, f"Scanning {root} ...")

    def _add_session(session_path: str) -> None:
        session = _build_session_entry(session_path)
        sessions.append(session)
        mf, ar = _scan_session(session, log_fn)
        all_methods.extend(mf)
        all_asc.extend(ar)

    if _root_is_session_folder(root):
        _add_session(root)
    else:
        try:
            top_children = sorted(os.listdir(root))
        except OSError as e:
            _log(log_fn, f"Cannot read root: {e}")
            return ScanCache(root_path=root, version=10)

        for name in top_children:
            full = os.path.join(root, name)
            if not os.path.isdir(full):
                continue
            if parse_session_folder(name) is not None:
                _add_session(full)
            elif is_legacy_condition_folder(name) or _has_asc_recursive(full):
                if not _contains_session_child(full):
                    _add_session(full)

    cache = ScanCache(
        root_path=root,
        version=10,
        sessions=sessions,
        method_folders=all_methods,
        asc_records=all_asc,
    )
    _log(log_fn, f"Scan complete: {len(sessions)} sessions, {len(all_asc)} records")
    return normalize_scan_cache(cache, root)


def _has_asc_recursive(path: str) -> bool:
    for _dp, _dn, filenames in os.walk(path):
        if any(f.lower().endswith(".asc") for f in filenames):
            return True
    return False


def session_uses_flat_nav(
    session: SessionEntry, method_folders: List[MethodFolderEntry]
) -> bool:
    """Legacy sessions without database.csv skip the Methods layer and list .asc directly."""
    if session.data_format != DataFormat.LEGACY:
        return False
    return not any(
        m.session_id == session.id and m.has_database_csv for m in method_folders
    )


def _contains_session_child(path: str) -> bool:
    """If folder has YYYYMMDD_Material subfolders, don't treat the parent as one session."""
    try:
        for name in os.listdir(path):
            sub = os.path.join(path, name)
            if os.path.isdir(sub) and parse_session_folder(name) is not None:
                return True
    except OSError:
        pass
    return False


def _preserve_user_fields(old: ScanCache, new: ScanCache) -> None:
    """Keep user edits (overrides, labels, notes, hidden) across rescan."""
    old_methods = {(os.path.normcase(m.folder_path), m.category.value): m for m in old.method_folders}
    for m in new.method_folders:
        prev = old_methods.get((os.path.normcase(m.folder_path), m.category.value))
        if not prev:
            continue
        if prev.category_override:
            m.category_override = prev.category_override
        if prev.time_resolve_override is not None:
            m.time_resolve_override = prev.time_resolve_override
        if prev.temp_dep_override is not None:
            m.temp_dep_override = prev.temp_dep_override
        if prev.pump_mode_override:
            m.pump_mode_override = prev.pump_mode_override
        if prev.label:
            m.label = prev.label
        if prev.note:
            m.note = prev.note
        if prev.hidden:
            m.hidden = prev.hidden

    old_recs = {os.path.normcase(r.asc_path): r for r in old.asc_records}
    for r in new.asc_records:
        prev = old_recs.get(os.path.normcase(r.asc_path))
        if not prev:
            continue
        if prev.category_override:
            r.category_override = prev.category_override
        if prev.label:
            r.label = prev.label
        if prev.note:
            r.note = prev.note
        if prev.hidden:
            r.hidden = prev.hidden
        if prev.decimal_overrides:
            r.decimal_overrides = dict(prev.decimal_overrides)

    old_sessions = {os.path.normcase(s.folder_path): s for s in old.sessions}
    for s in new.sessions:
        prev = old_sessions.get(os.path.normcase(s.folder_path))
        if not prev:
            continue
        if prev.label:
            s.label = prev.label
        if prev.note:
            s.note = prev.note
        if prev.hidden:
            s.hidden = prev.hidden
        if prev.merged_into:
            s.merged_into = prev.merged_into


def rescan_root(root: str, log_fn: LogFn = None) -> ScanCache:
    from .cache_manager import load_cache

    old = load_cache(root)
    new = scan_root(root, log_fn=log_fn, use_cache=False)
    if old is not None:
        _preserve_user_fields(old, new)
    return new
