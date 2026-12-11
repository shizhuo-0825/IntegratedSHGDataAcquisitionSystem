"""Backward-compatible re-exports — use asc_parser for new code."""

from __future__ import annotations

import os

from .asc_parser import (
    ATTR_ACQUISITION,
    ATTR_PROBE_POWER,
    ATTR_PROBE_RA_ANA,
    ATTR_PROBE_RA_POL,
    ATTR_SPOT_INDEX,
    ATTR_TEMPERATURE,
    ATTR_TIMESTAMP,
    asc_stem,
    category_from_parsed,
    detect_data_format,
    is_legacy_condition_folder,
    is_method_folder_name,
    is_spot_folder_name,
    is_timestamp_asc,
    is_timestamp_stem,
    method_folder_in_path,
    method_group_folder,
    parse_asc_file,
    parse_method_folder,
    parse_session_folder,
    record_timestamp,
)
from .models import MeasCategory


def parse_legacy_path_metadata(asc_path: str) -> dict:
    _cat, meta, _group, _label, _note = parse_asc_file(asc_path, os.path.dirname(asc_path))
    return meta


def find_legacy_group_folder(asc_path: str, session_path: str) -> str:
    return method_group_folder(asc_path, session_path)


def classify_legacy_asc(asc_path: str) -> MeasCategory:
    meta: dict = {}
    from .asc_parser import _parse_filename, _parse_path_segments

    _parse_path_segments(asc_path, meta)
    _parse_filename(asc_path, meta)
    return category_from_parsed(meta, asc_path)


def classify_legacy_path(path: str) -> MeasCategory:
    if path.lower().endswith(".asc"):
        return classify_legacy_asc(path)
    return MeasCategory.SHG_IMAGING
