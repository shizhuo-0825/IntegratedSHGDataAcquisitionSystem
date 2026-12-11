"""
Point group hierarchy: automatic super/subgroup lookup.

Motivation
----------
When a user provides a nominal point group hypothesis, the true crystal symmetry
might be either LOWER (subgroup) - due to strain, pinning, or lower-symmetry
domains - or HIGHER (supergroup) - if the user has under-estimated the ideal
symmetry.  Automating a search over the group's neighbourhood in the crystallo-
graphic point group poset makes the hypothesis test robust.

We work strictly in the c-axis || z convention.  A group G1 is called a
"direct subgroup" of G2 (in this basis) if every element of G1 is an element of
G2.  This does not include re-orientations of G1 (which would require a similarity
transform).  For a full geometric search over re-orientations, use
`related_groups_geometric` instead.
"""
from functools import lru_cache
import numpy as np

from .framework import enumerate_group, PG_GENERATORS


ALL_PGS = list(PG_GENERATORS.keys())


def _element_sets_equal(G1, G2, tol=1e-8):
    if len(G1) != len(G2):
        return False
    for g in G1:
        if not any(np.allclose(g, h, atol=tol) for h in G2):
            return False
    return True


def _is_direct_subgroup(G1, G2, tol=1e-8):
    """True if every element of G1 is present in G2 (same basis, c-axis || z)."""
    for g in G1:
        if not any(np.allclose(g, h, atol=tol) for h in G2):
            return False
    return True


@lru_cache(maxsize=64)
def direct_subgroups(pg_name):
    """
    Return the list of point groups that are direct subgroups of pg_name in the
    c-axis || z basis (i.e. their generator sets are subsets of pg_name's
    element set, without re-orientation).
    """
    G = enumerate_group(pg_name)
    out = []
    for other in ALL_PGS:
        if other == pg_name:
            continue
        G_other = enumerate_group(other)
        if len(G_other) < len(G) and _is_direct_subgroup(G_other, G):
            out.append(other)
    return out


@lru_cache(maxsize=64)
def direct_supergroups(pg_name):
    """
    Return the list of point groups that are direct supergroups of pg_name in
    the c-axis || z basis.
    """
    G = enumerate_group(pg_name)
    out = []
    for other in ALL_PGS:
        if other == pg_name:
            continue
        G_other = enumerate_group(other)
        if len(G_other) > len(G) and _is_direct_subgroup(G, G_other):
            out.append(other)
    return out


@lru_cache(maxsize=64)
def maximal_subgroups(pg_name):
    """
    Direct subgroups that are not subgroups of any other direct subgroup.
    (I.e. the maximal elements of the sub-lattice.)
    """
    subs = direct_subgroups(pg_name)
    maximal = []
    for s in subs:
        G_s = enumerate_group(s)
        # keep s if no other direct subgroup t satisfies s <= t < pg
        dominated = False
        for t in subs:
            if t == s:
                continue
            if len(enumerate_group(t)) > len(G_s):
                if _is_direct_subgroup(G_s, enumerate_group(t)):
                    dominated = True
                    break
        if not dominated:
            maximal.append(s)
    return maximal


@lru_cache(maxsize=64)
def minimal_supergroups(pg_name):
    """Minimal direct supergroups."""
    sups = direct_supergroups(pg_name)
    minimal = []
    for s in sups:
        G_s = enumerate_group(s)
        dominated = False
        for t in sups:
            if t == s:
                continue
            if len(enumerate_group(t)) < len(G_s):
                if _is_direct_subgroup(enumerate_group(t), G_s):
                    dominated = True
                    break
        if not dominated:
            minimal.append(s)
    return minimal


def expand_hypotheses(pg_name, mode,
                      include_subgroups=True,
                      include_supergroups=True,
                      only_maximal=False):
    """
    Expand a single (pg, mode) hypothesis into a list of related hypotheses,
    including sub- and/or super-groups of `pg_name` (all with the same `mode`).

    Parameters
    ----------
    pg_name : str
    mode : str  ('ED', 'MD', 'EQ', 'sED', 'sMD', 'sEQ')
    include_subgroups : bool
    include_supergroups : bool
    only_maximal : bool
        If True, restrict to MAXIMAL subgroups and MINIMAL supergroups
        (nearest neighbours in the point-group lattice), avoiding an
        explosion in the number of hypotheses.  Default False -> return all
        direct sub- and super-groups.

    Returns
    -------
    list of (pg, mode) tuples, always including (pg_name, mode) itself.
    """
    results = [(pg_name, mode)]
    if include_subgroups:
        subs = maximal_subgroups(pg_name) if only_maximal else direct_subgroups(pg_name)
        results.extend((s, mode) for s in subs)
    if include_supergroups:
        sups = minimal_supergroups(pg_name) if only_maximal else direct_supergroups(pg_name)
        results.extend((s, mode) for s in sups)
    return results


def hierarchy_summary(pg_name):
    """
    Return a human-readable summary of the sub/super-group hierarchy at pg_name.
    Handy for planning hypothesis exploration.
    """
    G = enumerate_group(pg_name)
    lines = [f"{pg_name}   |G| = {len(G)}"]
    ms = minimal_supergroups(pg_name)
    ds = direct_supergroups(pg_name)
    Ms = maximal_subgroups(pg_name)
    dsu = direct_subgroups(pg_name)
    lines.append(f"  minimal supergroups ({len(ms)}): "
                 + (", ".join(ms) if ms else "(none)"))
    lines.append(f"  all direct supergroups ({len(ds)}): "
                 + (", ".join(ds) if ds else "(none)"))
    lines.append(f"  maximal subgroups ({len(Ms)}): "
                 + (", ".join(Ms) if Ms else "(none)"))
    lines.append(f"  all direct subgroups ({len(dsu)}): "
                 + (", ".join(dsu) if dsu else "(none)"))
    return "\n".join(lines)
