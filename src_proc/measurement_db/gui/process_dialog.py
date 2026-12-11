"""Processing parameter panels and worker threads."""

from __future__ import annotations

import os
import traceback
from typing import Any, Dict, Optional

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

from ..cache_manager import load_processing_params, processing_params_path, save_processing_params
from ..models import MeasCategory, ScanCache, AscRecord
from ..asc_parser import extract_timestamp_stem
from ..pshg_pump_background import configure_pump_background_params, pump_records_for_signal_session
from ..pshg_pipeline import (
    default_params as pshg_defaults,
    pick_pshg_roi_from_asc,
    pick_pshg_roi_from_folder,
    process_pshg_folder,
    process_pshg_single,
)
from ..preset_utils import (
    effective_shg_orientation,
    get_rotation,
    merge_preset_params,
    rotation_label,
)
from ..rashg_pipeline import default_params as rashg_defaults, pick_roi_opencv, process_rashg
from ..scope_utils import pshg_params_base_for_asc_path
from ..shg_imaging_pipeline import default_params as shg_defaults, pick_roi_opencv as pick_shg_roi, process_shg_imaging


class ProcessWorker(QThread):
    finished_ok = pyqtSignal(dict)
    failed = pyqtSignal(str)
    log = pyqtSignal(str)

    def __init__(
        self,
        category: MeasCategory,
        target_path: str,
        params: Dict[str, Any],
        is_folder: bool,
        metadata: Optional[Dict[str, Any]] = None,
        cache: Optional[ScanCache] = None,
    ) -> None:
        super().__init__()
        self.category = category
        self.target_path = target_path
        self.params = params
        self.is_folder = is_folder
        self.metadata = metadata or {}
        self.cache = cache

    def run(self) -> None:
        try:
            log_fn = lambda m: self.log.emit(m)
            if self.category == MeasCategory.RASHG:
                result = process_rashg(
                    self.target_path,
                    params=self.params,
                    reselect_roi=False,
                    log_fn=log_fn,
                )
            elif self.category == MeasCategory.PSHG:
                if self.target_path.lower().endswith(".asc"):
                    result = process_pshg_single(
                        self.target_path,
                        metadata=self.metadata,
                        params=self.params,
                        reselect_roi=False,
                        log_fn=log_fn,
                        cache=self.cache,
                    )
                else:
                    result = process_pshg_folder(
                        self.target_path,
                        params=self.params,
                        reselect_roi=False,
                        log_fn=log_fn,
                    )
            elif self.category == MeasCategory.SHG_IMAGING:
                result = process_shg_imaging(
                    self.target_path,
                    params=self.params,
                    reselect_roi=False,
                    log_fn=log_fn,
                )
            else:
                raise ValueError(f"Unsupported category: {self.category}")
            self.finished_ok.emit(result)
        except Exception as e:
            self.failed.emit(f"{e}\n{traceback.format_exc()}")


