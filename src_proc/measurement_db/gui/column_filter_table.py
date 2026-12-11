"""Excel-style per-column filter, hide column, horizontal scroll."""

from __future__ import annotations

from typing import Any, Dict, List, Optional, Set

from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtGui import QAction
from PyQt6.QtWidgets import (
    QAbstractItemView,
    QHeaderView,
    QMenu,
    QTableWidget,
    QTableWidgetItem,
    QWidget,
)

from .column_filter_dialog import ColumnFilterDialog


class ColumnFilterTable(QTableWidget):
    """
    Table with:
      - Cell click → single cell selection
      - Row header click → select entire row
      - Column header click → select entire column
      - Right-click header → filter / hide column
      - Right-click cell → context menu (bulk set, collapse, etc.)
      - Double-click cell → edit (handled by main window)
    """

    cell_edit_requested = pyqtSignal(int, int)
    context_menu_requested = pyqtSignal(int, int, object)

    def __init__(self, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._column_filters: Dict[int, Optional[Set[str]]] = {}
        self._hidden_columns: Set[int] = set()
        self._filters_by_name: Dict[str, Set[str]] = {}
        self._hidden_by_name: Set[str] = set()
        self._row_ids: List[Any] = []
        self._column_labels: List[str] = []
        self._filter_dialogs: Dict[int, ColumnFilterDialog] = {}

        self.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectItems)
        self.setSelectionMode(QAbstractItemView.SelectionMode.ExtendedSelection)
        self.setHorizontalScrollMode(QAbstractItemView.ScrollMode.ScrollPerPixel)
        self.setVerticalScrollMode(QAbstractItemView.ScrollMode.ScrollPerPixel)
        self.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)
        self.customContextMenuRequested.connect(self._on_cell_context_menu)

        header = self.horizontalHeader()
        header.setStretchLastSection(False)
        header.setSectionResizeMode(QHeaderView.ResizeMode.Interactive)
        header.setDefaultSectionSize(140)
        header.setMinimumSectionSize(60)
        header.setSectionsClickable(True)
        header.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)
        header.customContextMenuRequested.connect(self._on_header_context_menu)
        header.sectionClicked.connect(self._on_column_header_clicked)

        vheader = self.verticalHeader()
        vheader.setSectionsClickable(True)
        vheader.sectionClicked.connect(self._on_row_header_clicked)

    def clear_data_keep_filters(self) -> None:
        """Clear table contents but preserve filters / hidden columns by column name."""
        filters_by_name = {}
        for col_idx, allowed in self._column_filters.items():
            if col_idx < len(self._column_labels):
                filters_by_name[self._column_labels[col_idx]] = set(allowed) if allowed else set()
        hidden_by_name = {
            self._column_labels[col_idx]
            for col_idx in self._hidden_columns
            if col_idx < len(self._column_labels)
        }
        self.setRowCount(0)
        self.setColumnCount(0)
        self._column_labels = []
        self._column_filters = {}
        self._hidden_columns = set()
        self._filters_by_name = filters_by_name
        self._hidden_by_name = hidden_by_name

    def _restore_filters_for_labels(self, labels: List[str]) -> None:
        filters_by_name = getattr(self, "_filters_by_name", {})
        hidden_by_name = getattr(self, "_hidden_by_name", set())
        for i, name in enumerate(labels):
            if name in filters_by_name:
                self._column_filters[i] = filters_by_name[name]
            if name in hidden_by_name:
                self._hidden_columns.add(i)
                self.setColumnHidden(i, True)

    def configure_columns(self, labels: List[str]) -> None:
        self._column_labels = list(labels)
        self.setColumnCount(len(labels))
        self.setHorizontalHeaderLabels(labels)
        for i in range(len(labels)):
            self.setColumnHidden(i, i in self._hidden_columns)
        self._restore_filters_for_labels(labels)

    def set_row_payloads(self, rows: List[List[str]], payloads: List[Any]) -> None:
        """Populate table; row payload stored on column 0 for drill-down."""
        self._row_ids = payloads
        self.setUpdatesEnabled(False)
        try:
            self.setRowCount(len(rows))
            for r, row_vals in enumerate(rows):
                payload = payloads[r] if r < len(payloads) else None
                for c, text in enumerate(row_vals):
                    item = QTableWidgetItem(text)
                    if c == 0 and payload is not None:
                        item.setData(Qt.ItemDataRole.UserRole, payload)
                    self.setItem(r, c, item)
            self._apply_column_filters()
        finally:
            self.setUpdatesEnabled(True)

    def column_name_at(self, col: int) -> Optional[str]:
        if col < 0 or col >= len(self._column_labels):
            return None
        return self._column_labels[col]

    def current_column_name(self) -> Optional[str]:
        col = self.currentColumn()
        if col < 0:
            sm = self.selectionModel()
            if sm:
                idxs = sm.selectedIndexes()
                if idxs:
                    col = idxs[0].column()
        return self.column_name_at(col)

    def primary_row(self) -> int:
        sm = self.selectionModel()
        if not sm:
            return -1
        idxs = sm.selectedIndexes()
        if idxs:
            return idxs[0].row()
        rows = sm.selectedRows()
        if rows:
            return rows[0].row()
        return self.currentRow()

    def column_index_by_name(self, name: str) -> int:
        try:
            return self._column_labels.index(name)
        except ValueError:
            return -1

    def capture_selection_state(self) -> Dict[str, Any]:
        sm = self.selectionModel()
        if not sm or self.rowCount() == 0:
            return {}
        idxs = sm.selectedIndexes()
        if not idxs:
            row = self.currentRow()
            col = self.currentColumn()
            if row >= 0 and col >= 0:
                return {"kind": "cell", "row": row, "col": col, "col_name": self.column_name_at(col)}
            return {}

        cols = {i.column() for i in idxs}
        rows = {i.row() for i in idxs}
        if len(cols) == 1 and len(rows) == self.rowCount():
            col = next(iter(cols))
            return {"kind": "column", "col": col, "col_name": self.column_name_at(col)}
        if len(idxs) == 1:
            idx = idxs[0]
            return {
                "kind": "cell",
                "row": idx.row(),
                "col": idx.column(),
                "col_name": self.column_name_at(idx.column()),
            }
        if sm.selectedRows() and len(rows) == len(sm.selectedRows()):
            return {"kind": "rows", "rows": sorted(rows)}
        return {"kind": "cells", "indexes": [(i.row(), i.column()) for i in idxs]}

    def restore_selection_state(self, state: Dict[str, Any]) -> None:
        if not state:
            return
        kind = state.get("kind")
        if kind == "column":
            col = state.get("col", -1)
            if col < 0 and state.get("col_name"):
                col = self.column_index_by_name(state["col_name"])
            if col >= 0:
                self.clearSelection()
                self.selectColumn(col)
            return
        if kind == "cell":
            row, col = state.get("row", -1), state.get("col", -1)
            if col < 0 and state.get("col_name"):
                col = self.column_index_by_name(state["col_name"])
            if row >= 0 and col >= 0 and row < self.rowCount() and col < self.columnCount():
                self.clearSelection()
                self.setCurrentCell(row, col)
                item = self.item(row, col)
                if item:
                    item.setSelected(True)
            return
        if kind == "rows":
            self.clearSelection()
            for row in state.get("rows", []):
                if 0 <= row < self.rowCount():
                    self.selectRow(row)
            return
        if kind == "cells":
            self.clearSelection()
            for row, col in state.get("indexes", []):
                item = self.item(row, col)
                if item:
                    item.setSelected(True)

    def visible_row_indices(self) -> List[int]:
        return [r for r in range(self.rowCount()) if not self.isRowHidden(r)]

    def selected_row_indices(self) -> List[int]:
        sm = self.selectionModel()
        if not sm:
            return []
        rows: Set[int] = set()
        for idx in sm.selectedRows():
            rows.add(idx.row())
        for idx in sm.selectedIndexes():
            rows.add(idx.row())
        return sorted(rows)

    def selected_visible_row_indices(self) -> List[int]:
        return [r for r in self.selected_row_indices() if not self.isRowHidden(r)]

    def select_all_visible_rows(self) -> None:
        self.clearSelection()
        for row in self.visible_row_indices():
            self.selectRow(row)

    def _on_row_header_clicked(self, row: int) -> None:
        self.clearSelection()
        self.selectRow(row)

    def _on_column_header_clicked(self, col: int) -> None:
        self.clearSelection()
        self.selectColumn(col)

    def _on_cell_context_menu(self, pos) -> None:
        item = self.itemAt(pos)
        if not item:
            return
        self.context_menu_requested.emit(
            item.row(), item.column(), self.viewport().mapToGlobal(pos)
        )

    def _unique_column_values(self, col: int) -> List[str]:
        vals: Set[str] = set()
        for row in range(self.rowCount()):
            cell = self.item(row, col)
            if cell:
                vals.add(cell.text())
        return sorted(vals, key=lambda x: (x == "", x))

    def _on_header_context_menu(self, pos) -> None:
        header = self.horizontalHeader()
        col = header.logicalIndexAt(pos)
        if col < 0:
            return

        col_name = self.horizontalHeaderItem(col).text() if self.horizontalHeaderItem(col) else f"Col {col}"
        menu = QMenu(self)

        hide_act = QAction(f"Hide column '{col_name}'", self)
        hide_act.triggered.connect(lambda: self._hide_column(col))
        menu.addAction(hide_act)

        show_act = QAction("Show all columns", self)
        show_act.triggered.connect(self._show_all_columns)
        menu.addSeparator()
        menu.addAction(show_act)

        clear_act = QAction("Clear filter on this column", self)
        clear_act.triggered.connect(lambda: self._clear_column_filter(col))
        menu.addAction(clear_act)
        menu.addSeparator()

        uniq = self._unique_column_values(col)
        current = self._column_filters.get(col)
        if current is None:
            current = set(uniq)

        filter_open = QAction(f"Filter values… ({col_name})", self)
        filter_open.triggered.connect(lambda: self._open_filter_dialog(col, col_name, uniq, current))
        menu.addAction(filter_open)
        menu.addSeparator()

        select_all = QAction("Select all values", self)
        select_all.triggered.connect(lambda: self._set_column_filter(col, set(uniq)))
        menu.addAction(select_all)

        deselect_all = QAction("Deselect all values", self)
        deselect_all.triggered.connect(lambda: self._set_column_filter(col, set()))
        menu.addAction(deselect_all)

        menu.exec(header.mapToGlobal(pos))

    def _open_filter_dialog(
        self, col: int, col_name: str, uniq: List[str], current: Set[str]
    ) -> None:
        existing = self._filter_dialogs.get(col)
        if existing is not None and existing.isVisible():
            existing.raise_()
            existing.activateWindow()
            return

        def on_apply(allowed: Set[str]) -> None:
            self._set_column_filter(col, allowed)

        dlg = ColumnFilterDialog(col_name, uniq, current, on_apply, parent=self)
        dlg.finished.connect(lambda _code: self._filter_dialogs.pop(col, None))
        self._filter_dialogs[col] = dlg
        dlg.show()

    def _hide_column(self, col: int) -> None:
        self._hidden_columns.add(col)
        self.setColumnHidden(col, True)

    def _show_all_columns(self) -> None:
        self._hidden_columns.clear()
        for i in range(self.columnCount()):
            self.setColumnHidden(i, False)

    def _clear_column_filter(self, col: int) -> None:
        self._column_filters.pop(col, None)
        self._apply_column_filters()

    def _set_column_filter(self, col: int, allowed: Set[str]) -> None:
        self._column_filters[col] = allowed
        self._apply_column_filters()

    def _toggle_filter_value(self, col: int, value: str, checked: bool) -> None:
        uniq = set(self._unique_column_values(col))
        current = self._column_filters.get(col)
        if current is None:
            current = set(uniq)
        if checked:
            current.add(value)
        else:
            current.discard(value)
        self._column_filters[col] = current
        self._apply_column_filters()

    def _apply_column_filters(self) -> None:
        active = {c: s for c, s in self._column_filters.items() if s is not None}
        for row in range(self.rowCount()):
            show = True
            for col, allowed in active.items():
                cell = self.item(row, col)
                text = cell.text() if cell else ""
                if text not in allowed:
                    show = False
                    break
            self.setRowHidden(row, not show)

    def payload_at_row(self, row: int):
        item = self.item(row, 0)
        return item.data(Qt.ItemDataRole.UserRole) if item else None

    def reset_filters_and_columns(self) -> None:
        self._column_filters.clear()
        self._hidden_columns.clear()
        self._filters_by_name = {}
        self._hidden_by_name = set()
        self._column_labels = []
        self.setRowCount(0)
        self.setColumnCount(0)

    def resize_columns_to_contents(self, min_width: int = 100, max_width: int = 320) -> None:
        self.resizeColumnsToContents()
        for i in range(self.columnCount()):
            w = self.columnWidth(i)
            self.setColumnWidth(i, max(min_width, min(w + 16, max_width)))
