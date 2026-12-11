"""
Orientation scan and hypothesis ranking (intensity-Fourier version).

--- Why intensity space ---
The phase-lifted E-Fourier coefficients a_meas are only recovered up to a
global U(1) phase AND up to Fejer-Riesz factorisation twins:
any positive trigonometric polynomial I(phi) admits 2^N different length-(2N+1)
factorisations a satisfying |E|^2 = I.  These factorisations correspond to
different pole configurations of the transfer polynomial.

If we compared a_meas linearly to a model a_model = M c, we would penalise
hypotheses whose model can only reproduce a different (but equally valid)
factorisation of the same |E|^2.  That gives false-positive residuals.

Instead we compare intensity Fourier coefficients I_m, which are unambiguous.
For a model E = sum_i c_i b_i we have

    a_n^model = sum_i M[n, i] c_i
    I_m^model = sum_n a_n conj(a_{n-m})
              = sum_{i,j} K_m[i, j] c_i c_j*
    with K_m[i, j] = sum_n M[n, i] M[n-m, j]*.

I_m is a Hermitian sesquilinear form in c; the residual
sum_m |I_m^meas - c^T K_m c*|^2 is quartic in real (Re c, Im c), invariant to
the global phase of c (as physics requires), and does NOT suffer from
Fejer-Riesz ambiguity.  We solve by Levenberg-Marquardt with a few restarts.

--- Multi-channel ---
The tensor chi is shared across channels; only the polarisation vectors change.
So all channels share the same c, giving a jointly overdetermined fit.
"""
import numpy as np

from .framework import (
    symmetrized_basis, rotate_tensor, rotation_z_to, rotation_crystal_to_lab,
    forward_a_coeffs, TENSOR_INFO,
)


# ----------------------------------------------------------------------
# Intensity Fourier coefficients from data
# ----------------------------------------------------------------------

def intensity_fourier_coeffs(I_samples, phi_samples, order_I):
    """
    DFT of intensity samples.  Returns I_m for m = -order_I .. order_I.
    Assumes uniformly sampled phi_samples on [0, 2 pi).
    """
    I_samples = np.asarray(I_samples, dtype=float).flatten()
    phi_samples = np.asarray(phi_samples, dtype=float).flatten()
    M = len(phi_samples)
    freqs = np.arange(-order_I, order_I + 1)
    return (np.exp(-1j * np.outer(freqs, phi_samples)) @ I_samples) / M


def intensity_coeffs_from_a(a):
    """
    Convert Fourier coefficients a of E (length 2N+1) to intensity coefficients
    I_m for m = -2N..2N.  I_m = sum_n a_n conj(a_{n-m}).

    This is a convolution: I = a * conj(a[::-1]).
    """
    a = np.asarray(a).flatten()
    n = len(a)
    order = (n - 1) // 2
    # Autocorrelation: I_m = sum_n a[n] * conj(a[n-m])
    # Using convolution: a * conj(a[::-1]) gives autocorrelation
    autocorr = np.convolve(a, np.conj(a[::-1]))
    # autocorr has length 2n - 1, centred so index n-1 corresponds to m = 0.
    # Physical m runs -2*order .. 2*order.
    return autocorr


# ----------------------------------------------------------------------
# Model kernels K_m[i, j]
# ----------------------------------------------------------------------

def _build_model_matrix(basis_lab, order, channel, theta_inc):
    """
    Return M[n, i] = a_n(basis_i, channel), shape (2*order+1, n_b).
    """
    cols = []
    for b in basis_lab:
        cols.append(forward_a_coeffs(b, order, channel, theta_inc))
    if len(cols) == 0:
        return np.zeros((2 * order + 1, 0), dtype=complex)
    return np.array(cols).T


def _intensity_kernels(M, order):
    """
    Build K_m[i, j] = sum_{n_idx=m..2N} M[n_idx, i] M[n_idx-m, j]* for m = 0..2N.

    Returns a (2*order+1, n_b, n_b) complex array.
    """
    N = order
    n_comp = 2 * N + 1
    n_b = M.shape[1]
    K = np.empty((n_comp, n_b, n_b), dtype=complex)
    Mc = np.conj(M)
    # Each K[m] = M[m:].T @ Mc[:n_comp-m] , a single matmul per m.
    for m in range(n_comp):
        K[m] = M[m:].T @ Mc[:n_comp - m]
    return K


