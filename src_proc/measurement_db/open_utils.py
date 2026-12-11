"""Open folders in the system file manager."""

from __future__ import annotations

import os
import subprocess
import sys


def open_folder(path: str) -> None:
    """Open a folder (or parent of a file) in the OS file manager."""
    path = os.path.abspath(path)
    if os.path.isfile(path):
        path = os.path.dirname(path)
    if not os.path.isdir(path):
        return
    if sys.platform == "win32":
        os.startfile(path)  # type: ignore[attr-defined]
    elif sys.platform == "darwin":
        subprocess.run(["open", path], check=False)
    else:
        subprocess.run(["xdg-open", path], check=False)
