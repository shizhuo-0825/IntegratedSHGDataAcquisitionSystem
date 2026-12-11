"""Read / update per-record PSHG results CSV."""

from __future__ import annotations

import os
from typing import Any, Dict, List, MutableMapping, Optional, Sequence

import pandas as pd

from .asc_parser import asc_stem, extract_timestamp_stem
from .models import AscRecord
from .pshg_pipeline import pshg_results_csv_path

CsvCache = MutableMapping[str, pd.DataFrame]


def _parse_numeric_value(val: Any) -> bool:
    text = str(val or "").strip()
    if not text:
        return False
    try:
        f = float(text)
        return f == f
    except (TypeError, ValueError):
        return False


def metadata_has_pshg_value(rec: AscRecord) -> bool:
    """Fast path: value already present on the in-memory record."""
    if _parse_numeric_value(rec.metadata.get("value")):
        return True
    return _parse_numeric_value(rec.metadata.get("Result"))


def load_pshg_results_df(csv_path: str, csv_cache: Optional[CsvCache] = None) -> pd.DataFrame:
    if csv_cache is not None and csv_path in csv_cache:
        return csv_cache[csv_path]
    if not os.path.isfile(csv_path):
        df = pd.DataFrame()
    else:
        try:
            df = pd.read_csv(csv_path, dtype=str, keep_default_na=False)
        except (OSError, ValueError, pd.errors.ParserError):
            df = pd.DataFrame()
    if csv_cache is not None:
        csv_cache[csv_path] = df
    return df


def invalidate_pshg_results_cache(asc_path: str, csv_cache: Optional[CsvCache] = None) -> None:
    if csv_cache is not None:
        csv_cache.pop(pshg_results_csv_path(asc_path), None)


def _match_results_row(df: pd.DataFrame, rec: AscRecord) -> pd.DataFrame:
    if df.empty:
        return pd.DataFrame()
    ts = extract_timestamp_stem(rec.timestamp or rec.metadata.get("Timestamp", ""))
    if ts and "Timestamp" in df.columns:
        match = df[df["Timestamp"].astype(str).map(extract_timestamp_stem) == ts]
        if not match.empty:
            return match
    asc_name = os.path.basename(rec.asc_path)
    if "ASC_File" in df.columns:
        match = df[df["ASC_File"].astype(str) == asc_name]
        if not match.empty:
            return match
    stem = asc_stem(rec.asc_path)
    if "ASC_File" in df.columns:
        match = df[
            df["ASC_File"]
            .astype(str)
            .map(lambda s: extract_timestamp_stem(os.path.splitext(str(s))[0]) or str(s))
            == stem
        ]
        if not match.empty:
            return match
    return pd.DataFrame()


def read_pshg_results_row(
    rec: AscRecord,
    csv_cache: Optional[CsvCache] = None,
) -> Dict[str, str]:
    csv_path = pshg_results_csv_path(rec.asc_path)
    df = load_pshg_results_df(csv_path, csv_cache)
    match = _match_results_row(df, rec)
    if match.empty:
        return {}
    row = match.iloc[0]
    return {col: str(row[col]).strip() for col in df.columns if str(row[col]).strip()}


def pshg_record_has_value(
    rec: AscRecord,
    csv_cache: Optional[CsvCache] = None,
) -> bool:
    if metadata_has_pshg_value(rec):
        return True
    row = read_pshg_results_row(rec, csv_cache)
    val = row.get("value", "").strip() or row.get("Result", "").strip()
    return _parse_numeric_value(val)


def apply_pshg_results_to_record(
    rec: AscRecord,
    csv_cache: Optional[CsvCache] = None,
) -> bool:
    """
    Sync result row from output/pshg_results.csv into record.metadata.
    Always refreshes value when the CSV row exists (supports re-process).
    Returns True when value metadata was set.
    """
    csv_path = pshg_results_csv_path(rec.asc_path)
    if not os.path.isfile(csv_path):
        if metadata_has_pshg_value(rec):
            rec.processed = True
        return metadata_has_pshg_value(rec)

    row = read_pshg_results_row(rec, csv_cache)
    if not row:
        return metadata_has_pshg_value(rec)

    updated = False
    val = row.get("value") or row.get("Result")
    if val:
        rec.metadata["value"] = val
        rec.processed = True
        updated = True
    for key, value in row.items():
        if key in ("value", "Result"):
            continue
        if key and value and key not in rec.metadata:
            rec.metadata[key] = value
    return updated or metadata_has_pshg_value(rec)


def apply_pshg_results_batch(
    records: Sequence[AscRecord],
    csv_cache: Optional[CsvCache] = None,
) -> None:
    """Apply CSV rows to records, reading each results file at most once."""
    cache: CsvCache = {} if csv_cache is None else csv_cache
    for rec in records:
        apply_pshg_results_to_record(rec, cache)


def ensure_pshg_value_metadata(
    records: Sequence[AscRecord],
    csv_cache: Optional[CsvCache] = None,
) -> int:
    """Fill missing value metadata only; returns count of records updated."""
    cache: CsvCache = {} if csv_cache is None else csv_cache
    updated = 0
    for rec in records:
        if metadata_has_pshg_value(rec):
            rec.processed = True
            continue
        before = metadata_has_pshg_value(rec)
        apply_pshg_results_to_record(rec, cache)
        if not before and metadata_has_pshg_value(rec):
            updated += 1
    return updated
