"""RA-SHG crystal-analysis helpers using the public RASHGLib API."""

from __future__ import annotations

import os
import sys
from dataclasses import dataclass, field
from itertools import combinations
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np

from .asc_parser import (
    ATTR_PROBE_RA_ANA,
    ATTR_PROBE_RA_POL,
    RA_POL_FILE_RE,
    asc_stem,
)
from .models import AscRecord, MeasCategory
from .pedal_plot_utils import find_pedal_csv, read_pedal_csv

_SRC_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _SRC_ROOT not in sys.path:
    sys.path.insert(0, _SRC_ROOT)

try:  # Prefer an installed package if present; otherwise use the vendored copy.
    import rashg as rs  # type: ignore
except ImportError:  # pragma: no cover - depends on user environment
    import RASHGLib as rs  # type: ignore


CHANNELS = ("PP", "PS", "SP", "SS")
BULK_MODES = ("ED", "MD", "EQ")
SURFACE_MODES = ("sED", "sMD", "sEQ")
ALL_MODES = BULK_MODES + SURFACE_MODES
RANK_ORDER = 4

# In the new RASHGLib convention, c_axis is the crystal direction mapped to lab +z.
CAXIS_PRESETS: Dict[str, Tuple[int, int, int]] = {
    "A": (1, 0, 0),  # a-cut / (100): a-axis normal to sample plane
    "B": (0, 1, 0),  # b-cut / (010): b-axis normal to sample plane
    "C": (0, 0, 1),  # c-cut / (001): c-axis normal to sample plane
}

SCHOENFLIES_TO_CRYST: Dict[str, str] = {
    "C1": "1",
    "Ci": "-1",
    "C2": "2",
    "Cs": "m",
    "C2h": "2/m",
    "D2": "222",
    "C2v": "mm2",
    "D2h": "mmm",
    "C4": "4",
    "S4": "-4",
    "C4h": "4/m",
    "D4": "422",
    "C4v": "4mm",
    "D2d": "-42m",
    "D4h": "4/mmm",
    "C3": "3",
    "S6": "-3",
    "D3": "32",
    "C3v": "3m",
    "D3d": "-3m",
    "C6": "6",
    "C3h": "-6",
    "C6h": "6/m",
    "D6": "622",
    "C6v": "6mm",
    "D3h": "-6m2",
    "D6h": "6/mmm",
    "T": "23",
    "Th": "m-3",
    "O": "432",
    "Td": "-43m",
    "Oh": "m-3m",
}
CRYST_TO_SCHOENFLIES: Dict[str, str] = {v: k for k, v in SCHOENFLIES_TO_CRYST.items()}
SCHOENFLIES_ORDER: List[str] = [
    "C1", "Ci", "C2", "Cs", "C2h",
    "C3", "S6", "D3", "C3v", "D3d",
    "C4", "S4", "C4h", "D4", "C4v", "D2d", "D4h",
    "C6", "C3h", "C6h", "D6", "C6v", "D3h", "D6h",
    "D2", "C2v", "D2h",
    "T", "Th", "O", "Td", "Oh",
]


@dataclass
class RashgChannelData:
    phi_rad: np.ndarray
    I_by_ch: Dict[str, np.ndarray]
    records_by_ch: Dict[str, AscRecord] = field(default_factory=dict)
    label: str = ""


@dataclass(frozen=True)
class CAxisOption:
    label: str
    auto: bool
    direction: Optional[Tuple[float, float, float]] = None


@dataclass
class CrystalHypothesis:
    shg_type: str
    point_group: str
    pg_cryst: str
    c_axis_label: str
    c_axis_crystal: Optional[Tuple[float, float, float]]
    auto_caxis: bool
    n_components: int
    possibility: str
    modes: Tuple[str, ...] = ()
    component_detail: str = ""
    residual: Optional[float] = None
    bic: Optional[float] = None
    best_axis: Optional[np.ndarray] = None
    grid: Optional[dict] = None
    ranking_entry: Optional[dict] = None
    is_surface: bool = False

    def __post_init__(self) -> None:
        if not self.modes:
            self.modes = tuple(self.shg_type.split("+"))


