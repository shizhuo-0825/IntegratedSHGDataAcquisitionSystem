"""
SHG modelling framework:
    - polarisation vectors for PP/PS/SP/SS at oblique incidence
    - rank-3 (ED, MD, sED, sMD) and rank-4 (EQ, sEQ) tensor rotation
    - point group generators for the 32 crystallographic groups
    - projection onto invariant subspace: chi -> basis of allowed tensors
    - forward model E(2 omega, phi) given chi_lab
"""
from functools import lru_cache
import numpy as np


# ----------------------------------------------------------------------
# Geometry
# ----------------------------------------------------------------------

def channel_polarisations(channel, theta_inc):
    """
    Return (e_out, e_in) real unit 3-vectors for reflection RA-SHG geometry.

    Convention
    ----------
        z = surface normal (out of sample)
        plane of incidence = xz plane
        light comes down from +z hemisphere
        s = y_hat (both in and out)
        p_in propagation direction (sin theta, 0, -cos theta)
        s x p = k_hat convention:
            p_in  = ( cos theta, 0,  sin theta)
            p_out = (-cos theta, 0,  sin theta)
        (Only the two components in the surface matter for chi_ij k_z=0 tensors,
        but we keep the full 3-vector for generality.)

    Parameters
    ----------
    channel : str
        Two letters, first = incoming, second = outgoing.  E.g. 'PS'.
        Case-insensitive.
    theta_inc : float
        Angle of incidence from surface normal (rad).

    Returns
    -------
    e_out, e_in : (3,) ndarray
    """
    c, s = np.cos(theta_inc), np.sin(theta_inc)
    s_hat = np.array([0.0, 1.0, 0.0])
    p_in = np.array([c, 0.0, s])
    p_out = np.array([-c, 0.0, s])
    in_c, out_c = channel[0].upper(), channel[1].upper()
    e_in = s_hat if in_c == 'S' else p_in
    e_out = s_hat if out_c == 'S' else p_out
    return e_out, e_in


def k_vectors(theta_inc):
    """Return (k_in_hat, k_out_hat) for oblique reflection geometry."""
    c, s = np.cos(theta_inc), np.sin(theta_inc)
    k_in = np.array([s, 0.0, -c])   # propagates into the sample
    k_out = np.array([s, 0.0, c])
    return k_in, k_out


# ----------------------------------------------------------------------
# Rotation matrices
# ----------------------------------------------------------------------

def rot_axis_angle(axis, angle):
    """Rodrigues rotation matrix for a unit axis and angle."""
    axis = np.asarray(axis, dtype=float)
    axis = axis / np.linalg.norm(axis)
    c = np.cos(angle)
    s = np.sin(angle)
    x, y, z = axis
    K = np.array([[0.0, -z, y],
                  [z, 0.0, -x],
                  [-y, x, 0.0]])
    return c * np.eye(3) + s * K + (1 - c) * np.outer(axis, axis)


def mirror_matrix(normal):
    """Reflection across plane with given normal (3x3)."""
    n = np.asarray(normal, dtype=float)
    n = n / np.linalg.norm(n)
    return np.eye(3) - 2.0 * np.outer(n, n)


INVERSION = -np.eye(3)


def rotation_z_to(direction):
    """
    Rotation matrix that maps z_hat to the given unit direction.
    Undefined rotation about the direction is fixed by choosing the axis
    in the (z x d) direction (or x_hat if d = +/- z).
    """
    d = np.asarray(direction, dtype=float)
    d = d / (np.linalg.norm(d) + 1e-30)
    z = np.array([0.0, 0.0, 1.0])
    v = np.cross(z, d)
    s = np.linalg.norm(v)
    c = np.dot(z, d)
    if s < 1e-12:
        # aligned or anti-aligned
        if c > 0:
            return np.eye(3)
        else:
            return rot_axis_angle([1.0, 0.0, 0.0], np.pi)
    return rot_axis_angle(v / s, np.arctan2(s, c))


# ----------------------------------------------------------------------
# Tensor rotation
# ----------------------------------------------------------------------

