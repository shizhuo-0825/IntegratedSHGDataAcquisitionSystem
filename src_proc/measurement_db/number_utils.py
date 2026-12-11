"""Numeric formatting helpers without heavy module dependencies."""

from __future__ import annotations

from typing import Any, Optional


def round_to_decimals(val: Any, decimals: Optional[int] = None) -> Optional[float]:
    """Round a numeric value using the same decimal formatting as the main table."""
    try:
        f = float(val)
    except (TypeError, ValueError):
        return None
    if decimals is None:
        return f
    return float(f"{f:.{decimals}f}")
