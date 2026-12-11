"""RA SHG crystallographic analysis dialog (point groups, cuts, ranking, fit)."""

from __future__ import annotations

import os
import sys
from typing import Dict, List, Optional, Sequence

import matplotlib

matplotlib.use("QtAgg")
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure
import numpy as np
from PyQt6.QtCore import Qt, QThread, pyqtSignal
from PyQt6.QtWidgets import (
    QCheckBox,
    QComboBox,
    QDialog,
    QDialogButtonBox,
    QDoubleSpinBox,
    QFormLayout,
    QGroupBox,
    QHBoxLayout,
    QHeaderView,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QMessageBox,
    QPushButton,
    QRadioButton,
    QSpinBox,
    QSplitter,
    QTableWidget,
    QTableWidgetItem,
    QTabWidget,
    QVBoxLayout,
    QWidget,
)

from ..models import AscRecord, ScanCache
from ..rashg_crystal_utils import (
    CHANNELS,
    CrystalHypothesis,
    RashgChannelData,
    detect_channels,
    enumerate_symmetry_hypotheses,
    fourier_order_for_mode,
    load_channel_pedals,
    point_groups_for_constraint,
    prepare_imeas,
    rank_with_data,
    rashg_api,
    selected_caxis_options,
    schoenflies_point_groups,
)

rs = rashg_api()


class CrystalComputeWorker(QThread):
    finished_ok = pyqtSignal(list, object)
    failed = pyqtSignal(str)
    progress = pyqtSignal(str)

    def __init__(
        self,
        hypotheses: List[CrystalHypothesis],
        channel_data: Optional[RashgChannelData],
        theta_inc_deg: float,
        fit_data: bool,
    ) -> None:
        super().__init__()
        self.hypotheses = hypotheses
        self.channel_data = channel_data
        self.theta_inc = np.deg2rad(theta_inc_deg)
        self.fit_data = fit_data

    def run(self) -> None:
        try:
            if not self.fit_data or self.channel_data is None:
                self.finished_ok.emit(self.hypotheses, None)
                return
            self.progress.emit("Phase-lifting pedal data…")
            Imeas = prepare_imeas(self.channel_data)
            self.progress.emit("Ranking hypotheses (C-axis scan)…")
            ranked = rank_with_data(
                self.hypotheses,
                Imeas,
                self.theta_inc,
                n_theta=7,
                n_phi=10,
                n_restarts=2,
                seed=7,
                parallel=True,
                progress_callback=lambda done, total, label: self.progress.emit(
                    f"Ranking {done}/{total}: {label}"
                ),
            )
            self.finished_ok.emit(ranked, Imeas)
        except Exception as e:
            import traceback

            self.failed.emit(f"{e}\n{traceback.format_exc()}")


class FitDetailWorker(QThread):
    finished_ok = pyqtSignal(object, object)
    failed = pyqtSignal(str)

    def __init__(
        self,
        hypothesis: CrystalHypothesis,
        channel_data: RashgChannelData,
        theta_inc: float,
    ) -> None:
        super().__init__()
        self.hypothesis = hypothesis
        self.channel_data = channel_data
        self.theta_inc = theta_inc

    def run(self) -> None:
        try:
            h = self.hypothesis
            axis = h.best_axis
            if axis is None:
                axis = np.array([0.0, 0.0, 1.0])
            fit_mode = h.modes[0] if h.modes else h.shg_type.split("+")[0]
            order = fourier_order_for_mode(fit_mode)
            result = rs.fit_petal(
                self.channel_data.phi_rad,
                self.channel_data.I_by_ch,
                h.pg_cryst,
                fit_mode,
                axis,
                self.theta_inc,
                order,
                n_restarts=3,
                seed=3,
            )
            if len(h.modes) > 1:
                result["note"] = (
                    f"Multi-mode hypothesis {h.shg_type}; petal plot shows {fit_mode} only."
                )
            self.finished_ok.emit(result, axis)
        except Exception as e:
            import traceback

            self.failed.emit(f"{e}\n{traceback.format_exc()}")


