#!/usr/bin/env python3
"""Part B of the off-axis position study: compare step 3 spectra of the two apps.

  AllOAPos        throws thrown at every detector position (true efficiency there):
                  one EtrimTree entry per selected throw, OAPos = (det pos + vtx x) [m].
  AssumeEqualEff  on-axis throws reused at every detector position: one
                  HistEtrimDetPosWithFDEventRate_FDEvt_<e>_vtxXpost_<x>_DetPos_<p> (and
                  HistVisEtrimNoFDEvRate_...) TH1D per (event, vtx x, det pos), in MeV.

Both apps weight a throw by weightPmuon * weightCAFLike (* FD event rate at OAPos for
the "rate" spectra). For each detector position this sums both over all events, vertex
positions and files, as a function of visible trimmed energy (Etrim + Emu), and plots
the ratio AssumeEqualEff / AllOAPos. At 0 m both use on-axis throws (different seeds),
so the 0 m ratio is the control for throw noise and event-matching.

Errors: jackknife over files. Each file is an independent set of FD events and both apps
see the same events, so leaving out one file at a time gives the error of the ratio with
the event-to-event correlation between the two apps included (the per-bin Sumw2 errors
treat every throw as independent and are far too small). The summary also gives the
ratio per E_trim^vis bin and the double ratio (ratio at a position / ratio at 0 m).

Run inside the step 2 environment (PyROOT + numpy + uproot):
  python3 compare_step3_spectra.py --alloa-dir DIR --eq-dir DIR --out OUTDIR \
      [--positions 0,-4,-12,-20,-28.5] [--max-files N]
"""
import argparse
import glob
import os
import re
import sys

import numpy as np
import ROOT
import uproot

ROOT.gROOT.SetBatch(True)
ROOT.gErrorIgnoreLevel = ROOT.kWarning

# Visible trimmed energy binning [GeV]: rebin of the 25000 x 1 MeV step 3 histograms.
REBIN = 250                    # 0.25 GeV bins
NBINS, EMIN, EMAX = 100, 0.0, 25.0
KINDS = {"rate": "HistEtrimDetPosWithFDEventRate", "norate": "HistVisEtrimNoFDEvRate"}
# Coarse E_trim^vis bins [GeV] for the per-bin table in the summary.
SUMMARY_EDGES = (0., 1., 2., 3., 4., 5., 6., 8., 10., 25.)
EQ_RE = re.compile(r"^(HistEtrimDetPosWithFDEventRate|HistVisEtrimNoFDEvRate)"
                   r"_FDEvt_(\d+)_vtxXpost_(-?[\d.]+)_DetPos_(-?[\d.]+)$")


def file_index(path):
    """Grid process number: the trailing _<N>.root of a step 3 output."""
    m = re.search(r"_(\d+)\.root$", path)
    return int(m.group(1)) if m else -1


def list_files(d, max_files):
    files = sorted(glob.glob(os.path.join(d, "*.root")), key=file_index)
    return files[:max_files] if max_files > 0 else files


def nearest_pos(x, positions):
    return min(positions, key=lambda p: abs(p - x))


def new_hist(name):
    h = ROOT.TH1D(name, name + ";E_{trim}^{vis} [GeV];weighted throws", NBINS, EMIN, EMAX)
    h.Sumw2()
    h.SetDirectory(0)
    return h


def fill_alloa(files, positions):
    """Per-file weighted VisEtrim spectra per detector position, from EtrimTree.

    Returns an array (n_files, kind, position, NBINS) in the order of KINDS.
    """
    edges = np.linspace(EMIN, EMAX, NBINS + 1)
    pos = np.asarray(positions, dtype=float)
    kinds = list(KINDS)
    out = np.zeros((len(files), len(kinds), len(pos), NBINS))
    branches = ["OAPos", "VisEtrim", "weightPmuon", "weightCAFLike", "FDEventRateEtrue"]
    for i, fn in enumerate(files):
        # "EtrimTree" is the highest cycle, as with TFile::Get.
        for a in uproot.iterate(fn + ":EtrimTree", branches, step_size="200 MB", library="np"):
            ip = np.abs(a["OAPos"][:, None] - pos[None, :]).argmin(1)    # nearest det pos
            w_norate = a["weightPmuon"] * a["weightCAFLike"]
            w = {"norate": w_norate, "rate": w_norate * a["FDEventRateEtrue"]}
            for k, kind in enumerate(kinds):
                for j in range(len(pos)):
                    m = ip == j
                    out[i, k, j] += np.histogram(a["VisEtrim"][m], bins=edges, weights=w[kind][m])[0]
        if (i + 1) % 10 == 0:
            print(f"  AllOAPos: {i + 1}/{len(files)} files", flush=True)
    return out


