"""Persistent column-value filter with shift-range checkbox selection."""

from __future__ import annotations

from typing import Callable, List, Set

from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import (
    QDialog,
    QDialogButtonBox,
    QHBoxLayout,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QPushButton,
    QVBoxLayout,
)


class FilterValueList(QListWidget):
    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self._anchor_row = -1

    def mousePressEvent(self, event) -> None:
        item = self.itemAt(event.pos())
        row = self.row(item) if item else -1
        if (
            event.button() == Qt.MouseButton.LeftButton
            and event.modifiers() & Qt.KeyboardModifier.ShiftModifier
            and self._anchor_row >= 0
            and row >= 0
            and item is not None
        ):
            start, end = sorted((self._anchor_row, row))
            state = item.checkState()
            for r in range(start, end + 1):
                it = self.item(r)
                if it:
                    it.setCheckState(state)
            event.accept()
            return
        if item is not None:
            self._anchor_row = row
        super().mousePressEvent(event)


class ColumnFilterDialog(QDialog):
    """Checkbox filter — stays open while toggling; Shift+click toggles a range."""

    def __init__(
        self,
        col_name: str,
        values: List[str],
        current: Set[str],
        on_apply: Callable[[Set[str]], None],
        parent=None,
    ) -> None:
        super().__init__(parent)
        self._on_apply = on_apply
        self.setWindowTitle(f"Filter — {col_name}")
        self.setMinimumSize(260, 360)

        layout = QVBoxLayout(self)
        layout.addWidget(QLabel(f"Column: {col_name}\nShift+click to toggle a range."))

        self._list = FilterValueList()
        self._list.setSelectionMode(QListWidget.SelectionMode.ExtendedSelection)
        for val in values:
            label = val if val else "(empty)"
            item = QListWidgetItem(label)
            item.setFlags(item.flags() | Qt.ItemFlag.ItemIsUserCheckable)
            item.setCheckState(
                Qt.CheckState.Checked if val in current else Qt.CheckState.Unchecked
            )
            item.setData(Qt.ItemDataRole.UserRole, val)
            self._list.addItem(item)
        layout.addWidget(self._list)

        row = QHBoxLayout()
        all_btn = QPushButton("All")
        none_btn = QPushButton("None")
        all_btn.clicked.connect(self._select_all)
        none_btn.clicked.connect(self._select_none)
        row.addWidget(all_btn)
        row.addWidget(none_btn)
        row.addStretch()
        layout.addLayout(row)

        buttons = QDialogButtonBox(
            QDialogButtonBox.StandardButton.Apply | QDialogButtonBox.StandardButton.Close
        )
        buttons.button(QDialogButtonBox.StandardButton.Apply).clicked.connect(self._apply)
        buttons.rejected.connect(self.close)
        layout.addWidget(buttons)

    def _select_all(self) -> None:
        for i in range(self._list.count()):
            self._list.item(i).setCheckState(Qt.CheckState.Checked)

    def _select_none(self) -> None:
        for i in range(self._list.count()):
            self._list.item(i).setCheckState(Qt.CheckState.Unchecked)

    def _checked_values(self) -> Set[str]:
        out: Set[str] = set()
        for i in range(self._list.count()):
            item = self._list.item(i)
            if item.checkState() == Qt.CheckState.Checked:
                out.add(item.data(Qt.ItemDataRole.UserRole))
        return out

    def _apply(self) -> None:
        self._on_apply(self._checked_values())
