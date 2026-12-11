"""Detail windows for method folders and individual ASC records."""

from __future__ import annotations

import os
from typing import Dict, List, Optional

import pandas as pd
from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtWidgets import (
    QAbstractItemView,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QMainWindow,
    QMessageBox,
    QPushButton,
    QSplitter,
    QTableWidget,
    QTableWidgetItem,
    QToolBar,
    QVBoxLayout,
    QWidget,
    QMenu,
    QInputDialog,
)

from ..category_utils import effective_category
from ..database_utils import read_database_csv
from ..cache_manager import save_cache
from ..export_utils import collect_result_paths, find_result_pngs
from ..pedal_plot_utils import find_pedal_csv
from ..models import AscRecord, MeasCategory, MethodFolderEntry, ScanCache
from .preview_window import AscPreviewSession
from .process_dialog import ProcessDialog
from .pshg_plot_dialog import PshgCurveDialog
from .result_gallery import ResultGallery


class FilterableTable(QTableWidget):
    """Table with sort, filter and decimal override support."""

    row_activated = pyqtSignal(str)
    context_action_requested = pyqtSignal(str, int, int)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setAlternatingRowColors(True)
        self.setSelectionBehavior(QTableWidget.SelectionBehavior.SelectRows)
        self.setSelectionMode(QAbstractItemView.SelectionMode.ExtendedSelection)
        self.setSortingEnabled(True)
        self.cellDoubleClicked.connect(self._on_dbl)
        self.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)
        self.customContextMenuRequested.connect(self._context_menu)
        self._records: List[AscRecord] = []
        self._decimal_cols: Dict[str, int] = {}
        self._filter_text = ""

    def load_records(self, records: List[AscRecord], columns: Optional[List[str]] = None) -> None:
        self._records = [r for r in records if not r.hidden]
        self._columns: List[str] = []
        if not self._records:
            self.setRowCount(0)
            self.setColumnCount(0)
            return

        if columns is None:
            keys = set()
            for r in self._records:
                keys.update(r.metadata.keys())
            columns = ["timestamp", "label", "note"] + sorted(k for k in keys if k != "Timestamp")
        self._columns = columns
        self.setColumnCount(len(columns))
        self.setHorizontalHeaderLabels(columns)
        self.setRowCount(len(self._records))

        for row, rec in enumerate(self._records):
            for col, key in enumerate(columns):
                if key == "timestamp":
                    val = rec.timestamp
                elif key == "label":
                    val = rec.label
                elif key == "note":
                    val = rec.note
                else:
                    val = rec.metadata.get(key, "")
                dec = rec.decimal_overrides.get(key)
                text = format_metadata_value(val, dec)
                item = QTableWidgetItem(text)
                item.setData(Qt.ItemDataRole.UserRole, rec.id)
                self.setItem(row, col, item)

    def apply_filter(self, text: str) -> None:
        self._filter_text = text.lower()
        for row in range(self.rowCount()):
            show = True
            if self._filter_text:
                show = any(
                    self._filter_text in (self.item(row, c).text().lower() if self.item(row, c) else "")
                    for c in range(self.columnCount())
                )
            self.setRowHidden(row, not show)

    def _on_dbl(self, row: int, _col: int) -> None:
        item = self.item(row, 0)
        if item:
            self.row_activated.emit(item.data(Qt.ItemDataRole.UserRole))

    def _context_menu(self, pos) -> None:
        row = self.rowAt(pos.y())
        col = self.columnAt(pos.x())
        if row < 0 or col < 0:
            return
        menu = QMenu(self)
        dec_act = menu.addAction("Set decimal places for column…")
        hide_col = menu.addAction("Hide this column")
        plot_db_cols = menu.addAction("Plot database columns…")
        export_drr = menu.addAction("Export selected rows to [timestamp].csv")
        plot_drr_csv = menu.addAction("Plot [timestamp].csv for this row…")
        action = menu.exec(self.mapToGlobal(pos))
        if action == dec_act:
            self._set_decimals(row, col)
        elif action == hide_col:
            self.setColumnHidden(col, True)
        elif action == plot_db_cols:
            self.context_action_requested.emit("plot_database_columns", row, col)
        elif action == export_drr:
            self.context_action_requested.emit("export_selected_rows", row, col)
        elif action == plot_drr_csv:
            self.context_action_requested.emit("plot_row_csv", row, col)

    def _set_decimals(self, row: int, col: int) -> None:
        if col >= len(self._columns):
            return
        key = self._columns[col]
        if key in ("timestamp", "label", "note"):
            return
        n, ok = QInputDialog.getInt(self, "Decimals", f"Decimal places for '{key}':", 3, 0, 12)
        if not ok:
            return
        item = self.item(row, 0)
        if not item:
            return
        rid = item.data(Qt.ItemDataRole.UserRole)
        for rec in self._records:
            if rec.id == rid:
                rec.decimal_overrides[key] = n
                val = rec.metadata.get(key, "")
                self.item(row, col).setText(format_metadata_value(val, n))
                break