def rotate_tensor(chi, R):
    """
    Rotate rank-r Cartesian tensor: chi'_{i0...} = R_{i0 j0} R_{i1 j1} ... chi_{j0...}.
    Works for any rank.
    """
    out = chi
    for axis in range(chi.ndim):
        out = np.tensordot(R, out, axes=[[1], [axis]])
        out = np.moveaxis(out, 0, axis)
    return out


# ----------------------------------------------------------------------
# Point-group generators (all 32 crystallographic groups)
# Convention: unique axis / c-axis along z, a-axis along x.
# For cubic groups the [001], [010], [100] directions are the cube edges.
# Trigonal / hexagonal use hexagonal convention with mirrors normal to x.
# ----------------------------------------------------------------------

def _z(angle): return rot_axis_angle([0, 0, 1], angle)
def _x(angle): return rot_axis_angle([1, 0, 0], angle)
def _y(angle): return rot_axis_angle([0, 1, 0], angle)
def _n(axis, angle): return rot_axis_angle(axis, angle)
def _mz(): return mirror_matrix([0, 0, 1])
def _mx(): return mirror_matrix([1, 0, 0])
def _my(): return mirror_matrix([0, 1, 0])


PG_GENERATORS = {
    # Triclinic
    '1':   [],
    '-1':  [INVERSION],

    # Monoclinic (unique axis b, so 2 || y; if you prefer c, swap)
    '2':   [_y(np.pi)],
    'm':   [_my()],
    '2/m': [_y(np.pi), INVERSION],

    # Orthorhombic
    '222': [_x(np.pi), _y(np.pi)],
    'mm2': [_mx(), _my()],
    'mmm': [_x(np.pi), _y(np.pi), INVERSION],

    # Tetragonal
    '4':     [_z(np.pi/2)],
    '-4':    [_z(np.pi/2) @ _mz()],
    '4/m':   [_z(np.pi/2), _mz()],
    '422':   [_z(np.pi/2), _x(np.pi)],
    '4mm':   [_z(np.pi/2), _mx()],
    '-42m':  [_z(np.pi/2) @ _mz(), _x(np.pi)],
    '4/mmm': [_z(np.pi/2), _x(np.pi), _mz()],

    # Trigonal
    '3':    [_z(2*np.pi/3)],
    '-3':   [_z(2*np.pi/3), INVERSION],
    '32':   [_z(2*np.pi/3), _x(np.pi)],
    '3m':   [_z(2*np.pi/3), _mx()],
    '-3m':  [_z(2*np.pi/3), _x(np.pi), INVERSION],

    # Hexagonal
    '6':     [_z(np.pi/3)],
    '-6':    [_z(np.pi/3) @ _mz()],
    '6/m':   [_z(np.pi/3), _mz()],
    '622':   [_z(np.pi/3), _x(np.pi)],
    '6mm':   [_z(np.pi/3), _mx()],
    '-6m2':  [_z(np.pi/3) @ _mz(), _mx()],
    '6/mmm': [_z(np.pi/3), _x(np.pi), _mz()],

    # Cubic
    '23':   [_z(np.pi), _n([1, 1, 1], 2*np.pi/3)],
    'm-3':  [_z(np.pi), _n([1, 1, 1], 2*np.pi/3), INVERSION],
    '432':  [_z(np.pi/2), _n([1, 1, 1], 2*np.pi/3)],
    '-43m': [_z(np.pi/2) @ _mz(), _n([1, 1, 1], 2*np.pi/3)],
    'm-3m': [_z(np.pi/2), _n([1, 1, 1], 2*np.pi/3), INVERSION],
}


@lru_cache(maxsize=64)
def _enumerate_group_cached(pg_name, max_size=200, tol=1e-8):
    """Cached implementation (returned tuple is immutable-safe)."""
    gens = PG_GENERATORS[pg_name]
    elems = [np.eye(3)]
    changed = True
    while changed and len(elems) < max_size:
        changed = False
        for g in gens + [np.linalg.inv(x) for x in gens]:
            for e in list(elems):
                new = g @ e
                if not any(np.allclose(new, x, atol=tol) for x in elems):
                    elems.append(new)
                    changed = True
    return tuple(elems)


