"""Shared curve style, figure export, and interactive colorbar helpers."""

from __future__ import annotations

import io
from typing import Optional

import numpy as np
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.colors import TwoSlopeNorm
from matplotlib.figure import Figure

from PyQt6.QtCore import Qt
from PyQt6.QtGui import QImage, QPixmap
from PyQt6.QtWidgets import (
    QApplication,
    QDialog,
    QDialogButtonBox,
    QFileDialog,
    QFormLayout,
    QLineEdit,
    QMenu,
    QWidget,
)

CURVE_LINEWIDTH = 0.8
CURVE_MARKERSIZE = 3.5
CURVE_MARKEREDGEWIDTH = 0.8

POLARIZATION_AXIS_HINTS = (
    "probe_p_polarizer",
    "probe_p_analyzer",
    "probe_ra_polarizer",
    "probe_ra_analyzer",
    "polarization_difference",
    "pump_pol",
    "polarizer",
    "analyzer",
)


def is_polarization_axis(column: str) -> bool:
    """True when the column is a polarization angle (use filled polar pedal plot)."""
    if not column:
        return False
    if column in ("P", "A", "polarization_difference"):
        return True
    c = column.lower().replace(" ", "_")
    return any(h in c for h in POLARIZATION_AXIS_HINTS)


def plot_curve(
    ax,
    x,
    y,
    *,
    color: Optional[str] = None,
    label: Optional[str] = None,
    zorder: int = 3,
    **extra,
):
    """Single-variable curve: hollow circles connected by thin straight lines."""
    kw = dict(
        linestyle="-",
        linewidth=CURVE_LINEWIDTH,
        marker="o",
        markersize=CURVE_MARKERSIZE,
        markerfacecolor="none",
        markeredgewidth=CURVE_MARKEREDGEWIDTH,
        zorder=zorder,
    )
    if color:
        kw["color"] = color
        kw["markeredgecolor"] = color
    if label:
        kw["label"] = label
    kw.update(extra)
    return ax.plot(x, y, **kw)


def plot_filled_pedal(
    ax,
    angles_deg,
    values,
    *,
    color: Optional[str] = None,
    label: Optional[str] = None,
    zorder: int = 3,
):
    """Polar pedal plot: line + semi-transparent fill (degrees on circumference)."""
    theta = np.deg2rad(np.asarray(angles_deg, dtype=float))
    r = np.asarray(values, dtype=float)
    order = np.argsort(theta)
    theta, r = theta[order], r[order]
    c = color or "C0"
    ax.plot(
        theta,
        r,
        linestyle="-",
        linewidth=CURVE_LINEWIDTH,
        color=c,
        marker="o",
        markersize=CURVE_MARKERSIZE,
        markerfacecolor="none",
        markeredgewidth=CURVE_MARKEREDGEWIDTH,
        markeredgecolor=c,
        label=label,
        zorder=zorder,
    )
    ax.fill(theta, r, alpha=0.3, color=c, zorder=zorder - 1)
    # 0 deg at the right (east); angles increase counter-clockwise.
    ax.set_theta_zero_location("E")
    ax.set_theta_direction(1)
    ax.grid(True, linestyle="--", alpha=0.5)


def copy_figure_to_clipboard(fig: Figure, dpi: int = 150) -> None:
    buf = io.BytesIO()
    fig.savefig(buf, format="png", bbox_inches="tight", dpi=dpi)
    buf.seek(0)
    img = QImage.fromData(buf.getvalue())
    QApplication.clipboard().setPixmap(QPixmap.fromImage(img))