def rashg_api():
    """Return the loaded public RASHGLib module."""
    return rs


def fourier_order_for_mode(mode: str) -> int:
    """The new RASHGLib examples use order=4 broadly; keep display compatibility."""
    return 4 if mode in ALL_MODES or "+" in mode else RANK_ORDER


def phase_lift_order() -> int:
    return RANK_ORDER


def channel_code(record: AscRecord) -> Optional[str]:
    stem = asc_stem(record.asc_path)
    m = RA_POL_FILE_RE.match(stem)
    if m:
        pol = m.group("pol").upper()
        if len(pol) >= 2:
            return pol[:2]
    pol = (record.metadata.get(ATTR_PROBE_RA_POL) or record.metadata.get("Probe_P_Polarizer") or "").strip()
    ana = (record.metadata.get(ATTR_PROBE_RA_ANA) or record.metadata.get("Probe_P_Analyzer") or "").strip()
    if pol and ana:
        return f"{pol[0]}{ana[0]}".upper()
    if pol and len(pol) >= 2:
        return pol[:2].upper()
    return None


def detect_channels(records: Sequence[AscRecord]) -> Dict[str, AscRecord]:
    from .category_utils import effective_category

    out: Dict[str, AscRecord] = {}
    for rec in records:
        if effective_category(rec) != MeasCategory.RASHG:
            continue
        ch = channel_code(rec)
        if ch in CHANNELS and ch not in out:
            out[ch] = rec
    return out


def load_channel_pedals(
    records_by_ch: Dict[str, AscRecord],
    channels: Sequence[str],
) -> RashgChannelData:
    angles_ref: Optional[np.ndarray] = None
    I_by_ch: Dict[str, np.ndarray] = {}
    used: Dict[str, AscRecord] = {}
    for ch in channels:
        rec = records_by_ch.get(ch)
        if rec is None:
            continue
        csv_path = find_pedal_csv(rec)
        if not csv_path or not os.path.isfile(csv_path):
            raise FileNotFoundError(
                f"No pedal CSV for channel {ch} ({os.path.basename(rec.asc_path)}). "
                "Run Batch Process first."
            )
        angles_deg, energy = read_pedal_csv(csv_path)
        if angles_ref is None:
            angles_ref = angles_deg
        elif angles_ref.shape != angles_deg.shape or not np.allclose(angles_ref, angles_deg):
            energy = np.interp(angles_ref, angles_deg, energy)
        I_by_ch[ch] = energy
        used[ch] = rec
    if angles_ref is None or not I_by_ch:
        raise ValueError("No pedal data loaded for the selected channels.")
    return RashgChannelData(phi_rad=np.deg2rad(angles_ref), I_by_ch=I_by_ch, records_by_ch=used)


def normalize_crystal_direction(
    u: float,
    v: float,
    w: float,
    lattice: Optional[Tuple[float, float, float]] = None,
) -> Tuple[float, float, float]:
    scale = np.asarray(lattice if lattice is not None else (1.0, 1.0, 1.0), dtype=float)
    vec = np.asarray((u, v, w), dtype=float) * scale
    n = np.linalg.norm(vec)
    if n < 1e-12:
        raise ValueError("C-axis direction must be non-zero.")
    vec = vec / n
    return float(vec[0]), float(vec[1]), float(vec[2])


def schoenflies_name(cryst_pg: str) -> str:
    return CRYST_TO_SCHOENFLIES.get(cryst_pg, cryst_pg)


def crystall_name(schoenflies_pg: str) -> str:
    return SCHOENFLIES_TO_CRYST.get(schoenflies_pg, schoenflies_pg)