class MethodDetailWindow(QMainWindow):
    """Shows database.csv entries for a method folder."""

    back_requested = pyqtSignal()

    def __init__(self, cache: ScanCache, entry: MethodFolderEntry, parent=None) -> None:
        super().__init__(parent)
        self.cache = cache
        self.entry = entry
        self.setWindowTitle(f"Method — {os.path.basename(entry.folder_path)}")
        self.resize(1100, 700)
        self._preview: Optional[AscPreviewSession] = None
        self._build_ui()
        self._reload_table()

    def _records_for_folder(self) -> List[AscRecord]:
        return [r for r in self.cache.asc_records if r.folder_path == self.entry.folder_path]

    def _build_ui(self) -> None:
        tb = QToolBar("Navigation")
        self.addToolBar(tb)
        back_btn = QPushButton("← Back")
        back_btn.clicked.connect(self.back_requested.emit)
        tb.addWidget(back_btn)

        central = QWidget()
        self.setCentralWidget(central)
        layout = QVBoxLayout(central)

        info = QLabel(
            f"<b>{self.entry.category.value}</b> — {self.entry.folder_path}<br>"
            f"{self.entry.asc_count} .asc files | database.csv: {'Yes' if self.entry.has_database_csv else 'No'}"
        )
        info.setTextFormat(Qt.TextFormat.RichText)
        layout.addWidget(info)

        filter_row = QHBoxLayout()
        filter_row.addWidget(QLabel("Filter:"))
        self._filter = QLineEdit()
        self._filter.setPlaceholderText("Type to filter rows…")
        self._filter.textChanged.connect(self._table.apply_filter)
        filter_row.addWidget(self._filter)
        layout.addLayout(filter_row)

        splitter = QSplitter(Qt.Orientation.Vertical)
        self._table = FilterableTable()
        self._table.row_activated.connect(self._open_file_detail)
        self._table.context_action_requested.connect(self._handle_table_context_action)
        splitter.addWidget(self._table)

        bottom = QWidget()
        bl = QVBoxLayout(bottom)
        btn_row = QHBoxLayout()
        prev_btn = QPushButton("Preview selected")
        proc_btn = QPushButton("Process")
        rescan_btn = QPushButton("Refresh results")
        heatmap_btn = QPushButton("Pedal heatmap…")
        prev_btn.clicked.connect(self._preview_selected)
        proc_btn.clicked.connect(self._process)
        rescan_btn.clicked.connect(self._show_results)
        heatmap_btn.clicked.connect(self._pedal_heatmap)
        btn_row.addWidget(prev_btn)
        btn_row.addWidget(proc_btn)
        btn_row.addWidget(rescan_btn)
        btn_row.addWidget(heatmap_btn)
        bl.addLayout(btn_row)
        self._gallery = ResultGallery()
        bl.addWidget(self._gallery)
        splitter.addWidget(bottom)
        splitter.setSizes([400, 300])
        layout.addWidget(splitter)

    def _reload_table(self) -> None:
        cols = None
        db = os.path.join(self.entry.folder_path, "database.csv")
        if os.path.isfile(db):
            try:
                df = read_database_csv(db, nrows=0)
                cols = ["timestamp", "label", "note"] + [c for c in df.columns if c != "Timestamp"]
            except Exception:
                pass
        self._table.load_records(self._records_for_folder(), cols)

    def _database_path(self) -> str:
        return os.path.join(self.entry.folder_path, "database.csv")

    def _database_df(self) -> Optional[pd.DataFrame]:
        db = self._database_path()
        if not os.path.isfile(db):
            return None
        try:
            return read_database_csv(db)
        except Exception as e:
            QMessageBox.critical(self, "database.csv", str(e))
            return None

    def _handle_table_context_action(self, action: str, row: int, _col: int) -> None:
        if action == "plot_database_columns":
            self._plot_database_columns()
        elif action == "export_selected_rows":
            if effective_category(self.entry) != MeasCategory.DRR:
                QMessageBox.information(self, "DRR", "This export is only for DRR database rows.")
                return
            self._export_selected_drr_rows()
        elif action == "plot_row_csv":
            if effective_category(self.entry) != MeasCategory.DRR:
                QMessageBox.information(self, "DRR", "This plot action is only for DRR exported CSV files.")
                return
            self._plot_drr_csv_for_row(row)

    def _numeric_database_columns(self, df: pd.DataFrame) -> List[str]:
        out: List[str] = []
        for col in df.columns:
            s = pd.to_numeric(df[col], errors="coerce")
            if s.notna().any():
                out.append(col)
        return out

    def _plot_dataframe_columns(self, df: pd.DataFrame, title: str) -> None:
        cols = self._numeric_database_columns(df)
        if len(cols) < 2:
            QMessageBox.information(self, "Plot", "Need at least two numeric columns.")
            return
        x_col, ok = QInputDialog.getItem(self, "X variable", "X column:", cols, 0, False)
        if not ok:
            return
        y_idx = 1 if len(cols) > 1 and cols[0] == x_col else 0
        y_col, ok = QInputDialog.getItem(self, "Y variable", "Y column:", cols, y_idx, False)
        if not ok:
            return
        plot_df = df.copy()
        plot_df["_x"] = pd.to_numeric(plot_df[x_col], errors="coerce")
        plot_df["_y"] = pd.to_numeric(plot_df[y_col], errors="coerce")
        plot_df = plot_df.dropna(subset=["_x", "_y"]).sort_values("_x")
        if plot_df.empty:
            QMessageBox.information(self, "Plot", "No numeric rows for selected columns.")
            return
        PshgCurveDialog(
            plot_df["_x"].values,
            plot_df["_y"].values,
            x_col,
            y_col,
            parent=self,
        ).exec()

    def _plot_database_columns(self) -> None:
        df = self._database_df()
        if df is None or df.empty:
            QMessageBox.information(self, "Plot", "No database.csv rows to plot.")
            return
        self._plot_dataframe_columns(df, "database.csv")

    def _selected_records(self) -> List[AscRecord]:
        records: List[AscRecord] = []
        for idx in sorted(self._table.selectionModel().selectedRows(), key=lambda x: x.row()):
            item = self._table.item(idx.row(), 0)
            if not item:
                continue
            rid = item.data(Qt.ItemDataRole.UserRole)
            rec = next((r for r in self.cache.asc_records if r.id == rid), None)
            if rec is not None and rec not in records:
                records.append(rec)
        return records

    def _export_selected_drr_rows(self) -> None:
        records = self._selected_records()
        if len(records) < 2:
            QMessageBox.information(self, "Export DRR", "Select at least two DRR rows.")
            return
        df = self._database_df()
        if df is None or df.empty or "Timestamp" not in df.columns:
            QMessageBox.warning(self, "Export DRR", "database.csv has no Timestamp column.")
            return
        timestamps = [str(r.timestamp).strip() for r in records if str(r.timestamp).strip()]
        if not timestamps:
            QMessageBox.warning(self, "Export DRR", "Selected rows have no timestamp.")
            return
        first_ts = timestamps[0]
        selected_df = df[df["Timestamp"].astype(str).isin(timestamps)].copy()
        if selected_df.empty:
            QMessageBox.warning(self, "Export DRR", "Selected rows were not found in database.csv.")
            return
        out_csv = os.path.join(self.entry.folder_path, f"{first_ts}.csv")
        selected_df.to_csv(out_csv, index=False)

        keep_mask = ~df["Timestamp"].astype(str).isin(timestamps[1:])
        df_new = df[keep_mask].copy()
        df_new.to_csv(self._database_path(), index=False)

        remove_ts = set(timestamps[1:])
        self.cache.asc_records = [
            r
            for r in self.cache.asc_records
            if not (r.folder_path == self.entry.folder_path and r.category == MeasCategory.DRR and r.timestamp in remove_ts)
        ]
        self.entry.asc_count = int(len(df_new))
        try:
            save_cache(self.cache)
        except Exception:
            pass
        self._reload_table()
        QMessageBox.information(self, "Export DRR", f"Saved {out_csv}\nKept row: {first_ts}")

    def _plot_drr_csv_for_row(self, row: int) -> None:
        item = self._table.item(row, 0)
        if not item:
            return
        rid = item.data(Qt.ItemDataRole.UserRole)
        rec = next((r for r in self.cache.asc_records if r.id == rid), None)
        if rec is None:
            return
        csv_path = os.path.join(self.entry.folder_path, f"{rec.timestamp}.csv")
        if not os.path.isfile(csv_path):
            QMessageBox.information(self, "Plot DRR", f"No exported CSV for {rec.timestamp}.")
            return
        try:
            df = read_database_csv(csv_path)
        except Exception as e:
            QMessageBox.critical(self, "Plot DRR", str(e))
            return
        self._plot_dataframe_columns(df, os.path.basename(csv_path))

    def _selected_record(self) -> Optional[AscRecord]:
        rows = self._table.selectionModel().selectedRows()
        if not rows:
            return None
        rid = self._table.item(rows[0].row(), 0).data(Qt.ItemDataRole.UserRole)
        for r in self.cache.asc_records:
            if r.id == rid:
                return r
        return None

    def _preview_selected(self) -> None:
        rec = self._selected_record()
        if not rec or not os.path.isfile(rec.asc_path):
            QMessageBox.warning(self, "Preview", "Select a valid row first.")
            return
        if self._preview:
            self._preview.close()
        self._preview = AscPreviewSession(rec.asc_path, cache=self.cache)
        self._preview.show()

    def _process(self) -> None:
        cat = effective_category(self.entry)
        if cat == MeasCategory.UNKNOWN:
            items = [c.value for c in (MeasCategory.RASHG, MeasCategory.PSHG, MeasCategory.SHG_IMAGING)]
            choice, ok = QInputDialog.getItem(self, "Measurement type", "Select method:", items, 0, False)
            if not ok:
                return
            cat = MeasCategory(choice)
        rec = self._selected_record()
        if not rec or not os.path.isfile(rec.asc_path):
            QMessageBox.warning(self, "Process", "Select a valid row first.")
            return
        cat = effective_category(self.entry)
        dlg = ProcessDialog(
            cat,
            rec.asc_path,
            is_folder=False,
            metadata=rec.metadata,
            cache=self.cache,
            parent=self,
        )
        if dlg.exec():
            self._show_results()

    def _show_results(self) -> None:
        rec = self._selected_record()
        paths: List[str] = []
        if rec:
            cat = effective_category(self.entry)
            paths = collect_result_paths(None, rec.asc_path, category=cat)
        if not paths:
            for sub in ("output", "bs_output"):
                d = os.path.join(self.entry.folder_path, sub)
                if os.path.isdir(d):
                    paths.extend(
                        os.path.join(d, f)
                        for f in os.listdir(d)
                        if f.lower().endswith(".png")
                    )
        self._gallery.set_images(sorted(set(paths)))

    def _pedal_heatmap(self) -> None:
        from ..export_utils import pedal_heatmap_from_csv
        from PyQt6.QtWidgets import QFileDialog

        rec = self._selected_record()
        if not rec:
            QMessageBox.information(self, "Heatmap", "Select a row first.")
            return
        csv_path = find_pedal_csv(rec)
        if not csv_path:
            QMessageBox.warning(self, "Heatmap", "No pedal plot CSV — process first.")
            return
        x_col, ok = QInputDialog.getText(self, "X axis", "Variable column name:", text="Temperature")
        if not ok or not x_col:
            return
        out, _ = QFileDialog.getSaveFileName(self, "Save heatmap", f"{stem}_pedal_heatmap.png", "PNG (*.png)")
        if out:
            try:
                pedal_heatmap_from_csv(csv_path, x_col, out)
                QMessageBox.information(self, "Heatmap", f"Saved {out}")
            except Exception as e:
                QMessageBox.critical(self, "Heatmap", str(e))

    def _open_file_detail(self, record_id: str) -> None:
        rec = next((r for r in self.cache.asc_records if r.id == record_id), None)
        if rec:
            win = FileDetailWindow(self.cache, rec, self.entry.category, parent=None)
            win.show()