def _model_intensity_coeffs(c, K):
    """
    Given c (n_b complex) and K (2N+1, n_b, n_b), return I_m^model for m = 0..2N.
    I_m = c^T K_m c^* = sum_{ij} c_i K_m[i,j] c_j*.
    """
    # I_m = c @ K_m @ conj(c) using vector notation
    # For each m: c^T K_m c* = einsum('i,ij,j->', c, K_m, c.conj())
    return np.einsum('i,mij,j->m', c, K, np.conj(c))


def _model_intensity_grad(c, K):
    """
    Return d(I_m^model)/dc_i and d(I_m^model)/dc_i* for m = 0..2N.

    d/dc_i:  sum_j K_m[i, j] c_j*   -> shape (2N+1, n_b), call this U[m, i]
    d/dc_i*: sum_j K_m[j, i] c_j    -> shape (2N+1, n_b), call this V[m, i]
    """
    # U[m, i] = sum_j K[m, i, j] * conj(c[j])
    U = np.einsum('mij,j->mi', K, np.conj(c))
    # V[m, i] = sum_j K[m, j, i] * c[j]
    V = np.einsum('mji,j->mi', K, c)
    return U, V


# ----------------------------------------------------------------------
# Nonlinear least squares in intensity space
# ----------------------------------------------------------------------

def _real_residual_and_jacobian(x, K_by_ch, Imeas_by_ch, weights_m,
                                _ch_order=None):
    """
    Real-valued residual and Jacobian for LM (fully vectorised).

    Layout (per channel, in this order across channels):
        for each channel, m = 0 gives a single real entry (weight sqrt(w_0));
        m = 1..2N gives (Re, Im) pair each (weight sqrt(2 w_m)).

    Wirtinger:
        d(c^T K_m c*)/dc_i   = (K_m c*)_i          = U[m, i]
        d(c^T K_m c*)/dc_i*  = (K_m^T c)_i         = V[m, i]
        c = xR + i xI  =>  d model / dxR = U + V, d model / dxI = i (U - V)
    Residual r = I_meas - I_model,  so dr/dx = - d model/dx.
    """
    n_b = len(x) // 2
    c = x[:n_b] + 1j * x[n_b:]
    c_conj = np.conj(c)

    # Weights
    w0 = np.sqrt(weights_m[0])
    wm = np.sqrt(2.0 * weights_m[1:])           # (2N,)

    if _ch_order is None:
        _ch_order = list(K_by_ch.keys())
    n_ch = len(_ch_order)
    # 2N+1 = number of intensity components (m = 0..2N)
    n_m = len(weights_m)
    # Per channel residual size = 1 (m=0 real) + 2 * (n_m - 1)
    per_ch = 1 + 2 * (n_m - 1)
    r_vec = np.empty(per_ch * n_ch)
    J_mat = np.empty((per_ch * n_ch, 2 * n_b))

    for ci, ch in enumerate(_ch_order):
        K = K_by_ch[ch]                         # (n_m, n_b, n_b)
        I_meas = Imeas_by_ch[ch]                # (n_m,) complex
        # I_model[m] = c^T K[m] c*
        I_model = np.einsum('mij,i,j->m', K, c, c_conj)
        # U[m, i] = sum_j K[m, i, j] * c_conj[j]
        U = K @ c_conj                          # (n_m, n_b)
        # V[m, i] = sum_j K[m, j, i] * c[j]
        V = np.einsum('mji,j->mi', K, c)        # (n_m, n_b)

        dmodel_dR = U + V                       # (n_m, n_b) complex
        dmodel_dI = 1j * (U - V)                # (n_m, n_b) complex
        dr_dR = -dmodel_dR
        dr_dI = -dmodel_dI

        r_m = I_meas - I_model                  # (n_m,) complex

        # Row layout in this channel block (per_ch rows):
        #   row 0             : m=0 real, weight w0
        #   rows 1..2(n_m-1)  : Re/Im interleaved for m = 1..2N, weight wm[m-1]
        base = ci * per_ch
        # m = 0 slot
        r_vec[base] = w0 * r_m[0].real
        J_mat[base, :n_b] = w0 * dr_dR[0].real
        J_mat[base, n_b:] = w0 * dr_dI[0].real

        # m >= 1 slots: real parts at even offsets, imag at odd
        rm_pos = r_m[1:]                        # (n_m-1,)
        dR_pos = dr_dR[1:]                      # (n_m-1, n_b)
        dI_pos = dr_dI[1:]                      # (n_m-1, n_b)

        # Bound slicing WITHIN the per_ch block for this channel
        end = base + per_ch
        r_vec[base + 1:end:2] = wm * rm_pos.real
        r_vec[base + 2:end:2] = wm * rm_pos.imag
        J_mat[base + 1:end:2, :n_b] = wm[:, None] * dR_pos.real
        J_mat[base + 1:end:2, n_b:] = wm[:, None] * dI_pos.real
        J_mat[base + 2:end:2, :n_b] = wm[:, None] * dR_pos.imag
        J_mat[base + 2:end:2, n_b:] = wm[:, None] * dI_pos.imag

    return r_vec, J_mat


