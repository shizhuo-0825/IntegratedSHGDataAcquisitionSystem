"""
rashg: Rotational-Anisotropy Second-Harmonic Generation (RA-SHG) analysis
========================================================================

Utilities for identifying crystal point group + orientation + tensor
coefficients from RA-SHG intensity vs. sample rotation angle.

Public API
----------

Framework (crystal groups, symmetrised tensor bases, orientation, forward model)
-------------------------------------------------------------------------------
- symmetrized_basis(pg, mode, perm_sym=None, surface_normal=None)
- enumerate_group(pg)
- rotate_tensor(chi, R)
- rotation_crystal_to_lab(c_axis, in_plane_angle=0.0)   # alias: rotation_from_cut
- E_channel_vs_phi(chi_lab, phi, channel, theta_inc)
- INTRINSIC_PERM_SYMS, TENSOR_INFO, PG_GENERATORS

Materials / cuts
----------------
- is_centrosymmetric(pg)
- allowed_modes(pg, surface_normal=None, ...)
- predict_intensity_for_cut(bulk_pg, mode, cut_hkl, tensor_coeffs, phi, ...)
- surface_point_group_elements(bulk_pg, surface_normal_crystal)

Point-group hierarchy (super/sub groups)
----------------------------------------
- direct_subgroups(pg), direct_supergroups(pg)
- maximal_subgroups(pg), minimal_supergroups(pg)
- expand_hypotheses(pg, mode, include_subgroups=True, include_supergroups=True,
                    only_maximal=False)
- hierarchy_summary(pg)

Phase lift
----------
- phase_lift(phi, I_samples, order)
- phase_lift_channels(phi, I_by_channel, order)

Scan + rank
-----------
- evaluate_orientation(c_axis, pg, mode, Imeas_by_ch, ...)
- evaluate_orientation_multi_mode(c_axis, pg_mode_list, ...)
- scan_orientation(pg, mode, Imeas_by_ch, ...)
- scan_multi_mode(pg_mode_list, Imeas_by_ch, ...)
- rank_hypotheses(pg_mode_list, Imeas_by_ch, ...)
- Imeas_from_intensity_samples(phi, I_by_ch, order)
- Imeas_from_a(a_by_ch)

Petal-plot fitting
------------------
- fit_petal(phi, I_meas, pg, mode, c_axis, theta_inc, order, ...)
- plot_petal_comparison(phi, I_meas, I_model, I_denoised=..., save=...)

Chi structure display
---------------------
- print_chi_structure(pg, mode, perm_sym=None, surface_normal=None, ...)
- chi_structure(basis)
- format_matrix_rank3, format_relations, format_zeros

Sphere-map plotting
-------------------
- plot_residual_mollweide(TH, PH, residual, ...)
- plot_ranking_grid(ranking, top_k=6, true_axis=..., ...)

Conventions
-----------
- Frames: lab z-axis = surface normal for a flat sample.
- `c_axis` (unit 3-vector in crystal frame) parametrises orientation UNIFORMLY:
  the crystal direction `c_axis` maps to lab +z.  For surface modes this is
  the cut (h k l); the surface is always perpendicular to `c_axis` by
  construction.
- The RA-SHG scan angle `phi` rotates the sample about lab z.
"""
from __future__ import annotations

import importlib.util
import os
import sys


def _load_compat_module(module_name: str, file_name: str) -> None:
    """Load packaged modules that were distributed with a suffixed filename."""
    fq_name = f"{__name__}.{module_name}"
    if fq_name in sys.modules:
        return
    path = os.path.join(os.path.dirname(__file__), file_name)
    if not os.path.exists(path):
        return
    spec = importlib.util.spec_from_file_location(fq_name, path)
    if spec is None or spec.loader is None:
        return
    module = importlib.util.module_from_spec(spec)
    sys.modules[fq_name] = module
    spec.loader.exec_module(module)


_load_compat_module("framework", "framework-2.py")
_load_compat_module("display", "display-2.py")
_load_compat_module("petal_fit", "petal_fit-2.py")

from .framework import (
    # groups
    PG_GENERATORS, enumerate_group, is_centrosymmetric,
    # tensor / basis
    TENSOR_INFO, INTRINSIC_PERM_SYMS,
    symmetrized_basis, surface_point_group_elements,
    _tensor_transform_matrix,
    # rotations
    rot_axis_angle, mirror_matrix, rotation_z_to, rotate_tensor,
    rotation_crystal_to_lab, rotation_from_cut,
    # materials / cuts
    allowed_modes, predict_intensity_for_cut,
    # forward model
    channel_polarisations, k_vectors,
    E_channel_vs_phi, forward_a_coeffs,
)

from .symmetry import (
    direct_subgroups, direct_supergroups,
    maximal_subgroups, minimal_supergroups,
    expand_hypotheses, hierarchy_summary,
    ALL_PGS,
)

from .phaselift import (
    phase_lift, phase_lift_channels,
)

from .scan import (
    intensity_fourier_coeffs, intensity_coeffs_from_a,
    Imeas_from_intensity_samples, Imeas_from_a,
    evaluate_orientation, evaluate_orientation_multi_mode,
    scan_orientation, scan_multi_mode,
    rank_hypotheses,
)

from .petal_fit import (
    fit_petal, plot_petal_comparison,
)

from .display import (
    chi_structure, format_index, format_matrix_rank3,
    format_relations, format_zeros, print_chi_structure,
)

from .plotting import (
    plot_residual_mollweide, plot_residual_3d, plot_ranking_grid,
)


__version__ = "0.1.0"
