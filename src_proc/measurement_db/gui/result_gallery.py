"""Thumbnail result gallery with context menu."""

from __future__ import annotations

import os
from typing import Callable, List, Optional

from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtGui import QAction, QPixmap
from PyQt6.QtWidgets import (
    QFileDialog,
    QFrame,
    QGridLayout,
    QLabel,
    QMenu,
    QScrollArea,
    QSizePolicy,
    QWidget,
)

from ..export_utils import copy_image_to_clipboard, export_images


class ThumbnailLabel(QLabel):
    clicked = pyqtSignal(str)
    right_clicked = pyqtSignal(str, object)

    def __init__(self, path: str, parent=None) -> None:
        super().__init__(parent)
        self.path = path
        self.setFixedSize(150, 150)
        self.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.setFrameStyle(QFrame.Shape.Box | QFrame.Shadow.Plain)
        self.setStyleSheet(
            "ThumbnailLabel { background: #152622; border: 1px solid #3d5c56; color: #b8d4ce; }"
        )
        pix = QPixmap(path)
        if not pix.isNull():
            self.setPixmap(pix.scaled(150, 150, Qt.AspectRatioMode.KeepAspectRatio, Qt.TransformationMode.SmoothTransformation))
        else:
            self.setText(os.path.basename(path)[:12])

    def mousePressEvent(self, event) -> None:
        if event.button() == Qt.MouseButton.LeftButton:
            self.clicked.emit(self.path)
        elif event.button() == Qt.MouseButton.RightButton:
            self.right_clicked.emit(self.path, event.globalPosition().toPoint())


class ResultGallery(QWidget):
    """Scrollable grid of result thumbnails."""

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self._paths: List[str] = []
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        self._container = QWidget()
        self._grid = QGridLayout(self._container)
        self._grid.setSpacing(8)
        scroll.setWidget(self._container)
        layout = QGridLayout(self)
        layout.addWidget(scroll)

    def set_images(self, paths: List[str]) -> None:
        self._paths = [p for p in paths if os.path.isfile(p)]
        while self._grid.count():
            item = self._grid.takeAt(0)
            if item.widget():
                item.widget().deleteLater()
        cols = 1
        for i, p in enumerate(self._paths):
            lbl = ThumbnailLabel(p)
            lbl.clicked.connect(self._on_click)
            lbl.right_clicked.connect(self._show_menu)
            self._grid.addWidget(lbl, i // cols, i % cols)

    def _on_click(self, path: str) -> None:
        from PyQt6.QtGui import QDesktopServices
        from PyQt6.QtCore import QUrl

        QDesktopServices.openUrl(QUrl.fromLocalFile(path))

    def _show_menu(self, path: str, global_pos) -> None:
        menu = QMenu(self)
        export_act = QAction("Export full image…", self)
        copy_act = QAction("Copy to clipboard", self)
        export_act.triggered.connect(lambda: self._export_one(path))
        copy_act.triggered.connect(lambda: copy_image_to_clipboard(path))
        menu.addAction(export_act)
        menu.addAction(copy_act)
        menu.exec(global_pos)

    def _export_one(self, path: str) -> None:
        dest = QFileDialog.getExistingDirectory(self, "Export to folder")
        if dest:
            export_images([path], dest)

    def all_paths(self) -> List[str]:
        return list(self._paths)