def selected_caxis_options(
    *,
    mode: str,
    preset_keys: Sequence[str],
    custom_uvw: Optional[Tuple[float, float, float]] = None,
    lattice: Optional[Tuple[float, float, float]] = None,
) -> List[CAxisOption]:
    """Build c_axis options under RASHGLib's crystal-direction-to-lab-z convention."""
    if mode == "auto":
        return [CAxisOption("automatic", True, None)]

    preset_names = {"A": "a-cut (100)", "B": "b-cut (010)", "C": "c-cut (001)"}
    out: List[CAxisOption] = []
    for key in preset_keys:
        if key in CAXIS_PRESETS:
            out.append(
                CAxisOption(
                    f"{key} ({preset_names[key]})",
                    False,
                    normalize_crystal_direction(*CAXIS_PRESETS[key], lattice),
                )
            )
    if custom_uvw is not None:
        out.append(CAxisOption("custom cut", False, normalize_crystal_direction(*custom_uvw, lattice)))
    if not out:
        out.append(CAxisOption("automatic", True, None))
    return out


def pg_contains_subgroup(pg_super: str, pg_sub: str, tol: float = 1e-5) -> bool:
    elems_super = rs.enumerate_group(pg_super)
    elems_sub = rs.enumerate_group(pg_sub)
    return all(any(np.allclose(R, S, atol=tol) for S in elems_super) for R in elems_sub)


def point_groups_for_constraint(selected_schoenflies: Optional[str]) -> List[str]:
    all_pgs = sorted(getattr(rs, "ALL_PGS", rs.PG_GENERATORS.keys()))
    if not selected_schoenflies:
        return all_pgs
    # Manual selection is a nominal point-group hypothesis.  All direct
    # sub/supergroups are added later via RASHGLib.expand_hypotheses per mode.
    return [crystall_name(selected_schoenflies)]


def schoenflies_point_groups() -> List[str]:
    return [s for s in SCHOENFLIES_ORDER if crystall_name(s) in rs.PG_GENERATORS]


def prepare_imeas(channel_data: RashgChannelData):
    a_dict, _, _ = rs.phase_lift_channels(
        channel_data.phi_rad,
        channel_data.I_by_ch,
        order=phase_lift_order(),
        n_restarts=6,
        seed=42,
    )
    return rs.Imeas_from_a(a_dict)


def _surface_normal_for_mode(mode: str, c_axis: Optional[np.ndarray]) -> Optional[np.ndarray]:
    if not mode.startswith("s"):
        return None
    return None if c_axis is None else np.asarray(c_axis, dtype=float)


def _component_detail(
    pg: str,
    modes: Sequence[str],
    c_axis: Optional[np.ndarray],
) -> Tuple[int, str]:
    total = 0
    parts: List[str] = []
    for mode in modes:
        surface_normal = _surface_normal_for_mode(mode, c_axis)
        if mode.startswith("s") and surface_normal is None:
            parts.append(f"{mode}(best-axis dependent)")
            continue
        basis = rs.symmetrized_basis(pg, mode, surface_normal=surface_normal)
        struct = rs.chi_structure(basis)
        n = int(struct.get("n_indep", 0))
        total += n
        elems: List[str] = []
        for cls in struct.get("classes", [])[:5]:
            if cls.get("members"):
                elems.append(f"chi_{rs.format_index(cls['members'][0][0])}")
        suffix = ", ".join(elems)
        if len(struct.get("classes", [])) > 5:
            suffix += ", ..."
        parts.append(f"{mode}({suffix or 'forbidden'})")
    return total, " + ".join(parts)


def _mode_sets_for_option(
    pg: str,
    copt: CAxisOption,
    include_surface: bool,
    include_multimode: bool,
) -> List[Tuple[str, ...]]:
    bulk_dims = rs.allowed_modes(pg, surface_normal=None)
    bulk_modes = [m for m in BULK_MODES if bulk_dims.get(m, 0)]
    if copt.auto:
        modes = list(bulk_modes)
        if include_surface:
            modes.extend(SURFACE_MODES)
    else:
        dims = rs.allowed_modes(pg, surface_normal=copt.direction)
        modes = [m for m in bulk_modes if dims.get(m, 0)]
        if include_surface:
            modes.extend(m for m in SURFACE_MODES if dims.get(m, 0))

    out: List[Tuple[str, ...]] = [(m,) for m in modes]
    if include_multimode:
        out.extend(tuple(c) for c in combinations(modes, 2))
    return out


