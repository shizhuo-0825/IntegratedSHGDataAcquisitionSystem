"""Display / persistence helpers for measurement categories."""

from __future__ import annotations

from typing import Union

from .models import AscRecord, MeasCategory, MethodFolderEntry

Entry = Union[AscRecord, MethodFolderEntry]


def effective_category(entry: Entry) -> MeasCategory:
    """User override if set, otherwise auto-detected category."""
    override = getattr(entry, "category_override", None)
    if override:
        try:
            return MeasCategory(override)
        except ValueError:
            pass
    return entry.category


def set_category_override(entry: Entry, category: MeasCategory) -> None:
    entry.category_override = category.value
