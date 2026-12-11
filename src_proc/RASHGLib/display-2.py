"""
Pretty-print the structure of the chi tensor for a given point group + mode.

Shows:
    - Which components are zero (chi_ijk = 0).
    - Which components share a coefficient (chi_ijk = chi_ilm, with sign).
    - A 3x3 (of 3x3 for rank 3, or 3x3x3 for rank 4) matrix layout.
    - The list of independent parameters and their definitions.
"""
import numpy as np
from .framework import symmetrized_basis, TENSOR_INFO, INTRINSIC_PERM_SYMS


AXIS_NAMES = ('x', 'y', 'z')


def format_index(idx_tup):
    """Convert index tuple like (0, 2, 1) -> 'xzy'."""
    return ''.join(AXIS_NAMES[i] for i in idx_tup)


def chi_structure(basis, atol=1e-8, round_dp=6):
    """
    Analyse the invariant-subspace basis to find:
        - zero indices (components identically zero in every basis element)
        - equivalence classes (index tuples with parallel coefficient vectors)
    """
    if not basis:
        return {'rank': None, 'zero_indices': set(), 'classes': [], 'n_indep': 0}
    rank = basis[0].ndim
    shape = (3,) * rank
    n_dim = 3 ** rank

    # Coefficient matrix: rows = flat tensor indices, cols = basis elements
    B = np.stack([np.asarray(b).flatten() for b in basis], axis=1)  # (n_dim, n_b)

    zero_indices = set()
    # Group indices by "canonical" coefficient direction: normalise sign and length.
    class_map = {}   # key: rounded canonical vector tuple -> list of (idx_tup, sign_relative)
    class_reps = []  # (rep_vector, first_idx_seen) in order

    for i in range(n_dim):
        v = B[i]
        norm = np.linalg.norm(v)
        if norm < atol:
            zero_indices.add(tuple(np.unravel_index(i, shape)))
            continue
        # Canonicalise sign so the first significant entry is positive.
        u = v / norm
        sign_ref = 1.0
        for a in u:
            if abs(a) > atol:
                sign_ref = 1.0 if a > 0 else -1.0
                break
        u_canon = tuple(np.round(sign_ref * u, round_dp).tolist())
        idx_tup = tuple(np.unravel_index(i, shape))
        sign_this = int(sign_ref)   # this index has coefficient sign relative to canonical
        # sign relative to canonical: v = norm * (sign_ref * u_canon) means
        # v_i = norm * sign_ref * (u_canon)_i.  So sign of THIS index relative
        # to the canonical class is sign_ref (since u_canon is +).
        if u_canon not in class_map:
            class_map[u_canon] = []
            class_reps.append((u_canon, idx_tup))
        class_map[u_canon].append((idx_tup, sign_this))

    # Sort classes by "smallest index" so numbering is stable / readable
    def _sort_key(cls):
        rep, _ = cls
        idxs = class_map[rep]
        return min(idxs, key=lambda t: t[0])[0]
    class_reps.sort(key=_sort_key)

    classes = []
    for i, (rep, first_idx) in enumerate(class_reps):
        classes.append({
            'name': f'a{i+1}',
            'rep': rep,
            'members': class_map[rep],   # list of (idx_tup, sign)
        })

    return {'rank': rank,
            'zero_indices': zero_indices,
            'classes': classes,
            'n_indep': len(classes)}


def _label_for(idx, structure):
    """Return the display label for an index tuple in the given structure dict.
    Returns ('0', 0) for zero indices, or ('a_n', sign) otherwise."""
    if idx in structure['zero_indices']:
        return ('0', 0)
    for cls in structure['classes']:
        for (m_idx, sign) in cls['members']:
            if m_idx == idx:
                return (cls['name'], sign)
    return ('?', 0)


def format_matrix_rank3(structure, col_width=8):
    """
    Format a rank-3 chi as 3 blocks, each a 3x3 matrix with rows j and cols k.
    Rows show axis names j = x, y, z; cols show k = x, y, z.
    Each entry is either the parameter name (like 'a1' or '-a1') or 0.
    """
    if structure['rank'] != 3:
        raise ValueError("format_matrix_rank3 requires a rank-3 tensor.")
    out_lines = []
    for i in range(3):
        header = f"  chi_{AXIS_NAMES[i]}jk = "
        out_lines.append(header + "[               k = x        k = y        k = z    ]")
        for j in range(3):
            row_entries = []
            for k in range(3):
                idx = (i, j, k)
                label, sign = _label_for(idx, structure)
                if label == '0':
                    row_entries.append(f"{'0':>{col_width}}")
                else:
                    disp = ('-' + label) if sign < 0 else (' ' + label)
                    row_entries.append(f"{disp:>{col_width}}")
            j_label = f"j = {AXIS_NAMES[j]}"
            out_lines.append(f"           {j_label:<8}[" + ", ".join(row_entries) + " ]")
        out_lines.append("")
    return "\n".join(out_lines)