def save_value_plot_png(
    x,
    y,
    x_name: str,
    y_name: str,
    out_path: str,
    *,
    plot_title: Optional[str] = None,
    polar: bool = False,
    dpi: int = 120,
) -> str:
    """Render a track/curve plot and save to disk without opening a dialog."""
    fig = Figure(figsize=(6, 6) if polar else (7, 4), dpi=dpi)
    if polar:
        ax = fig.add_subplot(111, projection="polar")
        plot_filled_pedal(ax, x, y)
        if plot_title:
            ax.set_title(plot_title, pad=16)
    else:
        ax = fig.add_subplot(111)
        plot_curve(ax, x, y)
        ax.set_xlabel(x_name)
        ax.set_ylabel(y_name)
        if plot_title:
            ax.set_title(plot_title)
        ax.grid(True, alpha=0.3)
    fig.tight_layout()
    fig.savefig(out_path, bbox_inches="tight", dpi=dpi)
    return out_path


def export_figure(fig: Figure, parent: QWidget, default_name: str = "plot.png", dpi: int = 150) -> bool:
    out, _ = QFileDialog.getSaveFileName(parent, "Export image", default_name, "PNG (*.png)")
    if not out:
        return False
    fig.savefig(out, bbox_inches="tight", dpi=dpi)
    return True


def attach_figure_context_menu(
    canvas: FigureCanvas,
    fig: Figure,
    parent: QWidget,
    default_name: str = "plot.png",
    *,
    ax=None,
    colorbar=None,
) -> None:
    canvas.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)

    def _menu(pos) -> None:
        menu = QMenu(parent)
        export_act = menu.addAction("Export image…")
        copy_act = menu.addAction("Copy to clipboard")
        edit_labels_act = None
        edit_legend_act = None
        if ax is not None:
            edit_labels_act = menu.addAction("Edit axis labels…")
            legend = ax.get_legend()
            if legend is not None and legend.get_texts():
                edit_legend_act = menu.addAction("Edit legend labels…")
        action = menu.exec(canvas.mapToGlobal(pos))
        if action == export_act:
            export_figure(fig, parent, default_name)
        elif action == copy_act:
            copy_figure_to_clipboard(fig)
        elif edit_labels_act is not None and action == edit_labels_act:
            edit_axis_labels(fig, canvas, ax, parent, colorbar=colorbar)
        elif edit_legend_act is not None and action == edit_legend_act:
            edit_legend_labels(fig, canvas, ax, parent)

    canvas.customContextMenuRequested.connect(_menu)


def edit_axis_labels(fig: Figure, canvas: FigureCanvas, ax, parent: QWidget, *, colorbar=None) -> None:
    dlg = QDialog(parent)
    dlg.setWindowTitle("Edit axis labels")
    form = QFormLayout(dlg)
    x_edit = QLineEdit(ax.get_xlabel())
    y_edit = QLineEdit(ax.get_ylabel())
    title_edit = QLineEdit(ax.get_title())
    form.addRow("X label", x_edit)
    form.addRow("Y label", y_edit)
    form.addRow("Title", title_edit)
    cbar_edit = None
    if colorbar is not None:
        cbar_edit = QLineEdit(colorbar.ax.get_ylabel())
        form.addRow("Colorbar label", cbar_edit)
    buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel)
    buttons.accepted.connect(dlg.accept)
    buttons.rejected.connect(dlg.reject)
    form.addRow(buttons)
    if dlg.exec() != QDialog.DialogCode.Accepted:
        return
    ax.set_xlabel(x_edit.text())
    ax.set_ylabel(y_edit.text())
    ax.set_title(title_edit.text())
    if colorbar is not None and cbar_edit is not None:
        colorbar.set_label(cbar_edit.text())
    fig.tight_layout()
    canvas.draw_idle()


def edit_legend_labels(fig: Figure, canvas: FigureCanvas, ax, parent: QWidget) -> None:
    legend = ax.get_legend()
    if legend is None:
        return
    handles, labels = ax.get_legend_handles_labels()
    visible_labels = [text.get_text() for text in legend.get_texts()]
    if not visible_labels:
        return

    dlg = QDialog(parent)
    dlg.setWindowTitle("Edit legend labels")
    form = QFormLayout(dlg)
    edits = []
    for i, label in enumerate(visible_labels):
        edit = QLineEdit(label)
        form.addRow(f"Entry {i + 1}", edit)
        edits.append(edit)
    buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel)
    buttons.accepted.connect(dlg.accept)
    buttons.rejected.connect(dlg.reject)
    form.addRow(buttons)
    if dlg.exec() != QDialog.DialogCode.Accepted:
        return

    new_labels = [edit.text() for edit in edits]
    if len(handles) >= len(new_labels):
        ax.legend(handles[: len(new_labels)], new_labels)
    else:
        for text, new_label in zip(legend.get_texts(), new_labels):
            text.set_text(new_label)
    fig.tight_layout()
    canvas.draw_idle()


