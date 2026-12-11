# rashg — Rotational-Anisotropy SHG analysis

A small library for identifying **crystal point group + orientation + tensor
coefficients** from RA-SHG data. Handles:

- Phase-lift denoising of channel intensities I(φ)
- Full 32 crystallographic point group support (bulk and surface)
- Intrinsic tensor permutation symmetries (ED: χᵢⱼₖ = χᵢₖⱼ, EQ: χᵢⱼₖₗ = χᵢⱼₗₖ)
- Surface point groups derived from bulk group + cut direction
- Symmetry-forbidden mode detection
- BIC-based hypothesis ranking with sphere scan over crystal orientation
- Automatic super/subgroup expansion (for strain/pinning-induced symmetry breaking)
- Petal-plot (polar I vs φ) fitting and visualisation
- χ tensor structure display in matrix form (3×3 of 3×3)
- Multi-mode co-fitting (ED + MD + EQ etc. sharing an orientation)

Physical convention: `c_axis` = **the crystallographic direction that lies along
lab +z** (i.e. the surface normal for a flat sample). This means the surface is
always perpendicular to `c_axis` by construction.

## Installation

Copy the `rashg/` package into your project or `pip install -e .` from the
repo root. Dependencies: `numpy`, `matplotlib`.

## Quick tour

```python
import numpy as np
import rashg as rs

# ---- 1. Show which components of chi are non-zero, and their relations ----
rs.print_chi_structure('4mm', 'ED')
# Output (abridged):
#   chi_xjk = [ [0, 0, a1], [0, 0, 0], [a1, 0, 0] ]
#   chi_yjk = [ [0, 0, 0], [0, 0, a1], [0, a1, 0] ]
#   chi_zjk = [ [a2, 0, 0], [0, a2, 0], [0, 0, -a3] ]
#   a1 = chi_xxz = chi_xzx = chi_yyz = chi_yzy
#   a2 = chi_zxx = chi_zyy
#   a3 = -chi_zzz

# ---- 2. Query allowed modes for a material or a specific cut ----
rs.allowed_modes('m-3m', surface_normal=(0, 0, 1))
# -> {'ED': 0, 'MD': 1, 'EQ': 3, 'sED': 3, 'sMD': 3, 'sEQ': 8}
# Bulk ED = 0 -> forbidden.  Surface ED (001) = 3 -> allowed on the surface.

# ---- 3. Forward prediction: given cut and tensor coefficients ----
phi = np.linspace(0, 2*np.pi, 72, endpoint=False)
I_pred = rs.predict_intensity_for_cut(
    bulk_pg='m-3m', mode='sED', cut_hkl=(1,1,1),
    tensor_coeffs=[1+0.5j, 2-1j, 0.5+0.5j, 1+0j],
    phi_array=phi, channels=['PP','PS','SP','SS'],
    theta_inc=np.deg2rad(45))

# ---- 4. Fit a known hypothesis to measured data ----
result = rs.fit_petal(phi, I_meas, '4mm', 'ED', c_axis=(0,0,1),
                      theta_inc=np.deg2rad(45), order=4, n_restarts=8)
fig = rs.plot_petal_comparison(phi, I_meas, result['I_model'],
                                I_denoised_by_ch=I_lifted,
                                save='petals.png')

# ---- 5. Rank hypotheses with hierarchy expansion + BIC ----
hyp_list = rs.expand_hypotheses('4mm', 'ED', only_maximal=True)
# -> [('4mm','ED'), ('mm2','ED'), ('4','ED'), ('4/mmm','ED')]

Imeas_by_ch = rs.Imeas_from_intensity_samples(phi, I_meas, order=4)
ranking = rs.rank_hypotheses(hyp_list, Imeas_by_ch, theta_inc=np.deg2rad(45),
                              order=4, n_theta=13, n_phi=24, n_restarts=2,
                              n_jobs=-1)              # parallel scan
ranking_bic = sorted(ranking, key=lambda d: d['bic'])
```

## Convention

Throughout the library, `c_axis` is a 3-vector in the CRYSTAL frame that maps
onto the lab +z axis (surface normal). Both bulk and surface modes use the
same `c_axis` semantic:

| `c_axis`               | For a bulk 4mm crystal            | For an m-3m surface |
| ---------------------- | ---------------------------------- | ------------------- |
| `(0, 0, 1)`            | crystal c-axis is vertical (c-cut) | (001) cut           |
| `(1, 0, 0)`            | crystal a-axis is vertical         | (100) cut           |
| `(1, 1, 1)/√3`         | (111) direction is vertical        | (111) cut           |

The rotation crystal → lab is `R = rashg.rotation_crystal_to_lab(c_axis)`, so
that `R @ c_axis = ẑ_lab`. `chi_lab = rashg.rotate_tensor(chi_crystal, R)`.

