"""Global UI presets (rotation, etc.) stored in ScanCache.ui_state."""

from __future__ import annotations

from enum import Enum
from typing import Any, Dict, List, Optional, Tuple

import numpy as np

from .asc_io import load_asc_image
from .models import ScanCache

UI_ROTATION_KEY = "rotation"


class RotationPreset(str, Enum):
    NONE = "none"
    ROT90_CW = "rot90_cw"
    ROT90_CCW = "rot90_ccw"


ROTATION_CHOICES: List[Tuple[str, str]] = [
    ("No rotation", RotationPreset.NONE.value),
    ("Rotate 90° clockwise", RotationPreset.ROT90_CW.value),
    ("Rotate 90° counter-clockwise", RotationPreset.ROT90_CCW.value),
]

_ROTATION_LABEL_BY_VALUE = {value: label for label, value in ROTATION_CHOICES}


def rotation_label(mode: str) -> str:
    return _ROTATION_LABEL_BY_VALUE.get(mode, _ROTATION_LABEL_BY_VALUE[RotationPreset.NONE.value])


def get_rotation(cache: Optional[ScanCache]) -> str:
    if cache is None:
        return RotationPreset.NONE.value
    raw = cache.ui_state.get(UI_ROTATION_KEY, RotationPreset.NONE.value)
    if raw in _ROTATION_LABEL_BY_VALUE:
        return raw
    return RotationPreset.NONE.value


def set_rotation(cache: ScanCache, mode: str) -> None:
    cache.ui_state[UI_ROTATION_KEY] = mode


def apply_rotation(img: np.ndarray, mode: str) -> np.ndarray:
    if mode == RotationPreset.ROT90_CW.value:
        return np.rot90(img, k=3)
    if mode == RotationPreset.ROT90_CCW.value:
        return np.rot90(img, k=1)
    return img


def load_asc_image_oriented(
    path: str,
    *,
    cache: Optional[ScanCache] = None,
    rotation: Optional[str] = None,
) -> np.ndarray:
    img = load_asc_image(path)
    rot = rotation if rotation is not None else get_rotation(cache)
    return apply_rotation(img, rot)


def merge_preset_params(
    cache: Optional[ScanCache],
    params: Optional[Dict[str, Any]] = None,
) -> Dict[str, Any]:
    """Inject global rotation into processing params."""
    out = dict(params or {})
    rot = get_rotation(cache)
    out["preset_rotation"] = rot
    out["orientation"] = rot
    if rot != RotationPreset.NONE.value:
        out["horizontal_flip"] = False
    return out


def effective_shg_orientation(cache: Optional[ScanCache], params: Dict[str, Any]) -> str:
    rot = params.get("preset_rotation")
    if rot is None:
        rot = get_rotation(cache)
    if rot != RotationPreset.NONE.value:
        return rot
    return str(params.get("orientation", "flip_ud"))
