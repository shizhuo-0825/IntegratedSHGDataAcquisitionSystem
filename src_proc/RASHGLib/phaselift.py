"""
Phase lift for RA-SHG intensity cleaning.

Model per channel:
    E(phi) = sum_{n=-N..N} a_n exp(i n phi)
    I(phi) = |E(phi)|^2
Recovers complex a_n from real I samples, up to a global U(1) phase.

Default max order N=4 covers ED (up to 3-fold) and EQ (up to 4-fold) contributions.
"""
import numpy as np


def phase_lift(phi, I_meas, order=4, max_iters=200, lam0=1e-3, tol=1e-14,
               n_restarts=8, seed=None, verbose=False):
    """
    Recover coherent complex Fourier coefficients of E(phi) from |E|^2 = I.

    Parameters
    ----------
    phi : (M,) array
        Azimuthal angles (rad).
    I_meas : (M,) array
        Measured intensity samples at phi.
    order : int
        Maximum Fourier order N of E. E has 2N+1 complex components,
        I has 2*(2N)+1 = 4N+1 non-zero Fourier components.
    max_iters : int
        LM iterations per restart.
    lam0 : float
        Initial LM damping.
    tol : float
        Loss tolerance for early stop.
    n_restarts : int
        Random restarts (phase lift is nonconvex).
    seed : int or None
    verbose : bool

    Returns
    -------
    a : (2N+1,) complex ndarray
        Fourier coefficients: E(phi) = sum_n a[n+N] exp(i n phi).
    residual : float
        Final MSE loss.
    I_rec : (M,) ndarray
        Reconstructed intensity.
    """
    phi = np.asarray(phi, dtype=float).flatten()
    I_meas = np.asarray(I_meas, dtype=float).flatten()
    n_comp = 2 * order + 1
    freqs = np.arange(-order, order + 1)
    X_phi = np.exp(1j * np.outer(freqs, phi))  # (n_comp, M)

    def pack(u): return np.hstack([u.real, u.imag])
    def unpack(z): return z[:n_comp] + 1j * z[n_comp:]

    rng = np.random.default_rng(seed)

    best_a = None
    best_loss = np.inf

    scale_meas = np.mean(I_meas) + 1e-12

    for restart in range(n_restarts):
        u = rng.standard_normal(n_comp) + 1j * rng.standard_normal(n_comp)
        u = u / np.linalg.norm(u)
        z = pack(u)

        lam = lam0
        prev_loss = np.inf

        for it in range(max_iters):
            u = unpack(z)
            E = u @ X_phi                     # (M,)
            AE2 = (E.real ** 2 + E.imag ** 2)
            # Optimal positive scale s so that s|E|^2 best matches I_meas
            num = np.sum(I_meas * AE2)
            den = np.sum(AE2 * AE2) + 1e-24
            s = num / den
            r = s * AE2 - I_meas              # (M,)
            loss = 0.5 * np.mean(r ** 2) / scale_meas ** 2

            # Jacobian of r w.r.t. (u^R, u^I) treating s as constant.
            # dE/du_j^R = X_phi[j, :], dE/du_j^I = i X_phi[j, :]
            # d|E|^2/du_j^R = 2 Re(conj(E) X[j,:])
            # d|E|^2/du_j^I = 2 Re(i conj(E) X[j,:]) = -2 Im(conj(E) X[j,:])
            conjE_X = np.conj(E)[None, :] * X_phi        # (n_comp, M)
            dR = (2.0 * s) * conjE_X.real                # (n_comp, M)
            dI = (-2.0 * s) * conjE_X.imag               # (n_comp, M)
            J = np.vstack([dR, dI]).T                    # (M, 2 n_comp)

            H = J.T @ J + lam * np.eye(2 * n_comp)
            g = J.T @ r
            try:
                delta = np.linalg.solve(H, g)
            except np.linalg.LinAlgError:
                lam = min(lam * 10, 1e10)
                continue

            z_new = z - delta
            u_new = unpack(z_new)
            E_new = u_new @ X_phi
            AE2_new = (E_new.real ** 2 + E_new.imag ** 2)
            num_n = np.sum(I_meas * AE2_new)
            den_n = np.sum(AE2_new * AE2_new) + 1e-24
            s_n = num_n / den_n
            r_new = s_n * AE2_new - I_meas
            loss_new = 0.5 * np.mean(r_new ** 2) / scale_meas ** 2

            if loss_new < loss:
                z = z_new
                lam = max(lam / 2.0, 1e-10)
                if abs(prev_loss - loss_new) < tol * max(1.0, loss_new):
                    break
                prev_loss = loss_new
            else:
                lam = min(lam * 10.0, 1e10)

            if loss_new < tol:
                break

        # Rescale to absorb s into u -> a = sqrt(s) u
        u_fin = unpack(z)
        E_fin = u_fin @ X_phi
        AE2_fin = np.abs(E_fin) ** 2
        num_f = np.sum(I_meas * AE2_fin)
        den_f = np.sum(AE2_fin * AE2_fin) + 1e-24
        s_f = max(num_f / den_f, 0.0)
        a_est = np.sqrt(s_f) * u_fin
        I_rec = np.abs(a_est @ X_phi) ** 2
        loss_final = 0.5 * np.mean((I_rec - I_meas) ** 2) / scale_meas ** 2

        if verbose:
            print(f"  restart {restart}: loss = {loss_final:.3e}")

        if loss_final < best_loss:
            best_loss = loss_final
            best_a = a_est

    I_rec = np.abs(best_a @ X_phi) ** 2
    return best_a, best_loss, I_rec


def phase_lift_channels(phi, I_dict, order=4, **kwargs):
    """
    Independent phase lift on each channel.  Each channel keeps its own
    arbitrary U(1) phase (this is fundamental to intensity-only measurements
    and must be marginalised at the model-fit stage).

    Parameters
    ----------
    phi : (M,) array
    I_dict : dict {'PP':..., 'PS':..., 'SP':..., 'SS':...}
    order : int

    Returns
    -------
    a_dict : {channel: (2N+1,) complex}
    residual_dict : {channel: float}
    I_rec_dict : {channel: (M,) float}
    """
    a_dict, res_dict, rec_dict = {}, {}, {}
    for ch, I in I_dict.items():
        a, r, I_rec = phase_lift(phi, I, order=order, **kwargs)
        a_dict[ch] = a
        res_dict[ch] = r
        rec_dict[ch] = I_rec
    return a_dict, res_dict, rec_dict


def E_from_coeffs(a, phi):
    """Evaluate E(phi) = sum_n a_n exp(i n phi). a has length 2N+1."""
    n_comp = len(a)
    order = (n_comp - 1) // 2
    freqs = np.arange(-order, order + 1)
    return a @ np.exp(1j * np.outer(freqs, phi))


def fourier_coeffs_of_E(E_samples, phi_samples, order):
    """Extract a_n from uniformly-sampled E(phi) via DFT."""
    freqs = np.arange(-order, order + 1)
    M = len(phi_samples)
    # a_n = (1/M) sum_k E(phi_k) exp(-i n phi_k)
    return (np.exp(-1j * np.outer(freqs, phi_samples)) @ E_samples) / M