def _expanded_pg_modes(
    pg: str,
    modes: Tuple[str, ...],
    *,
    expand_hierarchy: bool,
) -> List[Tuple[Tuple[Tuple[str, str], ...], str]]:
    """
    Return RASHGLib `(pg, mode)` lists for a mode set.

    For a user-selected nominal PG, single-mode hypotheses are expanded to all
    direct subgroups + all direct supergroups using the library API.
    Multi-mode combinations keep a shared PG so scan_multi_mode can co-fit
    contributions with a common orientation.
    """
    if len(modes) > 1:
        return [(tuple((pg, m) for m in modes), pg)]
    mode = modes[0]
    if not expand_hierarchy:
        return [(((pg, mode),), pg)]
    expanded = rs.expand_hypotheses(
        pg,
        mode,
        include_subgroups=True,
        include_supergroups=True,
        only_maximal=False,
    )
    expanded = sorted(
        expanded,
        key=lambda item: (
            len(rs.enumerate_group(item[0])),
            item[0] != pg,
            item[0],
        ),
    )
    out: List[Tuple[Tuple[Tuple[str, str], ...], str]] = []
    seen: set = set()
    for pg2, mode2 in expanded:
        key = (pg2, mode2)
        if key in seen:
            continue
        seen.add(key)
        out.append((((pg2, mode2),), pg))
    return out


def enumerate_symmetry_hypotheses(
    point_groups_cryst: Sequence[str],
    caxis_options: Sequence[CAxisOption],
    *,
    include_surface: bool = True,
    include_multimode: bool = True,
    lattice: Optional[Tuple[float, float, float]] = None,
) -> List[CrystalHypothesis]:
    del lattice  # Directions were already normalised in selected_caxis_options.
    rows: List[CrystalHypothesis] = []
    expand_hierarchy = len(point_groups_cryst) == 1
    for pg in point_groups_cryst:
        for copt in caxis_options:
            for modes in _mode_sets_for_option(pg, copt, include_surface, include_multimode):
                for pg_mode_list, nominal_pg in _expanded_pg_modes(
                    pg,
                    modes,
                    expand_hierarchy=expand_hierarchy,
                ):
                    modes2 = tuple(mode for _pg, mode in pg_mode_list)
                    pgs = tuple(pg2 for pg2, _mode in pg_mode_list)
                    pg_label = "+".join(schoenflies_name(x) for x in pgs)
                    is_surface = any(m.startswith("s") for m in modes2)
                    c_axis_arr = None if copt.direction is None else np.asarray(copt.direction, dtype=float)
                    n_comp, detail = _component_detail(pgs[0], modes2, c_axis_arr)
                    if not copt.auto and n_comp == 0:
                        continue
                    if nominal_pg != pgs[0]:
                        relation = "hierarchy"
                        detail = f"{relation} from {schoenflies_name(nominal_pg)}; {detail}"
                    rows.append(
                        CrystalHypothesis(
                            shg_type="+".join(modes2),
                            modes=modes2,
                            point_group=pg_label,
                            pg_cryst=pgs[0],
                            c_axis_label=copt.label,
                            c_axis_crystal=copt.direction,
                            auto_caxis=copt.auto,
                            n_components=n_comp,
                            component_detail=detail,
                            possibility=f"{n_comp or '?'} indep - rank to score",
                            is_surface=is_surface,
                            ranking_entry={"pg_mode_list": list(pg_mode_list), "nominal_pg": nominal_pg},
                        )
                    )
    return rows


def _match_score(residual: float, Imeas_by_ch: dict) -> float:
    scale = float(np.mean([np.mean(np.abs(v)) for v in Imeas_by_ch.values()]))
    if not np.isfinite(scale) or scale <= 0:
        return 0.0
    return float(max(0.0, min(99.9, 100.0 * (1.0 - residual / scale))))


def _grid_dict(TH: np.ndarray, PH: np.ndarray, XYZ: np.ndarray, residual: np.ndarray) -> dict:
    return {"theta": TH, "phi": PH, "xyz": XYZ, "residual": residual}