def _lm_fit_intensity(K_by_ch, Imeas_by_ch, weights_m, n_b,
                      max_iters=50, n_restarts=6, lam0=1e-3, tol=1e-14,
                      seed=None):
    """
    Levenberg-Marquardt fit of c against measured intensity Fourier coefficients.
    Returns (c_best, residual_norm_best).
    """
    if n_b == 0:
        # No free parameters: residual = ||I_meas||
        total = 0.0
        for ch in Imeas_by_ch:
            I = Imeas_by_ch[ch]
            total += weights_m[0] * I[0].real ** 2
            for m in range(1, len(weights_m)):
                total += 2.0 * weights_m[m] * (I[m].real ** 2 + I[m].imag ** 2)
        return np.zeros(0, dtype=complex), np.sqrt(total)

    rng = np.random.default_rng(seed)

    # Scale initial guess by average intensity magnitude
    I_scale = 0.0
    n_scale = 0
    for ch in Imeas_by_ch:
        I_scale += np.abs(Imeas_by_ch[ch][0])
        n_scale += 1
    I_scale /= max(1, n_scale)

    best_c = None
    best_r = np.inf

    for restart in range(n_restarts):
        # Random init
        c0 = rng.standard_normal(n_b) + 1j * rng.standard_normal(n_b)
        c0 = c0 / np.linalg.norm(c0) * np.sqrt(max(I_scale, 1e-12))
        x = np.concatenate([c0.real, c0.imag])

        lam = lam0
        prev_loss = np.inf

        for it in range(max_iters):
            r, J = _real_residual_and_jacobian(x, K_by_ch, Imeas_by_ch, weights_m)
            loss = 0.5 * np.dot(r, r)

            H = J.T @ J + lam * np.eye(len(x))
            g = J.T @ r
            try:
                delta = np.linalg.solve(H, g)
            except np.linalg.LinAlgError:
                lam = min(lam * 10.0, 1e12)
                continue

            x_new = x - delta
            r_new, _ = _real_residual_and_jacobian(x_new, K_by_ch, Imeas_by_ch, weights_m)
            loss_new = 0.5 * np.dot(r_new, r_new)

            if loss_new < loss:
                x = x_new
                lam = max(lam / 2.0, 1e-12)
                if abs(prev_loss - loss_new) < tol * max(1.0, loss_new):
                    prev_loss = loss_new
                    break
                prev_loss = loss_new
            else:
                lam = min(lam * 10.0, 1e12)
                if lam >= 1e12:
                    break

        # final residual
        r_fin, _ = _real_residual_and_jacobian(x, K_by_ch, Imeas_by_ch, weights_m)
        loss_fin = np.linalg.norm(r_fin)
        if loss_fin < best_r:
            best_r = loss_fin
            best_c = x[:n_b] + 1j * x[n_b:]

    return best_c, best_r


# ----------------------------------------------------------------------
# Public API
# ----------------------------------------------------------------------

def _default_weights(order_a):
    """
    Weights per intensity Fourier component.  order_a = N (order of E).
    order_I = 2N.  We weight all m equally by default.
    """
    return np.ones(2 * order_a + 1)