class InteractiveColorbar:
    """Draggable vmin / white-center (vcenter) / vmax on the colorbar."""

    def __init__(
        self,
        fig: Figure,
        ax,
        mappable,
        *,
        vmin: float,
        vcenter: float,
        vmax: float,
        label: str = "",
    ) -> None:
        self.fig = fig
        self.ax = ax
        self.mappable = mappable
        self.label = label
        self.vmin = float(vmin)
        self.vcenter = float(vcenter)
        self.vmax = float(vmax)
        self._drag: Optional[str] = None
        self.cbar = fig.colorbar(mappable, ax=ax, label=label)
        self._apply_norm()
        self._handle_lines = []
        self._draw_handles()

    def _apply_norm(self) -> None:
        eps = max(abs(self.vmax - self.vmin), 1e-12) * 1e-4
        self.vcenter = float(np.clip(self.vcenter, self.vmin + eps, self.vmax - eps))
        norm = TwoSlopeNorm(vmin=self.vmin, vcenter=self.vcenter, vmax=self.vmax)
        self.mappable.set_norm(norm)
        self.cbar.update_normal(self.mappable)

    def _clear_handles(self) -> None:
        for ln in self._handle_lines:
            try:
                ln.remove()
            except (ValueError, AttributeError):
                pass
        self._handle_lines = []

    def _draw_handles(self) -> None:
        self._clear_handles()
        self._handle_lines.append(
            self.cbar.ax.axhline(self.vcenter, color="white", linewidth=1.4, linestyle="-", zorder=5)
        )
        self._handle_lines.append(
            self.cbar.ax.axhline(self.vmin, color="0.45", linewidth=0.9, linestyle=":", zorder=4)
        )
        self._handle_lines.append(
            self.cbar.ax.axhline(self.vmax, color="0.45", linewidth=0.9, linestyle=":", zorder=4)
        )

    def connect(self, canvas: FigureCanvas) -> None:
        canvas.mpl_connect("button_press_event", self._on_press)
        canvas.mpl_connect("motion_notify_event", self._on_motion)
        canvas.mpl_connect("button_release_event", self._on_release)

    def _span(self) -> float:
        return max(self.vmax - self.vmin, 1e-12)

    def _pick_handle(self, val: float) -> str:
        span = self._span()
        tol = span * 0.07
        dists = {
            "center": abs(val - self.vcenter),
            "min": abs(val - self.vmin),
            "max": abs(val - self.vmax),
        }
        best = min(dists, key=dists.get)
        if dists[best] <= tol:
            return best
        return "center"

    def _on_press(self, event) -> None:
        if event.inaxes != self.cbar.ax or event.button != 1:
            return
        if event.ydata is None:
            return
        self._drag = self._pick_handle(float(event.ydata))

    def _on_motion(self, event) -> None:
        if not self._drag or event.inaxes != self.cbar.ax:
            return
        if event.ydata is None:
            return
        val = float(event.ydata)
        margin = self._span() * 0.02
        if self._drag == "center":
            self.vcenter = np.clip(val, self.vmin + margin, self.vmax - margin)
        elif self._drag == "min":
            self.vmin = min(val, self.vcenter - margin)
        elif self._drag == "max":
            self.vmax = max(val, self.vcenter + margin)
        self._apply_norm()
        self._draw_handles()
        self.fig.canvas.draw_idle()

    def _on_release(self, _event) -> None:
        self._drag = None
