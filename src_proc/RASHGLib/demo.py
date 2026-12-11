"""
Full end-to-end RA-SHG identification demo using the packaged `rashg` library.

Sections
--------
    A: chi tensor structure for common materials
    B: allowed modes per bulk material and per surface cut
    C: hierarchy-expanded hypothesis ranking (accounts for strain-induced
       symmetry breaking or supergroup over-estimation)
    D: petal-plot fitting at a fixed hypothesis
    E: surface response with c_axis (crystal-frame surface normal) directly
"""
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

import rashg as rs


rng = np.random.default_rng(0)

# =====================================================================
# PART A: chi structure display for common materials
# =====================================================================
print("=" * 72)
print("PART A: chi structure for common materials")
print("=" * 72)

showcase = [
    ('4mm', 'ED', None, None, "BaTiO3-like (tetragonal ferroelectric)"),
    ('3m',  'ED', None, None, "LiNbO3-like (trigonal ferroelectric)"),
    ('-43m','ED', None, None, "GaAs / ZnSe (cubic zincblende)"),
    ('m-3m','ED', None, None, "Si (centrosymmetric cubic) - BULK ED forbidden"),
    ('m-3m','sED',None, (0,0,1), "Si (001) surface - c_axis=(0,0,1) = surface normal in crystal"),
    ('m-3m','sED',None, (1,1,1), "Si (111) surface - c_axis=(1,1,1) = different cut"),
]
for pg, mode, ps, sn, comment in showcase:
    print()
    print(f"# {comment}")
    rs.print_chi_structure(pg, mode, perm_sym=ps, surface_normal=sn,
                           show_matrix=(rs.TENSOR_INFO[mode]['rank'] == 3),
                           show_relations=True, show_zeros=False)

# =====================================================================
# PART B: allowed modes per material
# =====================================================================
print()
print("=" * 72)
print("PART B: allowed modes per material")
print("=" * 72)
materials = [
    ('BaTiO3',  '4mm',  None),
    ('LiNbO3',  '3m',   None),
    ('GaAs',    '-43m', None),
    ('Si bulk', 'm-3m', None),
    ('Si (001) surface', 'm-3m', (0, 0, 1)),
    ('Si (110) surface', 'm-3m', (1, 1, 0)),
    ('Si (111) surface', 'm-3m', (1, 1, 1)),
]
print(f"  {'material':<20}  {'pg':>6}  {'ED':>4}  {'MD':>4}  {'EQ':>4}"
      f"  {'sED':>4}  {'sMD':>4}  {'sEQ':>4}  centrosym?")
for name, pg, cut in materials:
    a = rs.allowed_modes(pg, surface_normal=cut)
    print(f"  {name:<20}  {pg:>6}  "
          f"{a['ED']:>4}  {a['MD']:>4}  {a['EQ']:>4}  "
          f"{str(a['sED']):>4}  {str(a['sMD']):>4}  {str(a['sEQ']):>4}  "
          f"{'yes' if rs.is_centrosymmetric(pg) else 'no'}")

# =====================================================================
# PART C: hierarchy-expanded ranking
# =====================================================================
print()
print("=" * 72)
print("PART C: hierarchy-expanded ranking (nearest neighbours of 4mm)")
print("=" * 72)

pg_true, mode_true = '4mm', 'ED'
theta_inc = np.deg2rad(45.0)
# c_axis (NEW convention) = crystal direction that maps to lab +z (surface normal).
# For a c-cut, that's (0, 0, 1).  We'll use a slightly off-axis truth for a
# harder test.
c_axis_true = np.array([0.3, 0.4, np.sqrt(1 - 0.3**2 - 0.4**2)])

# Simulate
basis_crystal = rs.symmetrized_basis(pg_true, mode_true)
c_true = rng.standard_normal(len(basis_crystal)) + 1j * rng.standard_normal(len(basis_crystal))
chi_crystal = sum(c_true[i] * basis_crystal[i] for i in range(len(basis_crystal)))
R_true = rs.rotation_crystal_to_lab(c_axis_true)
chi_lab = rs.rotate_tensor(chi_crystal, R_true)

N_phi = 72
phi = np.linspace(0, 2*np.pi, N_phi, endpoint=False)
channels = ['PP', 'PS', 'SP', 'SS']
I_true = {ch: np.abs(rs.E_channel_vs_phi(chi_lab, phi, ch, theta_inc))**2 for ch in channels}
noise_mul, noise_add = 0.05, 0.02
I_meas = {}
for ch in channels:
    scale = I_true[ch].max()
    I_meas[ch] = np.maximum(
        I_true[ch] * (1 + noise_mul * rng.standard_normal(N_phi))
        + noise_add * scale * rng.standard_normal(N_phi), 0)

order = 4
a_meas, _, I_rec = rs.phase_lift_channels(phi, I_meas, order=order,
                                          n_restarts=6, seed=42)
Imeas_by_ch = rs.Imeas_from_a(a_meas)

# Nominal hypothesis + its nearest sub/supergroups
hyp = rs.expand_hypotheses('4mm', 'ED', only_maximal=True)
print(f"  nominal + nearest neighbours in the lattice: {hyp}")
print(f"  (this covers strain-induced symmetry breaking AND supergroup")
print(f"   over-estimation, for the reported 4mm hypothesis)")

ranking = rs.rank_hypotheses(hyp, Imeas_by_ch, theta_inc, order,
                              n_theta=13, n_phi=24, n_restarts=2, seed=7)