class RashgFitDetailDialog(QDialog):
    """Numerical fit, pedal plots, and true 3D sphere for one hypothesis."""

    def __init__(
        self,
        hypothesis: CrystalHypothesis,
        channel_data: RashgChannelData,
        theta_inc_deg: float,
        parent=None,
    ) -> None:
        super().__init__(parent)
        self.hypothesis = hypothesis
        self.channel_data = channel_data
        self.theta_inc = np.deg2rad(theta_inc_deg)
        self.order = fourier_order_for_mode(hypothesis.shg_type)
        self._worker: Optional[FitDetailWorker] = None
        self.setWindowTitle(
            f"Fit — {hypothesis.point_group} + {hypothesis.shg_type} @ {hypothesis.c_axis_label}"
        )
        self.resize(1100, 780)
        self._build_ui()
        self._start_fit()

    def _build_ui(self) -> None:
        layout = QVBoxLayout(self)
        self._status = QLabel("Fitting…")
        layout.addWidget(self._status)

        tabs = QTabWidget()
        self._pedal_canvas = FigureCanvas(Figure(figsize=(10, 4)))
        self._sphere_canvas = FigureCanvas(Figure(figsize=(6, 6)))
        tabs.addTab(self._pedal_canvas, "Petal plot")
        tabs.addTab(self._sphere_canvas, "3D sphere")
        layout.addWidget(tabs)

        info = QLabel()
        info.setWordWrap(True)
        layout.addWidget(info)
        self._info = info

        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.reject)
        buttons.accepted.connect(self.accept)
        layout.addWidget(buttons)

    def _start_fit(self) -> None:
        self._worker = FitDetailWorker(self.hypothesis, self.channel_data, self.theta_inc)
        self._worker.finished_ok.connect(self._on_fit_done)
        self._worker.failed.connect(self._on_fit_fail)
        self._worker.start()

    def _on_fit_fail(self, msg: str) -> None:
        self._status.setText(f"Fit failed: {msg[:500]}")

    def _on_fit_done(self, result: dict, axis: np.ndarray) -> None:
        h = self.hypothesis
        if result.get("basis_dim", 0) == 0:
            self._status.setText("Mode symmetry-forbidden for this hypothesis.")
            return

        self._status.setText(
            f"Residual = {result['residual']:.3e}  |  n_basis = {result['basis_dim']}"
            + (f"  |  {result['note']}" if result.get("note") else "")
        )

        fig = self._pedal_canvas.figure
        fig.clear()
        axes = fig.subplots(2, 2, subplot_kw={"projection": "polar"})
        channels = list(self.channel_data.I_by_ch.keys())
        for i, ch in enumerate(channels[:4]):
            ax = axes.flat[i]
            phi = self.channel_data.phi_rad
            Im = self.channel_data.I_by_ch[ch]
            Ip = result["I_model"][ch]
            phi_c = np.concatenate([phi, phi[:1]])
            ax.plot(phi_c, np.concatenate([Im, Im[:1]]), "o", ms=2, label="meas")
            ax.plot(phi_c, np.concatenate([Ip, Ip[:1]]), "-", lw=1.2, label="model")
            ax.set_title(ch, fontsize=9)
            ax.set_theta_zero_location("E")
            ax.set_theta_direction(1)
        fig.suptitle(f"{h.point_group} + {h.shg_type} @ {h.c_axis_label}", fontsize=11)
        fig.tight_layout()
        self._pedal_canvas.draw()

        self._draw_sphere_3d(h, result, axis)
        self._show_tensor_info(h)

    def _draw_sphere_3d(self, h: CrystalHypothesis, result: dict, axis: np.ndarray) -> None:
        fig = self._sphere_canvas.figure
        fig.clear()
        ax = fig.add_subplot(111, projection="3d")

        if h.grid and "theta" in h.grid and "residual" in h.grid:
            TH, PH = h.grid["theta"], h.grid["phi"]
            R = h.grid["residual"]
            XYZ = h.grid.get("xyz")
            if XYZ is None:
                XYZ = np.stack(
                    [np.sin(TH) * np.cos(PH), np.sin(TH) * np.sin(PH), np.cos(TH)],
                    axis=-1,
                )
            _draw_residual_sphere(ax, XYZ, R, alpha=0.5)
        else:
            u = np.linspace(0, 2 * np.pi, 48)
            v = np.linspace(0, np.pi, 24)
            x = np.outer(np.cos(u), np.sin(v))
            y = np.outer(np.sin(u), np.sin(v))
            z = np.outer(np.ones_like(u), np.cos(v))
            ax.plot_surface(
                x,
                y,
                z,
                color="#b8c9d9",
                alpha=0.35,
                linewidth=0,
                shade=False,
                zorder=1,
            )
        _draw_sphere_reference(ax)

        def _mark(v, color, label, marker="o"):
            v = np.asarray(v, dtype=float)
            v = v / (np.linalg.norm(v) + 1e-30) * 1.05
            ax.scatter([v[0]], [v[1]], [v[2]], c=color, s=80, marker=marker, label=label, zorder=12)

        _mark(axis, "gold", "C-axis", "*")

        basis_lab = result.get("basis_lab") or []
        for i, b in enumerate(basis_lab[:6]):
            flat = np.abs(np.asarray(b).flatten())
            if flat.size == 0:
                continue
            idx = int(np.argmax(flat))
            shape = b.shape
            tup = np.unravel_index(idx, shape)
            vec = np.array(tup, dtype=float) - 1.0
            vec = vec / (np.linalg.norm(vec) + 1e-30)
            _mark(vec, plt_color(i), f"χ basis {i+1}", "d")

        ax.set_box_aspect([1, 1, 1])
        ax.set_axis_off()
        ax.legend(loc="upper left", fontsize=7)
        ax.set_title("3D: C-axis orientation and χ tensor basis (N pole = +z)", fontsize=9)
        self._sphere_canvas.draw()

    def _show_tensor_info(self, h: CrystalHypothesis) -> None:
        lines = [
            f"Point group: {h.point_group}",
            f"SHG type: {h.shg_type} (modes: {', '.join(h.modes)})",
            f"C-axis: {h.c_axis_label}",
            f"Independent components: {h.n_components}",
        ]
        if h.component_detail:
            lines.append(f"χ elements: {h.component_detail}")
        for mode in h.modes:
            sn = None
            if mode.startswith("s"):
                sn = h.best_axis if h.auto_caxis and h.best_axis is not None else h.c_axis_crystal
            basis = rs.symmetrized_basis(h.pg_cryst, mode, surface_normal=sn)
            struct = rs.chi_structure(basis)
            lines.append(f"— {mode}: {struct['n_indep']} indep")
            for cls in struct.get("classes", [])[:4]:
                members = ", ".join(rs.format_index(m[0]) for m in cls["members"][:5])
                lines.append(f"    {cls['name']}: {members}")
        self._info.setText("\n".join(lines))