def _rank_one(
    h: CrystalHypothesis,
    Imeas_by_ch: dict,
    theta_inc: float,
    *,
    n_theta: int,
    n_phi: int,
    n_restarts: int,
    seed: int,
    n_jobs: int,
) -> CrystalHypothesis:
    if h.ranking_entry and h.ranking_entry.get("pg_mode_list"):
        pg_mode_list = [tuple(x) for x in h.ranking_entry["pg_mode_list"]]
    else:
        pg_mode_list = [(h.pg_cryst, mode) for mode in h.modes]
    multi = len(h.modes) > 1

    if h.auto_caxis:
        if multi:
            TH, PH, XYZ, residual_map = rs.scan_multi_mode(
                pg_mode_list,
                Imeas_by_ch,
                theta_inc,
                RANK_ORDER,
                n_theta=n_theta,
                n_phi=n_phi,
                n_restarts=n_restarts,
                seed=seed,
                n_jobs=n_jobs,
            )
            idx = np.unravel_index(np.argmin(residual_map), residual_map.shape)
            resid = float(residual_map[idx])
            best_axis = np.asarray(XYZ[idx], dtype=float)
            grid = _grid_dict(TH, PH, XYZ, residual_map)
            _r_eval, info = rs.evaluate_orientation_multi_mode(
                best_axis,
                pg_mode_list,
                Imeas_by_ch,
                theta_inc,
                RANK_ORDER,
                n_restarts=max(n_restarts, 3),
                seed=seed + 17,
            )
            n_basis = int(info.get("basis_dim", 0))
            n_data = len(Imeas_by_ch) * (4 * RANK_ORDER + 1)
            n_par = max(2 * n_basis - 1, 0) + 2
            bic = float(n_data * np.log(max(resid ** 2, 1e-30) / n_data) + n_par * np.log(n_data))
        else:
            ranked = rs.rank_hypotheses(
                pg_mode_list,
                Imeas_by_ch,
                theta_inc,
                RANK_ORDER,
                n_theta=n_theta,
                n_phi=n_phi,
                n_restarts=n_restarts,
                seed=seed,
                n_jobs=n_jobs,
            )
            if not ranked:
                raise RuntimeError(f"No ranking returned for {h.pg_cryst}+{h.shg_type}")
            entry = ranked[0]
            resid = float(entry["residual_min"])
            best_axis = np.asarray(entry["best_axis"], dtype=float)
            bic = float(entry.get("bic", np.nan))
            grid = entry.get("grid")
    else:
        if h.c_axis_crystal is None:
            raise ValueError(f"Manual hypothesis {h.shg_type} has no c_axis.")
        c_axis = np.asarray(h.c_axis_crystal, dtype=float)
        if multi:
            resid, info = rs.evaluate_orientation_multi_mode(
                c_axis,
                pg_mode_list,
                Imeas_by_ch,
                theta_inc,
                RANK_ORDER,
                n_restarts=max(n_restarts, 4),
                seed=seed,
            )
            n_basis = int(info.get("basis_dim", 0))
        else:
            resid, info = rs.evaluate_orientation(
                c_axis,
                h.pg_cryst,
                h.modes[0],
                Imeas_by_ch,
                theta_inc,
                RANK_ORDER,
                n_restarts=max(n_restarts, 4),
                seed=seed,
            )
            n_basis = int(info.get("basis_dim", 0))
        best_axis = c_axis
        grid = None
        n_data = len(Imeas_by_ch) * (4 * RANK_ORDER + 1)
        n_par = max(2 * n_basis - 1, 0) + 2
        bic = float(n_data * np.log(max(resid ** 2, 1e-30) / n_data) + n_par * np.log(n_data))

    n_comp, detail = _component_detail(h.pg_cryst, h.modes, best_axis)
    return CrystalHypothesis(
        shg_type=h.shg_type,
        modes=h.modes,
        point_group=h.point_group,
        pg_cryst=h.pg_cryst,
        c_axis_label=h.c_axis_label,
        c_axis_crystal=h.c_axis_crystal,
        auto_caxis=h.auto_caxis,
        n_components=n_comp,
        component_detail=detail,
        possibility=f"{_match_score(resid, Imeas_by_ch):.0f}% match (r={resid:.2e})",
        residual=resid,
        bic=bic,
        best_axis=best_axis,
        grid=grid,
        ranking_entry=h.ranking_entry,
        is_surface=h.is_surface,
    )