def enumerate_group(pg_name, max_size=200, tol=1e-8):
    """Close under the generators to enumerate all group elements."""
    return list(_enumerate_group_cached(pg_name, max_size, tol))


# ----------------------------------------------------------------------
# Tensor metadata
# ----------------------------------------------------------------------

# rank of the response tensor and its parity type
TENSOR_INFO = {
    # bulk
    'ED':  {'rank': 3, 'axial': False},   # polar rank-3, forbidden in centrosymm.
    'MD':  {'rank': 3, 'axial': True},    # pseudo (axial) rank-3, allowed in centrosymm.
    'EQ':  {'rank': 4, 'axial': False},   # polar rank-4, allowed in centrosymm.
    # surface (same intrinsic transformation - point group is that of the surface)
    'sED': {'rank': 3, 'axial': False},
    'sMD': {'rank': 3, 'axial': True},
    'sEQ': {'rank': 4, 'axial': False},
}


# Intrinsic permutation symmetries of chi from the physics of the source term.
# ED:  P_i^(2omega) = chi_ijk E_j E_k    -> chi symmetric in (j, k) = axes (1, 2)
# MD:  m_i involves  E_j (curl E)_k       -> no obvious intrinsic permutation symmetry
# EQ:  P_i involves  chi_ijkl E_k grad_l  -> chi symmetric in (k, l) here we take axes (2, 3)
#      (convention depends; user can override via `perm_sym` argument.)
INTRINSIC_PERM_SYMS = {
    'ED':  [(1, 2)],
    'MD':  [],
    'EQ':  [(2, 3)],
    'sED': [(1, 2)],
    'sMD': [],
    'sEQ': [(2, 3)],
}


def _tensor_transform_matrix(R, rank, axial):
    """
    Matrix acting on the flattened rank-r tensor: (chi_flat)' = T (chi_flat).
    Includes det(R) factor for axial (pseudo) tensors.
    """
    T = R
    for _ in range(rank - 1):
        T = np.kron(T, R)
    if axial:
        T = T * np.linalg.det(R)
    return T


@lru_cache(maxsize=32)
def _permutation_symmetrizer_cached(rank, perm):
    """(3**rank, 3**rank) matrix that averages a flattened tensor with its
    version having tensor axes `perm[0]` and `perm[1]` swapped.  Cached because
    it depends only on rank and perm."""
    n = 3 ** rank
    shape = (3,) * rank
    P = np.zeros((n, n))
    for idx_flat in range(n):
        idx_tup = list(np.unravel_index(idx_flat, shape))
        idx_swap = list(idx_tup)
        a, b = perm
        idx_swap[a], idx_swap[b] = idx_swap[b], idx_swap[a]
        idx_swap_flat = int(np.ravel_multi_index(tuple(idx_swap), shape))
        P[idx_flat, idx_flat] += 0.5
        P[idx_flat, idx_swap_flat] += 0.5
    return P


def surface_point_group_elements(bulk_pg, surface_normal_crystal, tol=1e-8):
    """
    Return the subset of bulk point group elements that leave the outward
    surface normal invariant (as a vector, not just a line).

    Physically: for a one-sided cut with outward normal n_hat_crystal in the
    crystal frame, only symmetry operations g with g n_hat = n_hat survive.
    This automatically breaks inversion, sigma_h (mirror across surface plane),
    and rotations that flip the normal.

    Example: bulk m-3m with a (001) cut -> surface group is 4mm (proper subset
    with no inversion, so surface ED is allowed).
    """
    n = np.asarray(surface_normal_crystal, dtype=float)
    n = n / (np.linalg.norm(n) + 1e-30)
    elems = enumerate_group(bulk_pg)
    return [R for R in elems if np.linalg.norm(R @ n - n) < tol]