def fill_eq(files, positions):
    """Per-file sums of the per-(event, vtx, det pos) TH1Ds of AssumeEqualEff.

    Returns (array (n_files, kind, position, NBINS) in GeV bins, number of histograms).
    """
    kinds = list(KINDS)
    out = np.zeros((len(files), len(kinds), len(positions), NBINS))
    nfound = 0
    for i, fn in enumerate(files):
        f = ROOT.TFile.Open(fn)
        if not f or f.IsZombie():
            raise RuntimeError("cannot open " + fn)
        for key in f.GetListOfKeys():
            m = EQ_RE.match(key.GetName())
            if not m:
                continue
            k = kinds.index("rate" if m.group(1) == KINDS["rate"] else "norate")
            j = positions.index(nearest_pos(float(m.group(4)), positions))
            h = key.ReadObj()
            if h.GetNbinsX() != NBINS * REBIN:
                raise RuntimeError("%s in %s has %d bins, expected %d"
                                   % (key.GetName(), fn, h.GetNbinsX(), NBINS * REBIN))
            # x axis in MeV, 1 MeV bins: sum groups of REBIN bins onto the GeV binning
            c = np.frombuffer(h.GetArray(), dtype=np.float64, count=h.GetNbinsX() + 2)[1:-1]
            out[i, k, j] += c.reshape(NBINS, REBIN).sum(1)
            nfound += 1
            h.Delete()
        f.Close()
        if (i + 1) % 10 == 0:
            print(f"  AssumeEqualEff: {i + 1}/{len(files)} files, {nfound} histograms", flush=True)
    return out, nfound


def jackknife_ratio(num, den):
    """Ratio sum(num)/sum(den) over files (axis 0) and its leave-one-file-out error."""
    N, D = num.sum(0), den.sum(0)
    with np.errstate(divide="ignore", invalid="ignore"):
        r = N / D
        r_jk = (N[None] - num) / (D[None] - den)
    n = num.shape[0]
    err = np.sqrt((n - 1) / n * np.nansum((r_jk - np.nanmean(r_jk, 0)) ** 2, 0))
    return r, err, r_jk


