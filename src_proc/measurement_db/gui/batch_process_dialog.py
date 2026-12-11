"""Batch processing for multiple .asc records."""

from __future__ import annotations

import os
import traceback
from typing import Any, Dict, List, Optional

from PyQt6.QtCore import QThread, pyqtSignal
from PyQt6.QtWidgets import (
    QCheckBox,
    QComboBox,
    QDialog,
    QDialogButtonBox,
    QDoubleSpinBox,
    QFormLayout,
    QLabel,
    QMessageBox,
    QSpinBox,
    QVBoxLayout,
)

from ..asc_parser import asc_stem, extract_timestamp_stem
from ..cache_manager import load_processing_params, processing_params_path, save_processing_params
from ..models import AscRecord, MeasCategory, ScanCache
from ..pshg_pipeline import default_params as pshg_defaults, process_pshg_single
from ..preset_utils import effective_shg_orientation, get_rotation, merge_preset_params, rotation_label
from ..pshg_results_utils import apply_pshg_results_to_record, pshg_record_has_value
from ..pshg_pump_background import configure_pump_background_params, pump_records_for_signal_session
from ..scope_utils import pshg_params_base_for_record, pshg_roi_scope_key_for_record
from ..rashg_pipeline import default_params as rashg_defaults, pick_roi_opencv, process_rashg
from ..shg_imaging_pipeline import default_params as shg_defaults, pick_roi_opencv as pick_shg_roi, process_shg_imaging


class BatchProcessWorker(QThread):
    progress = pyqtSignal(int, int, str)
    finished_ok = pyqtSignal(str)
    failed = pyqtSignal(str)
    log_line = pyqtSignal(str)

    def __init__(
        self,
        category: MeasCategory,
        records: List[AscRecord],
        params: Dict[str, Any],
        reselect_roi: bool = False,
        skip_processed: bool = False,
        cache: Optional[ScanCache] = None,
        method_group: Optional[List] = None,
    ) -> None:
        super().__init__()
        self.category = category
        self.records = records
        self.params = params
        self.reselect_roi = reselect_roi
        self.skip_processed = skip_processed
        self.cache = cache
        self.method_group = method_group

    def run(self) -> None:
        try:
            out_dirs: List[str] = []
            total = len(self.records)
            folder_rois: Dict[str, Any] = {}
            for i, rec in enumerate(self.records, start=1):
                if self.skip_processed and (
                    rec.processed
                    or (self.category == MeasCategory.PSHG and pshg_record_has_value(rec))
                ):
                    continue
                self.progress.emit(i, total, os.path.basename(rec.asc_path))
                params = dict(self.params)
                log_lines: List[str] = []

                def log_fn(msg: str, _lines=log_lines) -> None:
                    _lines.append(msg)

                if self.category == MeasCategory.RASHG:
                    result = process_rashg(
                        rec.asc_path,
                        params=params,
                        reselect_roi=self.reselect_roi and i == 1,
                        log_fn=log_fn,
                    )
                elif self.category == MeasCategory.PSHG:
                    method_group = getattr(self, "method_group", None)
                    if self.cache:
                        scope = pshg_roi_scope_key_for_record(
                            self.cache, rec, method_group=method_group
                        )
                    else:
                        scope = os.path.dirname(os.path.abspath(rec.asc_path))
                    if scope in folder_rois:
                        params["roi_rect"] = folder_rois[scope]
                        reselect = False
                    else:
                        reselect = self.reselect_roi
                    if self.params.get("use_pump_background") and self.cache:
                        log_msg = configure_pump_background_params(
                            self.cache, rec, params, use=True
                        )
                        if log_msg:
                            self.log_line.emit(log_msg)
                    result = process_pshg_single(
                        rec.asc_path,
                        metadata=rec.metadata,
                        params=params,
                        reselect_roi=reselect,
                        log_fn=log_fn,
                        cache=self.cache,
                    )
                    if result.get("roi_rect") is not None:
                        folder_rois[scope] = result["roi_rect"]
                elif self.category == MeasCategory.SHG_IMAGING:
                    result = process_shg_imaging(
                        rec.asc_path,
                        params=params,
                        reselect_roi=self.reselect_roi and i == 1,
                        log_fn=log_fn,
                    )
                else:
                    raise ValueError(f"Unsupported category: {self.category}")

                rec.processed = True
                if self.category == MeasCategory.PSHG:
                    apply_pshg_results_to_record(rec)
                out_dir = result.get("output_dir", "")
                if out_dir:
                    out_dirs.append(out_dir)

            primary = out_dirs[0] if out_dirs else os.path.dirname(self.records[0].asc_path)
            self.finished_ok.emit(primary)
        except Exception as e:
            self.failed.emit(f"{e}\n{traceback.format_exc()}")


