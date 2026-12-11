"""Plot PSHG per-file results from output/pshg_results.csv."""

from __future__ import annotations

import os
from typing import List, Optional, Sequence

import matplotlib

matplotlib.use("QtAgg")
import matplotlib.pyplot as plt
import pandas as pd
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure

from PyQt6.QtWidgets import (
    QComboBox,
    QDialog,
    QDialogButtonBox,
    QFormLayout,
    QLabel,
    QMessageBox,
    QVBoxLayout,
)

from .plot_style import attach_figure_context_menu, is_polarization_axis, plot_curve, plot_filled_pedal


class PedalPolarDialog(QDialog):
    """Filled polar pedal plot for polarization-angle sweeps."""

    def __init__(
        self,
        angles_deg,
        values,
        x_name: str,
        y_name: str,
        parent=None,
        *,
        window_title: Optional[str] = None,
        plot_title: Optional[str] = None,
    ) -> None:
        super().__init__(parent)
        self.setWindowTitle(window_title or f"Pedal plot: {y_name} vs {x_name}")
        self.resize(640, 640)
        layout = QVBoxLayout(self)

        fig = Figure(figsize=(6, 6), dpi=120)
        ax = fig.add_subplot(111, projection="polar")
        plot_filled_pedal(ax, angles_deg, values)
        if plot_title is not None:
            if plot_title:
                ax.set_title(plot_title, pad=16)
        else:
            ax.set_title(f"{y_name} vs {x_name}", pad=16)
        fig.tight_layout()

        canvas = FigureCanvas(fig)
        attach_figure_context_menu(
            canvas,
            fig,
            self,
            default_name=f"pedal_{y_name}_vs_{x_name}.png".replace(" ", "_"),
            ax=ax,
        )
        layout.addWidget(canvas)

        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.close)
        layout.addWidget(buttons)


class PshgCurveDialog(QDialog):
    """Interactive single-variable curve with export / copy."""

    def __init__(
        self,
        x,
        y,
        x_name: str,
        y_name: str,
        parent=None,
        *,
        window_title: Optional[str] = None,
        plot_title: Optional[str] = None,
    ) -> None:
        super().__init__(parent)
        self.setWindowTitle(window_title or f"PSHG: {y_name} vs {x_name}")
        self.resize(720, 480)
        layout = QVBoxLayout(self)

        fig = Figure(figsize=(7, 4), dpi=120)
        ax = fig.add_subplot(111)
        plot_curve(ax, x, y)
        ax.set_xlabel(x_name)
        ax.set_ylabel(y_name)
        if plot_title is not None:
            if plot_title:
                ax.set_title(plot_title)
        else:
            ax.set_title(f"PSHG: {y_name} vs {x_name}")
        ax.grid(True, alpha=0.3)
        fig.tight_layout()

        canvas = FigureCanvas(fig)
        attach_figure_context_menu(
            canvas,
            fig,
            self,
            default_name=f"plot_{y_name}_vs_{x_name}.png".replace(" ", "_"),
            ax=ax,
        )
        layout.addWidget(canvas)

        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.close)
        layout.addWidget(buttons)


class MultiCurveDialog(QDialog):
    """Multiple curves in one figure with a legend."""

    def __init__(
        self,
        series: Sequence[tuple],
        x_name: str,
        y_name: str,
        title: Optional[str] = None,
        parent=None,
    ) -> None:
        super().__init__(parent)
        self.setWindowTitle(title or f"{y_name} vs {x_name}")
        self.resize(760, 520)
        layout = QVBoxLayout(self)

        fig = Figure(figsize=(7.4, 4.6), dpi=120)
        ax = fig.add_subplot(111)
        for x, y, label in series:
            plot_curve(ax, x, y, label=str(label) if label else None)
        ax.set_xlabel(x_name)
        ax.set_ylabel(y_name)
        ax.set_title(title or f"{y_name} vs {x_name}")
        ax.grid(True, alpha=0.3)
        if any(label for _x, _y, label in series):
            ax.legend()
        fig.tight_layout()

        canvas = FigureCanvas(fig)
        attach_figure_context_menu(
            canvas,
            fig,
            self,
            default_name=f"multi_{y_name}_vs_{x_name}.png".replace(" ", "_"),
            ax=ax,
        )
        layout.addWidget(canvas)

        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.close)
        layout.addWidget(buttons)


class PshgPlotDialog(QDialog):
    def __init__(self, csv_path: str, parent=None) -> None:
        super().__init__(parent)
        self._csv_path = csv_path
        self.setWindowTitle("Plot PSHG results")
        self.resize(420, 200)

        layout = QVBoxLayout(self)
        layout.addWidget(QLabel(f"Data: {os.path.basename(csv_path)}"))

        if not os.path.isfile(csv_path):
            layout.addWidget(QLabel("No pshg_results.csv found. Process records first."))
            buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
            buttons.rejected.connect(self.reject)
            layout.addWidget(buttons)
            self._df = None
            self._numeric_cols: List[str] = []
            return

        self._df = pd.read_csv(csv_path, dtype=str, keep_default_na=False)
        self._numeric_cols = self._detect_numeric_columns(self._df)

        form = QFormLayout()
        self._x_col = QComboBox()
        self._y_col = QComboBox()
        for col in self._numeric_cols:
            self._x_col.addItem(col)
            self._y_col.addItem(col)
        if "value" in self._df.columns:
            idx = self._y_col.findText("value")
            if idx >= 0:
                self._y_col.setCurrentIndex(idx)
        elif "Result" in self._df.columns:
            idx = self._y_col.findText("Result")
            if idx >= 0:
                self._y_col.setCurrentIndex(idx)
        preferred_x = (
            "Pump_power",
            "Temperature",
            "polarization_difference",
            "Probe_P_Polarizer",
            "P",
            "Timestamp",
        )
        for name in preferred_x:
            idx = self._x_col.findText(name)
            if idx >= 0:
                self._x_col.setCurrentIndex(idx)
                break

        form.addRow("X axis", self._x_col)
        form.addRow("Y axis", self._y_col)
        layout.addLayout(form)

        buttons = QDialogButtonBox(
            QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel
        )
        buttons.accepted.connect(self._plot)
        buttons.rejected.connect(self.reject)
        layout.addWidget(buttons)

    @staticmethod
    def _detect_numeric_columns(df: pd.DataFrame) -> List[str]:
        cols: List[str] = []
        for col in df.columns:
            series = pd.to_numeric(df[col], errors="coerce")
            if series.notna().any():
                cols.append(col)
        return cols

    def _plot(self) -> None:
        if self._df is None or self._df.empty:
            QMessageBox.warning(self, "Plot", "No data to plot.")
            return
        if not self._numeric_cols:
            QMessageBox.warning(self, "Plot", "No numeric columns in results file.")
            return

        x_name = self._x_col.currentText()
        y_name = self._y_col.currentText()
        df = self._df.copy()
        df[x_name] = pd.to_numeric(df[x_name], errors="coerce")
        df[y_name] = pd.to_numeric(df[y_name], errors="coerce")
        df = df.dropna(subset=[x_name, y_name]).sort_values(x_name)
        if df.empty:
            QMessageBox.warning(self, "Plot", "No plottable rows after numeric conversion.")
            return

        if is_polarization_axis(x_name):
            PedalPolarDialog(
                df[x_name].values,
                df[y_name].values,
                x_name,
                y_name,
                parent=self,
            ).exec()
        else:
            PshgCurveDialog(
                df[x_name].values,
                df[y_name].values,
                x_name,
                y_name,
                parent=self,
            ).exec()
        self.accept()
