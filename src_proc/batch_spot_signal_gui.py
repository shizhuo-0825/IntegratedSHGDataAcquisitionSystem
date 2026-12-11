#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""GUI for batch spot signal extraction."""

from __future__ import annotations

import json
import os
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, scrolledtext, ttk
from typing import Any, Dict

import batch_spot_signal as bss

GUI_SETTINGS_PATH = os.path.join(
    os.path.dirname(os.path.abspath(__file__)),
    "batch_spot_signal_gui_settings.json",
)


def _coerce_bool(value: Any) -> bool:
    if isinstance(value, bool):
        return value
    s = str(value).strip().lower()
    if s in ("1", "true", "yes", "on"):
        return True
    if s in ("0", "false", "no", "off"):
        return False
    raise ValueError(f"Invalid boolean: {value!r}")


class SpotSignalApp(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title("Batch Spot Signal")
        self.minsize(560, 720)
        self._init_variables()
        self._build_ui()
        self._load_defaults()
        self._load_settings_file(silent=True)

    def _init_variables(self) -> None:
        self._root_folder = tk.StringVar(value="")
        self._bg_factor = tk.StringVar(value="1.0")
        self._hotspot_threshold = tk.StringVar(value="0")
        self._reselect_roi = tk.BooleanVar(value=True)
        self._roi_w = tk.StringVar(value="800")
        self._roi_h = tk.StringVar(value="800")
        self._prev_w = tk.StringVar(value="800")
        self._prev_h = tk.StringVar(value="800")
        self._line_thick = tk.StringVar(value="1")
        self._mosaic_thumb = tk.StringVar(value="220")
        self._roi_config = tk.StringVar(value=bss.DEFAULT_SETTINGS.roi_config_path)
        self._open_folder = tk.BooleanVar(value=True)
        self._open_preview = tk.BooleanVar(value=True)
        self._gui_settings_path = tk.StringVar(value=GUI_SETTINGS_PATH)

    def _load_defaults(self) -> None:
        s = bss.DEFAULT_SETTINGS
        self._bg_factor.set(str(s.background_modification_factor))
        self._hotspot_threshold.set(str(s.hotspot_threshold))
        self._reselect_roi.set(s.reselect_roi)
        self._roi_w.set(str(s.roi_window_width))
        self._roi_h.set(str(s.roi_window_height))
        self._prev_w.set(str(s.preview_window_width))
        self._prev_h.set(str(s.preview_window_height))
        self._line_thick.set(str(s.roi_line_thickness))
        self._mosaic_thumb.set(str(s.mosaic_thumb_size))
        self._roi_config.set(s.roi_config_path)
        self._open_folder.set(s.auto_open_output_folder)
        self._open_preview.set(s.auto_open_preview)

    def _build_ui(self) -> None:
        pad = {"padx": 8, "pady": 4}

        folder_frm = ttk.LabelFrame(self, text="Measurement folder")
        folder_frm.pack(fill=tk.X, **pad)
        self._add_labeled_entry(folder_frm, "Root folder", self._root_folder, browse_dir=True)

        act_frm = ttk.LabelFrame(self, text="Actions")
        act_frm.pack(fill=tk.X, **pad)
        btn_row = ttk.Frame(act_frm)
        btn_row.pack(fill=tk.X, padx=6, pady=6)
        self._btn_select = ttk.Button(
            btn_row, text="1. Select folder", command=self._on_select_folder
        )
        self._btn_select.pack(side=tk.LEFT, padx=(0, 6))
        self._btn_background = ttk.Button(
            btn_row, text="2. Process background (ROI)", command=self._on_process_background
        )
        self._btn_background.pack(side=tk.LEFT, padx=(0, 6))
        self._btn_data = ttk.Button(
            btn_row, text="3. Process data", command=self._on_process_data
        )
        self._btn_data.pack(side=tk.LEFT)

        cfg_frm = ttk.LabelFrame(self, text="Settings")
        cfg_frm.pack(fill=tk.X, **pad)
        cfg_inner = ttk.Frame(cfg_frm)
        cfg_inner.pack(fill=tk.X, padx=6, pady=6)

        self._add_labeled_entry(
            cfg_inner, "Background modification factor", self._bg_factor
        )
        self._add_labeled_entry(
            cfg_inner, "Hotspot threshold (0=off)", self._hotspot_threshold
        )
        self._add_checkbox(cfg_inner, "Reselect ROI (oval + rectangle)", self._reselect_roi)
        self._add_labeled_entry(cfg_inner, "ROI window width", self._roi_w)
        self._add_labeled_entry(cfg_inner, "ROI window height", self._roi_h)
        self._add_labeled_entry(cfg_inner, "Preview window width", self._prev_w)
        self._add_labeled_entry(cfg_inner, "Preview window height", self._prev_h)
        self._add_labeled_entry(cfg_inner, "ROI line thickness", self._line_thick)
        self._add_labeled_entry(cfg_inner, "Mosaic thumbnail size", self._mosaic_thumb)
        self._add_labeled_entry(
            cfg_inner, "ROI config file", self._roi_config, browse_file=True
        )
        self._add_checkbox(
            cfg_inner, "Open output folder after processing data", self._open_folder
        )
        self._add_checkbox(
            cfg_inner, "Open ROI preview after background step", self._open_preview
        )
        self._add_labeled_entry(
            cfg_inner, "GUI settings file", self._gui_settings_path, browse_file=True
        )

        save_row = ttk.Frame(cfg_frm)
        save_row.pack(fill=tk.X, padx=6, pady=(0, 8))
        ttk.Button(save_row, text="Save all settings", command=self._on_save_settings).pack(
            side=tk.LEFT, padx=(0, 6)
        )
        ttk.Button(save_row, text="Load settings", command=self._on_load_settings).pack(
            side=tk.LEFT
        )

        log_frm = ttk.LabelFrame(self, text="Log")
        log_frm.pack(fill=tk.BOTH, expand=True, **pad)
        self._log = scrolledtext.ScrolledText(
            log_frm, height=12, state=tk.DISABLED, wrap=tk.WORD
        )
        self._log.pack(fill=tk.BOTH, expand=True, padx=6, pady=6)

    def _add_labeled_entry(
        self,
        parent: tk.Widget,
        label: str,
        variable: tk.StringVar,
        browse_dir: bool = False,
        browse_file: bool = False,
    ) -> None:
        row = ttk.Frame(parent)
        row.pack(fill=tk.X, pady=2)
        ttk.Label(row, text=label, width=34, anchor=tk.W).pack(side=tk.LEFT)
        entry = ttk.Entry(row, textvariable=variable)
        entry.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(4, 0))
        if browse_dir:
            ttk.Button(row, text="...", width=3, command=self._on_select_folder).pack(
                side=tk.LEFT, padx=(4, 0)
            )
        elif browse_file:

            def browse() -> None:
                if "settings" in label.lower():
                    path = filedialog.asksaveasfilename(
                        title=label,
                        defaultextension=".json",
                        filetypes=[("JSON", "*.json"), ("All", "*.*")],
                        initialfile=os.path.basename(variable.get() or "settings.json"),
                    )
                else:
                    path = filedialog.asksaveasfilename(
                        title=label,
                        defaultextension=".json",
                        filetypes=[("JSON", "*.json"), ("All", "*.*")],
                        initialfile=os.path.basename(
                            variable.get() or "batch_spot_roi.json"
                        ),
                    )
                if path:
                    variable.set(path)

            ttk.Button(row, text="...", width=3, command=browse).pack(
                side=tk.LEFT, padx=(4, 0)
            )

    def _add_checkbox(
        self, parent: tk.Widget, label: str, variable: tk.BooleanVar
    ) -> None:
        row = ttk.Frame(parent)
        row.pack(fill=tk.X, pady=2)
        ttk.Checkbutton(row, text=label, variable=variable).pack(side=tk.LEFT, padx=(0, 4))

    def _settings_dict(self) -> Dict[str, Any]:
        return {
            "root_folder": self._root_folder.get().strip(),
            "background_modification_factor": self._bg_factor.get().strip(),
            "hotspot_threshold": self._hotspot_threshold.get().strip(),
            "reselect_roi": self._reselect_roi.get(),
            "roi_window_width": self._roi_w.get().strip(),
            "roi_window_height": self._roi_h.get().strip(),
            "preview_window_width": self._prev_w.get().strip(),
            "preview_window_height": self._prev_h.get().strip(),
            "roi_line_thickness": self._line_thick.get().strip(),
            "mosaic_thumb_size": self._mosaic_thumb.get().strip(),
            "roi_config_path": self._roi_config.get().strip(),
            "auto_open_output_folder": self._open_folder.get(),
            "auto_open_preview": self._open_preview.get(),
            "gui_settings_path": self._gui_settings_path.get().strip(),
        }

    def _apply_settings_dict(self, data: Dict[str, Any]) -> None:
        str_map = {
            "root_folder": self._root_folder,
            "background_modification_factor": self._bg_factor,
            "hotspot_threshold": self._hotspot_threshold,
            "roi_window_width": self._roi_w,
            "roi_window_height": self._roi_h,
            "preview_window_width": self._prev_w,
            "preview_window_height": self._prev_h,
            "roi_line_thickness": self._line_thick,
            "mosaic_thumb_size": self._mosaic_thumb,
            "roi_config_path": self._roi_config,
            "gui_settings_path": self._gui_settings_path,
        }
        bool_map = {
            "reselect_roi": self._reselect_roi,
            "auto_open_output_folder": self._open_folder,
            "auto_open_preview": self._open_preview,
        }
        for key, var in str_map.items():
            if key in data and data[key] is not None:
                var.set(str(data[key]))
        for key, var in bool_map.items():
            if key in data and data[key] is not None:
                var.set(_coerce_bool(data[key]))

    def _settings_file_path(self) -> str:
        path = self._gui_settings_path.get().strip()
        return path if path else GUI_SETTINGS_PATH

    def _on_save_settings(self) -> None:
        path = self._settings_file_path()
        try:
            self._get_settings()
        except ValueError as exc:
            self._log_line(f"[ERROR] Save settings failed: {exc}")
            return
        try:
            parent = os.path.dirname(os.path.abspath(path))
            if parent:
                os.makedirs(parent, exist_ok=True)
            with open(path, "w", encoding="utf-8") as f:
                json.dump(self._settings_dict(), f, indent=2, ensure_ascii=False)
            self._log_line(f"[INFO] Settings saved: {path}")
        except OSError as exc:
            self._log_line(f"[ERROR] Save settings failed: {exc}")

    def _on_load_settings(self) -> None:
        self._load_settings_file(silent=False)

    def _load_settings_file(self, silent: bool = False) -> None:
        path = self._settings_file_path()
        if not os.path.isfile(path):
            if not silent:
                self._log_line(f"[WARN] Settings file not found: {path}")
            return
        try:
            with open(path, "r", encoding="utf-8") as f:
                data = json.load(f)
            self._apply_settings_dict(data)
            if not silent:
                self._log_line(f"[INFO] Settings loaded: {path}")
        except (OSError, json.JSONDecodeError, TypeError, ValueError) as exc:
            self._log_line(f"[WARN] Could not load settings: {exc}")

    def _log_line(self, msg: str) -> None:
        self._log.configure(state=tk.NORMAL)
        self._log.insert(tk.END, msg + "\n")
        self._log.see(tk.END)
        self._log.configure(state=tk.DISABLED)

    def _clear_log(self) -> None:
        self._log.configure(state=tk.NORMAL)
        self._log.delete("1.0", tk.END)
        self._log.configure(state=tk.DISABLED)

    def _on_select_folder(self) -> None:
        folder = filedialog.askdirectory(title="Select measurement root folder")
        if folder:
            self._root_folder.set(folder)
            self._log_line(f"[INFO] Folder: {folder}")
            measurements = bss.discover_measurements(folder)
            self._log_line(f"[INFO] Found {len(measurements)} .asc file(s) matching layout.")

    def _get_settings(self) -> bss.SpotSignalSettings:
        try:
            return bss.SpotSignalSettings(
                background_modification_factor=float(self._bg_factor.get().strip()),
                hotspot_threshold=float(self._hotspot_threshold.get().strip()),
                reselect_roi=bool(self._reselect_roi.get()),
                roi_window_width=int(self._roi_w.get().strip()),
                roi_window_height=int(self._roi_h.get().strip()),
                preview_window_width=int(self._prev_w.get().strip()),
                preview_window_height=int(self._prev_h.get().strip()),
                roi_line_thickness=int(self._line_thick.get().strip()),
                mosaic_thumb_size=int(self._mosaic_thumb.get().strip()),
                roi_config_path=self._roi_config.get().strip(),
                auto_open_output_folder=bool(self._open_folder.get()),
                auto_open_preview=bool(self._open_preview.get()),
            )
        except (tk.TclError, ValueError) as exc:
            raise ValueError(f"Invalid settings: {exc}") from exc

    def _require_folder(self) -> str:
        root = self._root_folder.get().strip()
        if not root or not os.path.isdir(root):
            raise ValueError("Please select a valid measurement folder first.")
        return root

    def _set_busy(self, busy: bool) -> None:
        state = tk.DISABLED if busy else tk.NORMAL
        for btn in (self._btn_select, self._btn_background, self._btn_data):
            btn.configure(state=state)

    def _run_in_thread(self, title: str, func) -> None:
        def worker() -> None:
            try:
                func()
            except Exception as exc:
                self.after(0, lambda: messagebox.showerror(title, str(exc)))
                self.after(0, lambda: self._log_line(f"[ERROR] {exc}"))
            finally:
                self.after(0, lambda: self._set_busy(False))

        self._set_busy(True)
        threading.Thread(target=worker, daemon=True).start()

    def _on_process_background(self) -> None:
        try:
            self._clear_log()
            self._set_busy(True)
            self._process_background()
        except Exception as exc:
            messagebox.showerror("Background ROI", str(exc))
            self._log_line(f"[ERROR] {exc}")
        finally:
            self._set_busy(False)

    def _on_process_data(self) -> None:
        self._clear_log()
        self._run_in_thread("Process data", self._process_data)

    def _process_background(self) -> None:
        root = self._require_folder()
        settings = self._get_settings()

        def log(msg: str) -> None:
            self.after(0, lambda m=msg: self._log_line(m))

        log(f"[INFO] Background ROI on: {root}")
        log(f"[INFO] Reselect ROI: {settings.reselect_roi}")
        preview = bss.run_background_calibration(root, settings, log_callback=log)
        log(f"[INFO] Done. Preview: {preview}")
        if settings.auto_open_preview and os.path.isfile(preview):
            bss.open_file_in_os(preview)
            log("[INFO] Opened ROI preview.")

    def _process_data(self) -> None:
        root = self._require_folder()
        settings = self._get_settings()

        def log(msg: str) -> None:
            self.after(0, lambda m=msg: self._log_line(m))

        log(f"[INFO] Processing data: {root}")
        out_dir, preview_path, n = bss.run_data_processing(root, settings, log_callback=log)
        log(f"[INFO] Processed {n} file(s).")
        log(f"[INFO] Output: {out_dir}")
        mosaic_path = os.path.join(out_dir, bss.MOSAIC_FILENAME)
        if os.path.isfile(mosaic_path):
            log(f"[INFO] Mosaic: {mosaic_path}")
        if settings.auto_open_output_folder:
            bss.open_folder_in_os(out_dir)
            log("[INFO] Opened output folder.")
        if settings.auto_open_preview and os.path.isfile(preview_path):
            bss.open_file_in_os(preview_path)
            log("[INFO] Opened ROI preview.")


def main() -> None:
    app = SpotSignalApp()
    app.mainloop()


if __name__ == "__main__":
    main()
