"""Effective method flags (parsed + user overrides)."""

from __future__ import annotations

from .models import MethodFolderEntry, PumpMode


def effective_time_resolve(entry: MethodFolderEntry) -> bool:
    if entry.time_resolve_override is not None:
        return entry.time_resolve_override
    if entry.method_info:
        return entry.method_info.time_resolve
    return False


def effective_temp_dep(entry: MethodFolderEntry) -> bool:
    if entry.temp_dep_override is not None:
        return entry.temp_dep_override
    if entry.method_info:
        return entry.method_info.temp_dep
    return False


def effective_pump_mode(entry: MethodFolderEntry) -> PumpMode:
    if entry.pump_mode_override:
        try:
            return PumpMode(entry.pump_mode_override)
        except ValueError:
            pass
    if entry.method_info:
        return entry.method_info.pump_mode
    return PumpMode.UNDEFINED


def flag_has_override(entry: MethodFolderEntry) -> bool:
    return (
        entry.time_resolve_override is not None
        or entry.temp_dep_override is not None
        or entry.pump_mode_override is not None
    )


def set_method_flags(
    entry: MethodFolderEntry,
    *,
    time_resolve: bool,
    temp_dep: bool,
    pump_mode: PumpMode,
) -> None:
    parsed_tr = entry.method_info.time_resolve if entry.method_info else False
    parsed_td = entry.method_info.temp_dep if entry.method_info else False
    parsed_pump = entry.method_info.pump_mode if entry.method_info else PumpMode.UNDEFINED

    entry.time_resolve_override = time_resolve if time_resolve != parsed_tr else None
    entry.temp_dep_override = temp_dep if temp_dep != parsed_td else None
    entry.pump_mode_override = (
        pump_mode.value if pump_mode != parsed_pump else None
    )