@lru_cache(maxsize=512)
def _symmetrized_basis_cached(pg_name, mode, perm_sym_key, surface_normal_key,
                              tol=1e-6):
    info = TENSOR_INFO[mode]
    rank = info['rank']
    axial = info['axial']
    is_surface = mode.startswith('s')

    if is_surface:
        if surface_normal_key is None:
            raise ValueError(f"Surface mode {mode!r} requires surface_normal in "
                             "the CRYSTAL frame; use e.g. surface_normal=(0,0,1) "
                             "for a c-cut of tetragonal/hexagonal.")
        normal = np.array(surface_normal_key, dtype=float)
        elems = surface_point_group_elements(pg_name, normal)
    else:
        elems = enumerate_group(pg_name)

    if len(elems) == 0:
        return tuple()

    n_dim = 3 ** rank

    # Group-invariance projector: P_group = (1/|G|) sum_g T_g
    P_group = np.zeros((n_dim, n_dim))
    for R in elems:
        P_group += _tensor_transform_matrix(R, rank, axial)
    P_group /= len(elems)
    P_group = 0.5 * (P_group + P_group.T)

    # Intrinsic permutation symmetry: v = P_perm v for each permutation
    perm_sym = list(perm_sym_key) if perm_sym_key else []

    # Intersection of invariant subspaces: v is invariant under ALL projectors
    # (group + all permutations) iff v is a fixed point of their average.
    #   Sum_i P_i v = n_projs v  =>  each P_i v = v (since ||P_i v|| <= ||v||)
    P_avg = P_group.copy()
    for perm in perm_sym:
        P_avg = P_avg + _permutation_symmetrizer_cached(rank, tuple(perm))
    P_avg /= (1 + len(perm_sym))
    P_avg = 0.5 * (P_avg + P_avg.T)

    w, V = np.linalg.eigh(P_avg)
    keep = np.abs(w - 1.0) < tol
    if not np.any(keep):
        return tuple()
    B = V[:, keep]
    Q, _ = np.linalg.qr(B)
    shape = (3,) * rank
    return tuple(np.ascontiguousarray(Q[:, i].reshape(shape))
                 for i in range(Q.shape[1]))


def symmetrized_basis(pg_name, mode, perm_sym=None, surface_normal=None,
                      tol=1e-6):
    """
    Basis for the invariant subspace of the given tensor mode under the point group.

    Parameters
    ----------
    pg_name : str
        Bulk point group name.
    mode : str
        Tensor mode: 'ED', 'MD', 'EQ' (bulk) or 'sED', 'sMD', 'sEQ' (surface).
    perm_sym : list of 2-tuples, or None, or False/[]
        Intrinsic permutation symmetries (tensor-axis pairs to symmetrize over).
        None -> use INTRINSIC_PERM_SYMS[mode] (physical default per mode).
        False or [] -> disable permutation symmetrization (raw group projection).
    surface_normal : (3,) array-like, required for surface modes
        Outward surface normal EXPRESSED IN THE CRYSTAL FRAME.  For a
        (h k l) cut, pass (h, k, l) (need not be unit length).
    tol : float

    Returns
    -------
    List of ndarrays of shape (3,)*rank, real-valued, Frobenius-orthonormal.
    """
    if perm_sym is None:
        perm_sym = INTRINSIC_PERM_SYMS.get(mode, [])
    elif perm_sym is False:
        perm_sym = []
    perm_sym_key = tuple(tuple(int(a) for a in p) for p in perm_sym) if perm_sym else None

    if surface_normal is not None:
        n = np.asarray(surface_normal, dtype=float)
        n = n / (np.linalg.norm(n) + 1e-30)
        surface_normal_key = tuple(np.round(n, 8).tolist())
    else:
        surface_normal_key = None

    return list(_symmetrized_basis_cached(pg_name, mode, perm_sym_key,
                                          surface_normal_key, tol))


# ----------------------------------------------------------------------
# Material-level queries
# ----------------------------------------------------------------------

