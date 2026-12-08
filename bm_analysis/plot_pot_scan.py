#!/usr/bin/env python3
"""Plot the POT scans produced by potscan::POTScan (pot_scan.h) for the three observables.

Input: <tests_dir>/<prefix>_summary.txt, one per observable, one row per (type, POT), with header:
    type pot mu_n mu_v nValid nSkip
    medKS powKS medKSN powKSN medAD powAD medChi2 powChi2
  type = alt  -> nominal vs varied
  type = null -> nominal vs nominal (calibration of the tests)
  KSN = KS with ROOT option "N" (shape + total number of events)
  Chi2 = TH1::Chi2Test with option "UU" (both histograms unweighted)

Output, in <tests_dir>/{nu_energy,muon_energy,muon_momentum}/:
  pot_scan_pvalue_{KS,KSN,AD,Chi2}.png -> median p-value vs POT, with the POT where the
                                      median (nominal vs varied) crosses p = 0.05 and 0.01
  pot_scan_power.png               -> fraction of toys with p < 0.05 vs POT

Usage:
    python plot_pot_scan.py [tests_dir]
  tests_dir defaults to workspace/bm_results_all_stats/horn_current_neg/tests (kOutTests in my_analysis.C)
"""
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")  # no display needed (batch / ssh)
import matplotlib.pyplot as plt
import numpy as np

# (summary file prefix written by my_analysis.C, output subfolder, label in the plot titles)
SCANS = [
    ("pot_scan_reco_energy_numuCC_FV", "nu_energy", r"reco $\nu$ energy ($\nu_\mu$CC FV)"),
    ("pot_scan_reco_muon_energy_numuCC_FV", "muon_energy", r"reco $\mu$ energy ($\nu_\mu$CC FV)"),
    ("pot_scan_reco_muon_momentum_numuCC_FV", "muon_momentum", r"reco $\mu$ momentum ($\nu_\mu$CC FV)"),
]

TESTS = [("KS", "Kolmogorov-Smirnov"), ("KSN", "Kolmogorov-Smirnov (N)"), ("AD", "Anderson-Darling"),
         ("Chi2", r"$\chi^2$ (UU)")]
TYPES = [("alt", "C0", "nominal vs varied"), ("null", "C7", "nominal vs nominal")]
ALPHA = 0.05
THRESHOLDS = [(0.05, "red"), (0.01, "green")]  # p-value thresholds: lines and POT crossings
PMIN = 1e-12  # floor for p = 0 on log scale


def rows(d, typ):
    """Rows of a given type, sorted by POT, with at least one valid toy."""
    sel = d[(d["type"] == typ) & (d["nValid"] > 0)]
    return sel[np.argsort(sel["pot"])]


def clip(x):
    return np.clip(x, PMIN, 1.0)


def find_crossing(pot, p, thr):
    """POT where the median p first drops below thr: log-log interpolation with the previous point.
    Same method as potscan::FindCrossing (pot_scan.h).
    Returns (pot, status), status in {"interp", "below", "notReached", "noData"}."""
    if len(pot) == 0:
        return None, "noData"
    order = np.argsort(pot)
    pot, p = np.asarray(pot, float)[order], np.asarray(p, float)[order]
    below = np.nonzero(p < thr)[0]
    if len(below) == 0:
        return pot[-1], "notReached"
    i = below[0]
    if i == 0:
        return pot[0], "below"
    x0, x1 = np.log(pot[i - 1]), np.log(pot[i])
    y0, y1 = np.log(max(p[i - 1], 1e-300)), np.log(max(p[i], 1e-300))
    return float(np.exp(x0 + (np.log(thr) - y0) * (x1 - x0) / (y1 - y0))), "interp"


def sci_tex(x):
    """2.7e18 -> '2.7 \\times 10^{18}' (mathtext)."""
    exp = int(np.floor(np.log10(x)))
    mant = x / 10**exp
    if round(mant, 1) >= 10:
        mant, exp = mant / 10, exp + 1
    return rf"{mant:.1f} \times 10^{{{exp}}}"


def crossing_label(pot, status):
    if status == "noData":
        return "no data"
    if status == "below":
        return rf"$< {sci_tex(pot)}$ (below scan range)"
    if status == "notReached":
        return rf"$> {sci_tex(pot)}$ (not reached)"
    return rf"${sci_tex(pot)}$"


def save(fig, outdir, name):
    fig.tight_layout()
    fig.savefig(outdir / name, dpi=150)
    plt.close(fig)
    print(f"saved {outdir / name}")


