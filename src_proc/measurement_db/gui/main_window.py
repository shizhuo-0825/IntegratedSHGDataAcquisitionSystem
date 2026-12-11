"""Main application window — EndNote-style measurement database browser."""

from __future__ import annotations

import os
from enum import Enum
from typing import Dict, List, Optional

import pandas as pd
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure
from PyQt6.QtCore import Qt, QThread, QTimer, pyqtSignal
from PyQt6.QtGui import QAction, QActionGroup, QFont
from PyQt6.QtWidgets import (
    QApplication,
    QCheckBox,
    QComboBox,
    QDialog,
    QDialogButtonBox,
    QFileDialog,
    QFormLayout,
    QHBoxLayout,
    QInputDialog,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QMainWindow,
    QMessageBox,
    QMenu,
    QPushButton,
    QSplitter,
    QSizePolicy,
    QStatusBar,
    QTextEdit,
    QToolBar,
    QVBoxLayout,
    QWidget,
)

from ..cache_manager import (
    cache_path_for_root,
    clear_caches_under,
    collect_selected_folders,
    load_processing_params,
    processing_params_path,
    save_cache,
    save_processing_params,
)
from ..asc_parser import extract_timestamp_stem, timestamp_sort_key
from ..export_utils import (
    collect_result_paths,
    export_images,
    path_is_under,
    pick_primary_result_png,
    result_pngs_for_record,
    format_metadata_value,
    images_to_mp4,
    make_square_mosaic,
)
from ..open_utils import open_folder
from ..record_utils import record_column_label, set_record_column_value, sort_records_by_column
from ..category_utils import effective_category, set_category_override
from ..method_utils import (
    effective_pump_mode,
    effective_temp_dep,
    effective_time_resolve,
    flag_has_override,
    set_method_flags,
)
from ..models import AscRecord, MeasCategory, MethodFolderEntry, PumpMode, ScanCache, SessionEntry
from ..database_utils import read_database_csv
from ..pshg_pipeline import POL_DIFF_COL, default_params as pshg_default_params, process_pshg_single
from ..pshg_results_utils import (
    apply_pshg_results_batch,
    apply_pshg_results_to_record,
    ensure_pshg_value_metadata,
    invalidate_pshg_results_cache,
    metadata_has_pshg_value,
    pshg_record_has_value,
)
from ..pshg_pump_background import (
    configure_pump_background_params,
    pump_labeled_sessions_for_signal,
    pump_records_for_signal_session,
    pump_background_match_log,
    session_display_name,
)
from ..pshg_roi_cache import (
    clear_all_pshg_roi_store,
    clear_selected_pshg_roi,
    get_selected_pshg_roi,
    list_pshg_roi_entries,
    pshg_global_roi_store_dir,
    register_pshg_roi,
    resolve_active_pshg_roi_rect,
    roi_entry_for_timestamp,
    roi_rect_from_entry,
    set_selected_pshg_roi,
    sync_unified_pshg_roi_cache,
)
from ..preset_utils import merge_preset_params
from ..track_single_utils import (
    build_track_plot_series,
    distinguish_polarization_for_var,
    pick_track_variable,
    track_plot_save_path,
    track_record_groups,
)
from ..scanner import rescan_root, scan_root, session_uses_flat_nav
from ..preset_utils import ROTATION_CHOICES, get_rotation, set_rotation
from ..scope_utils import (
    group_methods_by_key,
    merged_session_entries,
    merged_session_ids,
    primary_session,
    records_for_collapse_scope,
)
from .batch_process_dialog import BatchProcessDialog
from .column_filter_table import ColumnFilterTable
from .rashg_crystal_dialog import open_rashg_crystal_dialog
from ..pedal_plot_utils import is_polarization_only_sweep, preferred_polarization_key, uses_pedal_plot
from .collapse_dialog import open_collapse_dialog
from .detail_window import FileDetailWindow
from .preview_window import AscPreviewSession
from .process_dialog import ProcessDialog
from .plot_style import attach_figure_context_menu, is_polarization_axis, save_value_plot_png
from ..pshg_pipeline import pshg_results_csv_path
from .pshg_plot_dialog import MultiCurveDialog, PedalPolarDialog, PshgCurveDialog, PshgPlotDialog
from .rashg_heatmap_dialog import PedalHeatmapDialog, collect_pedal_series
from .result_gallery import ResultGallery


class NavLevel(Enum):
    SESSIONS = "sessions"
    METHODS = "methods"
    RECORDS = "records"


class ScanThread(QThread):
    finished_scan = pyqtSignal(object)
    log_line = pyqtSignal(str)

    def __init__(self, root: str, force: bool = False) -> None:
        super().__init__()
        self.root = root
        self.force = force

    def run(self) -> None:
        fn = lambda m: self.log_line.emit(m)
        if self.force:
            cache = rescan_root(self.root, log_fn=fn)
        else:
            cache = scan_root(self.root, log_fn=fn, use_cache=True)
        save_cache(cache)
        self.finished_scan.emit(cache)


class MethodFlagsDialog(QDialog):
    """Edit time-resolve / temp-dep flags and pump mode for method folders."""

    def __init__(self, entry: MethodFolderEntry, parent=None) -> None:
        super().__init__(parent)
        self.setWindowTitle("Method flags")
        layout = QVBoxLayout(self)
        name = entry.method_info.raw_name if entry.method_info else os.path.basename(entry.folder_path)
        layout.addWidget(QLabel(f"Method folder: {name}"))

        form = QFormLayout()
        self._time_resolve = QCheckBox("Time resolve (Tr)")
        self._time_resolve.setChecked(effective_time_resolve(entry))
        form.addRow(self._time_resolve)

        self._temp_dep = QCheckBox("Temperature dependence (TempDep)")
        self._temp_dep.setChecked(effective_temp_dep(entry))
        form.addRow(self._temp_dep)

        self._pump = QComboBox()
        for pm in PumpMode:
            self._pump.addItem(pm.value, pm)
        current = effective_pump_mode(entry)
        idx = self._pump.findData(current)
        self._pump.setCurrentIndex(idx if idx >= 0 else 0)
        form.addRow("Pump", self._pump)
        layout.addLayout(form)

        buttons = QDialogButtonBox(
            QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel
        )
        buttons.accepted.connect(self.accept)
        buttons.rejected.connect(self.reject)
        layout.addWidget(buttons)

    def values(self) -> tuple:
        return (
            self._time_resolve.isChecked(),
            self._temp_dep.isChecked(),
            self._pump.currentData(),
        )