For surface modes, the surface point group is automatically the subgroup of
the bulk group that leaves `c_axis` invariant — **the surface is thus always
perpendicular to `c_axis`**.

## Point group hierarchy

Given a nominal point group, physical processes like strain or magnetic
pinning generically break symmetry (→ subgroup), while over-idealisation of
the crystal may leave you fitting a subgroup when actually a supergroup
holds. Both are automated:

```python
rs.hierarchy_summary('4mm')
# 4mm   |G| = 8
#   minimal supergroups (1): 4/mmm
#   all direct supergroups (2): 4/mmm, m-3m
#   maximal subgroups (2): mm2, 4
#   all direct subgroups (4): 1, m, mm2, 4

rs.expand_hypotheses('4mm', 'ED')                      # all direct neighbours
rs.expand_hypotheses('4mm', 'ED', only_maximal=True)   # nearest neighbours only
```

For a broader search you can build your own list:

```python
hyp = []
for pg in ['4mm', 'mm2', '4', '4/mmm', '3m', '6mm']:
    hyp.append((pg, 'ED'))
    hyp.append((pg, 'EQ'))
ranking = rs.rank_hypotheses(hyp, Imeas_by_ch, ...)
```

## Chi tensor structure display

`print_chi_structure(pg, mode, ...)` shows all components in a 3×3 (of 3×3)
matrix layout for rank-3, and 3×3 (of 3×3 of 3×3) for rank-4. Every non-zero
element is labelled `a1, a2, ...` (with sign), and the equivalence relations
`a1 = χ_xxz = χ_xzx = ...` are listed separately.

```python
rs.print_chi_structure('m-3m', 'sED', surface_normal=(1,1,1))
```

## Petal plot fitting

`fit_petal` is a single-hypothesis fitter: given `(pg, mode, c_axis)`, fit the
complex tensor coefficients and return per-channel `I_model(phi)` predictions.

`plot_petal_comparison(phi, I_meas, I_model, I_denoised_by_ch=...)` shows
polar plots per channel with measured points, phase-lifted denoised curve, and
model prediction overlaid.

## Sphere scan + hypothesis ranking

`rank_hypotheses` scans each `(pg, mode)` over a sphere of `c_axis` candidates
and reports:

- `residual_min`: intensity-space fit residual at the best axis
- `bic`: BIC score = n_data * log(rss/n_data) + n_par * log(n_data), where
  `n_par = 2 n_b - 1 + 2` (complex tensor coefficients modulo global phase,
  plus 2 sphere angles)

Rank by `residual_min` for raw likelihood, by `bic` for complexity-adjusted
model selection. In practice, correct hypotheses have BOTH low residual AND
a **sharp isolated minimum on the sphere** — plot the sphere maps with
`plot_ranking_grid(ranking, top_k=6, true_axis=..., save='...')` and eyeball
the localisation.

## Speed

- Sphere scan is parallelised via `multiprocessing`: pass `n_jobs=-1` to use
  all cores.
- Group enumeration, permutation symmetrizers, and symmetrized bases are
  LRU-cached.
- Intensity-space LM (in `scan.py`) uses fully vectorised residual and
  analytic Wirtinger Jacobian.
- Typical single-orientation LM cost: ~10 ms for `4mm` ED (n_b=3, 4
  channels, order 4).

## API index

See `rashg/__init__.py` for the full public API. Key modules:

| Module                | Purpose                                                |
| --------------------- | ------------------------------------------------------ |
| `rashg.framework`     | Groups, tensor bases, orientation rotations, forward model |
| `rashg.symmetry`      | Point group super/subgroup lookup and hypothesis expansion |
| `rashg.phaselift`     | Recovering complex Fourier E from intensity `I`       |
| `rashg.scan`          | Sphere-scan, LM fits, BIC ranking                      |
| `rashg.petal_fit`     | Fixed-hypothesis fits and polar plots                  |
| `rashg.display`       | χ non-zero structure display                           |
| `rashg.plotting`      | Mollweide sphere residual maps                         |

## Files

```
rashg/
    __init__.py           # package entry
    framework.py          # groups, tensors, orientations, forward model
    symmetry.py           # sub/supergroup hierarchy
    phaselift.py          # phase-lift denoising
    scan.py               # LM fit, sphere scan, BIC ranking
    petal_fit.py          # fixed-hypothesis fitting + polar plots
    display.py            # chi structure display
    plotting.py           # Mollweide plots

examples/
    demo.py               # end-to-end demo

docs/
    README.md             # this file
    API.md                # per-function reference
```

See also `docs/API.md` for a per-function reference.
