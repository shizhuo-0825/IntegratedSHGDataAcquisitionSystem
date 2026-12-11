"""Collapse records by column values; plot / heatmap within groups."""

from __future__ import annotations

import os
from typing import Dict, List, Optional, Sequence

import matplotlib

matplotlib.use("QtAgg")
import numpy as np
import pandas as pd
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure
from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import (
    QAbstractItemView,
    QDialog,
    QDialogButtonBox,
    QHBoxLayout,
    QInputDialog,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QMessageBox,
    QPushButton,
    QSplitter,
    QTableWidget,
    QTableWidgetItem,
    QVBoxLayout,
    QWidget,
)

from ..export_utils import format_metadata_value
from ..asc_parser import extract_timestamp_stem
from ..models import AscRecord, MeasCategory
from ..pshg_pipeline import POL_DIFF_COL, pshg_results_csv_path, polarization_difference_deg
from .plot_style import attach_figure_context_menu, is_polarization_axis
from .pshg_plot_dialog import MultiCurveDialog, PedalPolarDialog, PshgCurveDialog


def _format_cell(val, decimals: Optional[int]) -> str:
    if decimals is not None:
        return format_metadata_value(val, decimals)
    return str(val).strip() if val is not None else ""


def build_records_dataframe(records: Sequence[AscRecord]) -> pd.DataFrame:
    rows: List[Dict[str, str]] = []
    for rec in records:
        row: Dict[str, str] = {}
        for k, v in rec.metadata.items():
            if k == "asc_filename":
                continue
            row[k] = _format_cell(v, rec.decimal_overrides.get(k))
        row.setdefault("Timestamp", rec.timestamp or "")
        row["Label"] = rec.label or ""
        row["Note"] = rec.note or ""

        csv_path = pshg_results_csv_path(rec.asc_path)
        if os.path.isfile(csv_path):
            try:
                cdf = pd.read_csv(csv_path, dtype=str, keep_default_na=False)
                ts = extract_timestamp_stem(row.get("Timestamp", ""))
                match = pd.DataFrame()
                if ts and "Timestamp" in cdf.columns:
                    match = cdf[cdf["Timestamp"].astype(str).map(extract_timestamp_stem) == ts]
                if match.empty and "ASC_File" in cdf.columns:
                    match = cdf[cdf["ASC_File"] == os.path.basename(rec.asc_path)]
                if not match.empty:
                    val = match.iloc[0].get("value", match.iloc[0].get("Result", ""))
                    if str(val).strip():
                        row["value"] = _format_cell(val, rec.decimal_overrides.get("value"))
            except (OSError, ValueError, pd.errors.ParserError):
                pass

        pol_diff = polarization_difference_deg(
            rec.metadata, rec.decimal_overrides, formatted_row=row
        )
        if pol_diff is not None:
            row[POL_DIFF_COL] = str(pol_diff)

        row["_record_id"] = rec.id
        row["_asc_path"] = rec.asc_path
        rows.append(row)
    return pd.DataFrame(rows) if rows else pd.DataFrame()