ranking_bic = sorted(ranking, key=lambda d: d['bic'])
print(f"\n  {'rank':>4}  {'pg':>6} {'n_b':>3}  {'min r':>10}   BIC        best c_axis")
for k, e in enumerate(ranking_bic):
    ax = e['best_axis']
    star = ' <== TRUTH' if e['pg'] == pg_true else ''
    print(f"    {k+1:>4}  {e['pg']:>6} {e['n_basis']:>3}  "
          f"{e['residual_min']:>10.3e}  {e['bic']:+8.2f}   "
          f"({ax[0]:+.3f}, {ax[1]:+.3f}, {ax[2]:+.3f}){star}")

# =====================================================================
# PART D: petal fit
# =====================================================================
print()
print("=" * 72)
print("PART D: petal-plot fit at TRUE hypothesis, comparison with wrong hypothesis")
print("=" * 72)

result_true = rs.fit_petal(phi, I_meas, '4mm', 'ED', c_axis_true, theta_inc,
                            order, n_restarts=8, seed=3)
print(f"[D1] fit 4mm+ED @ true c_axis: residual = {result_true['residual']:.3e}, "
      f"n_b = {result_true['basis_dim']}")

result_wrong = rs.fit_petal(phi, I_meas, '-43m', 'ED', c_axis_true, theta_inc,
                             order, n_restarts=8, seed=3)
print(f"[D2] fit -43m+ED @ true c_axis: residual = {result_wrong['residual']:.3e} (WRONG hyp)")

# Combined comparison figure
fig, axes = plt.subplots(2, 4, figsize=(14, 7),
                         subplot_kw={'projection': 'polar'})
for row, (result, tag) in enumerate([(result_true, '4mm+ED (TRUE)'),
                                     (result_wrong, '-43m+ED (WRONG)')]):
    for i, ch in enumerate(channels):
        ax = axes[row, i]
        Im = I_meas[ch]; Ip = result['I_model'][ch]; Id = I_rec[ch]
        phi_c = np.concatenate([phi, phi[:1]])
        ax.plot(phi_c, np.concatenate([Im, Im[:1]]), 'o', ms=3,
                color='#1f77b4', alpha=0.6, label='measured')
        ax.plot(phi_c, np.concatenate([Id, Id[:1]]), '--', lw=1,
                color='#2ca02c', alpha=0.8, label='phase-lifted')
        ax.plot(phi_c, np.concatenate([Ip, Ip[:1]]), '-', lw=1.5,
                color='#d62728', label='model')
        rms = np.sqrt(np.mean((Im - Ip)**2)) / (Im.mean() + 1e-30)
        ax.set_title(f'{ch}  rel.RMS={rms:.2e}', fontsize=9)
        ax.tick_params(labelsize=7)
        ax.set_theta_zero_location('E'); ax.set_theta_direction(1)
        if row == 0 and i == 0:
            ax.legend(loc='upper right', fontsize=7, bbox_to_anchor=(1.4, 1.0))
    axes[row, 0].annotate(tag + f'\nres = {result["residual"]:.2e}',
                          xy=(-0.28, 0.5), xycoords='axes fraction',
                          rotation=90, va='center', ha='center', fontsize=11)
plt.suptitle('Petal plot comparison: true vs wrong hypothesis', fontsize=13, y=1.02)
plt.tight_layout()
plt.savefig('petals_comparison.png', dpi=100, bbox_inches='tight')
plt.close()
print("  saved petals_comparison.png")

# =====================================================================
# PART E: surface response with cut specified directly as c_axis
# =====================================================================
print()
print("=" * 72)
print("PART E: Si (111) surface response with c_axis=(1,1,1) = cut in crystal frame")
print("=" * 72)

pg_bulk = 'm-3m'
cut = np.array([1, 1, 1], dtype=float) / np.sqrt(3)
mode_surf = 'sED'

# Simulate an sED tensor on Si (111)
basis_s = rs.symmetrized_basis(pg_bulk, mode_surf, surface_normal=cut)
c_s = rng.standard_normal(len(basis_s)) + 1j * rng.standard_normal(len(basis_s))
chi_s_crystal = sum(c_s[i] * basis_s[i] for i in range(len(basis_s)))
R_cut = rs.rotation_crystal_to_lab(cut)
chi_s_lab = rs.rotate_tensor(chi_s_crystal, R_cut)

I_si = {ch: np.abs(rs.E_channel_vs_phi(chi_s_lab, phi, ch, theta_inc))**2 for ch in channels}
I_si_meas = {}
for ch in channels:
    scale = I_si[ch].max() if I_si[ch].max() > 0 else 1.0
    I_si_meas[ch] = np.maximum(
        I_si[ch]*(1+noise_mul*rng.standard_normal(N_phi))
        + noise_add*scale*rng.standard_normal(N_phi), 0)

# Fit with c_axis = cut (should recover)
res_si = rs.fit_petal(phi, I_si_meas, pg_bulk, 'sED', cut, theta_inc, order,
                      n_restarts=8, seed=5)
print(f"[E1] pure sED @ (111) cut: residual = {res_si['residual']:.3e}, "
      f"n_b = {res_si['basis_dim']}")

# Compare to a wrong cut hypothesis (001), which should fit MUCH worse
res_wrong_cut = rs.fit_petal(phi, I_si_meas, pg_bulk, 'sED', (0,0,1),
                              theta_inc, order, n_restarts=8, seed=5)
print(f"[E2] pure sED @ (001) cut (wrong): residual = {res_wrong_cut['residual']:.3e}, "
      f"n_b = {res_wrong_cut['basis_dim']}")

print("\ndone.")