def rank_with_data(
    hypotheses: Sequence[CrystalHypothesis],
    Imeas_by_ch: dict,
    theta_inc: float,
    *,
    n_theta: int = 13,
    n_phi: int = 24,
    n_restarts: int = 2,
    seed: int = 7,
    parallel: bool = True,
    max_workers: Optional[int] = None,
    progress_callback=None,
) -> List[CrystalHypothesis]:
    del parallel, max_workers  # RASHGLib parallelises each sphere scan via n_jobs.
    out: List[CrystalHypothesis] = []
    total = len(hypotheses)
    auto_single: List[CrystalHypothesis] = [
        h for h in hypotheses if h.auto_caxis and len(h.modes) == 1
    ]
    auto_single_keys: set = set()
    if auto_single:
        pg_mode_list: List[Tuple[str, str]] = []
        by_key: Dict[Tuple[str, str], CrystalHypothesis] = {}
        for h in auto_single:
            if h.ranking_entry and h.ranking_entry.get("pg_mode_list"):
                key = tuple(h.ranking_entry["pg_mode_list"][0])  # type: ignore
            else:
                key = (h.pg_cryst, h.modes[0])
            key = (str(key[0]), str(key[1]))
            if key not in by_key:
                by_key[key] = h
                pg_mode_list.append(key)
            auto_single_keys.add(id(h))
        if progress_callback is not None:
            progress_callback(0, total, f"batch rank {len(pg_mode_list)} single-mode hypotheses")
        ranking = rs.rank_hypotheses(
            pg_mode_list,
            Imeas_by_ch,
            theta_inc,
            RANK_ORDER,
            n_theta=n_theta,
            n_phi=n_phi,
            n_restarts=n_restarts,
            seed=seed,
            n_jobs=-1,
        )
        for entry in ranking:
            key = (str(entry["pg"]), str(entry["mode"]))
            h = by_key.get(key)
            if h is None:
                continue
            best_axis = np.asarray(entry["best_axis"], dtype=float)
            n_comp, detail = _component_detail(h.pg_cryst, h.modes, best_axis)
            out.append(
                CrystalHypothesis(
                    shg_type=h.shg_type,
                    modes=h.modes,
                    point_group=h.point_group,
                    pg_cryst=h.pg_cryst,
                    c_axis_label=h.c_axis_label,
                    c_axis_crystal=h.c_axis_crystal,
                    auto_caxis=h.auto_caxis,
                    n_components=n_comp,
                    component_detail=detail,
                    possibility=f"{_match_score(float(entry['residual_min']), Imeas_by_ch):.0f}% match "
                    f"(r={float(entry['residual_min']):.2e})",
                    residual=float(entry["residual_min"]),
                    bic=float(entry.get("bic", np.nan)),
                    best_axis=best_axis,
                    grid=entry.get("grid"),
                    ranking_entry=h.ranking_entry,
                    is_surface=h.is_surface,
                )
            )

    remaining = [h for h in hypotheses if id(h) not in auto_single_keys]
    for i, h in enumerate(remaining, start=1):
        if progress_callback is not None:
            progress_callback(len(out) + i - 1, total, f"{h.point_group} {h.shg_type}")
        out.append(
            _rank_one(
                h,
                Imeas_by_ch,
                theta_inc,
                n_theta=n_theta,
                n_phi=n_phi,
                n_restarts=n_restarts,
                seed=seed + i * 101,
                n_jobs=-1,
            )
        )
    if progress_callback is not None:
        progress_callback(total, total, "done")
    out.sort(key=lambda x: (x.bic if x.bic is not None and np.isfinite(x.bic) else np.inf, x.residual or np.inf))
    return out


def c_axis_direction_lab(c_axis_crystal: Tuple[float, float, float]) -> np.ndarray:
    """By convention, c_axis_crystal maps to lab +z."""
    _ = c_axis_crystal
    return np.array([0.0, 0.0, 1.0])