def _numeric_columns(df: pd.DataFrame, skip: Sequence[str]) -> List[str]:
    out: List[str] = []
    for col in df.columns:
        if col.startswith("_") or col in skip:
            continue
        vals = pd.to_numeric(df[col], errors="coerce")
        if vals.notna().sum() >= max(1, len(df) // 4):
            out.append(col)
    return out


class CollapseDialog(QDialog):
    """Collapse rows by chosen columns; plot / heatmap within the selected group."""

    _DEFAULT_GROUP_COLS = ("Temperature", "Pump_power", "Probe_power")

    def __init__(
        self,
        records: List[AscRecord],
        category: MeasCategory,
        df: pd.DataFrame,
        group_candidates: List[str],
        parent=None,
    ) -> None:
        super().__init__(parent)
        self._records = records
        self._category = category
        self._df = df
        self._group_candidates = group_candidates
        self._groups: Dict[str, pd.DataFrame] = {}
        self.setWindowTitle(f"Collapse — {category.value}")
        self.resize(1000, 760)

        layout = QVBoxLayout(self)

        split = QSplitter(Qt.Orientation.Horizontal)

        left = QWidget()
        left_lay = QVBoxLayout(left)
        left_lay.setContentsMargins(0, 0, 0, 0)

        left_lay.addWidget(QLabel("Collapse by columns (match after decimal formatting):"))
        self._group_col_list = QListWidget()
        self._group_col_list.setMaximumHeight(130)
        for name in group_candidates:
            item = QListWidgetItem(name)
            item.setFlags(item.flags() | Qt.ItemFlag.ItemIsUserCheckable)
            checked = name in self._DEFAULT_GROUP_COLS
            item.setCheckState(
                Qt.CheckState.Checked if checked else Qt.CheckState.Unchecked
            )
            self._group_col_list.addItem(item)
        left_lay.addWidget(self._group_col_list)

        update_btn = QPushButton("Update groups")
        update_btn.clicked.connect(self._rebuild_groups)
        left_lay.addWidget(update_btn)

        left_lay.addWidget(QLabel("Groups:"))
        self._group_list = QListWidget()
        self._group_list.setMinimumHeight(320)
        self._group_list.setSelectionMode(QAbstractItemView.SelectionMode.ExtendedSelection)
        self._group_list.currentRowChanged.connect(self._show_group)
        left_lay.addWidget(self._group_list, stretch=1)

        split.addWidget(left)

        right = QWidget()
        rlay = QVBoxLayout(right)
        rlay.setContentsMargins(0, 0, 0, 0)
        self._sub_table = QTableWidget()
        rlay.addWidget(self._sub_table, stretch=1)

        btn_row = QHBoxLayout()
        plot_btn = QPushButton("Plot variable…")
        plot_btn.clicked.connect(self._plot_variable)
        plot_groups_btn = QPushButton("Plot selected groups…")
        plot_groups_btn.clicked.connect(self._plot_selected_groups_variable)
        heat_btn = QPushButton("Heatmap (2 variables)…")
        heat_btn.clicked.connect(self._plot_heatmap)
        btn_row.addWidget(plot_btn)
        btn_row.addWidget(plot_groups_btn)
        btn_row.addWidget(heat_btn)
        btn_row.addStretch()
        rlay.addLayout(btn_row)
        split.addWidget(right)

        split.setStretchFactor(0, 2)
        split.setStretchFactor(1, 5)
        layout.addWidget(split, stretch=1)

        self._group_label = QLabel("")
        layout.addWidget(self._group_label)

        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.close)
        layout.addWidget(buttons)

        self._rebuild_groups()

    def _selected_group_cols(self) -> List[str]:
        cols: List[str] = []
        for i in range(self._group_col_list.count()):
            item = self._group_col_list.item(i)
            if item and item.checkState() == Qt.CheckState.Checked:
                cols.append(item.text())
        return cols

    def _rebuild_groups(self) -> None:
        group_cols = self._selected_group_cols()
        if not group_cols:
            QMessageBox.information(
                self, "Collapse", "Check at least one column to group by."
            )
            return

        self._group_cols = group_cols
        self._groups.clear()
        for key, sub in self._df.groupby(group_cols, dropna=False):
            label = " | ".join(
                f"{c}={v}"
                for c, v in zip(group_cols, key if isinstance(key, tuple) else (key,))
            )
            self._groups[label] = sub.reset_index(drop=True)

        prev = self._group_list.currentItem()
        prev_text = prev.text() if prev else ""

        self._group_list.blockSignals(True)
        self._group_list.clear()
        for name in sorted(self._groups.keys()):
            self._group_list.addItem(name)
        self._group_list.blockSignals(False)

        if prev_text:
            matches = self._group_list.findItems(prev_text, Qt.MatchFlag.MatchExactly)
            if matches:
                self._group_list.setCurrentItem(matches[0])
        if self._group_list.currentRow() < 0 and self._group_list.count():
            self._group_list.setCurrentRow(0)

        self._group_label.setText(f"Grouped by: {', '.join(group_cols)}")
        self._show_group(self._group_list.currentRow())

    def _current_group_df(self) -> Optional[pd.DataFrame]:
        item = self._group_list.currentItem()
        if not item:
            return None
        return self._groups.get(item.text())

    def _selected_group_dfs(self) -> Dict[str, pd.DataFrame]:
        out: Dict[str, pd.DataFrame] = {}
        for item in self._group_list.selectedItems():
            sub = self._groups.get(item.text())
            if sub is not None and not sub.empty:
                out[item.text()] = sub
        return out

    def _show_group(self, _row: int) -> None:
        sub = self._current_group_df()
        if sub is None or sub.empty:
            self._sub_table.setRowCount(0)
            self._sub_table.setColumnCount(0)
            return
        cols = [c for c in sub.columns if not c.startswith("_")]
        self._sub_table.setColumnCount(len(cols))
        self._sub_table.setHorizontalHeaderLabels(cols)
        self._sub_table.setRowCount(len(sub))
        for r in range(len(sub)):
            for c, col in enumerate(cols):
                self._sub_table.setItem(r, c, QTableWidgetItem(str(sub.iloc[r][col])))

    def _plot_variable(self) -> None:
        sub = self._current_group_df()
        if sub is None or sub.empty:
            return
        cols = _numeric_columns(sub, skip=("_record_id", "_asc_path"))
        if not cols:
            QMessageBox.information(self, "Plot", "No numeric columns in this group.")
            return
        x_col, ok1 = QInputDialog.getItem(self, "X axis", "X column:", cols, 0, False)
        if not ok1:
            return
        y_default = "value" if "value" in cols else cols[0]
        y_idx = cols.index(y_default) if y_default in cols else 0
        y_col, ok2 = QInputDialog.getItem(self, "Y axis", "Y column:", cols, y_idx, False)
        if not ok2:
            return
        x = pd.to_numeric(sub[x_col], errors="coerce")
        y = pd.to_numeric(sub[y_col], errors="coerce")
        mask = x.notna() & y.notna()
        if not mask.any():
            QMessageBox.warning(self, "Plot", "No numeric data for selected columns.")
            return
        order = np.argsort(x[mask])
        xv = x[mask].values[order]
        yv = y[mask].values[order]

        if is_polarization_axis(x_col):
            PedalPolarDialog(xv, yv, x_col, y_col, parent=self).exec()
        else:
            PshgCurveDialog(xv, yv, x_col, y_col, parent=self).exec()

    def _plot_selected_groups_variable(self) -> None:
        groups = self._selected_group_dfs()
        if len(groups) < 2:
            QMessageBox.information(self, "Plot", "Select at least two groups first.")
            return
        combined = pd.concat(groups.values(), ignore_index=True)
        cols = _numeric_columns(combined, skip=("_record_id", "_asc_path"))
        if not cols:
            QMessageBox.information(self, "Plot", "No numeric columns in selected groups.")
            return
        x_col, ok1 = QInputDialog.getItem(self, "X axis", "X column:", cols, 0, False)
        if not ok1:
            return
        y_default = "value" if "value" in cols else cols[0]
        y_idx = cols.index(y_default) if y_default in cols else 0
        y_col, ok2 = QInputDialog.getItem(self, "Y axis", "Y column:", cols, y_idx, False)
        if not ok2:
            return

        series = []
        for label, sub in groups.items():
            if x_col not in sub.columns or y_col not in sub.columns:
                continue
            x = pd.to_numeric(sub[x_col], errors="coerce")
            y = pd.to_numeric(sub[y_col], errors="coerce")
            mask = x.notna() & y.notna()
            if not mask.any():
                continue
            order = np.argsort(x[mask])
            series.append((x[mask].values[order], y[mask].values[order], label))
        if not series:
            QMessageBox.warning(self, "Plot", "No numeric data for selected columns.")
            return
        MultiCurveDialog(
            series,
            x_col,
            y_col,
            title=f"Grouped plot: {y_col} vs {x_col}",
            parent=self,
        ).exec()

    def _plot_heatmap(self) -> None:
        sub = self._current_group_df()
        if sub is None or len(sub) < 2:
            QMessageBox.information(self, "Heatmap", "Need at least 2 rows in the group.")
            return
        cols = _numeric_columns(sub, skip=("_record_id", "_asc_path"))
        if len(cols) < 2:
            QMessageBox.information(self, "Heatmap", "Need two numeric columns.")
            return
        x_col, ok1 = QInputDialog.getItem(self, "Heatmap X", "Column for X:", cols, 0, False)
        if not ok1:
            return
        y_col, ok2 = QInputDialog.getItem(
            self, "Heatmap Y", "Column for Y:", cols, min(1, len(cols) - 1), False
        )
        if not ok2:
            return
        v_default = "value" if "value" in cols else cols[0]
        v_idx = cols.index(v_default) if v_default in cols else 0
        v_col, ok3 = QInputDialog.getItem(self, "Heatmap value", "Color column:", cols, v_idx, False)
        if not ok3:
            return

        df = sub.copy()
        df["_x"] = pd.to_numeric(df[x_col], errors="coerce")
        df["_y"] = pd.to_numeric(df[y_col], errors="coerce")
        df["_z"] = pd.to_numeric(df[v_col], errors="coerce")
        df = df.dropna(subset=["_x", "_y", "_z"])
        if df.empty:
            QMessageBox.warning(self, "Heatmap", "No numeric data.")
            return

        pivot = df.pivot_table(index="_y", columns="_x", values="_z", aggfunc="mean")
        pivot = pivot.sort_index().sort_index(axis=1)

        dlg = QDialog(self)
        dlg.setWindowTitle(f"Heatmap: {v_col}")
        dlg.resize(720, 520)
        lay = QVBoxLayout(dlg)
        fig = Figure(figsize=(7, 4.5), dpi=120)
        ax = fig.add_subplot(111)
        im = ax.imshow(pivot.values, aspect="auto", origin="lower", cmap="RdBu_r")
        ax.set_xticks(range(len(pivot.columns)))
        ax.set_xticklabels([str(v) for v in pivot.columns], rotation=45, ha="right")
        ax.set_yticks(range(len(pivot.index)))
        ax.set_yticklabels([str(v) for v in pivot.index])
        ax.set_xlabel(x_col)
        ax.set_ylabel(y_col)
        cbar = fig.colorbar(im, ax=ax, label=v_col)
        fig.tight_layout()
        canvas = FigureCanvas(fig)
        attach_figure_context_menu(canvas, fig, dlg, "collapse_heatmap.png", ax=ax, colorbar=cbar)
        lay.addWidget(canvas)
        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(dlg.close)
        lay.addWidget(buttons)
        dlg.exec()


def open_collapse_dialog(
    records: List[AscRecord],
    category: MeasCategory,
    parent=None,
) -> None:
    if not records:
        QMessageBox.information(parent, "Collapse", "No records.")
        return
    df = build_records_dataframe(records)
    if df.empty:
        QMessageBox.warning(parent, "Collapse", "No data rows.")
        return
    skip = {"_record_id", "_asc_path", "ASC_File"}
    candidates = [c for c in df.columns if not c.startswith("_") and c not in skip]
    CollapseDialog(records, category, df, candidates, parent=parent).exec()