class MainWindow(QMainWindow):
    """Primary database management window with in-place drill-down navigation."""

    def __init__(self) -> None:
        super().__init__()
        self.cache: Optional[ScanCache] = None
        self._root = ""
        self._nav_level = NavLevel.SESSIONS
        self._current_session: Optional[SessionEntry] = None
        self._current_method: Optional[MethodFolderEntry] = None
        self._method_group: Optional[List[MethodFolderEntry]] = None
        self._method_groups: Dict[str, List[MethodFolderEntry]] = {}
        self._flat_records_mode = False
        self._drr_raw_folder: Optional[str] = None
        self._records_for_view: List[AscRecord] = []
        self._preview: Optional[AscPreviewSession] = None
        self._rotation_actions: Dict[str, QAction] = {}
        self._pshg_roi_synced = False
        self.setWindowTitle("Measurement Database Manager")
        self.resize(1280, 800)
        self._apply_style()
        self._build_ui()
        self._build_menu()
        self._clear_table()

    def _apply_style(self) -> None:
        self.setStyleSheet(
            """
            QMainWindow {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #1e3833, stop:1 #162e2a);
            }
            QToolBar {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #dff0ea, stop:1 #c8e4da);
                border-bottom: 1px solid #9fc7b8; spacing: 6px; padding: 5px;
            }
            QToolBar QLabel { color: #1a3d36; background: transparent; font-weight: 500; }
            QToolBar QPushButton {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #f4fbf8, stop:1 #e0f0ea);
                color: #1a3d36; border: 1px solid #9fc7b8;
                padding: 6px 12px; border-radius: 4px;
            }
            QToolBar QPushButton:hover {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #ffffff, stop:1 #eaf6f1);
            }
            QMenuBar {
                background: #1c3330; color: #d4ebe6;
            }
            QMenuBar::item:selected { background: #2a4540; }
            QMenu {
                background: #243d38; color: #e8f4f1; border: 1px solid #3d5c56;
            }
            QMenu::item:selected { background: #3a6b62; }
            #contentPanel {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #1a322e, stop:1 #142824);
            }
            #contentPanel QLabel { color: #d4ebe6; background: transparent; }
            #contentPanel QLabel#hintLabel { color: #8fb5ad; font-size: 11px; }
            QTableWidget {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #f2faf7, stop:1 #e3f2ec);
                color: #1a3d36;
                gridline-color: #b8d4c8;
                alternate-background-color: #eaf4ef;
                border: 1px solid #a8cfc0;
                selection-background-color: #6aab98;
                selection-color: #ffffff;
            }
            QHeaderView::section {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #d4ebe3, stop:1 #bdd9cf);
                color: #1a3d36; padding: 6px; font-weight: 600; border: none;
                border-right: 1px solid #a8cfc0;
            }
            QPushButton#actionBtn {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #5a9d8a, stop:1 #468574);
                color: #ffffff; border: 1px solid #3d7264;
                padding: 6px 14px; border-radius: 4px;
            }
            QPushButton#actionBtn:hover {
                background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                    stop:0 #6aab98, stop:1 #509182);
            }
            QTextEdit {
                background: #152622; color: #b8d4ce;
                font-family: Consolas; font-size: 11px;
                border: 1px solid #3d5c56;
            }
            QStatusBar {
                background: #1c3330; color: #b8d4ce;
            }
            QSplitter::handle { background: #4a7268; width: 3px; }
            """
        )

    def _build_menu(self) -> None:
        mb = self.menuBar()
        file_m = mb.addMenu("&File")
        file_m.addAction("Select Data Folder…", self._pick_folder)
        file_m.addAction("Rescan", lambda: self._start_scan(force=True))
        file_m.addSeparator()
        file_m.addAction("Exit", self.close)

        preset_m = mb.addMenu("&Preset")
        rot_m = preset_m.addMenu("Rotation")
        self._rotation_group = QActionGroup(self)
        self._rotation_group.setExclusive(True)
        for label, value in ROTATION_CHOICES:
            act = QAction(label, self)
            act.setCheckable(True)
            act.setData(value)
            self._rotation_group.addAction(act)
            rot_m.addAction(act)
            self._rotation_actions[value] = act
            act.triggered.connect(
                lambda checked, mode=value: checked and self._apply_rotation_preset(mode)
            )
        self._sync_rotation_menu()

        view_m = mb.addMenu("&View")
        view_m.addAction("Back", self._nav_back)
        view_m.addAction("Show hidden entries", self._toggle_hidden)
        view_m.addAction("Select all visible", self._select_all_visible)

        batch_m = mb.addMenu("&Batch")
        batch_m.addAction("Process selected…", self._batch_process)
        batch_m.addSeparator()
        batch_m.addAction("RA SHG crystal analysis…", self._rashg_crystal_analysis)
        batch_m.addSeparator()
        batch_m.addAction("Export selected results…", self._batch_export)
        batch_m.addAction("Create mosaic…", self._batch_mosaic)
        batch_m.addAction("Create MP4…", self._batch_mp4)
        batch_m.addAction("Heatmap…", self._batch_pedal_heatmap)

    def _sync_rotation_menu(self) -> None:
        mode = get_rotation(self.cache)
        for value, act in self._rotation_actions.items():
            blocked = act.blockSignals(True)
            act.setChecked(value == mode)
            act.blockSignals(blocked)

    def _apply_rotation_preset(self, mode: str) -> None:
        if not self.cache:
            QMessageBox.information(
                self,
                "Preset",
                "Select a data folder first.",
            )
            self._sync_rotation_menu()
            return
        set_rotation(self.cache, mode)
        save_cache(self.cache)
        self._sync_rotation_menu()

    def _build_ui(self) -> None:
        tb = QToolBar("Main")
        tb.setMovable(False)
        self.addToolBar(tb)

        self._folder_label = QLabel("No folder selected")
        self._folder_label.setMinimumWidth(320)
        tb.addWidget(self._folder_label)

        self._back_btn = QPushButton("← Back")
        self._back_btn.clicked.connect(self._nav_back)
        self._back_btn.setEnabled(False)
        tb.addWidget(self._back_btn)

        for text, slot in [
            ("Browse…", self._pick_folder),
            ("Rescan", lambda: self._start_scan(force=True)),
            ("Merge selected", self._merge_selected),
            ("Unmerge", self._unmerge_selected),
            ("Hide selected", self._hide_selected),
            ("Set method flags…", self._set_method_flags),
            ("Decimals −", lambda: self._adjust_column_decimals(-1)),
            ("Decimals +", lambda: self._adjust_column_decimals(1)),
            ("Clear cache", self._clear_selected_cache),
        ]:
            btn = QPushButton(text)
            btn.clicked.connect(slot)
            tb.addWidget(btn)

        central = QWidget()
        self.setCentralWidget(central)
        root_layout = QVBoxLayout(central)

        splitter = QSplitter(Qt.Orientation.Horizontal)

        left = QWidget()
        left.setObjectName("contentPanel")
        left_layout = QVBoxLayout(left)
        left_layout.setContentsMargins(0, 0, 0, 0)

        nav_row = QHBoxLayout()
        self._list_title = QLabel("Sessions")
        self._list_title.setStyleSheet("font-weight: 600; font-size: 13px;")
        nav_row.addWidget(self._list_title)
        nav_row.addStretch()
        left_layout.addLayout(nav_row)

        hint = QLabel(
            "Row header → select row; column header → select column. "
            "Double-click a cell to edit; multi-row + one column → right-click bulk set. "
            "Set session Label to «pump» (date+material row) for pump background pool. "
            "Matching uses same session identity + probe_P_analyzer (averaged). "
            "Batch / Process use row selection only."
        )
        hint.setObjectName("hintLabel")
        hint.setWordWrap(True)
        left_layout.addWidget(hint)

        content_split = QSplitter(Qt.Orientation.Horizontal)
        content_split.setChildrenCollapsible(False)

        gallery_panel = QWidget()
        self._gallery_panel = gallery_panel
        gallery_panel.setFixedWidth(180)
        gallery_layout = QVBoxLayout(gallery_panel)
        gallery_layout.setContentsMargins(0, 0, 0, 0)
        self._gallery_label = QLabel("Data preview")
        self._gallery_label.setStyleSheet("font-weight: 600;")
        self._gallery_label.setVisible(False)
        gallery_layout.addWidget(self._gallery_label)
        self._gallery = ResultGallery()
        self._gallery.setVisible(False)
        self._gallery.setSizePolicy(
            QSizePolicy.Policy.Fixed, QSizePolicy.Policy.Expanding
        )
        gallery_layout.addWidget(self._gallery, 1)
        content_split.addWidget(gallery_panel)

        table_panel = QWidget()
        table_panel.setSizePolicy(
            QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding
        )
        table_layout = QVBoxLayout(table_panel)
        table_layout.setContentsMargins(0, 0, 0, 0)

        self._table = ColumnFilterTable()
        self._table.setAlternatingRowColors(True)
        self._table.setSortingEnabled(True)
        self._table.setSizePolicy(
            QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding
        )
        self._table.cellDoubleClicked.connect(self._on_double_click)
        self._table.context_menu_requested.connect(self._on_cell_context_menu)
        self._table.itemSelectionChanged.connect(self._on_selection_changed)
        table_layout.addWidget(self._table, 1)

        self._action_row = QHBoxLayout()
        self._preview_btn = QPushButton("Preview")
        self._process_btn = QPushButton("Process")
        self._track_btn = QPushButton("Track single variable")
        self._plot_pshg_btn = QPushButton("Plot PSHG…")
        self._preview_btn.clicked.connect(self._preview_selected)
        self._process_btn.clicked.connect(self._process_selected)
        self._track_btn.clicked.connect(self._track_single_variable)
        self._plot_pshg_btn.clicked.connect(self._plot_pshg_results)
        for b in (self._preview_btn, self._process_btn, self._track_btn, self._plot_pshg_btn):
            b.setObjectName("actionBtn")
            b.setVisible(False)
            self._action_row.addWidget(b)
        table_layout.addLayout(self._action_row)
        content_split.addWidget(table_panel)
        content_split.setStretchFactor(0, 0)
        content_split.setStretchFactor(1, 1)
        content_split.setSizes([180, 1200])

        left_layout.addWidget(content_split, 1)
        splitter.addWidget(left)

        right = QWidget()
        right.setObjectName("contentPanel")
        right.setMaximumWidth(380)
        right_layout = QVBoxLayout(right)
        right_layout.addWidget(QLabel("Notes / Selection"))
        self._notes = QTextEdit()
        self._notes.setReadOnly(True)
        self._notes.setMaximumHeight(120)
        right_layout.addWidget(self._notes)

        self._pshg_roi_label = QLabel("PSHG ROI")
        self._pshg_roi_label.setStyleSheet("font-weight: 600;")
        right_layout.addWidget(self._pshg_roi_label)
        roi_row = QHBoxLayout()
        self._pshg_roi_list = QListWidget()
        self._pshg_roi_list.setMaximumHeight(88)
        self._pshg_roi_list.setSelectionMode(QListWidget.SelectionMode.SingleSelection)
        self._pshg_roi_list.itemSelectionChanged.connect(self._on_pshg_roi_selection_changed)
        roi_row.addWidget(self._pshg_roi_list, 1)
        self._pshg_roi_clear_btn = QPushButton("Clear")
        self._pshg_roi_clear_btn.setMaximumWidth(56)
        self._pshg_roi_clear_btn.setToolTip("Clear all ROI entries and selection (global store + legacy files)")
        self._pshg_roi_clear_btn.clicked.connect(self._clear_pshg_roi_selection)
        roi_row.addWidget(self._pshg_roi_clear_btn)
        right_layout.addLayout(roi_row)

        self._pump_bg_label = QLabel("Pump background")
        self._pump_bg_label.setStyleSheet("font-weight: 600;")
        right_layout.addWidget(self._pump_bg_label)
        self._pump_bg_check = QCheckBox(
            "Subtract pump-labeled session background (match analyzer ±2°, average)"
        )
        right_layout.addWidget(self._pump_bg_check)
        self._pump_bg_status = QLabel("")
        self._pump_bg_status.setObjectName("hintLabel")
        self._pump_bg_status.setWordWrap(True)
        right_layout.addWidget(self._pump_bg_status)

        right_layout.addWidget(QLabel("Log"))
        self._log = QTextEdit()
        self._log.setReadOnly(True)
        self._log.setPlaceholderText("Scan / process log")
        right_layout.addWidget(self._log, 1)

        self._pshg_side_panel = right
        splitter.addWidget(right)
        splitter.setStretchFactor(0, 1)
        splitter.setStretchFactor(1, 0)
        splitter.setSizes([1100, 320])

        root_layout.addWidget(splitter, 1)

        sb = QStatusBar()
        self.setStatusBar(sb)
        self._status = sb

    def _pick_folder(self) -> None:
        start = self._root or r"C:\AAASHIZHUO\Data"
        folder = QFileDialog.getExistingDirectory(self, "Select Data Folder", start)
        if folder:
            self._root = os.path.abspath(folder)
            self._folder_label.setText(self._root)
            self._start_scan(force=False)

    def _start_scan(self, force: bool = False) -> None:
        if not self._root:
            QMessageBox.information(self, "Scan", "Select a data folder first.")
            return
        msg = f"{'Rescanning' if force else 'Loading'} {self._root}…"
        self._status.showMessage(msg, 0)
        if hasattr(self, "_log"):
            self._log.append(msg)
        self._scan_thread = ScanThread(self._root, force=force)
        self._scan_thread.log_line.connect(self._on_scan_log_line)
        self._scan_thread.finished_scan.connect(self._on_scan_done)
        self._scan_thread.start()

    def _on_scan_log_line(self, msg: str) -> None:
        self._status.showMessage(msg, 0)
        if hasattr(self, "_log"):
            self._log.append(msg)

    def _pshg_scope_anchor_record(self) -> Optional[AscRecord]:
        records = self._records_for_current_view()
        if records:
            return records[0]
        if self.cache and self._method_group:
            from ..scope_utils import records_in_cross_session_scope

            scope_recs = records_in_cross_session_scope(
                self.cache, method_group=self._method_group
            )
            if scope_recs:
                return scope_recs[0]
        return None

    def _invalidate_derived_caches(self) -> None:
        self._pshg_roi_synced = False

    def _ensure_pshg_roi_synced(self) -> str:
        """Merge legacy ROI files once per scan/session — not on every table refresh."""
        if not self.cache:
            return ""
        if not self._pshg_roi_synced:
            sync_unified_pshg_roi_cache(self.cache)
            self._pshg_roi_synced = True
        return pshg_global_roi_store_dir(self.cache)

    def _pshg_roi_store(self) -> str:
        """Global ROI store path (read-only; no full-tree sync)."""
        if not self.cache:
            return ""
        return pshg_global_roi_store_dir(self.cache)

    def _current_pshg_roi_base(self) -> Optional[str]:
        if not self.cache or self._nav_level != NavLevel.RECORDS:
            return None
        anchor = self._pshg_scope_anchor_record()
        if not anchor:
            return None
        cat = (
            effective_category(self._current_method)
            if self._current_method
            else effective_category(anchor)
        )
        if cat != MeasCategory.PSHG:
            return None
        return pshg_global_roi_store_dir(self.cache)

    def _refresh_pshg_roi_list(self) -> None:
        if not hasattr(self, "_pshg_roi_list") or not self.cache:
            return
        primary = self._pshg_roi_store()
        self._pshg_roi_list.blockSignals(True)
        self._pshg_roi_list.clear()
        if not primary:
            self._pshg_roi_list.blockSignals(False)
            return
        selected_entry = get_selected_pshg_roi(primary)
        selected_ts = selected_entry["timestamp"] if selected_entry else None
        for entry in list_pshg_roi_entries(primary):
            ts = entry["timestamp"]
            item = QListWidgetItem(ts)
            item.setData(Qt.ItemDataRole.UserRole, ts)
            self._pshg_roi_list.addItem(item)
            if selected_ts and ts == selected_ts:
                item.setSelected(True)
                self._pshg_roi_list.setCurrentItem(item)
        if not selected_ts:
            self._pshg_roi_list.clearSelection()
            self._pshg_roi_list.setCurrentItem(None)
        self._pshg_roi_list.blockSignals(False)
        self._pshg_roi_list.repaint()

    def _roi_timestamp_from_list_ui(self) -> Optional[str]:
        if not hasattr(self, "_pshg_roi_list"):
            return None
        items = self._pshg_roi_list.selectedItems()
        if items:
            return items[0].data(Qt.ItemDataRole.UserRole)
        current = self._pshg_roi_list.currentItem()
        if current is not None:
            return current.data(Qt.ItemDataRole.UserRole)
        return None

    def _on_pshg_roi_selection_changed(self) -> None:
        if not self.cache:
            return
        primary = pshg_global_roi_store_dir(self.cache)
        ts = self._roi_timestamp_from_list_ui()
        if not ts:
            return
        os.makedirs(primary, exist_ok=True)
        set_selected_pshg_roi(primary, ts)

    def _clear_pshg_roi_selection(self) -> None:
        if not self.cache:
            return
        self._pshg_roi_list.blockSignals(True)
        clear_all_pshg_roi_store(self.cache, delete_legacy=True)
        self._pshg_roi_synced = True
        self._pshg_roi_list.clear()
        self._pshg_roi_list.clearSelection()
        self._pshg_roi_list.setCurrentItem(None)
        self._pshg_roi_list.blockSignals(False)
        if hasattr(self, "_log"):
            self._log.append("All PSHG ROI entries cleared (global store + legacy files).")
        self._status.showMessage("All ROI entries cleared", 3000)

    def _selected_pshg_roi_rect(self) -> Optional[tuple]:
        if not self.cache:
            return None
        primary = self._pshg_roi_store()
        if not primary:
            return None
        ui_ts = self._roi_timestamp_from_list_ui()
        if ui_ts:
            entry = roi_entry_for_timestamp(primary, ui_ts)
            if entry is not None:
                set_selected_pshg_roi(primary, ui_ts)
                return roi_rect_from_entry(entry)
        rect = resolve_active_pshg_roi_rect(primary, preferred_timestamp=ui_ts)
        if rect is not None and ui_ts:
            set_selected_pshg_roi(primary, ui_ts)
        return rect

    def _pshg_params_with_roi(self, rec: AscRecord, params: Dict[str, object]) -> Dict[str, object]:
        out = dict(params)
        roi = self._selected_pshg_roi_rect()
        if roi is not None:
            out["roi_rect"] = roi
        self._apply_pump_background_to_params(rec, out)
        return out

    def register_pshg_roi_from_pick(
        self,
        asc_path: str,
        metadata: Dict[str, object],
        roi_rect: tuple,
    ) -> None:
        if not self.cache:
            return
        primary = pshg_global_roi_store_dir(self.cache)
        if not primary:
            return
        ts = extract_timestamp_stem(str(metadata.get("Timestamp") or os.path.splitext(os.path.basename(asc_path))[0]))
        if not ts:
            return
        os.makedirs(primary, exist_ok=True)
        register_pshg_roi(
            primary,
            ts,
            roi_rect,
            source_folder=os.path.dirname(os.path.abspath(asc_path)),
        )
        set_selected_pshg_roi(primary, ts)
        self._refresh_pshg_roi_list()

    def _update_pshg_roi_panel_visible(self, *, refresh_lists: bool = True) -> None:
        show = self._current_pshg_roi_base() is not None
        self._pshg_roi_label.setVisible(show)
        self._pshg_roi_list.setVisible(show)
        self._pshg_roi_clear_btn.setVisible(show)
        self._pump_bg_label.setVisible(show)
        self._pump_bg_check.setVisible(show)
        self._pump_bg_status.setVisible(show)
        if show and refresh_lists:
            self._refresh_pshg_roi_list()
            self._refresh_pump_background_status()
        elif hasattr(self, "_pshg_roi_list"):
            self._pshg_roi_list.clear()
            self._pump_bg_status.clear()
            self._pump_bg_check.setChecked(False)
            self._pump_bg_check.setEnabled(True)

    def _refresh_pump_background_status(self) -> None:
        if not hasattr(self, "_pump_bg_status") or not self.cache:
            return
        signal = self._selected_record()
        if signal is None:
            self._pump_bg_status.setText("Select a record to preview pump session match.")
            self._pump_bg_check.setEnabled(False)
            self._pump_bg_check.setChecked(False)
            return
        sessions = pump_labeled_sessions_for_signal(self.cache, signal)
        pool = pump_records_for_signal_session(self.cache, signal)
        if not sessions:
            self._pump_bg_status.setText(
                "No pump-labeled session with same date+material as this record."
            )
            self._pump_bg_check.setEnabled(False)
            self._pump_bg_check.setChecked(False)
            return
        session_names = ", ".join(session_display_name(s) for s in sessions)
        self._pump_bg_status.setText(
            pump_background_match_log(
                signal,
                pool,
                pump_sessions=sessions,
            )
            + f" [pump session: {session_names}]"
        )
        self._pump_bg_check.setEnabled(True)

    def _apply_pump_background_to_params(self, rec: AscRecord, params: Dict[str, object]) -> None:
        use = (
            hasattr(self, "_pump_bg_check")
            and self._pump_bg_check.isChecked()
            and self.cache is not None
        )
        msg = configure_pump_background_params(self.cache, rec, params, use=use) if self.cache else ""
        if msg and use:
            self._append_log(msg)

    def _on_scan_done(self, cache: ScanCache) -> None:
        self.cache = cache
        self._invalidate_derived_caches()
        self._ensure_pshg_roi_synced()
        self._sync_rotation_menu()
        self._go_to_sessions()
        self._status.showMessage(
            f"{len(cache.sessions)} sessions | {len(cache.asc_records)} records", 5000
        )

    def _go_to_sessions(self) -> None:
        self._nav_level = NavLevel.SESSIONS
        self._current_session = None
        self._current_method = None
        self._method_group = None
        self._method_groups = {}
        self._flat_records_mode = False
        self._drr_raw_folder = None
        self._list_title.setText("Sessions")
        self._back_btn.setEnabled(False)
        self._set_action_row_visible(False)
        self._gallery.setVisible(False)
        self._populate_sessions()
        self._update_pshg_roi_panel_visible()

    def _go_to_methods(self, session: SessionEntry) -> None:
        self._nav_level = NavLevel.METHODS
        self._current_session = primary_session(self.cache, session) if self.cache else session
        self._current_method = None
        self._method_group = None
        self._flat_records_mode = False
        self._drr_raw_folder = None
        title = f"{session.date_str} {session.material}".strip() or os.path.basename(session.folder_path)
        self._list_title.setText(f"Methods — {title}")
        self._back_btn.setEnabled(True)
        self._set_action_row_visible(False)
        self._gallery.setVisible(False)
        self._populate_methods()
        self._update_pshg_roi_panel_visible()

    def _go_to_records(self, method: MethodFolderEntry) -> None:
        self._go_to_method_group([method])

    def _go_to_method_group(self, methods: List[MethodFolderEntry]) -> None:
        if not methods:
            return
        self._nav_level = NavLevel.RECORDS
        self._method_group = list(methods)
        self._current_method = methods[0]
        self._flat_records_mode = False
        self._drr_raw_folder = None
        m0 = methods[0]
        name = m0.method_info.raw_name if m0.method_info else os.path.basename(m0.folder_path)
        if len(methods) > 1:
            name = f"{name} ({len(methods)} folders)"
        self._list_title.setText(f"Records — {name}")
        self._back_btn.setEnabled(True)
        self._set_action_row_visible(True)
        if effective_category(methods[0]) == MeasCategory.PSHG:
            self._ensure_pshg_roi_synced()
        self._populate_records()
        self._gallery.set_images([])
        self._update_pshg_roi_panel_visible()

    def _go_to_flat_records(self, session: SessionEntry) -> None:
        """Legacy session without database.csv — show all .asc files directly."""
        self._nav_level = NavLevel.RECORDS
        self._current_session = primary_session(self.cache, session) if self.cache else session
        self._current_method = None
        self._method_group = None
        self._flat_records_mode = True
        self._drr_raw_folder = None
        title = f"{session.date_str} {session.material}".strip() or os.path.basename(session.folder_path)
        self._list_title.setText(f"Records — {title}")
        self._back_btn.setEnabled(True)
        self._set_action_row_visible(True)
        self._populate_records()
        self._gallery.set_images([])
        self._update_pshg_roi_panel_visible()

    def _set_action_row_visible(self, visible: bool) -> None:
        for b in (self._preview_btn, self._process_btn, self._track_btn):
            b.setVisible(visible)
        self._gallery.setVisible(visible)
        self._gallery_label.setVisible(visible)
        if hasattr(self, "_gallery_panel"):
            self._gallery_panel.setVisible(visible)
            self._gallery_panel.setFixedWidth(180 if visible else 0)

    def _nav_back(self) -> None:
        if self._nav_level == NavLevel.RECORDS:
            if self._drr_raw_folder:
                self._drr_raw_folder = None
                if self._current_method:
                    name = self._current_method.method_info.raw_name if self._current_method.method_info else os.path.basename(self._current_method.folder_path)
                    self._list_title.setText(f"Records — {name}")
                self._populate_records()
            elif self._flat_records_mode:
                self._go_to_sessions()
            elif self._current_session:
                self._go_to_methods(self._current_session)
        elif self._nav_level == NavLevel.METHODS:
            self._go_to_sessions()

    def _clear_table(self, keep_filters: bool = False) -> None:
        self._table.setSortingEnabled(False)
        if keep_filters:
            self._table.clear_data_keep_filters()
        else:
            self._table.reset_filters_and_columns()
        self._table.setSortingEnabled(True)

    def _populate_sessions(self, keep_filters: bool = False) -> None:
        if not self.cache:
            return
        sel_state = self._table.capture_selection_state() if keep_filters else None
        self._clear_table(keep_filters=keep_filters)
        sessions = [s for s in self.cache.sessions if not s.hidden and not s.merged_into]
        cols = ["Date", "Material", "Methods", "Format", "Label"]
        rows: List[List[str]] = []
        payloads = []
        for s in sessions:
            rows.append([
                s.display_date(),
                s.material,
                s.method_summary() or "(legacy)",
                s.data_format.value,
                s.label,
            ])
            payloads.append(("session", s.id))
        self._table.configure_columns(cols)
        self._table.set_row_payloads(rows, payloads)
        self._table.resize_columns_to_contents()
        if keep_filters and sel_state:
            self._table.restore_selection_state(sel_state)

    def _populate_methods(self, keep_filters: bool = False) -> None:
        if not self.cache or not self._current_session:
            return
        sel_state = self._table.capture_selection_state() if keep_filters else None
        self._clear_table(keep_filters=keep_filters)
        methods = [
            m
            for m in self.cache.method_folders
            if m.session_id in merged_session_ids(self.cache, self._current_session)
            and not m.hidden
        ]
        self._method_groups = group_methods_by_key(methods)
        cols = ["Method", "Category", "Time resolve", "Temp dep", "Pump", "ASC Files", "database.csv", "Label"]
        rows: List[List[str]] = []
        payloads = []
        for key in sorted(self._method_groups.keys()):
            ms = self._method_groups[key]
            m = ms[0]
            name = m.method_info.raw_name if m.method_info else os.path.basename(m.folder_path)
            if len(ms) > 1:
                name = f"{name} ({len(ms)} sessions)"
            cat = effective_category(m)
            tr = effective_time_resolve(m)
            td = effective_temp_dep(m)
            pump = effective_pump_mode(m)
            star = " *" if flag_has_override(m) else ""
            total_asc = sum(x.asc_count for x in ms)
            has_db = any(x.has_database_csv for x in ms)
            rows.append([
                name,
                cat.value + (" *" if m.category_override else ""),
                ("Yes" if tr else "No") + star,
                ("Yes" if td else "No") + star,
                pump.value + star,
                str(total_asc),
                "Yes" if has_db else "No",
                m.label,
            ])
            payloads.append(("method_group", key))
        self._table.configure_columns(cols)
        self._table.set_row_payloads(rows, payloads)
        self._table.resize_columns_to_contents()
        if keep_filters and sel_state:
            self._table.restore_selection_state(sel_state)

    def _record_meta_priority(self) -> List[str]:
        method = self._current_method
        if self._method_group:
            method = self._method_group[0]
        if method and effective_time_resolve(method):
            return ["Time_delay", "Time_delay(ps)", "time_delay"]
        if method:
            pump = effective_pump_mode(method)
            if pump == PumpMode.POW_DEP:
                return ["Pump_power", "Pump_Power", "pump_power"]
            if pump == PumpMode.POL_DEP:
                return ["Pump_Pol", "Pump_Polarizer", "pump_pol"]
            if pump == PumpMode.STATIC:
                return ["Pump_Pol", "Pump_Polarizer", "Pump_power", "Pump_Power"]
        return [
            "probe_P_polarizer",
            "Probe_P_Polarizer",
            "Probe_P_pol",
            "probe_P_analyzer",
            "Probe_P_Analyzer",
            "Probe_P_ana",
            POL_DIFF_COL,
            "polarization_difference",
            "value",
        ]

    def _populate_records(self, keep_filters: bool = False) -> None:
        if not self.cache:
            return
        records: List[AscRecord] = []
        if self._flat_records_mode and self._current_session:
            session_roots = [
                os.path.normpath(s.folder_path) + os.sep
                for s in merged_session_entries(self.cache, self._current_session)
            ]
            records = [
                r
                for r in self.cache.asc_records
                if any(os.path.normpath(r.asc_path).startswith(root) for root in session_roots)
                and not r.hidden
            ]
        elif self._method_group:
            folders = {m.folder_path for m in self._method_group}
            cats = {effective_category(m) for m in self._method_group}
            records = [
                r
                for r in self.cache.asc_records
                if r.folder_path in folders
                and effective_category(r) in cats
                and not r.hidden
            ]
        elif self._current_method:
            records = [
                r
                for r in self.cache.asc_records
                if r.folder_path == self._current_method.folder_path
                and r.category == self._current_method.category
                and not r.hidden
            ]
        else:
            return

        current_cat = (
            effective_category(self._current_method)
            if self._current_method
            else (effective_category(records[0]) if records else MeasCategory.UNKNOWN)
        )
        if current_cat == MeasCategory.DRR:
            if self._drr_raw_folder:
                raw_folder = os.path.normcase(os.path.abspath(self._drr_raw_folder))
                records = [
                    r
                    for r in records
                    if os.path.normcase(os.path.abspath(r.folder_path)) == raw_folder
                    and r.metadata.get("_drr_kind") == "raw_item"
                ]
            else:
                records = [r for r in records if r.metadata.get("_drr_kind") != "raw_item"]

        if keep_filters:
            need_values = [r for r in records if not metadata_has_pshg_value(r)]
            if need_values:
                apply_pshg_results_batch(need_values)
        else:
            apply_pshg_results_batch(records)

        records.sort(
            key=lambda r: timestamp_sort_key(r.timestamp or r.metadata.get("Timestamp", "")),
            reverse=True,
        )

        self._records_for_view = records
        sel_state = self._table.capture_selection_state() if keep_filters else None
        self._clear_table(keep_filters=keep_filters)

        if keep_filters and getattr(self, "_record_columns", None):
            cols = list(self._record_columns)
        else:
            cols = ["Timestamp", "ASC File", "Method", "Label", "Note", "Processed"]
            priority = list(self._record_meta_priority())
            priority.extend(
                (
                    "Probe_RA_Polarizer",
                    "Probe_RA_Analyzer",
                    "Probe_power",
                    "Temperature",
                    "Spot_Index",
                    "Acquisition_time",
                    "Pump_power",
                    "Magnetism",
                )
            )
            meta_cols: List[str] = []
            extra_keys: set = set()
            for rec in records:
                extra_keys.update(rec.metadata.keys())
            seen_norm: set = set()
            for k in priority:
                norm = k.lower()
                if norm in seen_norm:
                    continue
                for ek in extra_keys:
                    if ek.lower() == norm or ek == k:
                        meta_cols.append(ek)
                        seen_norm.add(norm)
                        break
            for k in sorted(extra_keys):
                if k not in meta_cols and k not in ("asc_filename",) and not k.startswith("_"):
                    meta_cols.append(k)
            cols.extend(meta_cols)
            self._record_columns = cols

        rows: List[List[str]] = []
        payloads = []
        for rec in records:
            row_vals: List[str] = []
            for key in cols:
                if key == "Timestamp":
                    val = extract_timestamp_stem(rec.timestamp or rec.metadata.get("Timestamp", ""))
                elif key == "ASC File":
                    val = rec.metadata.get(
                        "asc_filename", os.path.splitext(os.path.basename(rec.asc_path))[0]
                    )
                elif key == "Method":
                    cat = effective_category(rec)
                    val = cat.value + (" *" if rec.category_override else "")
                elif key == "Label":
                    val = rec.label
                elif key == "Note":
                    val = rec.note
                elif key == "Processed":
                    val = "Yes" if (rec.processed or metadata_has_pshg_value(rec)) else ""
                else:
                    val = rec.metadata.get(key, "")
                dec = rec.decimal_overrides.get(key)
                row_vals.append(format_metadata_value(val, dec))
            rows.append(row_vals)
            payloads.append(("record", rec.id))

        self._table.setUpdatesEnabled(False)
        try:
            self._table.configure_columns(cols)
            self._table.set_row_payloads(rows, payloads)
            if not keep_filters:
                self._table.resize_columns_to_contents(min_width=90, max_width=400)
            ts_col = cols.index("Timestamp") if "Timestamp" in cols else -1
            if ts_col >= 0:
                self._table.sortItems(ts_col, Qt.SortOrder.DescendingOrder)
            if keep_filters and sel_state:
                self._table.restore_selection_state(sel_state)
        finally:
            self._table.setUpdatesEnabled(True)

        self._update_pshg_roi_panel_visible(refresh_lists=not keep_filters)
        if keep_filters and self._current_pshg_roi_base() is not None:
            self._refresh_pshg_roi_list()

    def _records_for_current_view(self) -> List[AscRecord]:
        return getattr(self, "_records_for_view", [])

    def _row_payload(self, row: int):
        return self._table.payload_at_row(row)

    def _on_double_click(self, row: int, col: int) -> None:
        if not self.cache:
            return
        col_name = self._table.column_name_at(col)
        if self._is_editable_column(col_name):
            self._on_cell_edit_requested(row, col)
            return
        payload = self._row_payload(row)
        if not payload:
            return
        kind, eid = payload

        if kind == "session":
            session = next((s for s in self.cache.sessions if s.id == eid), None)
            if session:
                if session_uses_flat_nav(session, self.cache.method_folders):
                    self._go_to_flat_records(session)
                else:
                    self._go_to_methods(session)
        elif kind == "method":
            method = next((m for m in self.cache.method_folders if m.id == eid), None)
            if method:
                self._go_to_records(method)
        elif kind == "method_group":
            group_key = eid
            ms = self._method_groups.get(group_key, [])
            if ms:
                self._go_to_method_group(ms)
        elif kind == "record":
            rec = next((r for r in self.cache.asc_records if r.id == eid), None)
            if rec:
                is_raw_group = (
                    rec.metadata.get("_drr_kind") == "raw_group"
                    or str(rec.timestamp).strip().lower() == "raw data"
                    or str(rec.label).strip().lower() == "raw data"
                    or os.path.basename(str(rec.asc_path)).strip().lower() == "raw data"
                )
                if effective_category(rec) == MeasCategory.DRR and is_raw_group:
                    self._drr_raw_folder = rec.folder_path
                    self._list_title.setText(f"DRR raw data — {os.path.basename(rec.folder_path)}")
                    self._populate_records()
                    self._gallery.set_images([])
                    return

    def _selected_ids(self) -> List[tuple]:
        ids: List[tuple] = []
        seen: set = set()
        for row in self._table.selected_visible_row_indices():
            payload = self._row_payload(row)
            if payload and payload not in seen:
                ids.append(payload)
                seen.add(payload)
        return ids

    def _editable_column_names(self) -> set:
        fixed = {
            NavLevel.SESSIONS: {"Label"},
            NavLevel.METHODS: {"Category", "Label"},
            NavLevel.RECORDS: {"Method", "Label", "Note", "Timestamp"},
        }
        names = set(fixed.get(self._nav_level, set()))
        if self._nav_level == NavLevel.RECORDS and hasattr(self, "_record_columns"):
            for col in self._record_columns:
                if col not in ("ASC File", "Processed"):
                    names.add(col)
        return names

    def _is_editable_column(self, col_name: Optional[str]) -> bool:
        return bool(col_name) and col_name in self._editable_column_names()

    def _bulk_edit_rows(self, row: int, col: int) -> Optional[List[int]]:
        col_name = self._table.column_name_at(col)
        if not self._is_editable_column(col_name):
            return None
        sel_state = self._table.capture_selection_state()
        if sel_state.get("kind") == "column":
            cn = sel_state.get("col_name") or col_name
            if not self._is_editable_column(cn):
                return None
            rows = self._table.visible_row_indices()
            return rows if len(rows) >= 2 else None
        rows = self._table.selected_visible_row_indices()
        if len(rows) >= 2:
            return rows
        return None

    def _session_has_merged_children(self, session_id: str) -> bool:
        if not self.cache:
            return False
        return any(s.merged_into == session_id for s in self.cache.sessions)

    def _on_cell_context_menu(self, row: int, col: int, global_pos) -> None:
        menu = QMenu(self)
        col_name = self._table.column_name_at(col) or ""
        bulk_rows = self._bulk_edit_rows(row, col)
        bulk_act = None
        unmerge_act = None
        if bulk_rows:
            bulk_act = menu.addAction(f"Set '{col_name}' for {len(bulk_rows)} rows…")
            menu.addSeparator()
        collapse_act = None
        plot_db_act = None
        export_drr_act = None
        plot_drr_csv_act = None
        quick_sep_drr_act = None
        merge_drr_act = None
        plot_multi_drr_act = None
        if self._nav_level == NavLevel.RECORDS:
            rec = self._record_at_table_row(row)
            if rec:
                cat = (
                    effective_category(self._current_method)
                    if self._current_method
                    else effective_category(rec)
                )
                if cat in (MeasCategory.PSHG, MeasCategory.SHG_IMAGING):
                    collapse_act = menu.addAction("Collapse by columns…")
                if cat == MeasCategory.DRR:
                    menu.addSeparator()
                    plot_db_act = menu.addAction("Plot database columns…")
                    is_raw_group = (
                        rec.metadata.get("_drr_kind") == "raw_group"
                        or str(rec.timestamp).strip().lower() == "raw data"
                        or str(rec.label).strip().lower() == "raw data"
                        or os.path.basename(str(rec.asc_path)).strip().lower() == "raw data"
                    )
                    if is_raw_group:
                        quick_sep_drr_act = menu.addAction("Quick collapse raw data by parameter…")
                    if self._drr_raw_folder:
                        export_drr_act = menu.addAction("Collapse selected raw rows to [timestamp].csv")
                    if rec.metadata.get("_drr_kind") == "separated":
                        plot_drr_csv_act = menu.addAction("Plot [timestamp].csv for this row…")
                    if len(self._selected_drr_separated_records()) >= 2:
                        plot_multi_drr_act = menu.addAction("Plot selected separated data together…")
                    if len(self._selected_drr_separated_records()) == 2:
                        merge_drr_act = menu.addAction("Merge selected separated data")
        if self._nav_level == NavLevel.SESSIONS:
            payload = self._row_payload(row)
            if payload and payload[0] == "session" and self._session_has_merged_children(payload[1]):
                menu.addSeparator()
                unmerge_act = menu.addAction("Unmerge sessions…")
        chosen = menu.exec(global_pos)
        if bulk_act is not None and chosen is bulk_act:
            self._bulk_set_column(row, col, bulk_rows or [])
        elif collapse_act is not None and chosen is collapse_act:
            self._collapse_records_at_row(row)
        elif plot_db_act is not None and chosen is plot_db_act:
            self._plot_drr_database_columns(row)
        elif export_drr_act is not None and chosen is export_drr_act:
            self._export_selected_drr_rows()
        elif plot_drr_csv_act is not None and chosen is plot_drr_csv_act:
            self._plot_drr_csv_for_row(row)
        elif quick_sep_drr_act is not None and chosen is quick_sep_drr_act:
            self._quick_separate_drr_raw(row)
        elif plot_multi_drr_act is not None and chosen is plot_multi_drr_act:
            self._plot_selected_drr_separated_curves()
        elif merge_drr_act is not None and chosen is merge_drr_act:
            self._merge_selected_drr_separated()
        elif unmerge_act is not None and chosen is unmerge_act:
            self._unmerge_selected(row)

    def _apply_column_value(self, kind: str, eid: str, col_name: str, value: str) -> None:
        if not self.cache:
            return
        if kind == "session":
            entry = next((s for s in self.cache.sessions if s.id == eid), None)
            if entry and col_name == "Label":
                entry.label = value.strip()
                self._propagate_label("session", entry, entry.label)
                save_cache(self.cache)
                if self._nav_level == NavLevel.RECORDS:
                    self._refresh_pump_background_status()
                return
        elif kind == "method_group":
            ms = self._method_groups.get(eid, [])
            if not ms:
                return
            if col_name == "Label":
                for m in ms:
                    m.label = value.strip()
                self._propagate_label("method_group", ms, value.strip())
                save_cache(self.cache)
                if self._nav_level == NavLevel.RECORDS:
                    self._refresh_pump_background_status()
            elif col_name == "Category":
                cat_name = value.strip().rstrip(" *")
                cat = MeasCategory(cat_name)
                for m in ms:
                    set_category_override(m, cat)
        elif kind == "record":
            rec = next((r for r in self.cache.asc_records if r.id == eid), None)
            if not rec:
                return
            if col_name == "Method":
                cat_name = value.strip().rstrip(" *")
                set_category_override(rec, MeasCategory(cat_name))
            elif col_name == "Label":
                rec.label = value.strip()
            elif col_name == "Note":
                rec.note = value
            elif col_name == "Timestamp":
                rec.timestamp = value.strip()
            else:
                set_record_column_value(rec, col_name, value.strip())

    def _bulk_set_column(self, row: int, col: int, rows: List[int]) -> None:
        if not self.cache or not rows:
            return
        col_name = self._table.column_name_at(col)
        if not self._is_editable_column(col_name):
            return

        sample = self._table.item(row, col)
        current = sample.text() if sample else ""

        if col_name in ("Method", "Category"):
            items = [c.value for c in self._category_choices()]
            idx = items.index(current.rstrip(" *")) if current.rstrip(" *") in items else 0
            choice, ok = QInputDialog.getItem(
                self,
                "Bulk edit",
                f"Set '{col_name}' for {len(rows)} rows:",
                items,
                idx,
                False,
            )
            if not ok:
                return
            value = choice
        elif col_name == "Note":
            text, ok = QInputDialog.getMultiLineText(
                self,
                "Bulk edit",
                f"Set '{col_name}' for {len(rows)} rows:",
                text=current,
            )
            if not ok:
                return
            value = text
        else:
            text, ok = QInputDialog.getText(
                self,
                "Bulk edit",
                f"Set '{col_name}' for {len(rows)} rows:",
                text=current,
            )
            if not ok:
                return
            value = text

        for r in rows:
            payload = self._row_payload(r)
            if payload:
                self._apply_column_value(payload[0], payload[1], col_name, value)
        save_cache(self.cache)
        sel_state = self._table.capture_selection_state()
        if self._nav_level == NavLevel.RECORDS:
            self._populate_records(keep_filters=True)
        elif self._nav_level == NavLevel.METHODS:
            self._populate_methods(keep_filters=True)
        elif self._nav_level == NavLevel.SESSIONS:
            self._populate_sessions(keep_filters=True)
        self._table.restore_selection_state(sel_state)

    def _collapse_records_at_row(self, row: int) -> None:
        rec = self._record_at_table_row(row)
        if not rec or not self.cache:
            return
        visible: List[AscRecord] = []
        for r in self._table.visible_row_indices():
            rrec = self._record_at_table_row(r)
            if rrec:
                visible.append(rrec)
        records = records_for_collapse_scope(
            self.cache,
            rec,
            visible,
            current_session=self._current_session,
            current_method=self._current_method,
            method_group=self._method_group,
            flat_records_mode=self._flat_records_mode,
        )
        cat = (
            effective_category(self._current_method)
            if self._current_method
            else effective_category(rec)
        )
        open_collapse_dialog(records, cat, parent=self)

    def _drr_records_for_selection(self) -> List[AscRecord]:
        records: List[AscRecord] = []
        seen: set = set()
        for row in self._table.selected_visible_row_indices():
            rec = self._record_at_table_row(row)
            if rec and rec.id not in seen:
                cat = (
                    effective_category(self._current_method)
                    if self._current_method
                    else effective_category(rec)
                )
                if cat == MeasCategory.DRR:
                    records.append(rec)
                    seen.add(rec.id)
        return records

    def _selected_drr_separated_records(self) -> List[AscRecord]:
        records: List[AscRecord] = []
        seen: set = set()
        for row in self._table.selected_visible_row_indices():
            rec = self._record_at_table_row(row)
            if (
                rec
                and rec.id not in seen
                and effective_category(rec) == MeasCategory.DRR
                and rec.metadata.get("_drr_kind") == "separated"
            ):
                records.append(rec)
                seen.add(rec.id)
        return records

    def _database_df_for_record(self, rec: AscRecord) -> Optional[pd.DataFrame]:
        path = os.path.join(rec.folder_path, "database.csv")
        if not os.path.isfile(path):
            QMessageBox.information(self, "database.csv", "No database.csv in this DRR folder.")
            return None
        try:
            return read_database_csv(path)
        except Exception as e:
            QMessageBox.critical(self, "database.csv", str(e))
            return None

    def _numeric_columns(self, df: pd.DataFrame) -> List[str]:
        cols: List[str] = []
        for col in df.columns:
            vals = pd.to_numeric(df[col], errors="coerce")
            if vals.notna().any():
                cols.append(col)
        return cols

    def _plot_dataframe_columns(self, df: pd.DataFrame) -> None:
        cols = self._numeric_columns(df)
        if len(cols) < 2:
            QMessageBox.information(self, "Plot", "Need at least two numeric columns.")
            return
        x_col, ok = QInputDialog.getItem(self, "X variable", "X column:", cols, 0, False)
        if not ok:
            return
        y_default = 1 if len(cols) > 1 and cols[0] == x_col else 0
        y_col, ok = QInputDialog.getItem(self, "Y variable", "Y column:", cols, y_default, False)
        if not ok:
            return
        plot_df = df.copy()
        plot_df["_x"] = pd.to_numeric(plot_df[x_col], errors="coerce")
        plot_df["_y"] = pd.to_numeric(plot_df[y_col], errors="coerce")
        plot_df = plot_df.dropna(subset=["_x", "_y"]).sort_values("_x")
        if plot_df.empty:
            QMessageBox.information(self, "Plot", "No numeric data for selected columns.")
            return
        PshgCurveDialog(plot_df["_x"].values, plot_df["_y"].values, x_col, y_col, parent=self).exec()

    def _plot_drr_database_columns(self, row: int) -> None:
        rec = self._record_at_table_row(row)
        if not rec:
            return
        df = self._database_df_for_record(rec)
        if df is None or df.empty:
            QMessageBox.information(self, "Plot", "No rows in database.csv.")
            return
        self._plot_dataframe_columns(df)

    def _rebuild_drr_records_from_database(self, folder: str, df_new: pd.DataFrame) -> None:
        if not self.cache:
            return
        folder_key = os.path.normcase(os.path.abspath(folder))
        rows_by_ts: Dict[str, Dict[str, str]] = {}
        for _, row_data in df_new.iterrows():
            row_dict = {str(k): "" if pd.isna(v) else str(v) for k, v in row_data.to_dict().items()}
            ts = row_dict.get("Timestamp", "").strip()
            if ts:
                rows_by_ts[ts] = row_dict
        separated_ts = {
            os.path.splitext(name)[0]
            for name in os.listdir(folder)
            if name.lower().endswith(".csv")
            and name.lower() != "database.csv"
            and os.path.splitext(name)[0] in rows_by_ts
        }
        raw_ts = [ts for ts in rows_by_ts if ts not in separated_ts]

        rebuilt: List[AscRecord] = []
        first_meta = dict(rows_by_ts[raw_ts[0]]) if raw_ts else {}
        first_meta["Timestamp"] = "raw data"
        first_meta["_drr_kind"] = "raw_group"
        first_meta["_drr_members"] = "|".join(raw_ts)
        first_meta["Count"] = str(len(raw_ts))
        rebuilt.append(
            AscRecord(
                asc_path=os.path.join(folder, "raw data"),
                timestamp="raw data",
                folder_path=folder,
                category=MeasCategory.DRR,
                metadata=first_meta,
                label="raw data",
            )
        )
        for ts, row_dict in rows_by_ts.items():
            meta = dict(row_dict)
            meta.setdefault("Timestamp", ts)
            if ts in separated_ts:
                meta["_drr_kind"] = "separated"
                meta["_drr_csv"] = os.path.join(folder, f"{ts}.csv")
                rebuilt.append(
                    AscRecord(
                        asc_path=os.path.join(folder, f"{ts}.csv"),
                        timestamp=ts,
                        folder_path=folder,
                        category=MeasCategory.DRR,
                        metadata=meta,
                        label="separated data",
                    )
                )
            else:
                meta["_drr_kind"] = "raw_item"
                meta["_drr_parent"] = "raw data"
                rebuilt.append(
                    AscRecord(
                        asc_path=os.path.join(folder, f"{ts}.asc"),
                        timestamp=ts,
                        folder_path=folder,
                        category=MeasCategory.DRR,
                        metadata=meta,
                    )
                )
        self.cache.asc_records = [
            r
            for r in self.cache.asc_records
            if not (
                os.path.normcase(os.path.abspath(r.folder_path)) == folder_key
                and r.category == MeasCategory.DRR
            )
        ] + rebuilt
        for m in self.cache.method_folders:
            if os.path.normcase(os.path.abspath(m.folder_path)) == folder_key:
                m.asc_count = len(separated_ts) + 1

    def _quick_separate_drr_raw(self, row: int) -> None:
        if not self.cache:
            return
        rec = self._record_at_table_row(row)
        if not rec:
            return
        is_raw_group = (
            rec.metadata.get("_drr_kind") == "raw_group"
            or str(rec.timestamp).strip().lower() == "raw data"
            or str(rec.label).strip().lower() == "raw data"
            or os.path.basename(str(rec.asc_path)).strip().lower() == "raw data"
        )
        if not is_raw_group:
            return
        folder = rec.folder_path
        db_path = os.path.join(folder, "database.csv")
        if not os.path.isfile(db_path):
            QMessageBox.warning(self, "Separate DRR", "No database.csv found.")
            return
        df = read_database_csv(db_path)
        if df.empty or "Timestamp" not in df.columns:
            QMessageBox.warning(self, "Separate DRR", "database.csv has no Timestamp column.")
            return
        raw_ts = [ts for ts in str(rec.metadata.get("_drr_members", "")).split("|") if ts]
        if not raw_ts:
            separated_ts = {
                os.path.splitext(name)[0]
                for name in os.listdir(folder)
                if name.lower().endswith(".csv")
                and name.lower() != "database.csv"
            }
            raw_ts = [
                str(ts).strip()
                for ts in df["Timestamp"].astype(str)
                if str(ts).strip() and str(ts).strip() not in separated_ts
            ]
        if not raw_ts:
            QMessageBox.information(self, "Separate DRR", "No raw data rows to separate.")
            return
        raw_df = df[df["Timestamp"].astype(str).isin(raw_ts)].copy()
        if raw_df.empty:
            QMessageBox.information(self, "Separate DRR", "Raw rows were not found in database.csv.")
            return
        candidates = [
            col
            for col in raw_df.columns
            if col != "Timestamp"
            and not str(col).startswith("_")
            and raw_df[col].astype(str).str.strip().nunique(dropna=False) > 1
        ]
        if not candidates:
            QMessageBox.information(self, "Separate DRR", "No parameter with multiple values found.")
            return
        param, ok = QInputDialog.getItem(
            self,
            "Separate DRR",
            "Separate raw data by parameter:",
            candidates,
            0,
            False,
        )
        if not ok:
            return

        keep_ts = set(df.loc[~df["Timestamp"].astype(str).isin(raw_ts), "Timestamp"].astype(str))
        created = 0
        for _, group_df in raw_df.groupby(raw_df[param].astype(str).str.strip(), sort=True, dropna=False):
            if group_df.empty:
                continue
            first_ts = str(group_df.iloc[0]["Timestamp"]).strip()
            if not first_ts:
                continue
            group_df.to_csv(os.path.join(folder, f"{first_ts}.csv"), index=False)
            keep_ts.add(first_ts)
            created += 1
        if created == 0:
            QMessageBox.information(self, "Separate DRR", "No groups were exported.")
            return

        df_new = df[df["Timestamp"].astype(str).isin(keep_ts)].copy()
        df_new.to_csv(db_path, index=False)
        self._rebuild_drr_records_from_database(folder, df_new)
        save_cache(self.cache)
        self._drr_raw_folder = None
        self._populate_records()
        QMessageBox.information(
            self,
            "Separate DRR",
            f"Created {created} separated CSV file(s) by {param}.",
        )

    def _export_selected_drr_rows(self) -> None:
        if not self.cache:
            return
        records = self._drr_records_for_selection()
        if len(records) < 2:
            QMessageBox.information(self, "Export DRR", "Select at least two DRR rows first.")
            return
        folders = {os.path.normcase(os.path.abspath(r.folder_path)) for r in records}
        if len(folders) != 1:
            QMessageBox.warning(self, "Export DRR", "Please select rows from one DRR folder only.")
            return
        folder = records[0].folder_path
        db_path = os.path.join(folder, "database.csv")
        if not os.path.isfile(db_path):
            QMessageBox.warning(self, "Export DRR", "No database.csv found.")
            return
        df = read_database_csv(db_path)
        if df.empty or "Timestamp" not in df.columns:
            QMessageBox.warning(self, "Export DRR", "database.csv has no Timestamp column.")
            return
        timestamps = [str(r.timestamp).strip() for r in records if str(r.timestamp).strip()]
        first_ts = timestamps[0] if timestamps else ""
        if not first_ts:
            QMessageBox.warning(self, "Export DRR", "Selected rows have no Timestamp.")
            return
        selected_df = df[df["Timestamp"].astype(str).isin(timestamps)].copy()
        if selected_df.empty:
            QMessageBox.warning(self, "Export DRR", "Selected rows were not found in database.csv.")
            return
        out_csv = os.path.join(folder, f"{first_ts}.csv")
        selected_df.to_csv(out_csv, index=False)

        remove_ts = set(timestamps[1:])
        df_new = df[~df["Timestamp"].astype(str).isin(remove_ts)].copy()
        df_new.to_csv(db_path, index=False)
        self._rebuild_drr_records_from_database(folder, df_new)
        save_cache(self.cache)
        self._drr_raw_folder = None
        self._populate_records()
        QMessageBox.information(self, "Export DRR", f"Saved {out_csv}\nKept row: {first_ts}")

    def _plot_drr_csv_for_row(self, row: int) -> None:
        rec = self._record_at_table_row(row)
        if not rec:
            return
        csv_path = os.path.join(rec.folder_path, f"{rec.timestamp}.csv")
        if not os.path.isfile(csv_path):
            QMessageBox.information(self, "Plot DRR", f"No exported CSV for {rec.timestamp}.")
            return
        try:
            df = read_database_csv(csv_path)
        except Exception as e:
            QMessageBox.critical(self, "Plot DRR", str(e))
            return
        if df.empty:
            QMessageBox.information(self, "Plot DRR", "Exported CSV is empty.")
            return
        self._plot_dataframe_columns(df)

    def _plot_selected_drr_separated_curves(self) -> None:
        records = self._selected_drr_separated_records()
        if len(records) < 2:
            QMessageBox.information(self, "Plot DRR", "Select at least two separated data rows.")
            return
        folders = {os.path.normcase(os.path.abspath(r.folder_path)) for r in records}
        if len(folders) != 1:
            QMessageBox.warning(self, "Plot DRR", "Please select separated rows from one DRR folder.")
            return

        first_csv = os.path.join(records[0].folder_path, f"{records[0].timestamp}.csv")
        if not os.path.isfile(first_csv):
            QMessageBox.warning(self, "Plot DRR", f"No exported CSV for {records[0].timestamp}.")
            return
        first_df = read_database_csv(first_csv)
        cols = self._numeric_columns(first_df)
        if len(cols) < 2:
            QMessageBox.information(self, "Plot DRR", "Separated CSV needs at least two numeric columns.")
            return
        x_col, ok = QInputDialog.getItem(self, "DRR line plot X", "X column:", cols, 0, False)
        if not ok:
            return
        y_default = 1 if len(cols) > 1 and cols[0] == x_col else 0
        y_col, ok = QInputDialog.getItem(self, "DRR line plot Y", "Y column:", cols, y_default, False)
        if not ok:
            return

        legend_candidates = ["Timestamp", "Label", "Selection order"]
        metadata_keys = sorted({k for rec in records for k in rec.metadata if not str(k).startswith("_")})
        for key in metadata_keys:
            if key not in legend_candidates:
                legend_candidates.append(key)
        legend_col, ok = QInputDialog.getItem(
            self,
            "DRR line plot legend",
            "Legend label:",
            legend_candidates,
            0,
            False,
        )
        if not ok:
            return

        series = []
        for idx, rec in enumerate(records):
            csv_path = os.path.join(rec.folder_path, f"{rec.timestamp}.csv")
            if not os.path.isfile(csv_path):
                continue
            try:
                df = read_database_csv(csv_path)
            except Exception:
                continue
            if x_col not in df.columns or y_col not in df.columns:
                continue
            plot_df = df.copy()
            plot_df["_x"] = pd.to_numeric(plot_df[x_col], errors="coerce")
            plot_df["_y"] = pd.to_numeric(plot_df[y_col], errors="coerce")
            plot_df = plot_df.dropna(subset=["_x", "_y"]).sort_values("_x")
            if plot_df.empty:
                continue
            if legend_col == "Timestamp":
                label = rec.timestamp
            elif legend_col == "Label":
                label = rec.label or rec.timestamp
            elif legend_col == "Selection order":
                label = str(idx + 1)
            else:
                label = rec.metadata.get(legend_col, rec.timestamp)
            series.append((plot_df["_x"].values, plot_df["_y"].values, label))
        if not series:
            QMessageBox.warning(self, "Plot DRR", "No plottable separated CSV data.")
            return
        MultiCurveDialog(series, x_col, y_col, title=f"DRR: {y_col} vs {x_col}", parent=self).exec()

    def _merge_selected_drr_separated(self) -> None:
        if not self.cache:
            return
        records = self._selected_drr_separated_records()
        if len(records) != 2:
            QMessageBox.information(self, "Merge DRR", "Select exactly two separated data rows.")
            return
        folders = {os.path.normcase(os.path.abspath(r.folder_path)) for r in records}
        if len(folders) != 1:
            QMessageBox.warning(self, "Merge DRR", "Please select separated rows from one DRR folder.")
            return

        ordered = sorted(records, key=lambda r: str(r.timestamp).strip())
        keep_rec = ordered[0]
        remove_rec = ordered[-1]
        keep_ts = str(keep_rec.timestamp).strip()
        remove_ts = str(remove_rec.timestamp).strip()
        folder = keep_rec.folder_path
        keep_csv = os.path.join(folder, f"{keep_ts}.csv")
        remove_csv = os.path.join(folder, f"{remove_ts}.csv")
        db_path = os.path.join(folder, "database.csv")
        if not os.path.isfile(db_path):
            QMessageBox.warning(self, "Merge DRR", "No database.csv found.")
            return
        if not os.path.isfile(keep_csv) or not os.path.isfile(remove_csv):
            QMessageBox.warning(self, "Merge DRR", "Both separated CSV files must exist.")
            return

        keep_df = read_database_csv(keep_csv)
        remove_df = read_database_csv(remove_csv)
        pd.concat([keep_df, remove_df], ignore_index=True).to_csv(keep_csv, index=False)
        try:
            os.remove(remove_csv)
        except OSError as e:
            QMessageBox.warning(self, "Merge DRR", f"Merged CSV, but failed to delete {remove_csv}:\n{e}")
            return

        df = read_database_csv(db_path)
        if df.empty or "Timestamp" not in df.columns:
            QMessageBox.warning(self, "Merge DRR", "database.csv has no Timestamp column.")
            return
        df_new = df[df["Timestamp"].astype(str) != remove_ts].copy()
        df_new.to_csv(db_path, index=False)
        self._rebuild_drr_records_from_database(folder, df_new)
        save_cache(self.cache)
        self._drr_raw_folder = None
        self._populate_records()
        QMessageBox.information(
            self,
            "Merge DRR",
            f"Merged {remove_ts} into {keep_ts} and removed {remove_ts}.",
        )

    def _plot_drr_separated_heatmap(self, records: List[AscRecord]) -> None:
        records = [
            r
            for r in records
            if effective_category(r) == MeasCategory.DRR and r.metadata.get("_drr_kind") == "separated"
        ]
        if len(records) < 2:
            QMessageBox.information(self, "DRR heatmap", "Select at least two separated data rows.")
            return
        folders = {os.path.normcase(os.path.abspath(r.folder_path)) for r in records}
        if len(folders) != 1:
            QMessageBox.warning(self, "DRR heatmap", "Please select separated rows from one DRR folder.")
            return

        axis_candidates: List[str] = []
        for key in sorted({k for rec in records for k in rec.metadata if not str(k).startswith("_")}):
            vals = pd.to_numeric([rec.metadata.get(key, "") for rec in records], errors="coerce")
            if vals.notna().sum() >= 2:
                axis_candidates.append(key)
        axis_items = axis_candidates + ["Selection order"]
        x_axis_col, ok = QInputDialog.getItem(
            self,
            "DRR heatmap X",
            "X column (separated-data parameter):",
            axis_items,
            0,
            False,
        )
        if not ok:
            return

        first_csv = os.path.join(records[0].folder_path, f"{records[0].timestamp}.csv")
        if not os.path.isfile(first_csv):
            QMessageBox.warning(self, "DRR heatmap", f"No exported CSV for {records[0].timestamp}.")
            return
        first_df = read_database_csv(first_csv)
        csv_numeric = self._numeric_columns(first_df)
        if len(csv_numeric) < 2:
            QMessageBox.information(self, "DRR heatmap", "Exported CSV needs at least two numeric columns.")
            return
        curve_x_col, ok = QInputDialog.getItem(
            self,
            "DRR heatmap Y",
            "Y column (inside each separated CSV):",
            csv_numeric,
            0,
            False,
        )
        if not ok:
            return
        value_default = 1 if len(csv_numeric) > 1 and csv_numeric[0] == curve_x_col else 0
        value_col, ok = QInputDialog.getItem(
            self,
            "DRR heatmap Z",
            "Z column (color value):",
            csv_numeric,
            value_default,
            False,
        )
        if not ok:
            return

        rows: List[Dict[str, object]] = []
        for idx, rec in enumerate(records):
            csv_path = os.path.join(rec.folder_path, f"{rec.timestamp}.csv")
            if not os.path.isfile(csv_path):
                continue
            try:
                df = read_database_csv(csv_path)
            except Exception:
                continue
            if curve_x_col not in df.columns or value_col not in df.columns:
                continue
            if x_axis_col == "Selection order":
                axis_value = idx + 1
            else:
                axis_value = pd.to_numeric(pd.Series([rec.metadata.get(x_axis_col, "")]), errors="coerce").iloc[0]
            if pd.isna(axis_value):
                continue
            tmp = pd.DataFrame(
                {
                    "_sep_x": axis_value,
                    "_curve_y": pd.to_numeric(df[curve_x_col], errors="coerce"),
                    "_value": pd.to_numeric(df[value_col], errors="coerce"),
                }
            ).dropna()
            rows.extend(tmp.to_dict("records"))
        if not rows:
            QMessageBox.warning(self, "DRR heatmap", "No numeric data for selected columns.")
            return

        heat_df = pd.DataFrame(rows)
        pivot = heat_df.pivot_table(index="_curve_y", columns="_sep_x", values="_value", aggfunc="mean")
        pivot = pivot.sort_index().sort_index(axis=1)
        if pivot.empty:
            QMessageBox.warning(self, "DRR heatmap", "No heatmap grid could be built.")
            return

        dlg = QDialog(self)
        dlg.setWindowTitle(f"DRR heatmap: {value_col}")
        dlg.resize(760, 540)
        lay = QVBoxLayout(dlg)
        fig = Figure(figsize=(7.2, 4.8), dpi=120)
        ax = fig.add_subplot(111)
        im = ax.imshow(pivot.values, aspect="auto", origin="lower", cmap="RdBu_r")
        ax.set_xticks(range(len(pivot.columns)))
        ax.set_xticklabels([str(v) for v in pivot.columns], rotation=45, ha="right")
        ax.set_yticks(range(len(pivot.index)))
        ax.set_yticklabels([str(v) for v in pivot.index])
        ax.set_xlabel(x_axis_col)
        ax.set_ylabel(curve_x_col)
        cbar = fig.colorbar(im, ax=ax, label=value_col)
        fig.tight_layout()
        canvas = FigureCanvas(fig)
        attach_figure_context_menu(canvas, fig, dlg, "drr_heatmap.png", ax=ax, colorbar=cbar)
        lay.addWidget(canvas)
        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(dlg.close)
        lay.addWidget(buttons)
        dlg.exec()

    def _on_cell_edit_requested(self, row: int, col: int) -> None:
        if not self.cache:
            return
        col_name = self._table.column_name_at(col)
        if not self._is_editable_column(col_name):
            QMessageBox.information(
                self,
                "Edit",
                f"Column '{col_name or '(unknown)'}' cannot be edited here.",
            )
            return

        payload = self._row_payload(row)
        if not payload:
            return
        kind, eid = payload

        if col_name in ("Method", "Category"):
            self._edit_category_cell(kind, eid, row, col)
        elif col_name == "Label":
            self._edit_label_cell(kind, eid, row, col)
        elif col_name == "Note":
            self._edit_note_cell(kind, eid, row, col)
        elif kind == "record":
            self._edit_record_field_cell(kind, eid, row, col, col_name)

    def _edit_record_field_cell(
        self, kind: str, eid: str, row: int, col: int, col_name: str
    ) -> None:
        if kind != "record":
            QMessageBox.information(self, "Edit", "This field can only be edited on record rows.")
            return
        rec = next((r for r in self.cache.asc_records if r.id == eid), None)
        if rec is None:
            return

        if col_name == "Timestamp":
            current = rec.timestamp or ""
        elif col_name in ("Label", "Note"):
            return
        else:
            current = str(rec.metadata.get(col_name, ""))

        text, ok = QInputDialog.getText(
            self,
            col_name,
            f"Edit {col_name}.\nCurrent: {current or '(empty)'}",
            text=current,
        )
        if not ok:
            return
        self._apply_column_value(kind, eid, col_name, text)
        save_cache(self.cache)
        dec = rec.decimal_overrides.get(col_name)
        if col_name == "Timestamp":
            display = text.strip()
        else:
            display = format_metadata_value(text.strip(), dec)
        cell = self._table.item(row, col)
        if cell:
            cell.setText(display)
        self._on_selection_changed()

    def _category_choices(self) -> List[MeasCategory]:
        return [
            MeasCategory.RASHG,
            MeasCategory.PSHG,
            MeasCategory.SHG_IMAGING,
            MeasCategory.WHITE_LIGHT,
        ]

    def _edit_category_cell(self, kind: str, eid: str, row: int, col: int) -> None:
        entry = None
        if kind == "method":
            entry = next((m for m in self.cache.method_folders if m.id == eid), None)
        elif kind == "method_group":
            ms = self._method_groups.get(eid, [])
            entry = ms[0] if ms else None
        elif kind == "record":
            entry = next((r for r in self.cache.asc_records if r.id == eid), None)
        if entry is None:
            return

        current = effective_category(entry)
        items = [c.value for c in self._category_choices()]
        idx = items.index(current.value) if current.value in items else 0
        prompt = (
            f"Current: {current.value}\n"
            f"Auto-detected: {entry.category.value}\n"
            "Select method type (cache only, folders unchanged):"
        )
        choice, ok = QInputDialog.getItem(self, "Method type", prompt, items, idx, False)
        if not ok:
            return

        cat = MeasCategory(choice)
        if kind == "method_group":
            for m in self._method_groups.get(eid, []):
                set_category_override(m, cat)
        else:
            set_category_override(entry, cat)
        save_cache(self.cache)

        cell = self._table.item(row, col)
        if cell:
            cell.setText(cat.value + (" *" if entry.category_override else ""))

    def _propagate_label(self, kind: str, entry, new_label: str) -> None:
        if not self.cache:
            return
        if kind == "session":
            session_root = os.path.normpath(entry.folder_path) + os.sep
            for m in self.cache.method_folders:
                if m.session_id == entry.id:
                    m.label = new_label
            for r in self.cache.asc_records:
                if os.path.normpath(r.asc_path).startswith(session_root):
                    r.label = new_label
        elif kind == "method":
            folder_key = os.path.normcase(entry.folder_path)
            for r in self.cache.asc_records:
                if (
                    os.path.normcase(r.folder_path) == folder_key
                    and r.category == entry.category
                ):
                    r.label = new_label
        elif kind == "method_group":
            for m in entry:
                self._propagate_label("method", m, new_label)

    def _edit_label_cell(self, kind: str, eid: str, row: int, col: int) -> None:
        entry = None
        if kind == "session":
            entry = next((s for s in self.cache.sessions if s.id == eid), None)
        elif kind == "method":
            entry = next((m for m in self.cache.method_folders if m.id == eid), None)
        elif kind == "method_group":
            ms = self._method_groups.get(eid, [])
            entry = ms[0] if ms else None
        elif kind == "record":
            entry = next((r for r in self.cache.asc_records if r.id == eid), None)
        if entry is None:
            return

        current = entry.label or ""
        text, ok = QInputDialog.getText(
            self,
            "Label",
            f"Edit label.\nCurrent: {current or '(empty)'}",
            text=current,
        )
        if not ok:
            return
        entry.label = text.strip()
        if kind == "method_group":
            for m in self._method_groups.get(eid, []):
                m.label = entry.label
            self._propagate_label("method_group", self._method_groups.get(eid, []), entry.label)
        elif kind in ("session", "method"):
            self._propagate_label(kind, entry, entry.label)
        save_cache(self.cache)
        if self._nav_level == NavLevel.RECORDS:
            self._refresh_pump_background_status()
        sel_state = self._table.capture_selection_state()
        if self._nav_level == NavLevel.RECORDS and kind in ("session", "method"):
            self._populate_records(keep_filters=True)
            self._table.restore_selection_state(sel_state)
        elif self._nav_level == NavLevel.METHODS and kind == "session":
            self._populate_methods(keep_filters=True)
            self._table.restore_selection_state(sel_state)
        else:
            cell = self._table.item(row, col)
            if cell:
                cell.setText(entry.label)

    def _edit_note_cell(self, kind: str, eid: str, row: int, col: int) -> None:
        entry = None
        if kind == "session":
            entry = next((s for s in self.cache.sessions if s.id == eid), None)
        elif kind == "record":
            entry = next((r for r in self.cache.asc_records if r.id == eid), None)
        if entry is None:
            return

        current = entry.note or ""
        text, ok = QInputDialog.getMultiLineText(
            self,
            "Note",
            f"Edit note.\nCurrent:\n{current or '(empty)'}",
            text=current,
        )
        if not ok:
            return
        entry.note = text
        save_cache(self.cache)
        cell = self._table.item(row, col)
        if cell:
            cell.setText(entry.note)
        self._on_selection_changed()

    def _on_selection_changed(self) -> None:
        if not self.cache:
            return
        lines = []
        for kind, eid in self._selected_ids():
            if kind == "session":
                s = next((x for x in self.cache.sessions if x.id == eid), None)
                if s:
                    lines.append(f"• {s.date_str} {s.material} [{s.data_format.value}]")
                    if s.note:
                        lines.append(f"  Note: {s.note}")
            elif kind == "method":
                m = next((x for x in self.cache.method_folders if x.id == eid), None)
                if m:
                    cat = effective_category(m)
                    pump = effective_pump_mode(m)
                    tr = "Tr" if effective_time_resolve(m) else "—"
                    td = "TempDep" if effective_temp_dep(m) else "—"
                    lines.append(
                        f"• {os.path.basename(m.folder_path)} ({cat.value}, pump={pump.value}, {tr}, {td})"
                    )
            elif kind == "method_group":
                ms = self._method_groups.get(eid, [])
                if ms:
                    m = ms[0]
                    cat = effective_category(m)
                    name = m.method_info.raw_name if m.method_info else os.path.basename(m.folder_path)
                    suffix = f" ({len(ms)} sessions)" if len(ms) > 1 else ""
                    lines.append(f"• {name}{suffix} [{cat.value}]")
            elif kind == "record":
                r = next((x for x in self.cache.asc_records if x.id == eid), None)
                if r:
                    cat = effective_category(r)
                    lines.append(f"• {r.timestamp or r.metadata.get('asc_filename', '')} [{cat.value}]")
        self._notes.setPlainText("\n".join(lines))
        if self._nav_level == NavLevel.RECORDS:
            self._show_results()
            if self._current_pshg_roi_base() is not None:
                self._refresh_pump_background_status()

    def _selected_record(self) -> Optional[AscRecord]:
        row = self._table.primary_row()
        if row < 0 or not self.cache:
            return None
        payload = self._row_payload(row)
        if not payload or payload[0] != "record":
            return None
        eid = payload[1]
        return next((r for r in self.cache.asc_records if r.id == eid), None)

    def _preview_selected(self) -> None:
        rec = self._selected_record()
        if not rec or not os.path.isfile(rec.asc_path):
            QMessageBox.warning(self, "Preview", "Select a valid record first.")
            return
        if self._preview:
            self._preview.close(wait=True)
        self._preview = AscPreviewSession(rec.asc_path, cache=self.cache)
        self._preview.show()

    def _append_log(self, msg: str) -> None:
        if hasattr(self, "_log"):
            self._log.append(msg)

    def _finish_post_process(self, sel_state: Optional[Dict], output_dir: str = "") -> None:
        """Refresh UI after processing without blocking the dialog close."""
        if self.cache:
            for rec in self._records_for_current_view():
                if rec.processed:
                    apply_pshg_results_to_record(rec)
        save_cache(self.cache)
        self._populate_records(keep_filters=True)
        if sel_state:
            self._table.restore_selection_state(sel_state)
        self._refresh_pshg_roi_list()
        self._show_results()
        if output_dir:
            open_folder(output_dir)

    def _process_selected(self) -> None:
        if self._nav_level != NavLevel.RECORDS:
            return
        records = self._records_for_batch_selection()
        if not records:
            QMessageBox.warning(
                self,
                "Process",
                "Select row(s) with the row header (not column header).",
            )
            return
        if self._current_method:
            cat = effective_category(self._current_method)
        elif records:
            cat = effective_category(records[0])
        else:
            QMessageBox.warning(self, "Process", "Select a record first.")
            return
        if cat == MeasCategory.UNKNOWN:
            items = [c.value for c in (MeasCategory.RASHG, MeasCategory.PSHG, MeasCategory.SHG_IMAGING)]
            choice, ok = QInputDialog.getItem(self, "Measurement type", "Select method:", items, 0, False)
            if not ok:
                return
            cat = MeasCategory(choice)

        if len(records) == 1:
            rec = records[0]
            if not os.path.isfile(rec.asc_path):
                QMessageBox.warning(self, "Process", "Select a valid record first.")
                return
            dlg = ProcessDialog(
                cat,
                rec.asc_path,
                is_folder=False,
                metadata=rec.metadata,
                cache=self.cache,
                signal_record=rec,
                parent=self,
            )
            if dlg.exec():
                if dlg.result_data:
                    rec.processed = True
                    apply_pshg_results_to_record(rec)
                    val = rec.metadata.get("value", "")
                    self._append_log(f"Processed {os.path.basename(rec.asc_path)} → value={val}")
                    paths = collect_result_paths(dlg.result_data, rec.asc_path, category=cat)
                    self._gallery.set_images(paths)
                    sel_state = self._table.capture_selection_state()
                    QTimer.singleShot(
                        0,
                        lambda: self._finish_post_process(
                            sel_state,
                            dlg.result_data.get("output_dir", os.path.dirname(rec.asc_path)),
                        ),
                    )
                else:
                    self._show_results()
            return

        dlg = BatchProcessDialog(cat, records, cache=self.cache, parent=self)
        if dlg.exec():
            sel_state = self._table.capture_selection_state()
            out_dir = dlg.output_dir
            QTimer.singleShot(0, lambda: self._finish_post_process(sel_state, out_dir))

    def _show_results(self) -> None:
        rec = self._selected_record()
        if not rec:
            self._gallery.set_images([])
            return
        self._gallery.set_images(result_pngs_for_record(rec))

    def _pshg_saved_params(self, rec: AscRecord) -> Dict[str, object]:
        params = pshg_default_params()
        if self.cache:
            base = pshg_params_base_for_record(self.cache, rec)
            params.update(load_processing_params(processing_params_path(base, MeasCategory.PSHG.value)))
        params = merge_preset_params(self.cache, params)
        return self._pshg_params_with_roi(rec, params)

    def _pshg_track_params(
        self,
        rec: AscRecord,
        base_cache: Dict[str, Dict[str, object]],
    ) -> Dict[str, object]:
        """Reuse loaded ROI/preset params per scope; pump match stays per record."""
        if not self.cache:
            return self._pshg_saved_params(rec)
        base = pshg_params_base_for_record(self.cache, rec)
        if base not in base_cache:
            params = pshg_default_params()
            params.update(load_processing_params(processing_params_path(base, MeasCategory.PSHG.value)))
            params = merge_preset_params(self.cache, params)
            roi = self._selected_pshg_roi_rect()
            if roi is not None:
                params["roi_rect"] = roi
            base_cache[base] = params
        out = dict(base_cache[base])
        self._apply_pump_background_to_params(rec, out)
        return out

    def _ensure_pshg_values(self, records: List[AscRecord]) -> tuple[bool, bool]:
        """Return (success, values_changed)."""
        csv_cache: Dict[str, object] = {}
        missing = [r for r in records if not pshg_record_has_value(r, csv_cache)]
        if not missing:
            return True, False
        failed: List[tuple] = []
        params_cache: Dict[str, Dict[str, object]] = {}
        for rec in missing:
            try:
                process_pshg_single(
                    rec.asc_path,
                    metadata=rec.metadata,
                    params=self._pshg_track_params(rec, params_cache),
                    reselect_roi=False,
                    cache=self.cache,
                )
                rec.processed = True
                invalidate_pshg_results_cache(rec.asc_path, csv_cache)
                apply_pshg_results_to_record(rec, csv_cache)
            except Exception as exc:
                failed.append((rec, str(exc)))
        if failed:
            lines = "\n".join(
                f"{os.path.basename(r.asc_path)}: {msg}" for r, msg in failed[:6]
            )
            QMessageBox.warning(
                self,
                "Track",
                f"{len(failed)} file(s) could not be processed.\n"
                "If the message mentions ROI, select one in the ROI list (right panel) "
                "or enable Reselect ROI in Process.\n"
                f"{lines}",
            )
            return False, bool(missing) and len(failed) < len(missing)
        save_cache(self.cache)
        return True, True

    def _track_single_variable(self) -> None:
        if self._nav_level != NavLevel.RECORDS:
            QMessageBox.information(self, "Track", "Open a records list first.")
            return
        records = self._records_for_current_view()
        if not records:
            QMessageBox.information(self, "Track", "No records in the current view.")
            return
        cat = effective_category(self._current_method) if self._current_method else effective_category(records[0])
        if cat != MeasCategory.PSHG:
            QMessageBox.information(self, "Track", "Track single variable is currently supported for PSHG only.")
            return

        csv_cache: Dict[str, object] = {}
        metadata_updated = ensure_pshg_value_metadata(records, csv_cache)
        already = sum(1 for r in records if metadata_has_pshg_value(r))
        self._append_log(
            f"Track: {already}/{len(records)} record(s) already have value "
            f"(skip re-process; use Process to recompute)."
        )

        missing = [r for r in records if not pshg_record_has_value(r, csv_cache)]
        values_changed = False
        if missing:
            ok, values_changed = self._ensure_pshg_values(records)
            if not ok:
                sel_state = self._table.capture_selection_state()
                self._populate_records(keep_filters=True)
                self._table.restore_selection_state(sel_state)
                return
        elif metadata_updated:
            values_changed = True

        method = self._current_method
        if self._method_group:
            method = self._method_group[0]
        extra_keys = list(self._record_columns) if hasattr(self, "_record_columns") else []
        var_col = pick_track_variable(method, records, extra_keys=extra_keys)
        if not var_col:
            QMessageBox.warning(self, "Track", "Could not find a track variable for these records.")
            return

        distinguish = distinguish_polarization_for_var(var_col)
        distinguish_by = POL_DIFF_COL if distinguish else None
        groups = track_record_groups(records, var_col, distinguish_pol_diff=distinguish)
        if not groups:
            QMessageBox.information(self, "Track", "No track groups found.")
            return

        latest_two = groups[:2]
        series = build_track_plot_series(latest_two, var_col, distinguish_by=distinguish_by)
        if not series:
            QMessageBox.warning(self, "Track", "No plottable value data in the latest track groups.")
            return

        if values_changed or metadata_updated:
            sel_state = self._table.capture_selection_state()
            self._populate_records(keep_filters=True)
            self._table.restore_selection_state(sel_state)

        plot_title = "" if distinguish_by else f"value vs {var_col}"
        polar_plot = is_polarization_axis(var_col)
        saved_paths: List[str] = []
        for track_idx, (group, (xs, ys, window_title)) in enumerate(
            zip(latest_two, series[:2]), start=1
        ):
            try:
                out_path = track_plot_save_path(group, track_idx=track_idx)
                save_value_plot_png(
                    xs,
                    ys,
                    var_col,
                    "value",
                    out_path,
                    plot_title=plot_title,
                    polar=polar_plot,
                )
                saved_paths.append(out_path)
                if hasattr(self, "_log"):
                    self._log.append(f"Track plot {track_idx} saved: {out_path}")
            except OSError as exc:
                if hasattr(self, "_log"):
                    self._log.append(f"Track plot {track_idx} save failed: {exc}")

            if polar_plot:
                dlg = PedalPolarDialog(
                    xs,
                    ys,
                    var_col,
                    "value",
                    parent=None,
                    window_title=window_title,
                    plot_title=plot_title,
                )
            else:
                dlg = PshgCurveDialog(
                    xs,
                    ys,
                    var_col,
                    "value",
                    parent=None,
                    window_title=window_title,
                    plot_title=plot_title,
                )
            dlg.show()

        if saved_paths and hasattr(self, "_log"):
            self._log.append(f"Track: saved {len(saved_paths)} plot(s).")

    def _plot_pshg_results(self) -> None:
        if self._nav_level != NavLevel.RECORDS:
            QMessageBox.information(self, "Plot PSHG", "Open a method's records list first.")
            return
        rec = self._selected_record()
        if not rec:
            QMessageBox.information(self, "Plot PSHG", "Select a record in the same .asc folder.")
            return
        csv_path = pshg_results_csv_path(rec.asc_path)
        PshgPlotDialog(csv_path, parent=self).exec()

    def _adjust_column_decimals(self, delta: int) -> None:
        if self._nav_level != NavLevel.RECORDS or not self.cache:
            QMessageBox.information(
                self, "Decimals", "Open a records list and click a numeric column first."
            )
            return
        col_name = self._table.current_column_name()
        if not col_name:
            QMessageBox.information(
                self, "Decimals", "Click a cell in the column you want to format."
            )
            return
        if col_name in ("Timestamp", "ASC File", "Method", "Label", "Note"):
            QMessageBox.information(self, "Decimals", f"Column '{col_name}' is not numeric.")
            return

        records = self._records_for_current_view()
        if not records:
            return

        sample = records[0]
        current = sample.decimal_overrides.get(col_name, 3)
        new_dec = max(0, min(12, current + delta))

        for rec in records:
            rec.decimal_overrides[col_name] = new_dec
        save_cache(self.cache)
        sel_state = self._table.capture_selection_state()
        self._populate_records(keep_filters=True)
        self._table.restore_selection_state(sel_state)

    def _record_at_table_row(self, row: int) -> Optional[AscRecord]:
        payload = self._table.payload_at_row(row)
        if not payload or payload[0] != "record":
            return None
        return next((r for r in self.cache.asc_records if r.id == payload[1]), None)

    def _records_for_batch_selection(self) -> List[AscRecord]:
        if not self.cache:
            return []

        sel_state = self._table.capture_selection_state()
        if sel_state.get("kind") == "column":
            return []

        records: List[AscRecord] = []
        seen: set = set()

        def add_record(rec: Optional[AscRecord]) -> None:
            if rec and not rec.hidden and rec.id not in seen:
                records.append(rec)
                seen.add(rec.id)

        if self._nav_level == NavLevel.RECORDS:
            for row in self._table.selected_visible_row_indices():
                add_record(self._record_at_table_row(row))
            if records:
                return records

        for kind, eid in self._selected_ids():
            if kind == "record":
                add_record(next((r for r in self.cache.asc_records if r.id == eid), None))
            elif kind == "method":
                method = next((m for m in self.cache.method_folders if m.id == eid), None)
                if not method:
                    continue
                for r in self.cache.asc_records:
                    if r.folder_path == method.folder_path:
                        add_record(r)
            elif kind == "method_group":
                for method in self._method_groups.get(eid, []):
                    for r in self.cache.asc_records:
                        if r.folder_path == method.folder_path:
                            add_record(r)
            elif kind == "session":
                session = next((s for s in self.cache.sessions if s.id == eid), None)
                if not session:
                    continue
                for r in self.cache.asc_records:
                    if path_is_under(r.asc_path, session.folder_path) or path_is_under(
                        r.folder_path, session.folder_path
                    ):
                        add_record(r)
        return records

    def _pick_reference_column(self, records: List[AscRecord]) -> Optional[str]:
        if not records:
            return None
        if self._nav_level == NavLevel.RECORDS and hasattr(self, "_record_columns"):
            skip = {"Timestamp", "ASC File", "Method", "Label", "Note"}
            candidates = [c for c in self._record_columns if c not in skip]
        else:
            keys: set = set()
            for rec in records:
                keys.update(rec.metadata.keys())
            candidates = sorted(keys)
        if not candidates:
            candidates = ["Timestamp", "Label"]

        default = "Temperature" if "Temperature" in candidates else candidates[0]
        if is_polarization_only_sweep(records):
            pol_key = preferred_polarization_key(records)
            if pol_key and pol_key in candidates:
                default = pol_key
        idx = candidates.index(default) if default in candidates else 0
        choice, ok = QInputDialog.getItem(
            self,
            "Reference variable",
            "Sort and label by column:",
            candidates,
            idx,
            False,
        )
        return choice if ok else None

    def _rashg_crystal_analysis(self) -> None:
        records = self._records_for_batch_selection()
        if not records:
            QMessageBox.information(
                self,
                "RA SHG crystal analysis",
                "Select RA SHG record row(s) (PP / PS / SP / SS channels).",
            )
            return
        rashg = [r for r in records if effective_category(r) == MeasCategory.RASHG]
        if not rashg:
            QMessageBox.information(
                self,
                "RA SHG crystal analysis",
                "No RA SHG records in the selection.",
            )
            return
        open_rashg_crystal_dialog(rashg, cache=self.cache, parent=self)

    def _batch_process(self) -> None:
        records = self._records_for_batch_selection()
        if not records:
            QMessageBox.information(
                self,
                "Batch process",
                "Select row(s) with the row header (not column header).",
            )
            return
        if self._current_method:
            cat = effective_category(self._current_method)
        else:
            cat = effective_category(records[0])
        if cat == MeasCategory.UNKNOWN:
            items = [c.value for c in (MeasCategory.RASHG, MeasCategory.PSHG, MeasCategory.SHG_IMAGING)]
            choice, ok = QInputDialog.getItem(self, "Measurement type", "Select method:", items, 0, False)
            if not ok:
                return
            cat = MeasCategory(choice)
        dlg = BatchProcessDialog(cat, records, cache=self.cache, parent=self)
        if dlg.exec():
            open_folder(dlg.output_dir)
            self._show_results()

    def _records_for_pedal_heatmap(self) -> tuple[List[AscRecord], Optional[str]]:
        """Visible table rows only; optional X column from column/cell selection."""
        if not self.cache or self._nav_level != NavLevel.RECORDS:
            return [], None

        sel_state = self._table.capture_selection_state()
        default_x = sel_state.get("col_name")
        rows: List[int] = []

        kind = sel_state.get("kind")
        if kind == "column":
            col_name = sel_state.get("col_name")
            if not col_name or col_name in {"Timestamp", "ASC File", "Method", "Label", "Note"}:
                return [], None
            rows = self._table.visible_row_indices()
        elif kind == "cells":
            indexes = sel_state.get("indexes", [])
            cols = {c for _r, c in indexes}
            if len(cols) == 1:
                default_x = self._table.column_name_at(next(iter(cols)))
            rows = sorted({r for r, _c in indexes if not self._table.isRowHidden(r)})
        elif kind == "cell":
            row = sel_state.get("row", -1)
            if row >= 0 and not self._table.isRowHidden(row):
                rows = [row]
        elif kind == "rows":
            rows = [r for r in sel_state.get("rows", []) if not self._table.isRowHidden(r)]
        else:
            rows = self._table.selected_visible_row_indices()

        records: List[AscRecord] = []
        seen: set = set()
        for row in rows:
            rec = self._record_at_table_row(row)
            if rec and not rec.hidden and rec.id not in seen:
                records.append(rec)
                seen.add(rec.id)
        return records, default_x

    def _batch_pedal_heatmap(self) -> None:
        records, default_x = self._records_for_pedal_heatmap()
        if not records:
            QMessageBox.information(
                self,
                "Heatmap",
                "Select row(s) or a sweep column (e.g. Temperature).\n"
                "Only visible rows after column filters are included.",
            )
            return

        drr_records = [
            r
            for r in records
            if (effective_category(self._current_method) if self._current_method else effective_category(r))
            == MeasCategory.DRR
        ]
        if drr_records:
            self._plot_drr_separated_heatmap(drr_records)
            return

        eligible = []
        for r in records:
            cat = effective_category(self._current_method) if self._current_method else effective_category(r)
            if uses_pedal_plot(r, cat):
                eligible.append(r)
        if not eligible:
            QMessageBox.information(
                self,
                "Heatmap",
                "No polarization / pedal-plot measurements in the selection.",
            )
            return

        skip = {"Timestamp", "ASC File", "Method", "Label", "Note"}
        if default_x and default_x not in skip:
            x_col = default_x
        else:
            x_col = self._pick_reference_column(eligible)
        if not x_col:
            return

        series = collect_pedal_series(eligible, x_col)
        if not series:
            QMessageBox.warning(
                self,
                "Heatmap",
                "No pedal plot CSV found.\n"
                "Legacy RA SHG: PP_pedal_plot_data.csv in output/ or bs_output/\n"
                "New format: Process first to create *_pedal_plot_data.csv",
            )
            return

        cats = {
            effective_category(self._current_method) if self._current_method else effective_category(r)
            for r in eligible
        }
        title = (
            "RA SHG"
            if MeasCategory.RASHG in cats
            else "PSHG"
            if MeasCategory.PSHG in cats
            else "Pedal plot"
        )
        PedalHeatmapDialog(series, x_col, title=title, parent=self).exec()

    def _merge_selected(self) -> None:
        if self._nav_level != NavLevel.SESSIONS:
            QMessageBox.information(self, "Merge", "Merge is only available at the Sessions level.")
            return
        ids = [eid for kind, eid in self._selected_ids() if kind == "session"]
        if len(ids) < 2:
            QMessageBox.information(self, "Merge", "Select at least 2 sessions to merge (display only).")
            return
        primary = ids[0]
        primary_entry = next((s for s in self.cache.sessions if s.id == primary), None)
        for sid in ids[1:]:
            s = next((x for x in self.cache.sessions if x.id == sid), None)
            if s:
                s.merged_into = primary
        save_cache(self.cache)
        self._populate_sessions()
        if primary_entry:
            QMessageBox.information(
                self,
                "Merge",
                "Sessions merged by method (display only).\n"
                f"Open «{primary_entry.material or primary_entry.date_str}» to see "
                "combined methods and records.\n"
                "Use Unmerge to split them again.",
            )

    def _unmerge_selected(self, row: Optional[int] = None) -> None:
        if self._nav_level != NavLevel.SESSIONS or not self.cache:
            QMessageBox.information(self, "Unmerge", "Unmerge is only available at the Sessions level.")
            return
        ids = [eid for kind, eid in self._selected_ids() if kind == "session"]
        if not ids and row is not None:
            payload = self._row_payload(row)
            if payload and payload[0] == "session":
                ids = [payload[1]]
        if len(ids) != 1:
            QMessageBox.information(
                self,
                "Unmerge",
                "Select exactly one primary session that has merged children.",
            )
            return
        primary = ids[0]
        children = [s for s in self.cache.sessions if s.merged_into == primary]
        if not children:
            QMessageBox.information(self, "Unmerge", "This session has no merged children.")
            return
        primary_entry = next((s for s in self.cache.sessions if s.id == primary), None)
        names = ", ".join(s.material or s.date_str or s.id[:8] for s in children[:5])
        if len(children) > 5:
            names += f", … (+{len(children) - 5} more)"
        reply = QMessageBox.question(
            self,
            "Unmerge",
            f"Split {len(children)} merged session(s) from "
            f"«{primary_entry.material if primary_entry else primary}»?\n{names}",
            QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
        )
        if reply != QMessageBox.StandardButton.Yes:
            return
        for s in children:
            s.merged_into = None
        save_cache(self.cache)
        self._populate_sessions()
        QMessageBox.information(self, "Unmerge", f"Unmerged {len(children)} session(s).")

    def _hide_selected(self) -> None:
        if not self.cache:
            return
        for kind, eid in self._selected_ids():
            if kind == "session":
                s = next((x for x in self.cache.sessions if x.id == eid), None)
                if s:
                    s.hidden = True
            elif kind == "method":
                m = next((x for x in self.cache.method_folders if x.id == eid), None)
                if m:
                    m.hidden = True
            elif kind == "method_group":
                for m in self._method_groups.get(eid, []):
                    m.hidden = True
            elif kind == "record":
                r = next((x for x in self.cache.asc_records if x.id == eid), None)
                if r:
                    r.hidden = True
        save_cache(self.cache)
        if self._nav_level == NavLevel.SESSIONS:
            self._populate_sessions(keep_filters=True)
        elif self._nav_level == NavLevel.METHODS:
            self._populate_methods(keep_filters=True)
        else:
            self._populate_records(keep_filters=True)

    def _toggle_hidden(self) -> None:
        if not self.cache:
            return
        for coll in (self.cache.sessions, self.cache.method_folders, self.cache.asc_records):
            for item in coll:
                item.hidden = False
        save_cache(self.cache)
        if self._nav_level == NavLevel.SESSIONS:
            self._populate_sessions()
        elif self._nav_level == NavLevel.METHODS:
            self._populate_methods()
        else:
            self._populate_records()


    def _set_method_flags(self) -> None:
        if not self.cache or self._nav_level != NavLevel.METHODS:
            QMessageBox.information(
                self, "Method flags", "Select method folder(s) at the Methods level."
            )
            return
        method_ids = [eid for kind, eid in self._selected_ids() if kind == "method"]
        group_keys = [eid for kind, eid in self._selected_ids() if kind == "method_group"]
        methods = [
            next((m for m in self.cache.method_folders if m.id == mid), None)
            for mid in method_ids
        ]
        for key in group_keys:
            methods.extend(self._method_groups.get(key, []))
        methods = [m for m in methods if m]
        if not methods:
            QMessageBox.information(self, "Method flags", "Select at least one method folder.")
            return

        if len(methods) == 1:
            dlg = MethodFlagsDialog(methods[0], parent=self)
            if dlg.exec() != QDialog.DialogCode.Accepted:
                return
            tr, td, pump = dlg.values()
            set_method_flags(methods[0], time_resolve=tr, temp_dep=td, pump_mode=pump)
        else:
            tr, ok1 = QInputDialog.getItem(
                self, "Time resolve", "Time resolve (Tr):", ["No", "Yes"], 0, False
            )
            if not ok1:
                return
            td, ok2 = QInputDialog.getItem(
                self, "Temp dep", "Temperature dependence:", ["No", "Yes"], 0, False
            )
            if not ok2:
                return
            pump_items = [pm.value for pm in PumpMode]
            pump_choice, ok3 = QInputDialog.getItem(
                self, "Pump", "Pump mode:", pump_items, 0, False
            )
            if not ok3:
                return
            pump = PumpMode(pump_choice)
            for m in methods:
                set_method_flags(
                    m,
                    time_resolve=(tr == "Yes"),
                    temp_dep=(td == "Yes"),
                    pump_mode=pump,
                )

        save_cache(self.cache)
        self._populate_methods()

    def _clear_selected_cache(self) -> None:
        if not self.cache:
            return
        selected = self._selected_ids()
        if not selected:
            QMessageBox.information(self, "Clear cache", "Select one or more entries first.")
            return

        folders = collect_selected_folders(self.cache, selected)
        if not folders:
            QMessageBox.information(self, "Clear cache", "No folders resolved from selection.")
            return

        preview = "\n".join(f"• {f}" for f in sorted(folders)[:8])
        if len(folders) > 8:
            preview += f"\n… and {len(folders) - 8} more"
        reply = QMessageBox.question(
            self,
            "Clear cache",
            "Delete cache files under the selected folder(s) and all subfolders?\n\n"
            "This removes:\n"
            "  - .measurement_db_cache.json\n"
            "  - .proc_params_*.json\n"
            "  - local ROI sidecar files (dataproc_roi.txt, shg_imaging_roi.json)\n\n"
            f"{preview}",
            QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
            QMessageBox.StandardButton.No,
        )
        if reply != QMessageBox.StandardButton.Yes:
            return

        deleted: List[str] = []
        root_cache_hit = False
        root_cache_path = cache_path_for_root(self._root) if self._root else ""
        for folder in folders:
            for path in clear_caches_under(folder, include_db_cache=True):
                deleted.append(path)
                if root_cache_path and os.path.normcase(path) == os.path.normcase(root_cache_path):
                    root_cache_hit = True

        if root_cache_hit:
            self.cache = None
            self._invalidate_derived_caches()
            self._go_to_sessions()
            self._table.setRowCount(0)
            QMessageBox.information(
                self,
                "Clear cache",
                f"Removed {len(deleted)} cache file(s).\n"
                "The database index cache was cleared — click Rescan to rebuild.",
            )
        else:
            QMessageBox.information(
                self,
                "Clear cache",
                f"Removed {len(deleted)} cache file(s) under the selected folder(s).",
            )
        self._status.showMessage(f"Cleared {len(deleted)} cache file(s).", 5000)

    def _select_all_visible(self) -> None:
        self._table.select_all_visible_rows()

    def _batch_export(self) -> None:
        dest = QFileDialog.getExistingDirectory(self, "Export to")
        if not dest or not self.cache:
            return
        records = self._records_for_batch_selection()
        if not records:
            QMessageBox.information(
                self, "Export", "Select row(s) with the row header (not column header)."
            )
            return
        paths: List[str] = []
        for r in records:
            paths.extend(result_pngs_for_record(r))
        paths = sorted(set(paths))
        if not paths:
            QMessageBox.warning(self, "Export", "No result images found for the selection.")
            return
        exported = export_images(paths, dest)
        open_folder(dest)
        self._status.showMessage(f"Exported {len(exported)} image(s) to {dest}", 5000)

    def _batch_mosaic(self) -> None:
        if not self.cache:
            return
        records = self._records_for_batch_selection()
        if not records:
            QMessageBox.information(
                self, "Mosaic", "Select row(s) with the row header (not column header)."
            )
            return
        ref_col = self._pick_reference_column(records)
        if not ref_col:
            return
        records = sort_records_by_column(records, ref_col)
        paths, labels = [], []
        for r in records:
            ps = result_pngs_for_record(r)
            primary = pick_primary_result_png(ps, effective_category(r))
            if primary:
                paths.append(primary)
                labels.append(record_column_label(r, ref_col))
        if not paths:
            QMessageBox.warning(self, "Mosaic", "No result images found.")
            return
        out, _ = QFileDialog.getSaveFileName(self, "Save mosaic", "mosaic.png", "PNG (*.png)")
        if out:
            make_square_mosaic(paths, labels, out_path=out)
            open_folder(os.path.dirname(out))

    def _batch_mp4(self) -> None:
        if not self.cache:
            return
        records = self._records_for_batch_selection()
        if not records:
            QMessageBox.information(
                self, "MP4", "Select row(s) with the row header (not column header)."
            )
            return
        ref_col = self._pick_reference_column(records)
        if not ref_col:
            return
        records = sort_records_by_column(records, ref_col)
        paths = []
        for r in records:
            ps = result_pngs_for_record(r)
            primary = pick_primary_result_png(ps, effective_category(r))
            if primary:
                paths.append(primary)
        if not paths:
            QMessageBox.warning(self, "MP4", "No images found.")
            return
        out, _ = QFileDialog.getSaveFileName(self, "Save MP4", "results.mp4", "MP4 (*.mp4)")
        if out:
            images_to_mp4(paths, out)
            open_folder(os.path.dirname(out))


def run_app() -> None:
    import sys

    app = QApplication(sys.argv)
    app.setFont(QFont("Segoe UI", 10))
    win = MainWindow()
    win.show()
    sys.exit(app.exec())