def is_centrosymmetric(pg_name):
    """True if the point group contains the inversion operation."""
    return any(np.allclose(g, -np.eye(3)) for g in enumerate_group(pg_name))


def allowed_modes(pg_name, surface_normal=None, perm_sym_per_mode=None,
                  modes=None):
    """
    For each mode, return the dimension of the invariant subspace.  A mode
    with dim = 0 is symmetry-forbidden.

    Parameters
    ----------
    pg_name : str - bulk point group
    surface_normal : (3,) or None
        If provided, surface modes ('sED', 'sMD', 'sEQ') are analysed using
        the surface point group for this cut normal (in crystal frame).
        If not provided, surface modes are skipped.
    perm_sym_per_mode : dict {mode: perm_sym} or None
        Override intrinsic permutation defaults per mode.
    modes : list of modes or None (default: all modes in TENSOR_INFO)

    Returns
    -------
    dict {mode: n_independent_components}
    """
    if modes is None:
        modes = list(TENSOR_INFO.keys())
    perm_sym_per_mode = perm_sym_per_mode or {}
    out = {}
    for mode in modes:
        ps = perm_sym_per_mode.get(mode, None)
        try:
            basis = symmetrized_basis(pg_name, mode, perm_sym=ps,
                                      surface_normal=surface_normal
                                      if mode.startswith('s') else None)
            out[mode] = len(basis)
        except ValueError:
            out[mode] = None    # surface mode without surface_normal
    return out


# ----------------------------------------------------------------------
# Cut-based orientation
# ----------------------------------------------------------------------

def rotation_crystal_to_lab(c_axis, in_plane_angle=0.0):
    """
    Return the rotation R (crystal frame -> lab frame) such that the crystal
    direction `c_axis` becomes the lab +z (surface normal for a flat sample).

    An in-plane rotation about lab z can be pre-applied.

    Convention
    ----------
    Throughout the library, `c_axis` denotes the crystallographic direction
    that lies along the lab +z axis (i.e. the surface normal for a flat sample).

        * For bulk measurements, c_axis parametrises the crystal ORIENTATION.
          For a c-cut tetragonal sample, c_axis = (0, 0, 1) means the crystal
          c-axis is vertical.
        * For surface measurements, c_axis IS the surface normal in the crystal
          frame, i.e. the cut (h, k, l).

    In both cases, chi_lab = rotate_tensor(chi_crystal, R) with R from this
    function.
    """
    n_crystal = np.asarray(c_axis, dtype=float)
    n_crystal = n_crystal / (np.linalg.norm(n_crystal) + 1e-30)
    # rotation_z_to(v) sends z to v; we want v -> z, so use the transpose.
    R = rotation_z_to(n_crystal).T
    if in_plane_angle != 0.0:
        R = rot_axis_angle([0, 0, 1], in_plane_angle) @ R
    return R


def rotation_from_cut(cut_hkl, in_plane_angle=0.0):
    """
    Alias for `rotation_crystal_to_lab`, kept for backward compatibility.
    Returns R such that the crystal direction (h, k, l) maps to lab +z.
    """
    return rotation_crystal_to_lab(cut_hkl, in_plane_angle)


def predict_intensity_for_cut(bulk_pg, mode, cut_hkl, tensor_coeffs,
                              phi_array, channels, theta_inc,
                              perm_sym=None, in_plane_angle=0.0):
    """
    Predict I(phi) per channel for a bulk crystal cut along direction (h k l),
    given tensor coefficients in the CRYSTAL-frame invariant subspace.

    For surface modes the surface point group of this cut is used.
    """
    surface_normal = np.asarray(cut_hkl, dtype=float) if mode.startswith('s') else None
    basis = symmetrized_basis(bulk_pg, mode, perm_sym=perm_sym,
                              surface_normal=surface_normal)
    if len(tensor_coeffs) != len(basis):
        raise ValueError(
            f"tensor_coeffs has length {len(tensor_coeffs)} but the invariant "
            f"subspace of {bulk_pg!r} + {mode!r} on cut {cut_hkl} has "
            f"dim {len(basis)}.")
    if len(basis) == 0:
        raise ValueError(f"Mode {mode!r} is symmetry-forbidden for point group "
                         f"{bulk_pg!r}"
                         + (f" with cut {cut_hkl}" if surface_normal is not None else ""))
    chi_crystal = sum(tensor_coeffs[i] * basis[i] for i in range(len(basis)))
    R_to_lab = rotation_from_cut(cut_hkl, in_plane_angle)
    chi_lab = rotate_tensor(chi_crystal, R_to_lab)

    I_out = {}
    for ch in channels:
        E = E_channel_vs_phi(chi_lab, phi_array, ch, theta_inc)
        I_out[ch] = np.abs(E) ** 2
    return I_out