def format_index(idx_tup) -> str:
    names = "xyz"
    return "".join(names[i] for i in idx_tup)


def plt_color(i: int) -> str:
    colors = ["#1f77b4", "#ff7f0e", "#2ca02c", "#d62728", "#9467bd", "#8c564b"]
    return colors[i % len(colors)]


def _draw_residual_sphere(ax, XYZ: np.ndarray, residual: np.ndarray, alpha: float = 0.5) -> None:
    R = np.asarray(residual, dtype=float)
    R_norm = (R - np.nanmin(R)) / (np.nanmax(R) - np.nanmin(R) + 1e-30)
    colors = matplotlib.colormaps["viridis_r"](R_norm)
    ax.plot_surface(
        XYZ[..., 0],
        XYZ[..., 1],
        XYZ[..., 2],
        facecolors=colors,
        rstride=1,
        cstride=1,
        linewidth=0,
        antialiased=False,
        shade=False,
        alpha=alpha,
        zorder=1,
    )


def _draw_sphere_reference(ax) -> None:
    theta = np.linspace(0.0, np.pi, 72)
    for k in range(12):
        phi = 2.0 * np.pi * k / 12
        ax.plot(
            np.sin(theta) * np.cos(phi),
            np.sin(theta) * np.sin(phi),
            np.cos(theta),
            color="#64748b",
            linewidth=0.55,
            alpha=0.65,
            zorder=2,
        )
    phi = np.linspace(0.0, 2.0 * np.pi, 96)
    for k in range(1, 7):
        th = np.pi * k / 7
        ax.plot(
            np.sin(th) * np.cos(phi),
            np.sin(th) * np.sin(phi),
            np.full_like(phi, np.cos(th)),
            color="#64748b",
            linewidth=0.55,
            alpha=0.65,
            zorder=2,
        )
    axes = [
        (np.array([1.0, 0.0, 0.0]), "#d62728", "+X"),
        (np.array([0.0, 1.0, 0.0]), "#2ca02c", "+Y"),
        (np.array([0.0, 0.0, 1.0]), "#1f77b4", "+Z / N"),
    ]
    for vec, color, label in axes:
        p = vec * 1.35
        ax.plot([-p[0], p[0]], [-p[1], p[1]], [-p[2], p[2]], color=color, linewidth=1.2)
        ax.text(*(p * 1.08), label, color=color, fontsize=8, fontweight="bold")
    ax.text(0, 0, 1.12, "N (+z)", ha="center", va="bottom", fontsize=8)
    ax.text(0, 0, -1.12, "S (-z)", ha="center", va="top", fontsize=8)


