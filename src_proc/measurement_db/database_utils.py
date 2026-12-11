"""Shared database.csv helpers."""

from __future__ import annotations

import csv
import os
from typing import Any, Dict, Optional

import pandas as pd

from .asc_parser import asc_stem, extract_timestamp_stem


def read_database_csv(path: str, *, nrows: Optional[int] = None) -> pd.DataFrame:
    """
    Read database.csv using the header as the authoritative schema.

    Some acquisition runs produce rows with more fields than the header.  Pandas'
    CSV parser treats that as malformed; for database.csv we intentionally keep
    only the header columns and ignore any overflow fields.  Short rows are
    padded with empty strings.
    """
    rows = []
    with open(path, "r", encoding="utf-8-sig", errors="ignore", newline="") as f:
        reader = csv.reader(f)
        try:
            header = next(reader)
        except StopIteration:
            return pd.DataFrame()
        header = [str(col).strip() for col in header]
        if not header:
            return pd.DataFrame()
        for i, row in enumerate(reader):
            if nrows is not None and i >= nrows:
                break
            fixed = list(row[: len(header)])
            if len(fixed) < len(header):
                fixed.extend([""] * (len(header) - len(fixed)))
            rows.append(fixed)
    return pd.DataFrame(rows, columns=header, dtype=str).fillna("")


def load_database_rows(folder: str) -> Dict[str, Dict[str, str]]:
    """timestamp -> row dict from database.csv in folder."""
    db_path = os.path.join(folder, "database.csv")
    if not os.path.isfile(db_path):
        return {}
    try:
        df = read_database_csv(db_path)
    except OSError:
        return {}
    rows: Dict[str, Dict[str, str]] = {}
    for _, row in df.iterrows():
        ts = extract_timestamp_stem(str(row.get("Timestamp", "")).strip())
        if not ts:
            continue
        rows[ts] = {col: str(row.get(col, "")).strip() for col in df.columns}
        rows[ts]["Timestamp"] = ts
    return rows


def database_row_for_asc(asc_path: str, metadata: Dict[str, Any]) -> Dict[str, str]:
    """Copy database.csv row for this .asc; fall back to cache metadata."""
    asc_dir = os.path.dirname(os.path.abspath(asc_path))
    ts = extract_timestamp_stem(str(metadata.get("Timestamp") or asc_stem(asc_path)).strip())
    db_rows = load_database_rows(asc_dir)
    if ts and ts in db_rows:
        return dict(db_rows[ts])
    out: Dict[str, str] = {}
    for k, v in metadata.items():
        if k == "asc_filename":
            continue
        s = str(v).strip() if v is not None else ""
        if s:
            out[k] = s
    if ts:
        out.setdefault("Timestamp", ts)
    return out
