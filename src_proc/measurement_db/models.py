"""Data models for the measurement database."""

from __future__ import annotations

import uuid
from dataclasses import dataclass, field
from enum import Enum
from typing import Any, Dict, List, Optional


class DataFormat(str, Enum):
    NEW = "new"
    LEGACY = "legacy"


class MeasCategory(str, Enum):
    RASHG = "RA SHG"
    PSHG = "P SHG"
    SHG_IMAGING = "SHG Imaging"
    WHITE_LIGHT = "White Light Imaging"
    DRR = "DRR"
    UNKNOWN = "Unknown"


class PumpMode(str, Enum):
    NA = "N/A"
    STATIC = "static"
    POL_DEP = "polarization dependence"
    POW_DEP = "power dependence"
    UNDEFINED = "undefined"


# Tokens from GetSaveMeas() — extend here when new methods are added
MEAS_TYPE_TOKENS = {
    "RASHG": MeasCategory.RASHG,
    "PSHG": MeasCategory.PSHG,
    "SHGImage": MeasCategory.SHG_IMAGING,
    "DRR": MeasCategory.DRR,
    "WhiteLightImage": MeasCategory.WHITE_LIGHT,
}

PUMP_TOKEN_MAP = {
    "NoPump": PumpMode.NA,
    "PumpStatic": PumpMode.STATIC,
    "PumpPolDep": PumpMode.POL_DEP,
    "PumpPowDep": PumpMode.POW_DEP,
    "undefinedPump": PumpMode.UNDEFINED,
}

PUMP_TOKENS = set(PUMP_TOKEN_MAP.keys())
FLAG_TOKENS = {"Tr", "TempDep", "MagDep"}

# Legacy RA SHG polarization folder names
RA_POL_FOLDERS = {"PP", "PS", "SP", "SS"}


@dataclass
class MethodInfo:
    """Parsed measurement-method folder name (new format)."""

    raw_name: str
    tokens: List[str]
    category: MeasCategory
    pump_mode: PumpMode = PumpMode.UNDEFINED
    time_resolve: bool = False
    temp_dep: bool = False
    mag_dep: bool = False

    def to_dict(self) -> Dict[str, Any]:
        return {
            "raw_name": self.raw_name,
            "tokens": self.tokens,
            "category": self.category.value,
            "pump_mode": self.pump_mode.value,
            "time_resolve": self.time_resolve,
            "temp_dep": self.temp_dep,
            "mag_dep": self.mag_dep,
        }

    @classmethod
    def from_dict(cls, d: Dict[str, Any]) -> "MethodInfo":
        pump_raw = d.get("pump_mode", PumpMode.UNDEFINED.value)
        try:
            pump_mode = PumpMode(pump_raw)
        except ValueError:
            pump_mode = PumpMode.UNDEFINED
        return cls(
            raw_name=d["raw_name"],
            tokens=d.get("tokens", []),
            category=MeasCategory(d.get("category", MeasCategory.UNKNOWN.value)),
            pump_mode=pump_mode,
            time_resolve=bool(d.get("time_resolve", False)),
            temp_dep=bool(d.get("temp_dep", False)),
            mag_dep=bool(d.get("mag_dep", False)),
        )


@dataclass
class SessionEntry:
    """Top-level list row: one material session folder (e.g. 20260626_Test)."""

    id: str = field(default_factory=lambda: str(uuid.uuid4()))
    date_str: str = ""
    material: str = ""
    folder_path: str = ""
    data_format: DataFormat = DataFormat.NEW
    methods: List[MethodInfo] = field(default_factory=list)
    hidden: bool = False
    merged_into: Optional[str] = None
    note: str = ""
    label: str = ""

    def display_date(self) -> str:
        return self.date_str

    def method_summary(self) -> str:
        if not self.methods:
            return ""
        return ", ".join(m.raw_name for m in self.methods)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "id": self.id,
            "date_str": self.date_str,
            "material": self.material,
            "folder_path": self.folder_path,
            "data_format": self.data_format.value,
            "methods": [m.to_dict() for m in self.methods],
            "hidden": self.hidden,
            "merged_into": self.merged_into,
            "note": self.note,
            "label": self.label,
        }

    @classmethod
    def from_dict(cls, d: Dict[str, Any]) -> "SessionEntry":
        return cls(
            id=d.get("id", str(uuid.uuid4())),
            date_str=d.get("date_str", ""),
            material=d.get("material", ""),
            folder_path=d.get("folder_path", ""),
            data_format=DataFormat(d.get("data_format", DataFormat.NEW.value)),
            methods=[MethodInfo.from_dict(m) for m in d.get("methods", [])],
            hidden=bool(d.get("hidden", False)),
            merged_into=d.get("merged_into"),
            note=d.get("note", ""),
            label=d.get("label", ""),
        )


