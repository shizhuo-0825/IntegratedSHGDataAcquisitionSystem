"""
Petal plot fitting: given a specific hypothesis (point group, mode, c-axis
orientation), fit the complex tensor coefficients to measured intensity data and
produce polar ("petal") plots comparing measurement vs model per channel.

Two usage patterns:
    (a) You know the hypothesis and just want to fit + visualise:
            c_fit, resid, I_model = fit_petal(...)
            plot_petal_comparison(phi, I_meas, I_model, I_lifted=...)

    (b) You want to fit a hypothesis to phase-lifted (denoised) intensity too:
            phase_lift_channels(...) -> I_rec dict
            fit_petal(..., I_meas=I_rec)   # or use the raw I_meas
"""
import numpy as np
import matplotlib.pyplot as plt

from .framework import (symmetrized_basis, rotate_tensor, rotation_z_to,
                        rotation_crystal_to_lab,
                        E_channel_vs_phi, TENSOR_INFO)
from .scan import (_build_model_matrix, _intensity_kernels, _lm_fit_intensity,
                   Imeas_from_intensity_samples, _default_weights)


def fit_petal(phi, I_meas_by_ch, pg_name, mode, c_axis, theta_inc, order,
              perm_sym=None, surface_normal=None,
              n_restarts=8, seed=None):
    """
    Fit complex tensor coefficients for a fixed hypothesis to measured I(phi).

    Convention
    ----------
    `c_axis` is the CRYSTAL direction that lies along the lab +z axis (the
    surface normal for a flat sample).

        * For bulk modes this is the crystal orientation parameter.
        * For surface modes this is the cut direction (surface normal in the
          crystal frame); the `surface_normal` argument is then optional
          (defaults to c_axis).

    Parameters
    ----------
    phi : (M,) angles (uniform on [0, 2 pi))
    I_meas_by_ch : dict {channel: (M,) intensity}
    pg_name : point group of the crystal (bulk)
    mode : 'ED', 'MD', 'EQ', 'sED', 'sMD', 'sEQ'
    c_axis : (3,) crystal direction along lab +z
    theta_inc : angle of incidence (rad)
    order : Fourier order of E (default 4 covers ED and EQ)
    perm_sym : intrinsic tensor-axis permutation symmetry
    surface_normal : (3,) crystal-frame surface normal.  For surface modes,
        defaults to `c_axis` if not given.  Ignored for bulk modes.

    Returns
    -------
    result : dict with keys 'c', 'chi_lab', 'residual', 'I_model',
             'basis_dim', 'basis_lab'.
    """
    if mode.startswith('s') and surface_normal is None:
        surface_normal = np.asarray(c_axis, dtype=float)

    basis = symmetrized_basis(pg_name, mode, perm_sym=perm_sym,
                              surface_normal=surface_normal)
    n_b = len(basis)
    if n_b == 0:
        return {'c': np.zeros(0, dtype=complex), 'chi_lab': None,
                'residual': np.inf, 'I_model': None, 'basis_dim': 0,
                'basis_lab': [],
                'note': 'mode symmetry-forbidden for this point group'}

    R_orient = rotation_crystal_to_lab(c_axis)
    basis_lab = [rotate_tensor(b, R_orient) for b in basis]

    # Intensity Fourier coefficients from raw intensity samples
    Imeas_by_ch = Imeas_from_intensity_samples(phi, I_meas_by_ch, order)

    K_by_ch = {}
    for ch in I_meas_by_ch:
        M = _build_model_matrix(basis_lab, order, ch, theta_inc)
        K_by_ch[ch] = _intensity_kernels(M, order)

    weights_m = _default_weights(order)
    c_fit, resid = _lm_fit_intensity(K_by_ch, Imeas_by_ch, weights_m, n_b,
                                     n_restarts=n_restarts, seed=seed)

    chi_lab = sum(c_fit[i] * basis_lab[i] for i in range(n_b))
    I_model = {}
    for ch in I_meas_by_ch:
        E_pred = E_channel_vs_phi(chi_lab, phi, ch, theta_inc)
        I_model[ch] = np.abs(E_pred) ** 2

    return {'c': c_fit, 'chi_lab': chi_lab, 'residual': float(resid),
            'I_model': I_model, 'basis_dim': n_b, 'basis_lab': basis_lab}


def plot_petal_comparison(phi, I_meas_by_ch, I_model_by_ch,
                          I_denoised_by_ch=None,
                          title=None, save=None, ncols=None,
                          share_scale=False,
                          markersize=3):
    """
    Polar (petal) plots comparing measured and modelled intensity per channel.

    Parameters
    ----------
    phi : (M,) angles
    I_meas_by_ch : {channel: (M,) intensity}  raw measurement
    I_model_by_ch : {channel: (M,) intensity} model prediction (from fit)
    I_denoised_by_ch : {channel: (M,) intensity} optional phase-lifted denoised curve
    title : figure suptitle
    save : path to save png
    ncols : number of columns (default: min(channels, 4))
    share_scale : normalise all channels to same radial scale
    markersize : size for the measured-data markers
    """
    channels = list(I_meas_by_ch.keys())
    n = len(channels)
    if ncols is None:
        ncols = min(n, 4)
    nrows = (n + ncols - 1) // ncols

    fig, axes = plt.subplots(nrows, ncols,
                             figsize=(3.5 * ncols, 3.5 * nrows),
                             subplot_kw={'projection': 'polar'})
    axes_arr = np.atleast_1d(axes).flatten()

    r_max = 0.0
    if share_scale:
        for ch in channels:
            r_max = max(r_max, I_meas_by_ch[ch].max(), I_model_by_ch[ch].max())

    for i, ch in enumerate(channels):
        ax = axes_arr[i]
        I_m = np.asarray(I_meas_by_ch[ch])
        I_p = np.asarray(I_model_by_ch[ch])
        # Repeat first point at end so the curve closes visually
        phi_c = np.concatenate([phi, phi[:1]])
        Im_c = np.concatenate([I_m, I_m[:1]])
        Ip_c = np.concatenate([I_p, I_p[:1]])

        ax.plot(phi_c, Im_c, 'o', markersize=markersize, color='#1f77b4',
                alpha=0.6, label='measured')
        if I_denoised_by_ch is not None and ch in I_denoised_by_ch:
            I_d = np.asarray(I_denoised_by_ch[ch])
            Id_c = np.concatenate([I_d, I_d[:1]])
            ax.plot(phi_c, Id_c, '--', linewidth=1.0, color='#2ca02c',
                    alpha=0.8, label='phase-lifted')
        ax.plot(phi_c, Ip_c, '-', linewidth=1.5, color='#d62728',
                label='model')

        # Residual metric
        rss = np.sqrt(np.mean((I_m - I_p) ** 2)) / (np.mean(I_m) + 1e-30)
        ax.set_title(f"{ch}   rel. RMS = {rss:.2e}", fontsize=9)
        ax.tick_params(labelsize=7)
        ax.set_theta_zero_location('E')
        ax.set_theta_direction(1)
        if share_scale:
            ax.set_rmax(r_max * 1.05)
        if i == 0:
            ax.legend(loc='upper right', fontsize=7,
                      bbox_to_anchor=(1.35, 1.05))

    for j in range(n, len(axes_arr)):
        axes_arr[j].axis('off')

    if title:
        fig.suptitle(title, fontsize=12, y=1.02)

    plt.tight_layout()
    if save:
        plt.savefig(save, dpi=120, bbox_inches='tight')
    return fig