# ----------------------------------------------------------------------
# Forward model
# ----------------------------------------------------------------------

def E_channel_vs_phi(chi_lab_at_zero, phi_array, channel, theta_inc,
                     rotate='pol'):
    """
    Compute E(2 omega, phi) for a sample rotated by phi about z (vectorised).

    Sample rotation by phi rotates the crystal (equivalently rotates
    polarisation and k-vectors by -phi in a frame where the crystal is fixed).

    Parameters
    ----------
    chi_lab_at_zero : ndarray of rank 3 or 4
        Tensor in lab frame with sample at phi=0.
    phi_array : (M,) array
    channel : str  ('PP', 'PS', 'SP', 'SS')
    theta_inc : float

    Returns
    -------
    E : (M,) complex ndarray
    """
    e_out, e_in = channel_polarisations(channel, theta_inc)
    rank = chi_lab_at_zero.ndim
    k_in, _ = k_vectors(theta_inc)
    phi_array = np.asarray(phi_array, dtype=float)

    # Rz(-phi) applied to a fixed 3-vector v = [vx, vy, vz]:
    #   Rz(-phi) v = [ cos(phi) vx + sin(phi) vy,
    #                 -sin(phi) vx + cos(phi) vy,
    #                  vz ]
    cphi = np.cos(phi_array)
    sphi = np.sin(phi_array)

    def _rotm(v):
        # v is a fixed 3-vector; return (M, 3) of Rz(-phi) v
        vx, vy, vz = v
        out = np.empty((len(phi_array), 3))
        out[:, 0] = cphi * vx + sphi * vy
        out[:, 1] = -sphi * vx + cphi * vy
        out[:, 2] = vz
        return out

    eo_arr = _rotm(e_out)          # (M, 3)
    ei_arr = _rotm(e_in)           # (M, 3)

    if rank == 3:
        # E = sum_{ijk} eo[m,i] chi[i,j,k] ei[m,j] ei[m,k]
        E = np.einsum('mi,ijk,mj,mk->m', eo_arr, chi_lab_at_zero, ei_arr, ei_arr,
                      optimize=True)
    elif rank == 4:
        kv_arr = _rotm(k_in)       # (M, 3)
        E = np.einsum('mi,ijkl,mj,mk,ml->m', eo_arr, chi_lab_at_zero,
                      ei_arr, ei_arr, kv_arr, optimize=True)
    else:
        raise ValueError(f"unsupported tensor rank {rank}")
    return E


def forward_a_coeffs(chi_lab_at_zero, order, channel, theta_inc, n_phi=None):
    """
    Compute Fourier coefficients a_n (n = -N..N) of E(phi) for the given
    lab-frame tensor and channel.  Uses uniform DFT sampling.
    """
    n_comp = 2 * order + 1
    if n_phi is None:
        # oversample generously to avoid aliasing from higher harmonics
        n_phi = 8 * n_comp + 1
    phi_s = np.linspace(0.0, 2 * np.pi, n_phi, endpoint=False)
    E = E_channel_vs_phi(chi_lab_at_zero, phi_s, channel, theta_inc)
    freqs = np.arange(-order, order + 1)
    # a_n = (1/n_phi) sum_k E(phi_k) exp(-i n phi_k)
    return (np.exp(-1j * np.outer(freqs, phi_s)) @ E) / n_phi