def format_relations(structure):
    """List independent parameters and the components equal to each."""
    lines = []
    for cls in structure['classes']:
        parts_pos = [f"chi_{format_index(idx)}"
                     for idx, s in cls['members'] if s > 0]
        parts_neg = [f"-chi_{format_index(idx)}"
                     for idx, s in cls['members'] if s < 0]
        pieces = parts_pos + parts_neg
        lines.append(f"    {cls['name']} = " + " = ".join(pieces))
    return "\n".join(lines)


def format_zeros(structure, per_row=8):
    """Compact listing of zero components."""
    zeros = sorted(structure['zero_indices'])
    if not zeros:
        return "    (none)"
    strs = ['chi_' + format_index(idx) + ' = 0' for idx in zeros]
    lines = []
    for i in range(0, len(strs), per_row):
        lines.append('    ' + ', '.join(strs[i:i + per_row]))
    return '\n'.join(lines)


def print_chi_structure(pg_name, mode, perm_sym=None, surface_normal=None,
                        show_matrix=True, show_relations=True, show_zeros=False):
    """
    Pretty-print the chi tensor structure for the given point group + mode.

    Parameters
    ----------
    pg_name : str
    mode : str  ('ED', 'MD', 'EQ', 'sED', 'sMD', 'sEQ')
    perm_sym : list of 2-tuples or None or False
        Intrinsic tensor-axis permutation symmetries.  None uses defaults from
        INTRINSIC_PERM_SYMS (physically motivated: ED and EQ symmetric in the
        electric-field axes).  False disables the symmetrisation.
    surface_normal : (3,) tuple, required for surface modes
        Outward surface normal in the CRYSTAL frame.  E.g., pass (0, 0, 1) for
        a c-plane cut of tetragonal/hexagonal.
    """
    basis = symmetrized_basis(pg_name, mode, perm_sym=perm_sym,
                              surface_normal=surface_normal)
    rank = TENSOR_INFO[mode]['rank']

    header = f"chi^({mode}) for point group {pg_name}"
    if mode.startswith('s'):
        header += f", surface cut normal = {surface_normal} (crystal frame)"
    if perm_sym is None:
        default = INTRINSIC_PERM_SYMS.get(mode, [])
        if default:
            header += f"; intrinsic sym: axes {default}"
    elif perm_sym is False or perm_sym == []:
        header += "; intrinsic sym: OFF"
    else:
        header += f"; intrinsic sym: axes {list(perm_sym)}"

    print(header)
    print(f"  Rank {rank} tensor, {len(basis)} independent parameter"
          + ("s" if len(basis) != 1 else "")
          + (" (SYMMETRY FORBIDDEN)" if len(basis) == 0 else ""))
    print()

    if len(basis) == 0:
        print("  All components vanish.")
        return

    structure = chi_structure(basis)

    if show_matrix and rank == 3:
        print(format_matrix_rank3(structure))
    elif show_matrix and rank == 4:
        # rank-4: represent as a 3x3 "matrix of 3x3 blocks" indexed by (i, j)
        # each block is a 3x3 matrix indexed by (k, l).
        print("  Rank-4 tensor: outer (i, j) selects a 3x3 (k, l) block.")
        print()
        for i in range(3):
            for j in range(3):
                print(f"  chi_{AXIS_NAMES[i]}{AXIS_NAMES[j]}kl = ")
                for k in range(3):
                    row = []
                    for l in range(3):
                        idx = (i, j, k, l)
                        label, sign = _label_for(idx, structure)
                        if label == '0':
                            row.append(f"{'0':>7}")
                        else:
                            disp = ('-' + label) if sign < 0 else (' ' + label)
                            row.append(f"{disp:>7}")
                    print("        [" + ", ".join(row) + " ]")
                print()

    if show_relations:
        print("  Independent parameter definitions:")
        print(format_relations(structure))
        print()

    if show_zeros:
        print("  Zero components:")
        print(format_zeros(structure))
        print()