class RashgCrystalDialog(QDialog):
    """Main RA SHG crystal analysis window."""

    def __init__(
        self,
        records: List[AscRecord],
        cache: Optional[ScanCache] = None,
        parent=None,
    ) -> None:
        super().__init__(parent)
        self.records = records
        self.cache = cache
        self._available = detect_channels(records)
        self._results: List[CrystalHypothesis] = []
        self._channel_data: Optional[RashgChannelData] = None
        self._imeas = None
        self.setWindowTitle("RA SHG Crystal Analysis")
        self.resize(980, 720)
        self._build_ui()
        self._sync_channels()

    def _build_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.addWidget(
            QLabel(
                "RA: rotation ⊥ sample plane. Automatic: scan C-axis on sphere; "
                "surface sED uses broken symmetry per cut (a/b/c = distinct directions). "
                "Manual: choose which axis is ⊥ the plane."
            )
        )

        splitter = QSplitter(Qt.Orientation.Horizontal)

        left = QWidget()
        left_layout = QVBoxLayout(left)

        ch_box = QGroupBox("Channels")
        ch_layout = QHBoxLayout(ch_box)
        self._ch_checks: Dict[str, QCheckBox] = {}
        for ch in CHANNELS:
            cb = QCheckBox(ch)
            self._ch_checks[ch] = cb
            ch_layout.addWidget(cb)
        left_layout.addWidget(ch_box)

        caxis_box = QGroupBox("C-axis (cut normal)")
        caxis_form = QFormLayout(caxis_box)
        self._caxis_auto = QRadioButton("Automatic (scan C-axis)")
        self._caxis_manual = QRadioButton("Manual crystal axes")
        self._caxis_custom = QRadioButton("Custom direction")
        self._caxis_auto.setChecked(True)
        caxis_form.addRow(self._caxis_auto)
        caxis_form.addRow(self._caxis_manual)
        preset_row = QHBoxLayout()
        self._caxis_a = QCheckBox("A (a-axis)")
        self._caxis_b = QCheckBox("B (b-axis)")
        self._caxis_c = QCheckBox("C (c-axis)")
        for cb in (self._caxis_a, self._caxis_b, self._caxis_c):
            cb.setChecked(True)
            preset_row.addWidget(cb)
        caxis_form.addRow(preset_row)
        caxis_form.addRow(self._caxis_custom)
        self._u_spin = QSpinBox()
        self._v_spin = QSpinBox()
        self._w_spin = QSpinBox()
        for w in (self._u_spin, self._v_spin, self._w_spin):
            w.setRange(-9, 9)
        self._u_spin.setValue(0)
        self._v_spin.setValue(0)
        self._w_spin.setValue(1)
        uvw_row = QHBoxLayout()
        uvw_row.addWidget(QLabel("u"))
        uvw_row.addWidget(self._u_spin)
        uvw_row.addWidget(QLabel("v"))
        uvw_row.addWidget(self._v_spin)
        uvw_row.addWidget(QLabel("w"))
        uvw_row.addWidget(self._w_spin)
        caxis_form.addRow("Direction", uvw_row)
        self._lat_a = QDoubleSpinBox()
        self._lat_b = QDoubleSpinBox()
        self._lat_c = QDoubleSpinBox()
        for w, val in ((self._lat_a, 1.0), (self._lat_b, 1.0), (self._lat_c, 1.0)):
            w.setRange(0.1, 100.0)
            w.setDecimals(4)
            w.setValue(val)
        lat_row = QHBoxLayout()
        for lbl, w in (("a", self._lat_a), ("b", self._lat_b), ("c", self._lat_c)):
            lat_row.addWidget(QLabel(lbl))
            lat_row.addWidget(w)
        caxis_form.addRow("Lattice constants", lat_row)
        self._caxis_auto.toggled.connect(self._sync_caxis_controls)
        self._caxis_manual.toggled.connect(self._sync_caxis_controls)
        self._caxis_custom.toggled.connect(self._sync_caxis_controls)
        left_layout.addWidget(caxis_box)
        self._sync_caxis_controls()

        mode_box = QGroupBox("Tensor modes")
        mode_layout = QVBoxLayout(mode_box)
        self._surface_check = QCheckBox("Surface modes (sED, sMD, sEQ)")
        self._surface_check.setChecked(True)
        self._multimode_check = QCheckBox("Multi-mode combinations (e.g. ED+EQ, sED+EQ)")
        self._multimode_check.setChecked(True)
        mode_layout.addWidget(self._surface_check)
        mode_layout.addWidget(self._multimode_check)
        left_layout.addWidget(mode_box)

        pg_box = QGroupBox("Point group (Schoenflies)")
        pg_form = QFormLayout(pg_box)
        self._pg_auto = QRadioButton("Automatic (all groups)")
        self._pg_manual = QRadioButton("Nominal PG (include all direct sub/supergroups)")
        self._pg_auto.setChecked(True)
        pg_form.addRow(self._pg_auto)
        pg_form.addRow(self._pg_manual)
        self._pg_list = QListWidget()
        self._pg_list.setSelectionMode(QListWidget.SelectionMode.SingleSelection)
        for pg in schoenflies_point_groups():
            self._pg_list.addItem(pg)
        self._pg_list.setMaximumHeight(140)
        pg_form.addRow(self._pg_list)
        left_layout.addWidget(pg_box)

        params_box = QGroupBox("Measurement")
        params_form = QFormLayout(params_box)
        self._theta_spin = QDoubleSpinBox()
        self._theta_spin.setRange(1.0, 89.0)
        self._theta_spin.setValue(45.0)
        self._theta_spin.setSuffix(" °")
        params_form.addRow("Angle of incidence", self._theta_spin)
        params_form.addRow(
            QLabel("Fourier order follows SHG type (ED/MD/sED/sMD→3, EQ/sEQ→4).")
        )
        self._fit_check = QCheckBox("Rank with pedal data (slower)")
        self._fit_check.setChecked(True)
        params_form.addRow(self._fit_check)
        left_layout.addWidget(params_box)

        self._compute_btn = QPushButton("Compute possibilities")
        self._compute_btn.clicked.connect(self._compute)
        left_layout.addWidget(self._compute_btn)
        left_layout.addStretch()
        splitter.addWidget(left)

        right = QWidget()
        right_layout = QVBoxLayout(right)
        self._table = QTableWidget()
        self._table.setColumnCount(5)
        self._table.setHorizontalHeaderLabels(
            ["SHG Type", "Point Group", "C-axis", "Components", "Possibility"]
        )
        self._table.horizontalHeader().setSectionResizeMode(QHeaderView.ResizeMode.Stretch)
        self._table.setSelectionBehavior(QTableWidget.SelectionBehavior.SelectRows)
        self._table.setEditTriggers(QTableWidget.EditTrigger.NoEditTriggers)
        self._table.doubleClicked.connect(self._on_row_double_click)
        right_layout.addWidget(self._table)
        self._status = QLabel("Ready.")
        right_layout.addWidget(self._status)
        splitter.addWidget(right)
        splitter.setSizes([360, 620])

        layout.addWidget(splitter)
        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
        buttons.rejected.connect(self.reject)
        layout.addWidget(buttons)

    def _sync_caxis_controls(self) -> None:
        manual = self._caxis_manual.isChecked() or self._caxis_custom.isChecked()
        for w in (
            self._caxis_a,
            self._caxis_b,
            self._caxis_c,
            self._u_spin,
            self._v_spin,
            self._w_spin,
            self._lat_a,
            self._lat_b,
            self._lat_c,
        ):
            w.setEnabled(manual)

    def _sync_channels(self) -> None:
        for ch, cb in self._ch_checks.items():
            has = ch in self._available
            cb.setChecked(has)
            cb.setEnabled(has)
            if has:
                rec = self._available[ch]
                cb.setToolTip(os.path.basename(rec.asc_path))

    def _selected_channels(self) -> List[str]:
        return [ch for ch, cb in self._ch_checks.items() if cb.isChecked() and cb.isEnabled()]

    def _caxis_config(self):
        presets = []
        if self._caxis_a.isChecked():
            presets.append("A")
        if self._caxis_b.isChecked():
            presets.append("B")
        if self._caxis_c.isChecked():
            presets.append("C")
        custom = None
        if self._caxis_custom.isChecked():
            custom = (
                float(self._u_spin.value()),
                float(self._v_spin.value()),
                float(self._w_spin.value()),
            )
        if self._caxis_auto.isChecked():
            return "auto", presets, custom
        return "manual", presets, custom

    def _lattice(self) -> tuple:
        return (self._lat_a.value(), self._lat_b.value(), self._lat_c.value())

    def _selected_pg(self) -> Optional[str]:
        if self._pg_auto.isChecked():
            return None
        items = self._pg_list.selectedItems()
        return items[0].text() if items else None

    def _compute(self) -> None:
        channels = self._selected_channels()
        if not channels:
            QMessageBox.information(self, "Channels", "Select at least one channel with pedal data.")
            return
        try:
            self._channel_data = load_channel_pedals(self._available, channels)
        except (FileNotFoundError, ValueError) as e:
            QMessageBox.warning(self, "Pedal data", str(e))
            return

        caxis_mode, presets, custom = self._caxis_config()
        lattice = self._lattice()
        caxis_opts = selected_caxis_options(
            mode=caxis_mode,
            preset_keys=presets,
            custom_uvw=custom,
            lattice=lattice,
        )
        pg_list = point_groups_for_constraint(self._selected_pg())
        if self._pg_manual.isChecked() and not self._selected_pg():
            QMessageBox.information(
                self,
                "Point group",
                "Select a nominal point group (all direct sub/supergroups are included).",
            )
            return
        self._status.setText("Enumerating symmetry-allowed hypotheses…")
        hypotheses = enumerate_symmetry_hypotheses(
            pg_list,
            caxis_opts,
            include_surface=self._surface_check.isChecked(),
            include_multimode=self._multimode_check.isChecked(),
            lattice=lattice,
        )
        if not hypotheses:
            QMessageBox.information(self, "Results", "No allowed hypotheses for these constraints.")
            return

        self._compute_btn.setEnabled(False)
        self._worker = CrystalComputeWorker(
            hypotheses,
            self._channel_data if self._fit_check.isChecked() else None,
            self._theta_spin.value(),
            fit_data=self._fit_check.isChecked(),
        )
        self._worker.progress.connect(self._status.setText)
        self._worker.finished_ok.connect(self._on_compute_done)
        self._worker.failed.connect(self._on_compute_fail)
        self._worker.start()

    def _on_compute_done(self, results: list, imeas) -> None:
        self._compute_btn.setEnabled(True)
        self._results = results
        self._imeas = imeas
        self._populate_table(results)
        self._status.setText(f"{len(results)} hypothesis(es) listed.")

    def _on_compute_fail(self, msg: str) -> None:
        self._compute_btn.setEnabled(True)
        QMessageBox.critical(self, "Compute", msg[:3000])
        self._status.setText("Compute failed.")

    def _populate_table(self, rows: Sequence[CrystalHypothesis]) -> None:
        self._table.setRowCount(len(rows))
        for r, h in enumerate(rows):
            comp_text = h.component_detail or str(h.n_components)
            if h.n_components and comp_text != str(h.n_components):
                comp_text = f"{h.n_components} indep: {comp_text}"
            items = [
                h.shg_type,
                h.point_group,
                h.c_axis_label,
                comp_text,
                h.possibility,
            ]
            for c, text in enumerate(items):
                item = QTableWidgetItem(text)
                item.setData(Qt.ItemDataRole.UserRole, r)
                self._table.setItem(r, c, item)

    def _on_row_double_click(self, index) -> None:
        row = index.row()
        if row < 0 or row >= len(self._results):
            return
        h = self._results[row]
        if not self._channel_data:
            QMessageBox.information(self, "Fit", "Load channel data first (Compute).")
            return
        dlg = RashgFitDetailDialog(
            h,
            self._channel_data,
            self._theta_spin.value(),
            parent=self,
        )
        dlg.exec()


def open_rashg_crystal_dialog(
    records: List[AscRecord],
    cache: Optional[ScanCache] = None,
    parent=None,
) -> None:
    RashgCrystalDialog(records, cache=cache, parent=parent).exec()