class ProcessDialog(QDialog):
    """Modal dialog for processing parameters."""

    def __init__(
        self,
        category: MeasCategory,
        target_path: str,
        is_folder: bool = False,
        metadata: Optional[Dict[str, Any]] = None,
        cache: Optional[ScanCache] = None,
        signal_record: Optional[AscRecord] = None,
        parent=None,
    ) -> None:
        super().__init__(parent)
        self.category = category
        self.target_path = target_path
        self.is_folder = is_folder
        self.metadata = metadata or {}
        self.cache = cache
        self.signal_record = signal_record
        self.result_data: Optional[Dict[str, Any]] = None
        self._saved_params: Dict[str, Any] = {}
        self.setWindowTitle(f"Process - {category.value}")
        self.setMinimumSize(480, 400)
        self.resize(520, 440)
        self._build_ui()
        self._load_saved()

    def _defaults(self) -> Dict[str, Any]:
        if self.category == MeasCategory.RASHG:
            return rashg_defaults()
        if self.category == MeasCategory.PSHG:
            return pshg_defaults()
        if self.category == MeasCategory.SHG_IMAGING:
            return shg_defaults()
        return {}

    def _params_path(self) -> str:
        if (
            self.category == MeasCategory.PSHG
            and self.target_path.lower().endswith(".asc")
            and self.cache
        ):
            return processing_params_path(
                pshg_params_base_for_asc_path(self.cache, self.target_path),
                self.category.value,
            )
        if self.category == MeasCategory.PSHG and self.target_path.lower().endswith(".asc"):
            return processing_params_path(
                os.path.dirname(os.path.abspath(self.target_path)),
                self.category.value,
            )
        return processing_params_path(self.target_path, self.category.value)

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
                elif isinstance(widget, QCheckBox):
                    widget.setChecked(bool(val))
            except (TypeError, ValueError):
                continue
        if self.category == MeasCategory.SHG_IMAGING and hasattr(self, "_bg_path"):
            self._bg_path.setText(str(d.get("background_asc", "")))
            self._bg_check.setChecked(bool(d.get("background_asc", "")))
        if self.category == MeasCategory.RASHG:
            if hasattr(self, "_horizontal_flip"):
                self._horizontal_flip.setChecked(bool(d.get("horizontal_flip", False)))

    def _build_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.addWidget(QLabel(f"Target: {os.path.basename(self.target_path)}"))
        layout.addWidget(
            QLabel(f"Rotation preset: {rotation_label(get_rotation(self.cache))}")
        )
        form = QFormLayout()
        self._fields: Dict[str, Any] = {}
        self._roi_check = QCheckBox("Reselect ROI interactively")
        layout.addWidget(self._roi_check)

        if self.category == MeasCategory.RASHG:
            self._add_spin(form, "hot_n", "Hot pixel factor", 0.5, 20, 3.0, float)
            self._add_spin(form, "blur_sigma", "Blur sigma", 0, 10, 1.2, float)
            self._add_spin(form, "peak_ratio", "Weak peak ratio", 0.01, 1, 0.5, float)
            self._add_spin(form, "dr", "Band half-width", 1, 50, 5, int)
            self._add_spin(form, "thr_n", "Noise threshold (n*std)", 0.1, 20, 3.0, float)
            self._add_spin(form, "noise_level", "Background noise level (x)", 0.0, 10, 1.1, float)
            self._horizontal_flip = QCheckBox("Horizontal flip")
            form.addRow(self._horizontal_flip)
        elif self.category == MeasCategory.PSHG:
            self._roi_check.setText("Reselect background ROI")
            self._add_spin(form, "threshold", "Preprocess threshold", 0, 1e9, 650000, float)
            self._add_spin(form, "hot_spot_size", "Hot spot size", 0, 50, 5, int)
            self._add_spin(form, "hot_spot_ratio", "Hot spot ratio", 0.1, 50, 5.0, float)
            self._add_spin(form, "mad_k", "MAD k", 0.1, 20, 3.0, float)
            self._add_spin(form, "noise_level", "Noise level (x)", 0.0, 20, 1.0, float)
            self._pump_bg_check = QCheckBox(
                "Subtract pump-labeled session background (match analyzer, average)"
            )
            form.addRow(self._pump_bg_check)
            has_pumps = False
            if self.cache and self.signal_record is not None:
                pool = pump_records_for_signal_session(self.cache, self.signal_record)
                has_pumps = bool(pool)
            elif self.cache:
                pool = pump_records_for_signal_session(
                    self.cache,
                    AscRecord(asc_path=self.target_path, metadata=dict(self.metadata)),
                )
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
            from PyQt6.QtWidgets import QLineEdit

            self._bg_path = QLineEdit()
            self._bg_path.setPlaceholderText("Background .asc path (optional)")
            form.addRow("Background file", self._bg_path)
            self._bg_check.toggled.connect(self._bg_path.setEnabled)
            self._bg_path.setEnabled(False)

        layout.addLayout(form)
        self._log = QLabel("")
        self._log.setWordWrap(True)
        layout.addWidget(self._log)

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

    def _collect_params(self) -> Dict[str, Any]:
        p = self._defaults()
        p.update(self._saved_params)
        for key, widget in self._fields.items():
            if isinstance(widget, (QDoubleSpinBox, QSpinBox)):
                p[key] = widget.value()
        if self.category == MeasCategory.SHG_IMAGING and hasattr(self, "_roi_scale"):
            p["use_roi_scale"] = self._roi_scale.isChecked()
            if hasattr(self, "_bg_check") and self._bg_check.isChecked():
                p["background_asc"] = self._bg_path.text().strip()
            else:
                p["background_asc"] = ""
        if self.category == MeasCategory.RASHG:
            if hasattr(self, "_horizontal_flip"):
                p["horizontal_flip"] = self._horizontal_flip.isChecked()
        if self.category == MeasCategory.PSHG and hasattr(self, "_pump_bg_check"):
            self._apply_pump_background_params(p)
            parent = self.parent()
            if parent is not None and hasattr(parent, "_selected_pshg_roi_rect"):
                roi = parent._selected_pshg_roi_rect()
                if roi is not None:
                    p["roi_rect"] = roi
        return merge_preset_params(self.cache, p)

    def _apply_pump_background_params(self, p: Dict[str, Any]) -> None:
        if not self.cache:
            p.pop("use_pump_background", None)
            p.pop("pump_background_asc", None)
            p.pop("pump_background_asc_paths", None)
            p.pop("pump_background_timestamp", None)
            return
        use = hasattr(self, "_pump_bg_check") and self._pump_bg_check.isChecked()
        if not use:
            configure_pump_background_params(
                self.cache,
                AscRecord(asc_path=self.target_path, metadata=dict(self.metadata)),
                p,
                use=False,
            )
            return
        if not self.target_path.lower().endswith(".asc"):
            return
        signal_rec = self.signal_record
        if signal_rec is None:
            signal_rec = AscRecord(
                asc_path=self.target_path,
                metadata=dict(self.metadata),
            )
        configure_pump_background_params(self.cache, signal_rec, p, use=True)

    def _params_for_save(self, params: Dict[str, Any]) -> Dict[str, Any]:
        return {k: v for k, v in params.items() if k != "preset_rotation"}

    def _run_roi_on_main_thread(self, params: Dict[str, Any]) -> bool:
        """OpenCV ROI must run on the GUI thread."""
        if not self._roi_check.isChecked():
            return True
        try:
            if self.category == MeasCategory.RASHG:
                pick_roi_opencv(
                    self.target_path,
                    params.get("hot_n", 3.0),
                    params.get("blur_sigma", 1.2),
                    params.get("orientation", "none"),
                    bool(params.get("horizontal_flip")),
                )
            elif self.category == MeasCategory.PSHG:
                rot = params.get("preset_rotation", "none")
                if self.target_path.lower().endswith(".asc"):
                    roi = pick_pshg_roi_from_asc(self.target_path, rotation=rot)
                else:
                    roi = pick_pshg_roi_from_folder(self.target_path, rotation=rot)
                params["roi_rect"] = roi
                parent = self.parent()
                if parent is not None and hasattr(parent, "register_pshg_roi_from_pick"):
                    parent.register_pshg_roi_from_pick(self.target_path, self.metadata, roi)
            elif self.category == MeasCategory.SHG_IMAGING:
                pick_shg_roi(
                    self.target_path,
                    rotation=effective_shg_orientation(self.cache, params),
                )
            return True
        except Exception as e:
            QMessageBox.critical(self, "ROI Error", str(e))
            return False

    def _run(self) -> None:
        params = self._collect_params()
        if not self._run_roi_on_main_thread(params):
            return
        save_processing_params(self._params_path(), self._params_for_save(params))

        self._buttons = self.findChild(QDialogButtonBox)
        if self._buttons:
            self._buttons.setEnabled(False)
        self._log.setText("Processing...")

        self._worker = ProcessWorker(
            self.category,
            self.target_path,
            params,
            self.is_folder,
            metadata=self.metadata,
            cache=self.cache,
        )
        self._worker.log.connect(lambda m: self._log.setText(m))
        self._worker.finished_ok.connect(self._on_done)
        self._worker.failed.connect(self._on_fail)
        self._worker.start()

    def _on_done(self, data: dict) -> None:
        self.result_data = data
        self.accept()

    def _on_fail(self, msg: str) -> None:
        if self._buttons:
            self._buttons.setEnabled(True)
        QMessageBox.critical(self, "Error", msg[:2000])
