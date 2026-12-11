# Measurement DB — Data Storage & Read/Write Contract

This document defines **where data lives**, **who writes it**, and **how the GUI reads it**.
Keep this file updated when storage paths or semantics change.

## 1. Index cache (sessions / methods / records)

| Item | Path | Writer | Reader |
|------|------|--------|--------|
| Scan index | `{data_root}/.measurement_db_cache.json` | `scanner.scan_root`, `save_cache` | `load_cache`, `MainWindow` |

- `AscRecord.metadata` holds display fields including **`value`** after PSHG processing.
- `AscRecord.processed` is a UI flag; persisted in the index cache.
- **After re-process**: always call `apply_pshg_results_to_record(rec)` so `metadata["value"]` is refreshed from CSV, then `save_cache`.

## 2. PSHG results (per method folder)

| Item | Path | Writer | Reader |
|------|------|--------|--------|
| Integrated values | `{method_folder}/output/pshg_results.csv` | `process_pshg_single` → `_upsert_results_csv` | `read_pshg_results_row`, `apply_pshg_results_to_record` |

- One CSV per **method folder** (all `.asc` in that folder share it).
- Row key: `Timestamp` stem (ignores suffix after `YYYYMMDD_HHMMSS`).
- **`value` column** is the authoritative numeric result on disk.
- `apply_pshg_results_to_record` **always overwrites** `metadata["value"]` when the CSV row exists (supports re-process).

## 3. PSHG ROI (global, single store)

| Item | Path | Writer | Reader |
|------|------|--------|--------|
| Global ROI store | `{data_root}/.measurement_db/pshg_roi_store/.pshg_roi_cache.json` | `register_pshg_roi`, `set_selected_pshg_roi`, `clear_all_pshg_roi_store` | `list_pshg_roi_entries`, `get_selected_pshg_roi` |

### JSON shape

```json
{
  "entries": [
    {"timestamp": "20260714_120000", "roi_rect": [r0,c0,r1,c1], "source_folder": "..."}
  ],
  "selected_timestamp": "20260714_120000",
  "selection_cleared": false,
  "entries_cleared": false
}
```

### Rules

- **Only one canonical store** under `pshg_roi_store/`.
- `sync_unified_pshg_roi_cache` runs on **scan** and **first open of PSHG records** — merges legacy per-folder `.pshg_roi_cache.json` once.
- If `entries_cleared: true`, sync **does not** re-import legacy files (user pressed **Clear**).
- **Clear button**: `clear_all_pshg_roi_store` — empties entries, clears selection, sets `entries_cleared`, deletes legacy ROI files under data root.
- **New ROI** from interactive pick: `register_pshg_roi` sets `entries_cleared: false`.
- Processing uses **selected** ROI from global store (`get_selected_pshg_roi`), not per-session copies.

### Legacy files (do not write new ones)

- Old path: `{any_folder}/.pshg_roi_cache.json` — merged on first sync, deleted on Clear.

## 4. Pump background subtraction

| Item | Source | Matching rule |
|------|--------|----------------|
| Pump label | **Session row only** (`date` + `material`, Label = `pump`) | `is_pump_labeled_session` |
| Pump pool | All PSHG `.asc` under pump-labeled sessions | `list_pump_pshg_records` |
| Session match | Signal session ↔ pump session with same `date_str` + `material` | `pump_records_for_signal_session` |
| Analyzer field | **`probe_P_analyzer` only** (not RA/Pump analyzer columns) | `probe_p_analyzer_*` helpers |
| Match tolerance | ±2° after decimal rounding | `ANALYZER_MATCH_TOL` |
| Period | ±360° equivalent (e.g. 370° ↔ 10°) | `_analyzer_periodic_diff_deg` |

- **Do not** mark individual record timestamps or method folders as `pump` for background subtraction.
- Pump folder may contain **many angles**; log shows count per angle: `90°×3, 270°×2`.
- All files matching the signal's `probe_P_analyzer` are **pixel-averaged** before subtraction (`average_asc_signals`).
- Subtraction is **pixel-wise**: `signal_image - mean(background_images)` before ROI integration.

## 5. Processing params (per scope)

| Item | Path |
|------|------|
| PSHG params | `{scope}/.proc_params_P_SHG.json` |

- Scope from `pshg_params_base_for_record` (method folder or cross-session key).
- ROI rect and pump background asc path are injected at run time from GUI state.

## 6. Track single variable

1. Load existing values: `ensure_pshg_value_metadata` (CSV → metadata, no recompute).
2. **Only** records without `value` trigger `process_pshg_single`.
3. Track plots use `metadata["value"]` from already-processed data.
4. To force recompute: use **Process**, not Track.

## 7. UI refresh after Process

1. Worker sets `rec.processed = True` and writes CSV.
2. `apply_pshg_results_to_record(rec)` refreshes `metadata["value"]`.
3. `save_cache` persists to index JSON.
4. `_populate_records(keep_filters=True)` refreshes table.
5. `_refresh_pshg_roi_list()` restores ROI list highlight (list is not wiped).

## 8. Common inconsistencies (avoid)

| Symptom | Cause | Fix |
|---------|-------|-----|
| Re-process but old `value` in table | Early return in `apply_pshg_results_to_record` | Fixed: always read CSV when file exists |
| ROI list repopulates after Clear | `sync` re-imports legacy | `entries_cleared` + delete legacy files |
| ROI highlight lost after Process | `keep_filters` skipped ROI refresh | Refresh ROI list after post-process |
| Wrong pump match | Used `Probe_RA_Analyzer` | Use `probe_P_analyzer` only + ±360° |
| Track re-processes everything | Missing value check | Track only processes records without value |
