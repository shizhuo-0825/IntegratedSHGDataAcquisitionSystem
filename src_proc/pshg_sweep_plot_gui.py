#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""GUI: plot signal vs temperature/power at selected polarization angles."""

from __future__ import annotations

import os
import tkinter as tk
from tkinter import filedialog, ttk
from typing import List

from pshg_sweep_analysis import plot_angles_vs_condition


def _parse_angles(text: str) -> List[float]:
    parts = [p.strip() for p in text.replace(";", ",").split(",") if p.strip()]
    if not parts:
        raise ValueError("Enter at least one angle (e.g. 0, 45, 90).")
    return [float(p) for p in parts]


class SweepPlotWindow(tk.Toplevel):
    def __init__(self, master: tk.Tk, initial_csv: str = "") -> None:
        super().__init__(master)
        self.title("Sweep Angle Plotter")
        self.minsize(480, 280)
        self._csv_path = tk.StringVar(value=initial_csv)
        self._angles = tk.StringVar(value="0, 45, 90")
        self._normalize = tk.BooleanVar(value=False)
        self._status = tk.StringVar(value="")
        self._last_plot = ""
        self._build_ui()

    def _build_ui(self) -> None:
        pad = {"padx": 8, "pady": 4}

        file_frm = ttk.LabelFrame(self, text="Sweep matrix CSV")
        file_frm.pack(fill=tk.X, **pad)
        row = ttk.Frame(file_frm)
        row.pack(fill=tk.X, padx=6, pady=6)
        ttk.Label(row, text="File", width=8).pack(side=tk.LEFT)
        ttk.Entry(row, textvariable=self._csv_path).pack(
            side=tk.LEFT, fill=tk.X, expand=True, padx=4
        )
        ttk.Button(row, text="...", width=3, command=self._browse_csv).pack(side=tk.LEFT)

        ttk.Label(
            file_frm,
            text="Example: bs_output/summary/copolar_K_sweep.csv",
            foreground="#555",
        ).pack(anchor=tk.W, padx=8, pady=(0, 6))

        ang_frm = ttk.LabelFrame(self, text="Polarization angles (deg)")
        ang_frm.pack(fill=tk.X, **pad)
        ttk.Label(
            ang_frm,
            text="Comma-separated; nearest available angle in the file is used.",
            foreground="#555",
        ).pack(anchor=tk.W, padx=8, pady=(6, 2))
        ttk.Entry(ang_frm, textvariable=self._angles).pack(fill=tk.X, padx=8, pady=(0, 8))

        opt_frm = ttk.Frame(self)
        opt_frm.pack(fill=tk.X, **pad)
        ttk.Checkbutton(
            opt_frm,
            text="Normalize each curve by its maximum",
            variable=self._normalize,
        ).pack(side=tk.LEFT)

        btn_frm = ttk.Frame(self)
        btn_frm.pack(fill=tk.X, **pad)
        ttk.Button(btn_frm, text="Plot vs condition", command=self._on_plot).pack(
            side=tk.LEFT, padx=(0, 8)
        )
        ttk.Button(btn_frm, text="Open last plot", command=self._open_plot).pack(side=tk.LEFT)

        ttk.Label(self, textvariable=self._status, foreground="#444", wraplength=440).pack(
            anchor=tk.W, padx=12, pady=4
        )

    def _set_status(self, msg: str) -> None:
        self._status.set(msg)

    def _browse_csv(self) -> None:
        path = filedialog.askopenfilename(
            title="Select sweep matrix CSV",
            filetypes=[("CSV", "*.csv"), ("All files", "*.*")],
        )
        if path:
            self._csv_path.set(path)

    def _on_plot(self) -> None:
        path = self._csv_path.get().strip()
        if not path or not os.path.isfile(path):
            self._set_status("[ERROR] Please select a valid CSV file.")
            return
        try:
            angles = _parse_angles(self._angles.get())
            out = plot_angles_vs_condition(
                path,
                angles,
                normalize=bool(self._normalize.get()),
            )
            self._last_plot = out
            self._set_status(f"[OK] Saved: {out}")
        except Exception as exc:
            self._set_status(f"[ERROR] {exc}")

    def _open_plot(self) -> None:
        path = self._last_plot.strip()
        if not path or not os.path.isfile(path):
            self._set_status("[WARN] No plot saved yet.")
            return
        try:
            os.startfile(path)  # type: ignore[attr-defined]
            self._set_status(f"[OK] Opened: {path}")
        except Exception as exc:
            self._set_status(f"[ERROR] Open plot: {exc}")