def evaluate_orientation(c_axis, pg_name, mode, Imeas_by_ch,
                         theta_inc, order,
                         weights_m=None, perm_sym=None,
                         n_restarts=6, seed=None):
    """
    Evaluate goodness-of-fit residual for one candidate crystal orientation.

    Convention (unified across bulk and surface modes)
    --------------------------------------------------
    `c_axis` is the CRYSTAL direction that maps onto lab +z (the surface normal
    for a flat sample).  So for a c-cut of a tetragonal crystal, c_axis =
    (0, 0, 1); for a (110) cut of a cubic crystal, c_axis = (1, 1, 0)/sqrt(2).

    In both bulk and surface modes:
        R = rotation_crystal_to_lab(c_axis)
        chi_lab = rotate_tensor(chi_crystal, R)

    For surface modes, the surface point group is the subset of the bulk group
    that leaves `c_axis` invariant (== surface normal in the crystal frame).
    Thus the surface is ALWAYS perpendicular to `c_axis` by construction.
    """
    if weights_m is None:
        weights_m = _default_weights(order)

    # Surface normal in the CRYSTAL frame = c_axis directly
    surface_normal = np.asarray(c_axis, dtype=float) if mode.startswith('s') else None

    basis = symmetrized_basis(pg_name, mode, perm_sym=perm_sym,
                              surface_normal=surface_normal)
    n_b = len(basis)

    if n_b == 0:
        c, r = _lm_fit_intensity({}, Imeas_by_ch, weights_m, n_b=0)
        return r, {'reason': 'no invariant tensors', 'basis_dim': 0}

    R_orient = rotation_crystal_to_lab(c_axis)
    basis_lab = [rotate_tensor(b, R_orient) for b in basis]

    K_by_ch = {}
    for ch in Imeas_by_ch:
        M = _build_model_matrix(basis_lab, order, ch, theta_inc)
        K_by_ch[ch] = _intensity_kernels(M, order)

    c, resid = _lm_fit_intensity(K_by_ch, Imeas_by_ch, weights_m, n_b,
                                 n_restarts=n_restarts, seed=seed)
    return resid, {'c': c, 'basis_dim': n_b}


def evaluate_orientation_multi_mode(c_axis, pg_mode_list, Imeas_by_ch,
                                    theta_inc, order,
                                    weights_m=None, perm_sym_per_mode=None,
                                    n_restarts=8, seed=None):
    """
    Multi-mode hypothesis: all modes share the same c-axis (surface normal in
    crystal frame) but each contributes its own linear combination of invariant
    tensors.

    Convention: same as `evaluate_orientation`.
    """
    if weights_m is None:
        weights_m = _default_weights(order)
    perm_sym_per_mode = perm_sym_per_mode or {}

    all_basis_lab = []
    n_per_mode = []
    R_orient = rotation_crystal_to_lab(c_axis)
    surface_normal = np.asarray(c_axis, dtype=float)
    for pg, mode in pg_mode_list:
        sn = surface_normal if mode.startswith('s') else None
        ps = perm_sym_per_mode.get(mode, None)
        basis = symmetrized_basis(pg, mode, perm_sym=ps, surface_normal=sn)
        n_per_mode.append(len(basis))
        for b in basis:
            all_basis_lab.append(rotate_tensor(b, R_orient))
    n_b_total = len(all_basis_lab)

    if n_b_total == 0:
        c, r = _lm_fit_intensity({}, Imeas_by_ch, weights_m, n_b=0)
        return r, {'reason': 'no invariant tensors', 'basis_dim': 0}

    K_by_ch = {}
    for ch in Imeas_by_ch:
        M = _build_model_matrix(all_basis_lab, order, ch, theta_inc)
        K_by_ch[ch] = _intensity_kernels(M, order)

    c, resid = _lm_fit_intensity(K_by_ch, Imeas_by_ch, weights_m, n_b_total,
                                 n_restarts=n_restarts, seed=seed)
    return resid, {'c': c, 'basis_dim': n_b_total, 'n_per_mode': n_per_mode}


# ----------------------------------------------------------------------
# Sphere scan
# ----------------------------------------------------------------------

def make_sphere_grid(n_theta=25, n_phi=48):
    """
    Regular (theta, phi) grid on the unit sphere.
    Returns TH, PH, XYZ where XYZ has shape (n_theta, n_phi, 3).
    """
    theta = np.linspace(0.0, np.pi, n_theta)
    phi = np.linspace(0.0, 2 * np.pi, n_phi, endpoint=False)
    TH, PH = np.meshgrid(theta, phi, indexing='ij')
    x = np.sin(TH) * np.cos(PH)
    y = np.sin(TH) * np.sin(PH)
    z = np.cos(TH)
    return TH, PH, np.stack([x, y, z], axis=-1)


