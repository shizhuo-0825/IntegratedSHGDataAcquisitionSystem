"""Helpers to read display/sort values from AscRecord rows."""

from __future__ import annotations

import os
from typing import Any, List, Optional, Tuple

from .asc_parser import asc_stem
from .category_utils import effective_category
from .models import AscRecord


def record_column_value(rec: AscRecord, col_name: str) -> Any:
    if col_name == "Timestamp":
        return rec.timestamp
    if col_name == "ASC File":
        return rec.metadata.get("asc_filename", asc_stem(rec.asc_path))
    if col_name == "Method":
        return effective_category(rec).value
    if col_name == "Label":
        return rec.label
    if col_name == "Note":
        return rec.note
    return rec.metadata.get(col_name, "")


def record_column_sort_key(rec: AscRecord, col_name: str) -> Tuple[int, float, str]:
    val = record_column_value(rec, col_name)
    if val is None or val == "":
        return (2, 0.0, "")
    try:
        return (0, float(val), "")
    except (TypeError, ValueError):
        return (1, 0.0, str(val).lower())


def sort_records_by_column(records: List[AscRecord], col_name: str) -> List[AscRecord]:
    return sorted(records, key=lambda r: record_column_sort_key(r, col_name))


def set_record_column_value(rec: AscRecord, col_name: str, value: str) -> None:
    if col_name == "Timestamp":
        rec.timestamp = value
    elif col_name == "Label":
        rec.label = value
    elif col_name == "Note":
        rec.note = value
    elif col_name not in ("ASC File", "Method"):
        rec.metadata[col_name] = value


def record_column_label(rec: AscRecord, col_name: str, decimals: Optional[int] = None) -> str:
    from .export_utils import format_metadata_value

    val = record_column_value(rec, col_name)
    if decimals is not None:
        return format_metadata_value(val, decimals)
    if val is None or val == "":
        return asc_stem(rec.asc_path)[:12]
    return str(val)
