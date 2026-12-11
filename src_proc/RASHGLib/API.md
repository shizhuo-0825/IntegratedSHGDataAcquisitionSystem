# rashg API reference

Complete function reference. All items are importable from the top-level
package: `import rashg as rs`, then `rs.func_name(...)`.

## Table of contents

- [Framework: groups, tensors, orientations](#framework)
- [Symmetry: sub/supergroup hierarchy](#symmetry)
- [Phase lift](#phase-lift)
- [Scan and rank](#scan-and-rank)
- [Petal fit and plotting](#petal-fit)
- [Chi structure display](#display)
- [Sphere-map plotting](#plotting)

---

## <a id="framework"></a>Framework: groups, tensors, orientations

### `PG_GENERATORS`
Dict mapping each of the 32 crystallographic point group names to a list of
generator matrices in the c-axis ‖ z convention. Names use the international
short symbol: `1, -1, 2, m, 2/m, 222, mm2, mmm, 4, -4, 4/m, 422, 4mm, -42m,
4/mmm, 3, -3, 32, 3m, -3m, 6, -6, 6/m, 622, 6mm, -6m2, 6/mmm, 23, m-3, 432,
-43m, m-3m`.

### `enumerate_group(pg_name) -> list of (3,3) matrices`
Close under the generators to enumerate all group elements. Cached.

### `is_centrosymmetric(pg_name) -> bool`
True iff the point group contains inversion.

### `TENSOR_INFO`
Dict `{mode: {'rank': int, 'axial': bool}}` for modes `ED, MD, EQ, sED, sMD,
sEQ`.

### `INTRINSIC_PERM_SYMS`
Default intrinsic permutation symmetries per mode. `ED` and `sED`: axes
`(1, 2)` (E-field symmetry). `EQ` and `sEQ`: axes `(2, 3)`. `MD` and `sMD`:
empty (no default).

### `symmetrized_basis(pg, mode, perm_sym=None, surface_normal=None, tol=1e-6) -> list of ndarrays`
Return the invariant subspace basis for the given mode under the point group
(and optionally under intrinsic tensor-axis permutation symmetries).

**Parameters**:
- `pg` (str): bulk point group.
- `mode` (str): one of the modes in `TENSOR_INFO`.
- `perm_sym`: list of 2-tuples of tensor-axis indices to symmetrize over.
  `None` uses `INTRINSIC_PERM_SYMS[mode]` (physical default). `False` or `[]`
  disables symmetrization.
- `surface_normal`: (3,) array in the CRYSTAL frame. Required for surface
  modes. For a `(h, k, l)` cut, pass `(h, k, l)`.

**Returns**: List of `ndarray(3, 3, ..., 3)` (rank = 3 or 4), Frobenius-
orthonormal, real-valued.

### `surface_point_group_elements(bulk_pg, surface_normal_crystal, tol=1e-8) -> list`
Return the subset of bulk group elements that leave the outward surface
normal (in the crystal frame) invariant.

### `rot_axis_angle(axis, angle) -> (3, 3)`, `mirror_matrix(normal) -> (3, 3)`
Utility rotation and mirror matrix constructors.

### `rotation_z_to(direction) -> (3, 3)`
Rotation R such that `R @ [0, 0, 1] = direction`.

### `rotation_crystal_to_lab(c_axis, in_plane_angle=0.0) -> (3, 3)`
Rotation R (crystal → lab) such that `R @ c_axis = ẑ_lab`. This is used
uniformly for both bulk and surface modes. `in_plane_angle` pre-composes an
in-plane rotation about lab z.

### `rotation_from_cut(cut_hkl, in_plane_angle=0.0)`
Alias for `rotation_crystal_to_lab`.

### `rotate_tensor(chi, R)`
Apply rotation R to all indices of `chi` (rank 3 or 4). Handles axial factor
for MD/sMD internally via the per-basis convention.

### `E_channel_vs_phi(chi_lab, phi_array, channel, theta_inc) -> (M,) complex`
Compute `E(2ω, φ)` for a sample rotated by `phi` about lab z, for a given
polarisation channel (`PP`, `PS`, `SP`, `SS`) and incidence angle. Handles
rank-3 (ED/MD/sED/sMD) and rank-4 (EQ/sEQ).

### `channel_polarisations(channel, theta_inc)`, `k_vectors(theta_inc)`
Building blocks for the forward model.

### `allowed_modes(pg, surface_normal=None, perm_sym_per_mode=None, modes=None) -> dict`
For each mode, return the dimension of the invariant subspace (0 means the
mode is symmetry-forbidden). Surface modes are skipped if `surface_normal` is
None.

### `predict_intensity_for_cut(bulk_pg, mode, cut_hkl, tensor_coeffs, phi_array, channels, theta_inc, perm_sym=None, in_plane_angle=0.0) -> dict`
Forward prediction for a specific bulk point group, mode, and cut. Returns
`{channel: I(φ)}` where `tensor_coeffs` is a complex vector in the
CRYSTAL-frame invariant subspace.

---

## <a id="symmetry"></a>Symmetry: sub/supergroup hierarchy

### `direct_subgroups(pg) -> list of str`
Return all point groups whose element set (in the c-axis ‖ z convention) is a
proper subset of pg's element set.

### `direct_supergroups(pg) -> list of str`
The reverse: all point groups whose element set contains pg's element set as
a proper subset.

### `maximal_subgroups(pg) -> list of str`
Direct subgroups with no other direct subgroup dominating them — the
"nearest neighbours" going down in the lattice.

### `minimal_supergroups(pg) -> list of str`
Nearest neighbours going up.

### `expand_hypotheses(pg, mode, include_subgroups=True, include_supergroups=True, only_maximal=False) -> list of (pg, mode) tuples`
Expand a single hypothesis into a list including sub- and/or super-group
neighbours (all with the same mode). Use `only_maximal=True` to get just
nearest neighbours (recommended default for hypothesis ranking).

### `hierarchy_summary(pg) -> str`
Human-readable summary of neighbours in the point-group lattice.

### `ALL_PGS`
List of all 32 point group names.

---

## <a id="phase-lift"></a>Phase lift

### `phase_lift(phi, I_samples, order, n_restarts=1, seed=None) -> (a, residual, I_rec)`
Given `I(φ)` = `|E(φ)|²` samples on a uniform grid, recover the complex
Fourier coefficients of `E` up to order `order` and a global phase. Returns
`(a, residual, I_rec)` where `a` has shape `(2*order+1,)`, indexed with
Fourier index `n = -order..order`, and `I_rec` is the reconstructed intensity
samples.

### `phase_lift_channels(phi, I_by_channel, order, n_restarts=6, seed=None) -> (a_dict, res_dict, I_rec_dict)`
Apply `phase_lift` per channel.

---

## <a id="scan-and-rank"></a>Scan and rank

### `intensity_fourier_coeffs(I_samples, phi_samples, order_I)`, `intensity_coeffs_from_a(a, order_a)`
Utilities to compute intensity Fourier coefficients `I_m` from raw `I(φ)` or
from `a` respectively.

### `Imeas_from_intensity_samples(phi, I_by_ch, order) -> dict`
Convenience wrapper: from raw intensity samples, build a `{ch: I_m}` dict
covering `m = 0..2N`.

### `Imeas_from_a(a_by_ch) -> dict`
Same, but from phase-lifted `a_by_ch`.

### `evaluate_orientation(c_axis, pg, mode, Imeas_by_ch, theta_inc, order, weights_m=None, perm_sym=None, n_restarts=6, seed=None) -> (residual, info)`
LM fit at a single candidate `c_axis`. `Imeas_by_ch` is `{channel: I_m}`.
Returns residual norm and `info = {'c': ..., 'basis_dim': n_b}`.

### `evaluate_orientation_multi_mode(c_axis, pg_mode_list, ..., perm_sym_per_mode=None, n_restarts=8, seed=None) -> (residual, info)`
Same, but with multiple `(pg, mode)` contributions sharing the c_axis.

### `scan_orientation(pg, mode, Imeas_by_ch, theta_inc, order, n_theta=25, n_phi=48, weights_m=None, perm_sym=None, n_restarts=4, seed=0, verbose=False, n_jobs=1) -> (TH, PH, XYZ, residual)`
Scan a single `(pg, mode)` over a sphere grid. `n_jobs=-1` uses all cores.

### `scan_multi_mode(pg_mode_list, ..., n_jobs=1) -> (TH, PH, XYZ, residual)`
Same, for a multi-mode hypothesis.

### `rank_hypotheses(pg_mode_list, Imeas_by_ch, theta_inc, order, n_theta=15, n_phi=30, weights_m=None, perm_sym_per_mode=None, n_restarts=3, seed=0, verbose=False, n_jobs=1) -> list of dicts`
Sphere-scan each `(pg, mode)` in `pg_mode_list` and return a list of dicts
sorted by `residual_min`. Each dict has:

- `pg`, `mode`, `n_basis`, `n_params`
- `residual_min`, `bic`
- `best_axis`, `best_theta`, `best_phi`
- `grid`: the raw scan output (nested dict with theta, phi, xyz, residual)

Sort by `bic` for complexity-adjusted ranking.

---

## <a id="petal-fit"></a>Petal fit and plotting

### `fit_petal(phi, I_meas_by_ch, pg, mode, c_axis, theta_inc, order, perm_sym=None, surface_normal=None, n_restarts=8, seed=None) -> dict`
Fit a fixed `(pg, mode, c_axis)` hypothesis to measured intensity. Returns:

- `c`: complex coefficients in the CRYSTAL-frame invariant subspace
- `chi_lab`: rank-3 or rank-4 tensor in the lab frame at φ = 0
- `residual`: intensity-space fit residual
- `I_model`: `{channel: (M,) predicted intensity}`
- `basis_dim`: size of the invariant subspace
- `basis_lab`: list of basis tensors rotated to the lab frame

For surface modes, `surface_normal` defaults to `c_axis` if not provided.

### `plot_petal_comparison(phi, I_meas_by_ch, I_model_by_ch, I_denoised_by_ch=None, title=None, save=None, ncols=None, share_scale=False, markersize=3) -> Figure`
Polar (petal) plots per channel with measured points, optional phase-lifted
denoised curve, and model prediction overlaid. Per-panel relative RMS is
computed and shown in the title.

---

## <a id="display"></a>Chi structure display

### `chi_structure(basis, atol=1e-8, round_dp=6) -> dict`
Analyse an invariant-subspace basis to find zero components and equivalence
classes. Returns:

- `rank`
- `zero_indices`: set of index tuples that vanish
- `classes`: list of `{'name': 'a1', 'rep': ..., 'members': [(idx, sign), ...]}`
- `n_indep`

### `format_index(idx_tup) -> str`
Convert `(0, 2, 1)` to `'xzy'`.

### `format_matrix_rank3(structure)`, `format_relations(structure)`, `format_zeros(structure)`
String formatters used by `print_chi_structure`.

### `print_chi_structure(pg, mode, perm_sym=None, surface_normal=None, show_matrix=True, show_relations=True, show_zeros=False) -> None`
Pretty-print the χ tensor structure. For rank-3 modes, uses the 3×3-of-3×3
matrix layout. For rank-4, uses a nested 3×3-of-3×3 block layout.

---

## <a id="plotting"></a>Sphere-map plotting

### `plot_residual_mollweide(TH, PH, residual, title=None, ax=None, best_axis=None, true_axis=None, log=True, cmap='viridis') -> None`
Draw a residual map on a Mollweide sphere projection. `TH, PH` are the
spherical polar and azimuthal arrays; `best_axis` and `true_axis` are
optional overlays.

### `plot_residual_3d(TH, PH, residual, title=None, ax=None, log=True) -> None`
3D sphere rendering.

### `plot_ranking_grid(ranking, top_k=6, true_axis=None, log=True, ncols=3, save=None) -> Figure`
Grid of Mollweide sphere maps for the top-`top_k` entries in a ranking list.

## Conventions

- All angles in radians.
- All intensity Fourier indices `m` are integers `-2N..2N` (for order `N`
  Fourier series of `E`). We use `m = 0..2N` because `I_{-m} = conj(I_m)`.
- All tensors have `axis 0` = polarisation output index `i`, then `E`-field
  indices for rank-3, then gradient index for rank-4.
- Rotations act on tensor indices via `T_R = R ⊗ R ⊗ R (⊗ R)`.