def scan_orientation(pg_name, mode, Imeas_by_ch, theta_inc, order,
                     n_theta=25, n_phi=48, weights_m=None, perm_sym=None,
                     n_restarts=4, seed=0, verbose=False, n_jobs=1):
    """
    Scan c-axis over the sphere for a single (point group, mode) hypothesis.

    Parameters
    ----------
    n_jobs : int
        If > 1 (or -1 for all cores), evaluate grid points in parallel using
        multiprocessing.  Speedup is nearly linear in the number of cores.

    Returns (TH, PH, XYZ, residual_map).
    """
    TH, PH, XYZ = make_sphere_grid(n_theta, n_phi)
    n_i, n_j = TH.shape
    n_pts = n_i * n_j
    axes_flat = XYZ.reshape(-1, 3)

    if n_jobs == 1 or n_pts < 8:
        residual = np.zeros(n_pts)
        for k, axis in enumerate(axes_flat):
            r, _ = evaluate_orientation(axis, pg_name, mode, Imeas_by_ch,
                                        theta_inc, order,
                                        weights_m=weights_m,
                                        perm_sym=perm_sym,
                                        n_restarts=n_restarts,
                                        seed=seed + k * 97)
            residual[k] = r
        return TH, PH, XYZ, residual.reshape(n_i, n_j)

    # Parallel evaluation
    import multiprocessing as mp
    if n_jobs == -1 or n_jobs is None:
        n_jobs = mp.cpu_count()
    tasks = [(axes_flat[k], pg_name, mode, Imeas_by_ch, theta_inc, order,
              weights_m, perm_sym, n_restarts, seed + k * 97)
             for k in range(n_pts)]
    with mp.Pool(n_jobs) as pool:
        res = pool.starmap(_scan_worker, tasks, chunksize=max(1, n_pts // (n_jobs * 8)))
    residual = np.array(res).reshape(n_i, n_j)
    return TH, PH, XYZ, residual


def _scan_worker(axis, pg_name, mode, Imeas_by_ch, theta_inc, order,
                 weights_m, perm_sym, n_restarts, seed):
    """Picklable worker for parallel sphere scan."""
    r, _ = evaluate_orientation(axis, pg_name, mode, Imeas_by_ch, theta_inc,
                                order, weights_m=weights_m, perm_sym=perm_sym,
                                n_restarts=n_restarts, seed=seed)
    return r


def rank_hypotheses(pg_mode_list, Imeas_by_ch, theta_inc, order,
                    n_theta=15, n_phi=30, weights_m=None,
                    perm_sym_per_mode=None,
                    n_restarts=3, seed=0, verbose=False, n_jobs=1):
    """
    Scan every (pg, mode) hypothesis and rank by minimum residual.

    Adds a BIC-style complexity-penalised score:

        n_data  = n_channels * (4N+1)              (real observations)
        n_par   = 2 n_b - 1 + 2                    (complex tensor c, minus
                                                    global phase, plus 2
                                                    sphere-orientation angles)
        BIC     = n_data * log(residual^2 / n_data) + n_par * log(n_data)

    Lower BIC = preferred.  This penalises over-parameterised (low-symmetry)
    groups that always achieve small residuals.
    """
    n_ch = len(Imeas_by_ch)
    n_data = n_ch * (4 * order + 1)     # real observations across all channels
    perm_sym_per_mode = perm_sym_per_mode or {}

    results = []
    for pg, mode in pg_mode_list:
        if verbose:
            print(f"scanning {pg} + {mode}")
        try:
            ps = perm_sym_per_mode.get(mode, None)
            TH, PH, XYZ, R = scan_orientation(
                pg, mode, Imeas_by_ch, theta_inc, order,
                n_theta=n_theta, n_phi=n_phi,
                weights_m=weights_m, perm_sym=ps,
                n_restarts=n_restarts, seed=seed, n_jobs=n_jobs)
        except Exception as e:
            if verbose:
                print(f"  failed: {e}")
            continue
        rmin = float(np.min(R))
        idx = np.unravel_index(np.argmin(R), R.shape)
        best_axis = XYZ[idx]

        # Number of basis parameters at the best point (surface modes may vary
        # over the sphere; use the best-axis value as representative).
        surface_normal = None
        if mode.startswith('s'):
            # unified convention: c_axis IS the surface normal in crystal frame
            surface_normal = np.asarray(best_axis, dtype=float)
        n_b = len(symmetrized_basis(pg, mode,
                                    perm_sym=perm_sym_per_mode.get(mode),
                                    surface_normal=surface_normal))
        n_par = max(2 * n_b - 1, 0) + 2
        rss = max(rmin ** 2, 1e-30)
        bic = n_data * np.log(rss / n_data) + n_par * np.log(n_data)

        results.append({
            'pg': pg, 'mode': mode,
            'residual_min': rmin,
            'n_params': n_par,
            'n_basis': n_b,
            'bic': float(bic),
            'best_axis': best_axis,
            'best_theta': float(TH[idx]),
            'best_phi': float(PH[idx]),
            'grid': {'theta': TH, 'phi': PH, 'xyz': XYZ, 'residual': R},
        })
    results.sort(key=lambda d: d['residual_min'])
    return results


def scan_multi_mode(pg_mode_list, Imeas_by_ch, theta_inc, order,
                    n_theta=15, n_phi=30, weights_m=None,
                    perm_sym_per_mode=None,
                    n_restarts=4, seed=0, verbose=False, n_jobs=1):
    """
    Scan c-axis for a multi-mode combination (all modes sharing the same c-axis).
    """
    TH, PH, XYZ = make_sphere_grid(n_theta, n_phi)
    n_i, n_j = TH.shape
    n_pts = n_i * n_j
    axes_flat = XYZ.reshape(-1, 3)

    if n_jobs == 1 or n_pts < 8:
        residual = np.zeros(n_pts)
        for k, axis in enumerate(axes_flat):
            r, _ = evaluate_orientation_multi_mode(
                axis, pg_mode_list, Imeas_by_ch, theta_inc, order,
                weights_m=weights_m,
                perm_sym_per_mode=perm_sym_per_mode,
                n_restarts=n_restarts,
                seed=seed + k * 97)
            residual[k] = r
        return TH, PH, XYZ, residual.reshape(n_i, n_j)

    import multiprocessing as mp
    if n_jobs == -1 or n_jobs is None:
        n_jobs = mp.cpu_count()
    tasks = [(axes_flat[k], pg_mode_list, Imeas_by_ch, theta_inc, order,
              weights_m, perm_sym_per_mode, n_restarts, seed + k * 97)
             for k in range(n_pts)]
    with mp.Pool(n_jobs) as pool:
        res = pool.starmap(_scan_multi_worker, tasks,
                           chunksize=max(1, n_pts // (n_jobs * 8)))
    return TH, PH, XYZ, np.array(res).reshape(n_i, n_j)


def _scan_multi_worker(axis, pg_mode_list, Imeas_by_ch, theta_inc, order,
                       weights_m, perm_sym_per_mode, n_restarts, seed):
    r, _ = evaluate_orientation_multi_mode(
        axis, pg_mode_list, Imeas_by_ch, theta_inc, order,
        weights_m=weights_m, perm_sym_per_mode=perm_sym_per_mode,
        n_restarts=n_restarts, seed=seed)
    return r


# ----------------------------------------------------------------------
# Helper: build Imeas dict from either raw intensity or phase-lifted a
# ----------------------------------------------------------------------

def Imeas_from_intensity_samples(phi, I_dict, order_a):
    """
    Compute I_m^{ch} for m = 0..2N from raw intensity samples I(phi).
    """
    out = {}
    for ch, I in I_dict.items():
        full = intensity_fourier_coeffs(I, phi, 2 * order_a)  # index m = -2N..2N
        # keep m = 0..2N: index 2N..4N (since freqs go -2N..2N)
        out[ch] = full[2 * order_a:]
    return out


def Imeas_from_a(a_dict):
    """
    Compute I_m^{ch} for m = 0..2N from phase-lifted a coefficients per channel.
    """
    out = {}
    for ch, a in a_dict.items():
        n_a = len(a)
        order_a = (n_a - 1) // 2
        autocorr = intensity_coeffs_from_a(a)  # length 2*(2N)+1, index m = -2N..2N
        # keep m = 0..2N: centre is at index 2*order_a
        out[ch] = autocorr[2 * order_a:]
    return out