class FileDetailWindow(QMainWindow):
    """Single ASC: preview, results, process."""

    def __init__(
        self,
        cache: ScanCache,
        record: AscRecord,
        category: MeasCategory,
        parent=None,
    ) -> None:
        super().__init__(parent)
        self.cache = cache
        self.record = record
        self.category = category if category != MeasCategory.UNKNOWN else record.category
        self.setWindowTitle(f"Data — {record.timestamp}")
        self.resize(900, 650)
        self._build_ui()
        self._refresh_gallery()

    def _build_ui(self) -> None:
        central = QWidget()
        self.setCentralWidget(central)
        layout = QVBoxLayout(central)
        layout.addWidget(QLabel(f"<b>{self.record.asc_path}</b>"))
        if self.record.metadata:
            meta = " | ".join(f"{k}: {v}" for k, v in list(self.record.metadata.items())[:8])
            layout.addWidget(QLabel(meta))

        row = QHBoxLayout()
        for text, slot in [
            ("Preview (inferno)", self._preview),
            ("Process", self._process),
            ("Refresh results", self._refresh_gallery),
        ]:
            b = QPushButton(text)
            b.clicked.connect(slot)
            row.addWidget(b)
        layout.addLayout(row)
        self._gallery = ResultGallery()
        layout.addWidget(self._gallery)

    def _preview(self) -> None:
        if os.path.isfile(self.record.asc_path):
            AscPreviewSession(self.record.asc_path, cache=self.cache).show()

    def _process(self) -> None:
        cat = self.category
        if cat == MeasCategory.UNKNOWN:
            cat = self._pick_category()
            if cat is None:
                return
        if cat == MeasCategory.UNKNOWN:
            QMessageBox.warning(self, "Process", "Please select a measurement type.")
            return
        dlg = ProcessDialog(
            cat,
            self.record.asc_path,
            is_folder=False,
            metadata=self.record.metadata,
            parent=self,
        )
        if dlg.exec():
            self._refresh_gallery()

    def _pick_category(self) -> Optional[MeasCategory]:
        items = [c.value for c in (MeasCategory.RASHG, MeasCategory.PSHG, MeasCategory.SHG_IMAGING)]
        choice, ok = QInputDialog.getItem(self, "Measurement type", "Select method:", items, 0, False)
        if not ok:
            return None
        return MeasCategory(choice)

    def _refresh_gallery(self) -> None:
        paths = collect_result_paths(None, self.record.asc_path, category=self.category)
        self._gallery.set_images(paths)