def to_hist(name, contents, errors=None):
    h = new_hist(name)
    for b in range(NBINS):
        h.SetBinContent(b + 1, contents[b])
        if errors is not None:
            h.SetBinError(b + 1, errors[b])
    return h


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--alloa-dir", required=True)
    ap.add_argument("--eq-dir", required=True)
    ap.add_argument("--out", default="output_step3_compare")
    ap.add_argument("--positions", default="0,-4,-12,-20,-28.5", help="detector positions [m]")
    ap.add_argument("--max-files", type=int, default=0)
    args = ap.parse_args(argv)
    positions = [float(x) for x in args.positions.split(",")]
    os.makedirs(args.out, exist_ok=True)

    fa = list_files(args.alloa_dir, args.max_files)
    fe = list_files(args.eq_dir, args.max_files)
    if len(fa) != len(fe):
        print(f"WARNING: {len(fa)} AllOAPos files vs {len(fe)} AssumeEqualEff files;"
              " pairing is by sorted process number", file=sys.stderr)
    n = min(len(fa), len(fe))
    fa, fe = fa[:n], fe[:n]
    print(f"{n} file pairs; positions {positions}", flush=True)

    print("AllOAPos: reading EtrimTree ...", flush=True)
    A = fill_alloa(fa, positions)
    print("AssumeEqualEff: summing histograms ...", flush=True)
    E, nh = fill_eq(fe, positions)
    print(f"  {nh} histograms read", flush=True)
    kinds = list(KINDS)
    np.savez(os.path.join(args.out, "per_file_spectra.npz"), alloa=A, eq=E,
             positions=np.asarray(positions), kinds=np.asarray(kinds),
             edges=np.linspace(EMIN, EMAX, NBINS + 1))

    # summary bins as index ranges on the 0.25 GeV binning
    width = (EMAX - EMIN) / NBINS
    sbins = [(int(round((lo - EMIN) / width)), int(round((hi - EMIN) / width)))
             for lo, hi in zip(SUMMARY_EDGES[:-1], SUMMARY_EDGES[1:])]
    i0 = positions.index(0.0) if 0.0 in positions else None

    rf = ROOT.TFile(os.path.join(args.out, "step3_compare.root"), "RECREATE")
    lines = ["# Part B: step 3 spectra, AssumeEqualEff / AllOAPos", "",
             f"{n} files. Weighted sums over all events, vertex x and throws.",
             "Errors: jackknife over files (events are shared by both apps, so this includes their correlation).", "",
             "## Totals", "",
             "| det pos [m] | spectrum | AllOAPos | AssumeEqualEff | ratio | err | ratio / ratio(0 m) | err |",
             "|---|---|---|---|---|---|---|---|"]
    per_bin = {}
    for k, kind in enumerate(kinds):
        a_tot, e_tot = A[:, k].sum(-1), E[:, k].sum(-1)                  # (file, pos)
        r, err, r_jk = jackknife_ratio(e_tot, a_tot)
        if i0 is not None:
            dr_jk = r_jk / r_jk[:, i0:i0 + 1]
            dr = r / r[i0]
            nf = dr_jk.shape[0]
            dr_err = np.sqrt((nf - 1) / nf * np.nansum((dr_jk - np.nanmean(dr_jk, 0)) ** 2, 0))
        for j, p in enumerate(positions):
            drs = (f"{dr[j]:.4f} | {dr_err[j]:.4f}" if i0 is not None and j != i0 else "- | -")
            lines.append(f"| {p:g} | {kind} | {a_tot[:, j].sum():.6g} | {e_tot[:, j].sum():.6g} | "
                         f"{r[j]:.4f} | {err[j]:.4f} | {drs} |")
        # per summary bin
        a_b = np.stack([A[:, k, :, lo:hi].sum(-1) for lo, hi in sbins], -1)   # (file, pos, sbin)
        e_b = np.stack([E[:, k, :, lo:hi].sum(-1) for lo, hi in sbins], -1)
        per_bin[kind] = jackknife_ratio(e_b, a_b)[:2]
    for kind in kinds:
        r, err = per_bin[kind]
        lines += ["", f"## Ratio per E_trim^vis bin, {kind}", "",
                  "| det pos [m] | " + " | ".join(f"{lo:g}-{hi:g} GeV" for lo, hi in
                                                    zip(SUMMARY_EDGES[:-1], SUMMARY_EDGES[1:])) + " |",
                  "|---|" + "---|" * (len(SUMMARY_EDGES) - 1)]
        for j, p in enumerate(positions):
            lines.append(f"| {p:g} | " + " | ".join(f"{r[j, b]:.4f} ± {err[j, b]:.4f}"
                                                    for b in range(len(SUMMARY_EDGES) - 1)) + " |")

    pdf = os.path.join(args.out, "step3_compare.pdf")
    c = ROOT.TCanvas("c", "c", 900, 800)
    c.Print(pdf + "[")
    keep = []
    for k, kind in enumerate(kinds):
        rb, eb, _ = jackknife_ratio(E[:, k], A[:, k])                     # (pos, bin)
        sa = np.sqrt(np.var(A[:, k], 0, ddof=1) * n)                       # file-to-file spread of the sum
        se = np.sqrt(np.var(E[:, k], 0, ddof=1) * n)
        for j, p in enumerate(positions):
            ha = to_hist(f"alloa_{kind}_{p:g}", A[:, k, j].sum(0), sa[j])
            he = to_hist(f"eq_{kind}_{p:g}", E[:, k, j].sum(0), se[j])
            hr = to_hist(f"ratio_{kind}_{p:g}", np.nan_to_num(rb[j]), np.nan_to_num(eb[j]))
            hr.SetTitle(f"AssumeEqualEff / AllOAPos, {kind}, det pos {p:g} m;E_{{trim}}^{{vis}} [GeV];ratio")
            keep += [ha, he, hr]
            for h in (ha, he, hr):
                h.Write()
            # plot: spectra + ratio
            c.Clear()
            top = ROOT.TPad("top", "", 0, 0.35, 1, 1); top.SetBottomMargin(0.02); top.Draw()
            bot = ROOT.TPad("bot", "", 0, 0, 1, 0.35); bot.SetTopMargin(0.02); bot.SetBottomMargin(0.25); bot.Draw()
            keep += [top, bot]
            top.cd()
            ha.SetLineColor(ROOT.kBlue + 1); he.SetLineColor(ROOT.kRed + 1)
            ha.SetLineWidth(2); he.SetLineWidth(2)
            ha.GetXaxis().SetRangeUser(0, 10)
            ha.SetTitle(f"det pos {p:g} m, {kind}")
            ha.SetMaximum(1.15 * max(ha.GetMaximum(), he.GetMaximum()))
            ha.Draw("hist e"); he.Draw("hist e same")
            leg = ROOT.TLegend(0.6, 0.72, 0.88, 0.88)
            leg.AddEntry(ha, "AllOAPos (true eff.)", "l"); leg.AddEntry(he, "AssumeEqualEff", "l"); leg.Draw()
            keep.append(leg)
            bot.cd()
            hr.GetXaxis().SetRangeUser(0, 10); hr.SetMinimum(0.8); hr.SetMaximum(1.2)
            hr.SetLineColor(ROOT.kBlack); hr.SetMarkerStyle(20); hr.SetMarkerSize(0.6)
            hr.GetYaxis().SetLabelSize(0.08); hr.GetXaxis().SetLabelSize(0.08); hr.GetXaxis().SetTitleSize(0.09)
            hr.SetTitle("")
            hr.Draw("e")
            one = ROOT.TLine(0, 1, 10, 1); one.SetLineStyle(2); one.Draw()
            keep.append(one)
            c.Print(pdf)
    c.Print(pdf + "]")
    rf.Close()
    with open(os.path.join(args.out, "summary_partB.md"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