class BatchProcessDialog(QDialog):
    def __init__(
        self,
        category: MeasCategory,
        records: List[AscRecord],
        cache: Optional[ScanCache] = None,
        parent=None,
    ) -> None:
        super().__init__(parent)
        self.category = category
        self.records = records
        self.cache = cache
        self.output_dir = ""
        self._saved_params: Dict[str, Any] = {}
        self.setWindowTitle(f"Batch process — {category.value}")
        self.setMinimumSize(500, 420)
        self._build_ui()
        self._load_saved()

    def _params_path(self) -> str:
        if self.records:
            first = self.records[0]
            if self.category == MeasCategory.PSHG and self.cache:
                base = pshg_params_base_for_record(self.cache, first)
            elif self.category == MeasCategory.PSHG:
                base = os.path.dirname(os.path.abspath(first.asc_path))
            else:
                base = first.folder_path
            return processing_params_path(base, self.category.value)
        return ""

    def _defaults(self) -> Dict[str, Any]:
        if self.category == MeasCategory.RASHG:
            return rashg_defaults()
        if self.category == MeasCategory.PSHG:
            return pshg_defaults()
        if self.category == MeasCategory.SHG_IMAGING:
            return shg_defaults()
        return {}

    def _build_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.addWidget(QLabel(f"Processing {len(self.records)} file(s)"))
        layout.addWidget(QLabel(f"Rotation preset: {rotation_label(get_rotation(self.cache))}"))
        form = QFormLayout()
        self._fields: Dict[str, Any] = {}
        self._roi_check = QCheckBox(
            "Reselect background ROI (once per session / method folder)"
        )
        self._skip_processed = QCheckBox("Skip already processed records")
        self._skip_processed.setChecked(True)
        layout.addWidget(self._roi_check)
        layout.addWidget(self._skip_processed)

        if self.category == MeasCategory.RASHG:
            self._add_spin(form, "hot_n", "Hot pixel factor", 0.5, 20, 3.0, float)
            self._add_spin(form, "blur_sigma", "Blur sigma", 0, 10, 1.2, float)
            self._add_spin(form, "noise_level", "Background noise level (x)", 0.0, 10, 1.1, float)
        elif self.category == MeasCategory.PSHG:
            self._add_spin(form, "threshold", "Preprocess threshold", 0, 1e9, 650000, float)
            self._add_spin(form, "noise_level", "Noise level (x)", 0.0, 20, 1.0, float)
            self._pump_bg_check = QCheckBox(
                "Subtract pump-labeled session background (match analyzer, average)"
            )
            form.addRow(self._pump_bg_check)
            has_pumps = False
            if self.cache and self.records:
                pool = pump_records_for_signal_session(self.cache, self.records[0])
                has_pumps = bool(pool)
            self._pump_bg_check.setEnabled(has_pumps)
            parent = self.parent()
            if parent is not None and hasattr(parent, "_pump_bg_check"):
                if parent._pump_bg_check.isChecked() and has_pumps:
                    self._pump_bg_check.setChecked(True)
        elif self.category == MeasCategory.SHG_IMAGING:
            self._add_spin(form, "threshold", "Despike threshold", 0, 1e9, 5000, float)
            self._add_spin(form, "despike_n", "Despike passes (nxn)", 1, 10, 3, int)
            self._roi_scale = QCheckBox("ROI-adaptive color scale")
            self._roi_scale.setChecked(True)
            form.addRow(self._roi_scale)
            self._bg_check = QCheckBox("Subtract background: (A − B) / B")
            form.addRow(self._bg_check)
            self._bg_combo = QComboBox()
            for rec in self.records:
                label = rec.label or rec.timestamp or asc_stem(rec.asc_path)
                self._bg_combo.addItem(label, rec.asc_path)
            form.addRow("Background row", self._bg_combo)
            self._bg_check.toggled.connect(self._bg_combo.setEnabled)
            self._bg_combo.setEnabled(False)

        layout.addLayout(form)
        self._status = QLabel("")
        self._status.setWordWrap(True)
        layout.addWidget(self._status)

        buttons = QDialogButtonBox(
            QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel
        )
        buttons.accepted.connect(self._run)
        buttons.rejected.connect(self.reject)
        layout.addWidget(buttons)

    def _add_spin(self, form, key, label, lo, hi, default, typ):
        if typ is float:
            w = QDoubleSpinBox()
            w.setRange(lo, hi)
            w.setDecimals(3)
            w.setValue(default)
        else:
            w = QSpinBox()
            w.setRange(int(lo), int(hi))
            w.setValue(int(default))
        form.addRow(label, w)
        self._fields[key] = w

    def _load_saved(self) -> None:
        saved = load_processing_params(self._params_path())
        self._saved_params = {k: v for k, v in saved.items() if v is not None}
        d = self._defaults()
        d.update(self._saved_params)
        for key, widget in self._fields.items():
            if key not in d:
                continue
            val = d[key]
            if val is None:
                continue
            try:
                if isinstance(widget, QDoubleSpinBox):
                    widget.setValue(float(val))
                elif isinstance(widget, QSpinBox):
                    widget.setValue(int(val))
            except (TypeError, ValueError):
                continue

    def _collect_params(self) -> Dict[str, Any]:
        p = self._defaults()
        p.update(self._saved_params)
        for key, widget in self._fields.items():
            if isinstance(widget, (QDoubleSpinBox, QSpinBox)):
                p[key] = widget.value()
        if self.category == MeasCategory.SHG_IMAGING:
            if hasattr(self, "_roi_scale"):
                p["use_roi_scale"] = self._roi_scale.isChecked()
            if hasattr(self, "_bg_check") and self._bg_check.isChecked():
                p["background_asc"] = self._bg_combo.currentData()
            else:
                p["background_asc"] = ""
        p = merge_preset_params(self.cache, p)
        if self.category == MeasCategory.PSHG and self.parent() is not None:
            parent = self.parent()
            if hasattr(parent, "_selected_pshg_roi_rect"):
                roi = parent._selected_pshg_roi_rect()
                if roi is not None:
                    p["roi_rect"] = roi
        if self.category == MeasCategory.PSHG and hasattr(self, "_pump_bg_check"):
            configure_pump_background_params(
                self.cache,
                self.records[0] if self.records else AscRecord(asc_path="", metadata={}),
                p,
                use=self._pump_bg_check.isChecked() and bool(self.cache),
            )
        return p

    def _params_for_save(self, params: Dict[str, Any]) -> Dict[str, Any]:
        return {k: v for k, v in params.items() if k != "preset_rotation"}

    def _run_roi_first(self, params: Dict[str, Any]) -> bool:
        if not self._roi_check.isChecked() or not self.records:
            return True
        try:
            first = self.records[0].asc_path
            if self.category == MeasCategory.RASHG:
                pick_roi_opencv(
                    first,
                    params.get("hot_n", 3.0),
                    params.get("blur_sigma", 1.2),
                    params.get("orientation", "none"),
                    bool(params.get("horizontal_flip")),
                )
            elif self.category == MeasCategory.SHG_IMAGING:
                pick_shg_roi(
                    first,
                    rotation=effective_shg_orientation(self.cache, params),
                )
            return True
        except Exception as e:
            QMessageBox.critical(self, "ROI Error", str(e))
            return False

    def _run(self) -> None:
        params = self._collect_params()
        if not self._run_roi_first(params):
            return
        save_processing_params(self._params_path(), self._params_for_save(params))
        self._status.setText("Processing…")

        method_group = None
        parent = self.parent()
        if parent is not None and getattr(parent, "_method_group", None):
            method_group = parent._method_group

        self._worker = BatchProcessWorker(
            self.category,
            self.records,
            params,
            reselect_roi=self._roi_check.isChecked(),
            skip_processed=self._skip_processed.isChecked(),
            cache=self.cache,
            method_group=method_group,
        )
        self._worker.progress.connect(
            lambda i, t, name: self._status.setText(f"[{i}/{t}] {name}")
        )
        self._worker.log_line.connect(self._on_worker_log)
        self._worker.finished_ok.connect(self._on_done)
        self._worker.failed.connect(self._on_fail)
        self._worker.start()

    def _on_worker_log(self, msg: str) -> None:
        parent = self.parent()
        if parent is not None and hasattr(parent, "_append_log"):
            parent._append_log(msg)

    def _on_done(self, out_dir: str) -> None:
        self.output_dir = out_dir
        self.accept()

    def _on_fail(self, msg: str) -> None:
        QMessageBox.critical(self, "Batch process", msg[:2000])
        self._status.setText("Failed.")
