#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""Measurement Database Manager — entry point."""

import os
import sys

# Allow running as script or frozen exe
_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

from measurement_db.gui.main_window import run_app

if __name__ == "__main__":
    run_app()
