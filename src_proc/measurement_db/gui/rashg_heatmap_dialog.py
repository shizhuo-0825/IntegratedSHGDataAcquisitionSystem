"""Pedal-plot variable heatmap — measured columns pinned, minimal X fill, RdBu_r."""

from __future__ import annotations

import os
from dataclasses import dataclass
from typing import List, Optional, Tuple

import matplotlib

matplotlib.use("QtAgg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure
from matplotlib.colors import TwoSlopeNorm

from PyQt6.QtWidgets import (
    QDialog,
    QDialogButtonBox,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSplitter,
    QVBoxLayout,
    QWidget,
)

from ..models import AscRecord
from ..pedal_plot_utils import (
    find_pedal_csv,
    pshg_pedal_csv_candidates,
    read_pedal_csv,
    sample_energy_at_angle,
)
from ..record_utils import record_column_value
from .plot_style import (
    InteractiveColorbar,
    attach_figure_context_menu,
    plot_curve,
)


@dataclass
class PedalSeries:
    record: AscRecord
    x_value: float
    angles: np.ndarray
    energy: np.ndarray
    label: str
    csv_path: str = ""


def thermometer_cmap():
    """Red–white–blue diverging map (matplotlib built-in)."""
    return plt.get_cmap("RdBu_r")


def load_pedal_series(record: AscRecord, x_column: str) -> Optional[PedalSeries]:
    csv_path = find_pedal_csv(record)
    if not csv_path:
        cands = pshg_pedal_csv_candidates(record)
        csv_path = cands[0] if cands else None
    if not csv_path:
        return None

    if os.path.basename(csv_path).startswith("PSHG_") and csv_path.endswith(".csv"):
        return _load_pshg_group_csv(record, csv_path, x_column)

    try:
        angles, energy = read_pedal_csv(csv_path)
    except (OSError, ValueError):
        return None
    if angles.size == 0:
        return None

    raw_x = record_column_value(record, x_column)
    try:
        x_value = float(raw_x)
    except (TypeError, ValueError):
        return None

    label = f"{x_column}={raw_x}"
    return PedalSeries(
        record=record,
        x_value=x_value,
        angles=angles,
        energy=energy,
        label=label,
        csv_path=csv_path,
    )


def _load_pshg_group_csv(record: AscRecord, csv_path: str, x_column: str) -> Optional[PedalSeries]:
    df = pd.read_csv(csv_path)
    if "result" not in df.columns or "P" not in df.columns:
        return None
    angles = pd.to_numeric(df["P"], errors="coerce").values
    energy = pd.to_numeric(df["result"], errors="coerce").values
    mask = np.isfinite(angles) & np.isfinite(energy)
    angles, energy = angles[mask], energy[mask]
    if angles.size == 0:
        return None
    raw_x = record_column_value(record, x_column)
    try:
        x_value = float(raw_x)
    except (TypeError, ValueError):
        return None
    return PedalSeries(
        record=record,
        x_value=x_value,
        angles=angles,
        energy=energy,
        label=f"{x_column}={raw_x}",
        csv_path=csv_path,
    )


def energy_at_angle(angles: np.ndarray, energy: np.ndarray, target: float) -> float:
    return sample_energy_at_angle(angles, energy, target)


def _value_edges(centers: np.ndarray) -> np.ndarray:
    centers = np.asarray(centers, dtype=float)
    if centers.size == 1:
        c = float(centers[0])
        span = max(abs(c) * 0.05, 0.5)
        return np.array([c - span, c + span])
    mids = (centers[:-1] + centers[1:]) / 2.0
    left = centers[0] - (mids[0] - centers[0])
    right = centers[-1] + (centers[-1] - mids[-1])
    return np.concatenate(([left], mids, [right]))


def build_heatmap_grid(
    series_list: List[PedalSeries],
    *,
    x_subdiv: int = 0,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray, np.ndarray, List[PedalSeries]]:
    """
    Build heatmap from original pedal curves only.

    - Each measurement column uses exact (angle, energy) from its CSV.
    - X positions are real measurement values (pcolormesh edges from midpoints).
    - x_subdiv=0: no interpolation between measurements (best for 1st-order transitions).
    - x_subdiv=1: one linear midpoint between neighbours (values pinned at measurements).
    - Never fills NaN with synthetic bulk values.
    """
    ordered = sorted(series_list, key=lambda s: s.x_value)
    if not ordered:
        raise ValueError("No pedal data.")

    n_meas = len(ordered)
    xs_meas = np.array([s.x_value for s in ordered], dtype=float)
    # Match pedal CSV convention: integer degree bins 0 … 359
    n_angle = 360
    angle_edges = np.arange(n_angle + 1, dtype=float)
    angle_centers = np.arange(n_angle, dtype=float)

    z_meas = np.full((n_angle, n_meas), np.nan, dtype=float)
    for col, series in enumerate(ordered):
        for row, ang in enumerate(angle_centers):
            z_meas[row, col] = sample_energy_at_angle(series.angles, series.energy, ang)

    xi_cols: List[float] = []
    z_cols: List[np.ndarray] = []

    for col in range(n_meas):
        xi_cols.append(float(xs_meas[col]))
        z_cols.append(z_meas[:, col].copy())

        if col < n_meas - 1 and x_subdiv > 0:
            x0, x1 = xs_meas[col], xs_meas[col + 1]
            z0, z1 = z_meas[:, col], z_meas[:, col + 1]
            for k in range(1, x_subdiv + 1):
                t = k / (x_subdiv + 1)
                xi_cols.append(float(x0 + t * (x1 - x0)))
                z_cols.append((1.0 - t) * z0 + t * z1)

    xi = np.array(xi_cols, dtype=float)
    zi = np.column_stack(z_cols)
    x_edges = _value_edges(xi)

    return x_edges, angle_edges, zi, xi, angle_centers, ordered


class PedalHeatmapDialog(QDialog):
    """Interactive pedal heatmap; curve extraction always from raw pedal CSV data."""

    def __init__(
        self,
        series_list: List[PedalSeries],
        x_column: str,
        title: str = "Pedal plot heatmap",
        parent=None,
    ) -> None:
        super().__init__(parent)
        self._x_column = x_column
        self.setWindowTitle(f"{title} — {x_column}")
        self.resize(1100, 700)

        x_edges, y_edges, zi, xi, _yc, ordered = build_heatmap_grid(series_list, x_subdiv=0)
        finite = zi[np.isfinite(zi)]
        if finite.size:
            vmin = float(np.percentile(finite, 2))
            vmax = float(np.percentile(finite, 98))
            if vmax <= vmin:
                vmin, vmax = float(finite.min()), float(finite.max())
            vcenter = float(np.median(finite))
        else:
            vmin, vmax, vcenter = 0.0, 1.0, 0.5

        self._series = ordered
        self._xs_meas = np.array([s.x_value for s in ordered], dtype=float)
        self._x_edges = x_edges
        self._y_edges = y_edges
        self._highlight_artists: List = []
        self._vmin = vmin
        self._vcenter = vcenter
        self._vmax = vmax

        layout = QVBoxLayout(self)
        splitter = QSplitter()

        self._fig_main = Figure(figsize=(6, 5), dpi=100)
        self._canvas_main = FigureCanvas(self._fig_main)
        self._ax_main = self._fig_main.add_subplot(111)

        cmap = thermometer_cmap().copy()
        cmap.set_bad(color="#e8e8e8")
        zi_masked = np.ma.masked_invalid(zi)

        self._pcm = self._ax_main.pcolormesh(
            x_edges,
            y_edges,
            zi_masked,
            cmap=cmap,
            norm=TwoSlopeNorm(vmin=vmin, vcenter=vcenter, vmax=vmax),
            shading="flat",
        )
        self._ax_main.set_xlabel(x_column)
        self._ax_main.set_ylabel("Angle (deg)")
        self._ax_main.set_title(title)
        self._icbar = InteractiveColorbar(
            self._fig_main,
            self._ax_main,
            self._pcm,
            vmin=vmin,
            vcenter=vcenter,
            vmax=vmax,
            label="Energy",
        )
        self._icbar.connect(self._canvas_main)
        attach_figure_context_menu(
            self._canvas_main,
            self._fig_main,
            self,
            "pedal_heatmap.png",
            ax=self._ax_main,
            colorbar=self._icbar.cbar,
        )
        self._canvas_main.mpl_connect("button_press_event", self._on_click)

        self._fig_overlay = Figure(figsize=(4, 5), dpi=100)
        self._canvas_overlay = FigureCanvas(self._fig_overlay)
        self._ax_overlay = self._fig_overlay.add_subplot(111)
        self._ax_overlay.set_xlabel("Angle (deg)")
        self._ax_overlay.set_ylabel("Energy")
        self._ax_overlay.set_title("Extracted curves (double-click)")
        self._ax_overlay.grid(True, alpha=0.3)
        attach_figure_context_menu(
            self._canvas_overlay,
            self._fig_overlay,
            self,
            "pedal_curve.png",
            ax=self._ax_overlay,
        )

        left = QWidget()
        ll = QVBoxLayout(left)
        ll.addWidget(self._canvas_main)
        right = QWidget()
        rl = QVBoxLayout(right)
        clear_btn = QPushButton("Clear curves")
        clear_btn.clicked.connect(self._clear_curves)
        rl.addWidget(clear_btn)
        rl.addWidget(self._canvas_overlay)
        splitter.addWidget(left)
        splitter.addWidget(right)
        splitter.setSizes([700, 380])
        layout.addWidget(splitter)

        layout.addWidget(
            QLabel(
                "Curve: hollow circles + lines. Double-click → highlight yellow dashed row/column. "
                "Drag colorbar: white=center, dotted=min/max. Right-click plot → export / copy."
            )
        )

        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.close)
        layout.addWidget(buttons)

    def _x_tolerance(self) -> float:
        if self._xs_meas.size < 2:
            span = max(abs(float(self._xs_meas[0])) * 0.05, 0.5) if self._xs_meas.size else 1.0
            return span
        gaps = np.diff(np.sort(self._xs_meas))
        return float(np.median(gaps[gaps > 0]) * 0.45) if np.any(gaps > 0) else 1.0

    def _nearest_series(self, x_click: float) -> Tuple[PedalSeries, float]:
        dists = [abs(s.x_value - x_click) for s in self._series]
        idx = int(np.argmin(dists))
        return self._series[idx], dists[idx]

    def _on_click(self, event) -> None:
        if event.inaxes != self._ax_main or not event.dblclick:
            return
        if event.xdata is None or event.ydata is None:
            return

        x_click = float(event.xdata)
        angle_click = float(event.ydata) % 360.0
        nearest, dist = self._nearest_series(x_click)

        if dist <= self._x_tolerance():
            self._highlight_column(series=nearest)
            self._plot_full_pedal(nearest)
        else:
            self._highlight_row(angle_click)
            self._plot_angle_slice(angle_click)

    def _clear_highlight(self) -> None:
        for artist in self._highlight_artists:
            try:
                artist.remove()
            except (ValueError, AttributeError):
                pass
        self._highlight_artists = []

    def _highlight_row(self, angle: float) -> None:
        """Yellow dashed horizontal line = selected heatmap row."""
        self._clear_highlight()
        self._highlight_artists.append(
            self._ax_main.axhline(
                angle,
                color="yellow",
                linewidth=0.9,
                linestyle="--",
                zorder=12,
            )
        )
        self._canvas_main.draw_idle()

    def _highlight_column(self, series: PedalSeries) -> None:
        """Yellow dashed vertical lines at the selected measurement column."""
        self._clear_highlight()
        idx = int(np.argmin(np.abs(self._xs_meas - series.x_value)))
        n = len(self._xs_meas)
        if len(self._x_edges) == n + 1:
            x0, x1 = float(self._x_edges[idx]), float(self._x_edges[idx + 1])
        else:
            tol = self._x_tolerance()
            x0, x1 = series.x_value - tol, series.x_value + tol
        for x in (x0, x1):
            self._highlight_artists.append(
                self._ax_main.axvline(
                    x,
                    color="yellow",
                    linewidth=0.9,
                    linestyle="--",
                    zorder=12,
                )
            )
        self._canvas_main.draw_idle()

    def _plot_full_pedal(self, series: PedalSeries) -> None:
        order = np.argsort(series.angles)
        ang = series.angles[order]
        eng = series.energy[order]
        plot_curve(self._ax_overlay, ang, eng, label=series.label)
        self._ax_overlay.set_xlabel("Angle (deg)")
        self._ax_overlay.set_ylabel("Energy")
        self._ax_overlay.legend(fontsize=8, loc="best")
        self._canvas_overlay.draw_idle()

    def _plot_angle_slice(self, angle_click: float) -> None:
        xs: List[float] = []
        es: List[float] = []
        for s in self._series:
            e_at = energy_at_angle(s.angles, s.energy, angle_click)
            if np.isfinite(e_at):
                xs.append(s.x_value)
                es.append(e_at)
        if not xs:
            return
        order = np.argsort(xs)
        xs_arr = np.array(xs)[order]
        es_arr = np.array(es)[order]
        plot_curve(
            self._ax_overlay,
            xs_arr,
            es_arr,
            label=f"angle={angle_click:.1f}°",
        )
        self._ax_overlay.set_xlabel(self._x_column)
        self._ax_overlay.set_ylabel("Energy")
        self._ax_overlay.legend(fontsize=8, loc="best")
        self._canvas_overlay.draw_idle()

    def _clear_curves(self) -> None:
        self._clear_highlight()
        self._ax_overlay.clear()
        self._ax_overlay.set_xlabel("Angle (deg)")
        self._ax_overlay.set_ylabel("Energy")
        self._ax_overlay.set_title("Extracted curves (double-click)")
        self._ax_overlay.grid(True, alpha=0.3)
        self._canvas_overlay.draw_idle()


RashgHeatmapDialog = PedalHeatmapDialog


def collect_pedal_series(records: List[AscRecord], x_column: str) -> List[PedalSeries]:
    out: List[PedalSeries] = []
    for rec in records:
        s = load_pedal_series(rec, x_column)
        if s:
            out.append(s)
    return out