@dataclass
class MethodFolderEntry:
    """A method subfolder under a session (new format) or classified legacy group."""

    id: str = field(default_factory=lambda: str(uuid.uuid4()))
    session_id: str = ""
    folder_path: str = ""
    method_info: Optional[MethodInfo] = None
    category: MeasCategory = MeasCategory.UNKNOWN
    asc_count: int = 0
    has_database_csv: bool = False
    hidden: bool = False
    note: str = ""
    label: str = ""
    category_override: Optional[str] = None
    time_resolve_override: Optional[bool] = None
    temp_dep_override: Optional[bool] = None
    pump_mode_override: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        return {
            "id": self.id,
            "session_id": self.session_id,
            "folder_path": self.folder_path,
            "method_info": self.method_info.to_dict() if self.method_info else None,
            "category": self.category.value,
            "asc_count": self.asc_count,
            "has_database_csv": self.has_database_csv,
            "hidden": self.hidden,
            "note": self.note,
            "label": self.label,
            "category_override": self.category_override,
            "time_resolve_override": self.time_resolve_override,
            "temp_dep_override": self.temp_dep_override,
            "pump_mode_override": self.pump_mode_override,
        }

    @classmethod
    def from_dict(cls, d: Dict[str, Any]) -> "MethodFolderEntry":
        mi = d.get("method_info")
        return cls(
            id=d.get("id", str(uuid.uuid4())),
            session_id=d.get("session_id", ""),
            folder_path=d.get("folder_path", ""),
            method_info=MethodInfo.from_dict(mi) if mi else None,
            category=MeasCategory(d.get("category", MeasCategory.UNKNOWN.value)),
            asc_count=int(d.get("asc_count", 0)),
            has_database_csv=bool(d.get("has_database_csv", False)),
            hidden=bool(d.get("hidden", False)),
            note=d.get("note", ""),
            label=d.get("label", ""),
            category_override=d.get("category_override"),
            time_resolve_override=d.get("time_resolve_override"),
            temp_dep_override=d.get("temp_dep_override"),
            pump_mode_override=d.get("pump_mode_override"),
        )


@dataclass
class AscRecord:
    """Single .asc file record (from database.csv row or legacy scan)."""

    id: str = field(default_factory=lambda: str(uuid.uuid4()))
    asc_path: str = ""
    timestamp: str = ""
    folder_path: str = ""
    category: MeasCategory = MeasCategory.UNKNOWN
    metadata: Dict[str, Any] = field(default_factory=dict)
    hidden: bool = False
    note: str = ""
    label: str = ""
    decimal_overrides: Dict[str, int] = field(default_factory=dict)
    category_override: Optional[str] = None
    processed: bool = False

    def to_dict(self) -> Dict[str, Any]:
        return {
            "id": self.id,
            "asc_path": self.asc_path,
            "timestamp": self.timestamp,
            "folder_path": self.folder_path,
            "category": self.category.value,
            "metadata": self.metadata,
            "hidden": self.hidden,
            "note": self.note,
            "label": self.label,
            "decimal_overrides": self.decimal_overrides,
            "category_override": self.category_override,
            "processed": self.processed,
        }

    @classmethod
    def from_dict(cls, d: Dict[str, Any]) -> "AscRecord":
        return cls(
            id=d.get("id", str(uuid.uuid4())),
            asc_path=d.get("asc_path", ""),
            timestamp=d.get("timestamp", ""),
            folder_path=d.get("folder_path", ""),
            category=MeasCategory(d.get("category", MeasCategory.UNKNOWN.value)),
            metadata=d.get("metadata", {}),
            hidden=bool(d.get("hidden", False)),
            note=d.get("note", ""),
            label=d.get("label", ""),
            decimal_overrides=d.get("decimal_overrides", {}),
            category_override=d.get("category_override"),
            processed=bool(d.get("processed", False)),
        )


@dataclass
class ScanCache:
    """Persisted scan result under the data root folder."""

    root_path: str = ""
    version: int = 10
    sessions: List[SessionEntry] = field(default_factory=list)
    method_folders: List[MethodFolderEntry] = field(default_factory=list)
    asc_records: List[AscRecord] = field(default_factory=list)
    ui_state: Dict[str, Any] = field(default_factory=dict)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "root_path": self.root_path,
            "version": self.version,
            "sessions": [s.to_dict() for s in self.sessions],
            "method_folders": [m.to_dict() for m in self.method_folders],
            "asc_records": [a.to_dict() for a in self.asc_records],
            "ui_state": self.ui_state,
        }

    @classmethod
    def from_dict(cls, d: Dict[str, Any]) -> "ScanCache":
        return cls(
            root_path=d.get("root_path", ""),
            version=int(d.get("version", 1)),
            sessions=[SessionEntry.from_dict(s) for s in d.get("sessions", [])],
            method_folders=[MethodFolderEntry.from_dict(m) for m in d.get("method_folders", [])],
            asc_records=[AscRecord.from_dict(a) for a in d.get("asc_records", [])],
            ui_state=d.get("ui_state", {}),
        )
