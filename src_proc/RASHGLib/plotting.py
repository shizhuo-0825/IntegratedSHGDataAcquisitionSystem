"""
Plotting utilities for sphere-scan residual maps.

Two flavours:
    - Mollweide flat projection (fast, one plot per hypothesis)
    - 3D surface on the unit sphere (rotatable)
    - grid of many hypotheses stacked into a single figure
"""
import numpy as np
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D  # noqa: F401  (register 3d proj)


def _to_lon_lat(TH, PH):
    """
    Convert (theta, phi) with theta in [0, pi] (from +z) and phi in [0, 2 pi)
    to (lon, lat) suitable for a Mollweide plot.

        lat = pi/2 - theta   (in [-pi/2, pi/2])
        lon = phi wrapped to [-pi, pi]
    """
    lat = np.pi / 2.0 - TH
    lon = PH.copy()
    lon = ((lon + np.pi) % (2 * np.pi)) - np.pi
    return lon, lat


def plot_residual_mollweide(TH, PH, residual, title=None, ax=None,
                            best_axis=None, true_axis=None, log=False,
                            cmap='viridis_r'):
    """
    Plot a residual map on a Mollweide projection.

    Parameters
    ----------
    TH, PH : (n_theta, n_phi) arrays
        theta from 0 to pi (pole to pole), phi from 0 to 2 pi.
    residual : (n_theta, n_phi) array
    title : str
    ax : matplotlib axes with mollweide projection, or None (creates new figure)
    best_axis, true_axis : (3,) unit vectors to overlay as markers
    log : bool - use log colormap
    """
    if ax is None:
        fig = plt.figure(figsize=(7, 4.5))
        ax = fig.add_subplot(111, projection='mollweide')
    lon, lat = _to_lon_lat(TH, PH)

    # phi wraps at pi -> lon is not monotonic across columns.  Sort columns
    # by lon of the first row (all rows share the same phi values).
    order = np.argsort(lon[0, :])
    lon = lon[:, order]
    lat = lat[:, order]
    Z = np.log10(residual + 1e-30) if log else residual
    Z = Z[:, order]

    pcm = ax.pcolormesh(lon, lat, Z, shading='auto', cmap=cmap)
    plt.colorbar(pcm, ax=ax, orientation='horizontal', pad=0.05, shrink=0.7,
                 label=('log10 residual' if log else 'residual'))
    ax.grid(True, alpha=0.3)

    def _xyz_to_lonlat(v):
        v = np.asarray(v, dtype=float)
        v = v / (np.linalg.norm(v) + 1e-30)
        theta = np.arccos(np.clip(v[2], -1, 1))
        phi = np.arctan2(v[1], v[0])
        return phi, np.pi / 2 - theta

    if best_axis is not None:
        lon_b, lat_b = _xyz_to_lonlat(best_axis)
        ax.plot(lon_b, lat_b, 'w*', markersize=14, markeredgecolor='black',
                label='best fit', zorder=5)
    if true_axis is not None:
        lon_t, lat_t = _xyz_to_lonlat(true_axis)
        ax.plot(lon_t, lat_t, 'ro', markersize=8, markeredgecolor='black',
                label='truth', zorder=5)
    if best_axis is not None or true_axis is not None:
        ax.legend(loc='lower right', fontsize=8, framealpha=0.7)

    if title:
        ax.set_title(title, fontsize=10)
    return ax


def plot_residual_3d(TH, PH, XYZ, residual, title=None, ax=None,
                     best_axis=None, true_axis=None, cmap='viridis_r'):
    """
    Plot residual map on a 3D unit sphere.  Colour = residual value.
    """
    if ax is None:
        fig = plt.figure(figsize=(6, 6))
        ax = fig.add_subplot(111, projection='3d')

    R = residual
    R_norm = (R - R.min()) / (R.max() - R.min() + 1e-30)
    colors = plt.get_cmap(cmap)(R_norm)

    x = XYZ[..., 0]
    y = XYZ[..., 1]
    z = XYZ[..., 2]
    ax.plot_surface(x, y, z, facecolors=colors, rstride=1, cstride=1,
                    linewidth=0, antialiased=False, shade=False)

    def _mark(v, marker, color, label):
        v = np.asarray(v, dtype=float)
        v = v / (np.linalg.norm(v) + 1e-30) * 1.05
        ax.scatter([v[0]], [v[1]], [v[2]], marker=marker, color=color,
                   edgecolors='black', s=100, label=label, zorder=10)

    if best_axis is not None:
        _mark(best_axis, '*', 'white', 'best fit')
    if true_axis is not None:
        _mark(true_axis, 'o', 'red', 'truth')

    ax.set_box_aspect([1, 1, 1])
    ax.set_axis_off()
    if title:
        ax.set_title(title, fontsize=10)
    return ax


def plot_ranking_grid(ranking, top_k=None, true_axis=None, log=False,
                      figsize_per_panel=(4.5, 3.0), ncols=3,
                      cmap='viridis_r', save=None):
    """
    Plot the top-K hypotheses in a grid of Mollweide panels, sorted by residual.

    ranking : list of dicts (from rank_hypotheses).
    """
    if top_k is None:
        top_k = len(ranking)
    top = ranking[:top_k]
    n = len(top)
    ncols = min(ncols, n) if n > 0 else 1
    nrows = (n + ncols - 1) // ncols

    fig = plt.figure(figsize=(figsize_per_panel[0] * ncols,
                              figsize_per_panel[1] * nrows))
    for i, entry in enumerate(top):
        ax = fig.add_subplot(nrows, ncols, i + 1, projection='mollweide')
        R = entry['grid']['residual']
        TH = entry['grid']['theta']
        PH = entry['grid']['phi']
        title = f"{entry['pg']} + {entry['mode']}   min r = {entry['residual_min']:.2e}"
        plot_residual_mollweide(TH, PH, R, title=title, ax=ax,
                                 best_axis=entry['best_axis'],
                                 true_axis=true_axis, log=log, cmap=cmap)
    plt.tight_layout()
    if save:
        plt.savefig(save, dpi=120, bbox_inches='tight')
    return fig