def plot_summary(infile, outdir, varlab):
    """All the plots of one summary file, written in outdir."""
    outdir.mkdir(parents=True, exist_ok=True)
    d = np.atleast_1d(np.genfromtxt(infile, names=True, dtype=None, encoding=None))
    print(f"--- {infile.name} -> {outdir}")
    # tests present in this summary (older summaries have no Chi2 columns)
    tests = [(k, n) for k, n in TESTS if f"med{k}" in d.dtype.names]
    missing = [k for k, _ in TESTS if f"med{k}" not in d.dtype.names]
    if missing:
        print(f"note: no columns for {', '.join(missing)} in {infile.name} (rerun my_analysis.C), skipped")

    # ---- p-value vs POT, one plot per test
    for key, name in tests:
        fig, ax = plt.subplots(figsize=(6, 4.5))
        for typ, col, lab in TYPES:
            s = rows(d, typ)
            if len(s) == 0:
                continue
            ax.plot(s["pot"], clip(s[f"med{key}"]), "o-", color=col, lw=1.5, ms=5, label=f"{lab} (median)")
        for thr, col in THRESHOLDS:
            ax.axhline(thr, color=col, ls="--", lw=1, label=f"p = {thr}")
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.set_ylim(bottom=min(ax.get_ylim()[0], 3e-3))  # keep both threshold lines visible
        xlim, ylim = ax.get_xlim(), ax.get_ylim()         # the annotations below must not rescale the axes

        # POT where the median p (nominal vs varied) crosses each threshold
        s = rows(d, "alt")
        lines = []
        for thr, col in THRESHOLDS:
            pot, status = find_crossing(s["pot"], s[f"med{key}"], thr)
            if status == "interp":
                ax.vlines(pot, ylim[0], thr, color=col, ls=":", lw=1.2)
                ax.plot(pot, thr, "*", color=col, ms=12, mec="k", mew=0.5, zorder=5)
            lines.append(rf"median $p < {thr}$:  " + crossing_label(pot, status))
            print(f"{key:4s} p < {thr}: POT {pot:.3e} ({status})" if pot else f"{key:4s} p < {thr}: no data")
        ax.set_xlim(xlim)
        ax.set_ylim(ylim)
        ax.text(0.03, 0.04, "POT needed (nominal vs varied)\n" + "\n".join(lines), transform=ax.transAxes,
                fontsize=8.5, va="bottom", ha="left", linespacing=1.5,
                bbox=dict(boxstyle="round,pad=0.45", fc="white", ec="0.6", alpha=0.95))

        ax.set_xlabel("POT")
        ax.set_ylabel("p-value")
        ax.set_title(f"{name} - {varlab}")
        ax.grid(True, which="both", alpha=0.3)
        ax.legend(fontsize=8, loc="center left")
        save(fig, outdir, f"pot_scan_pvalue_{key}.png")

    # ---- power: fraction of toys with p < alpha, all tests on the same plot
    fig, ax = plt.subplots(figsize=(6, 4.5))
    for i, (key, name) in enumerate(tests):
        for typ, ls, suffix in [("alt", "-", ""), ("null", "--", " (nom vs nom)")]:
            s = rows(d, typ)
            if len(s) == 0:
                continue
            ax.plot(s["pot"], s[f"pow{key}"], "o" + ls, color=f"C{i}", lw=1.5, ms=4, label=name + suffix)
    ax.axhline(ALPHA, color="gray", ls=":", lw=1)
    ax.set_xscale("log")
    ax.set_ylim(-0.02, 1.02)
    ax.set_xlabel("POT")
    ax.set_ylabel(rf"fraction of toys with p < {ALPHA}")
    ax.set_title(f"Power - {varlab}")
    ax.grid(True, which="both", alpha=0.3)
    ax.legend(fontsize=8)
    save(fig, outdir, "pot_scan_power.png")

    # ---- warn about POT points where some toys were skipped (empty histograms)
    skipped = d[d["nSkip"] > 0]
    for r in skipped:
        print(f"warning: {r['type']} POT={r['pot']:.2e}: {r['nSkip']} toys skipped (empty histogram), "
              f"<N_n>={r['mu_n']:.2f} <N_v>={r['mu_v']:.2f}")


tests_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("workspace/bm_results_all_stats/horn_current_neg/tests")
for prefix, subdir, varlab in SCANS:
    infile = tests_dir / f"{prefix}_summary.txt"
    if not infile.is_file():
        print(f"warning: {infile} not found, skipped")
        continue
    plot_summary(infile, tests_dir / subdir, varlab)
