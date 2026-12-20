#!/usr/bin/env python3
"""Off-axis position / number-of-throws study of the ND geometric efficiency.

Inputs: step 1 (hadron) and step 2 (muon) outputs of the same FD files, run
with several ND detector positions (fcl/study_oa) and save_throw_blocks: true.

  A. Position dependence: for every event and vtx_x, delta = eff(pos) - eff(on-axis)
     for the hadron, muon-selected and combined efficiencies, with its throw
     uncertainty from a jackknife over the 64 blocks of 64 throws, and the
     efficiency-weighted totals sum eff(pos) / sum eff(on-axis) per E_nu bin.
  C. Number of throws: the blocks are grouped into disjoint subsets of
     k = 64, 128, ..., 4096 throws; spread, bias and empty-subset fraction of
     the efficiency, and throw noise on eff- and 1/eff-weighted E_nu spectra.
  D. Seed check (optional, --ref-pairs): on-axis efficiencies of the same
     events from an independent run (other seed, e.g. the on-axis production).

Run inside the step 2 environment (PyROOT + numpy + uproot):

  source scripts/env/setup_step2.sh
  python3 macros/study_oa/analyze_oa_throws.py --step1-dir S1 --step2-dir S2 \
      [--ref-pairs pairs.txt] --out output_study_oa

Step 1 and step 2 files are paired by name: step 2 writes
<step 1 basename>_MuCombinedEff.root. --ref-pairs is a text file with lines
"<study step 2 file basename> <reference step 2 file path>".
"""
import argparse
import glob
import os
import sys

import numpy as np
import uproot
import awkward as ak

EFF_TYPES = ("hadron", "muon", "combined")
STEP2_EFF_BRANCH = {"hadron": "hadron_selected_eff", "muon": "muon_selected_eff",
                    "combined": "combined_eff"}
BLOCK_BRANCH = {"hadron": "throw_block_hadron", "muon": "throw_block_muon",
                "combined": "throw_block_combined"}
ENU_EDGES = np.array([0., 1., 2., 3., 4., 5., 6., 8., 10., 20.])   # GeV
GROUP_SIZES = (1, 2, 4, 8, 16, 32, 64)                              # blocks of 64 throws


def to_regular(arr, shape):
    """Jagged awkward array with uniform inner sizes -> numpy array of shape."""
    flat = ak.to_numpy(ak.flatten(arr, axis=None))
    if flat.size != int(np.prod(shape)):
        raise RuntimeError("unexpected jagged sizes: %d values for shape %s" % (flat.size, shape))
    return flat.reshape(shape)


def read_pair(f1, f2):
    """Return per-file arrays: positions [cm], vtx_x, E_nu, eff, blocks."""
    with uproot.open(f1) as t1:
        pos = np.asarray(t1["effPosND"]["ND_LAr_dtctr_pos_vec"].array(library="np")[0], dtype=float)
        vtx = np.asarray(t1["effPosND"]["ND_vtx_vx_vec"].array(library="np")[0], dtype=float)
        enu = t1["effTreeND"]["ND_Gen_numu_E"].array(library="np")
    n_ev, n_pos, n_vtx = len(enu), len(pos), len(vtx)
    with uproot.open(f2) as t2:
        tree = t2["event_data"]
        if tree.num_entries != n_ev:
            raise RuntimeError("%s has %d events, %s has %d" % (f2, tree.num_entries, f1, n_ev))
        missing = [b for b in ["throw_block_n_fv"] + list(BLOCK_BRANCH.values()) if b not in tree]
        if missing:
            raise RuntimeError("%s lacks %s: run step 2 with save_throw_blocks: true" % (f2, missing))
        if n_ev == 0:
            return None
        names = list(STEP2_EFF_BRANCH.values()) + ["throw_block_n_fv"] + list(BLOCK_BRANCH.values())
        arr = tree.arrays(names, library="ak")
    n_blk = len(arr["throw_block_n_fv"][0][0])
    out = {"pos": pos, "vtx": vtx, "enu": enu, "n_blk": n_blk,
           "nfv": to_regular(arr["throw_block_n_fv"], (n_ev, n_pos, n_vtx, n_blk)).astype(float)}
    for t in EFF_TYPES:
        # The stored efficiencies are only used as a cross-check of the block sums.
        # muon_selected_eff gets no -1 placeholder for entries without FV throws
        # (pre-existing in make_tree_fd.py), so it can be shorter: then skip it.
        try:
            out["eff_" + t] = to_regular(arr[STEP2_EFF_BRANCH[t]], (n_ev, n_pos, n_vtx)).astype(float)
        except RuntimeError:
            print("WARNING %s: %s not aligned, not cross-checked" % (os.path.basename(f2), STEP2_EFF_BRANCH[t]),
                  file=sys.stderr)
            out["eff_" + t] = None
        out["blk_" + t] = to_regular(arr[BLOCK_BRANCH[t]], (n_ev, n_pos, n_vtx, n_blk)).astype(float)
    return out


def safe_div(a, b):
    with np.errstate(divide="ignore", invalid="ignore"):
        return np.where(b > 0, a / np.where(b > 0, b, 1.), np.nan)


class Accumulator:
    """Sums over all files, so that only small arrays are kept in memory."""

    def __init__(self):
        self.pos = None
        self.n_events = 0
        self.n_files = 0
        nE = len(ENU_EDGES) - 1
        # A: per type, per entry lists (concatenated at the end)
        self.delta = {t: [] for t in EFF_TYPES}       # (n, n_pos)
        self.sigma = {t: [] for t in EFF_TYPES}       # (n, n_pos)
        self.eff = {t: [] for t in EFF_TYPES}         # (n, n_pos)
        self.ebin = []                                 # (n,)
        self.vtx = []                                  # (n,)
        # A: per type, per position, per E bin: sums of eff and jackknife replicas
        self.sum_eff = {}
        self.sum_eff_jk = {}
        # C: per type, per group size
        self.c = {t: {m: dict(var=0., var_exp=0., n_var=0, bias=0., bias2=0., n=0,
                              zero=0, empty=0, n_groups=0,
                              spec=np.zeros((64 // m, nE)), spec_inv=np.zeros((64 // m, nE)))
                      for m in GROUP_SIZES} for t in EFF_TYPES}
        # D
        self.seed_pull = {t: [] for t in EFF_TYPES}
        self.seed_delta = {t: [] for t in EFF_TYPES}

    def add(self, d, ref=None):
        if self.pos is None:
            self.pos = d["pos"]
            n_pos = len(self.pos)
            nE = len(ENU_EDGES) - 1
            for t in EFF_TYPES:
                self.sum_eff[t] = np.zeros((n_pos, nE))
                self.sum_eff_jk[t] = np.zeros((d["n_blk"], n_pos, nE))
        elif not np.allclose(self.pos, d["pos"]):
            raise RuntimeError("detector positions differ between files")
        if d["n_blk"] != 64:
            raise RuntimeError("expected 64 blocks of 64 throws, got %d" % d["n_blk"])
        self.n_files += 1
        n_ev, n_pos, n_vtx = d["nfv"].shape[:3]
        self.n_events += n_ev
        ebin = np.clip(np.digitize(d["enu"], ENU_EDGES) - 1, 0, len(ENU_EDGES) - 2)
        nfv = d["nfv"]                               # (ev, pos, vtx, blk)
        S_N = nfv.sum(-1)
        valid_all = (S_N > 0).all(axis=1)            # (ev, vtx): valid at every position
        ev_idx, vtx_idx = np.nonzero(valid_all)
        self.ebin.append(ebin[ev_idx])
        self.vtx.append(d["vtx"][vtx_idx])

        for t in EFF_TYPES:
            P = d["blk_" + t]
            S_P = P.sum(-1)
            eff = safe_div(S_P, S_N)                                  # (ev, pos, vtx)
            # the block sums must reproduce the stored efficiency
            stored = d["eff_" + t]
            ok = S_N > 0
            if stored is not None and not np.allclose(eff[ok], stored[ok], rtol=1e-4, atol=1e-5):
                raise RuntimeError("block sums do not reproduce %s efficiency" % t)
            # leave-one-block-out efficiencies, (ev, pos, vtx, blk)
            eff_jk = safe_div(S_P[..., None] - P, S_N[..., None] - nfv)
            d_jk = eff_jk - eff_jk[:, :1]                             # delta vs on-axis
            B = P.shape[-1]
            sig = np.sqrt((B - 1) / B * np.nansum((d_jk - np.nanmean(d_jk, -1, keepdims=True)) ** 2, -1))
            delta = eff - eff[:, :1]
            # per-entry arrays (entries valid at all positions), shape (n, pos)
            self.delta[t].append(delta[ev_idx, :, vtx_idx])
            self.sigma[t].append(sig[ev_idx, :, vtx_idx])
            self.eff[t].append(eff[ev_idx, :, vtx_idx])
            # efficiency-weighted sums per position and E_nu bin, + jackknife replicas
            e_sel = eff[ev_idx, :, vtx_idx]                           # (n, pos)
            ejk_sel = eff_jk[ev_idx, :, vtx_idx, :]                   # (n, pos, blk)
            for b in range(len(ENU_EDGES) - 1):
                m = ebin[ev_idx] == b
                self.sum_eff[t][:, b] += e_sel[m].sum(0)
                self.sum_eff_jk[t][:, :, b] += np.transpose(np.nan_to_num(ejk_sel[m]).sum(0))
            # C: throws, pooled over all positions and vtx_x with S_N > 0
            evb = np.broadcast_to(ebin[:, None, None], S_N.shape)[ok]
            for m in GROUP_SIZES:
                R = 64 // m
                Pg = P.reshape(P.shape[:-1] + (R, m)).sum(-1)[ok]     # (n_ok, R)
                Ng = nfv.reshape(nfv.shape[:-1] + (R, m)).sum(-1)[ok]
                eg = safe_div(Pg, Ng)
                full = eff[ok]
                acc = self.c[t][m]
                acc["n_groups"] += Ng.size
                acc["empty"] += int((Ng == 0).sum())
                acc["zero"] += int(((Pg == 0) & (Ng > 0) & (full[:, None] > 0)).sum())
                mean_g = np.nanmean(eg, 1)
                acc["bias"] += np.nansum(mean_g - full)
                acc["bias2"] += np.nansum((mean_g - full) ** 2)
                acc["n"] += int(np.isfinite(mean_g).sum())
                if R > 1:
                    v = np.nanvar(eg, 1, ddof=1)
                    good = np.isfinite(v)
                    acc["var"] += v[good].sum()
                    # binomial expectation for k throws (exact for the hadron 0/1 outcome)
                    acc["var_exp"] += (full * (1 - full) * R / S_N[ok])[good].sum()
                    acc["n_var"] += int(good.sum())
                egz = np.nan_to_num(eg)
                inv = np.where(egz > 0, 1. / np.where(egz > 0, egz, 1.), 0.)
                for b in range(len(ENU_EDGES) - 1):
                    sel = evb == b
                    acc["spec"][:, b] += egz[sel].sum(0)
                    acc["spec_inv"][:, b] += inv[sel].sum(0)
            # D: seed check against an independent on-axis run of the same events
            if ref is not None:
                r = ref[STEP2_EFF_BRANCH[t]]                           # (ev, vtx) on-axis
                e0 = eff[:, 0]
                s0 = np.sqrt((B - 1) / B * np.nansum(
                    (eff_jk[:, 0] - np.nanmean(eff_jk[:, 0], -1, keepdims=True)) ** 2, -1))
                # Error floor: the binomial error of a Jeffreys estimate with no passes,
                # p = 0.5/(N+1). Without it the jackknife error collapses (~1e-7) when the
                # efficiency is near 0 or 1, e.g. one hadron-passing throw with a tiny muon
                # probability, while an independent run can differ by ~1e-4.
                n0 = S_N[:, 0]
                p_fl = 0.5 / (n0 + 1.)
                s_fl = np.sqrt(p_fl * (1. - p_fl) / np.where(n0 > 0, n0, 1.))
                s0 = np.maximum(s0, s_fl)
                good = (n0 > 0) & (r >= 0)
                dd = (e0 - r)[good]
                self.seed_delta[t].append(dd)
                self.seed_pull[t].append(dd / (np.sqrt(2.) * s0[good]))

    def finish(self):
        cat = lambda l: np.concatenate(l) if l else np.zeros(0)
        for t in EFF_TYPES:
            self.delta[t], self.sigma[t], self.eff[t] = cat(self.delta[t]), cat(self.sigma[t]), cat(self.eff[t])
            self.seed_delta[t], self.seed_pull[t] = cat(self.seed_delta[t]), cat(self.seed_pull[t])
        self.ebin, self.vtx = cat(self.ebin), cat(self.vtx)


def read_ref(path, n_ev):
    with uproot.open(path) as f:
        tree = f["event_data"]
        if tree.num_entries != n_ev:
            raise RuntimeError("reference %s has %d events, expected %d" % (path, tree.num_entries, n_ev))
        arr = tree.arrays(list(STEP2_EFF_BRANCH.values()), library="ak")
    n_vtx = len(arr["combined_eff"][0])
    out = {}
    for b in STEP2_EFF_BRANCH.values():
        try:
            out[b] = to_regular(arr[b], (n_ev, n_vtx)).astype(float)
        except RuntimeError:
            out[b] = np.full((n_ev, n_vtx), -1.)   # not aligned: excluded from the check
    return out


def ratio_with_jk(acc, t):
    """sum eff(pos)/sum eff(on-axis) per E bin and in total, with jackknife errors."""
    s, jk = acc.sum_eff[t], acc.sum_eff_jk[t]
    B = jk.shape[0]
    res = {}
    for label, num, num_jk in (("total", s.sum(-1), jk.sum(-1)), ("enu", s, jk)):
        r = safe_div(num, num[:1])
        r_jk = safe_div(num_jk, num_jk[:, :1])
        err = np.sqrt((B - 1) / B * np.nansum((r_jk - np.nanmean(r_jk, 0)) ** 2, 0))
        res[label] = (r, err)
    return res


def write_outputs(acc, outdir):
    import ROOT
    ROOT.gROOT.SetBatch(True)
    ROOT.gStyle.SetOptStat(0)
    os.makedirs(outdir, exist_ok=True)
    pos_m = acc.pos / 100.
    nE = len(ENU_EDGES) - 1
    rf = ROOT.TFile(os.path.join(outdir, "study_oa_throws.root"), "RECREATE")
    pdf = os.path.join(outdir, "study_oa_throws.pdf")
    c = ROOT.TCanvas("c", "c", 900, 700)
    c.Print(pdf + "[")
    keep = []
    lines = ["# Off-axis position / number-of-throws study", "",
             "Files: %d, events: %d, (event, vtx_x) entries valid at all positions: %d" %
             (acc.n_files, acc.n_events, len(acc.ebin)),
             "Positions [m]: %s" % ", ".join("%g" % p for p in pos_m), ""]

    # ---- A. position dependence -------------------------------------------
    lines += ["## A. Efficiency vs ND position (same events, same throws)", "",
              "delta = eff(pos) - eff(on-axis) per (event, vtx_x); pull = delta / jackknife throw error.", "",
              "| eff | pos [m] | mean delta | RMS delta | mean pull | RMS pull | frac abs(pull)>3 | sum eff ratio |",
              "|---|---|---|---|---|---|---|---|"]
    for t in EFF_TYPES:
        rat = ratio_with_jk(acc, t)
        g_tot = ROOT.TGraphErrors(len(pos_m))
        g_tot.SetName("g_ratio_vs_pos_" + t)
        g_tot.SetTitle("%s: #Sigma#varepsilon(pos)/#Sigma#varepsilon(0);ND position [m];ratio" % t)
        for ip, p in enumerate(pos_m):
            d = acc.delta[t][:, ip]
            s = acc.sigma[t][:, ip]
            ok = np.isfinite(d)
            pull = np.where(s[ok] > 0, d[ok] / np.where(s[ok] > 0, s[ok], 1.), 0.)
            r, e = rat["total"][0][ip], rat["total"][1][ip]
            g_tot.SetPoint(ip, p, r)
            g_tot.SetPointError(ip, 0., e)
            if ip == 0:
                continue
            lines.append("| %s | %g | %+.4f | %.4f | %+.2f | %.2f | %.3f | %.4f +- %.4f |" % (
                t, p, d[ok].mean(), d[ok].std(), pull.mean(), pull.std(),
                np.mean(np.abs(pull) > 3), r, e))
            h = ROOT.TH1D("h_delta_%s_pos%d" % (t, ip),
                          "%s, %g m;#varepsilon(pos)-#varepsilon(0);entries" % (t, p), 200, -0.5, 0.5)
            hp = ROOT.TH1D("h_pull_%s_pos%d" % (t, ip),
                           "%s, %g m;pull;entries" % (t, p), 200, -20, 20)
            for x in d[ok]:
                h.Fill(x)
            for x in pull:
                hp.Fill(x)
            h.Write(); hp.Write(); keep += [h, hp]
        g_tot.Write(); keep.append(g_tot)
        c.Clear(); g_tot.SetMarkerStyle(20); g_tot.Draw("AP"); c.Print(pdf)
        # ratio vs E_nu per position
        c.Clear()
        mg = ROOT.TMultiGraph("mg_ratio_vs_enu_" + t,
                              "%s: #Sigma#varepsilon(pos)/#Sigma#varepsilon(0);E_{#nu} [GeV];ratio" % t)
        leg = ROOT.TLegend(0.7, 0.7, 0.9, 0.9)
        for ip, p in enumerate(pos_m):
            if ip == 0:
                continue
            g = ROOT.TGraphErrors(nE)
            g.SetName("g_ratio_vs_enu_%s_pos%d" % (t, ip))
            for b in range(nE):
                g.SetPoint(b, 0.5 * (ENU_EDGES[b] + ENU_EDGES[b + 1]), rat["enu"][0][ip, b])
                g.SetPointError(b, 0.5 * (ENU_EDGES[b + 1] - ENU_EDGES[b]), rat["enu"][1][ip, b])
            g.SetMarkerStyle(20 + ip); g.SetMarkerColor(ip + 1); g.SetLineColor(ip + 1)
            g.Write(); mg.Add(g); leg.AddEntry(g, "%g m" % p, "lp"); keep.append(g)
        mg.Draw("AP"); leg.Draw(); c.Print(pdf); keep += [mg, leg]
    lines += ["", "Ratio errors are throw (jackknife) errors only: the events are the same at all positions.", ""]

    # ---- C. number of throws ----------------------------------------------
    lines += ["## C. Number of throws (pooled over positions and vtx_x)", "",
              "| eff | throws k | RMS spread | binomial expect. | mean bias | frac empty-pass subsets | max rel. spread of eff-weighted E_nu spectrum | of 1/eff-weighted |",
              "|---|---|---|---|---|---|---|---|"]
    for t in EFF_TYPES:
        g_sp = ROOT.TGraph(); g_sp.SetName("g_spread_vs_k_" + t)
        g_sp.SetTitle("%s: throw spread of #varepsilon;throws k;RMS spread" % t)
        g_ex = ROOT.TGraph(); g_ex.SetName("g_spread_expect_vs_k_" + t)
        g_zero = ROOT.TGraph(); g_zero.SetName("g_zero_frac_vs_k_" + t)
        g_zero.SetTitle("%s: subsets with no passing throw;throws k;fraction" % t)
        for m in GROUP_SIZES:
            a = acc.c[t][m]
            k = 64 * m
            spread = np.sqrt(a["var"] / a["n_var"]) if a["n_var"] else np.nan
            expect = np.sqrt(a["var_exp"] / a["n_var"]) if a["n_var"] else np.nan
            bias = a["bias"] / a["n"] if a["n"] else np.nan
            zero = a["zero"] / a["n_groups"] if a["n_groups"] else np.nan

            def rel_spread(spec):
                if spec.shape[0] < 2:
                    return np.nan
                mean = spec.mean(0)
                return np.nanmax(safe_div(spec.std(0, ddof=1), mean))
            rs, rsi = rel_spread(a["spec"]), rel_spread(a["spec_inv"])
            if np.isfinite(spread):
                g_sp.SetPoint(g_sp.GetN(), k, spread)
                g_ex.SetPoint(g_ex.GetN(), k, expect)
            g_zero.SetPoint(g_zero.GetN(), k, zero)
            lines.append("| %s | %d | %.4f | %.4f | %+.5f | %.4f | %.4f | %.4f |" % (
                t, k, spread, expect, bias, zero, rs, rsi))
        for g in (g_sp, g_ex, g_zero):
            g.Write(); keep.append(g)
        c.Clear(); c.SetLogx(1); c.SetLogy(1)
        g_sp.SetMarkerStyle(20); g_sp.Draw("APL")
        g_ex.SetLineStyle(2); g_ex.SetLineColor(2); g_ex.Draw("L")
        c.Print(pdf)
        c.Clear(); c.SetLogy(0); g_zero.SetMarkerStyle(20); g_zero.Draw("APL"); c.Print(pdf); c.SetLogx(0)
    lines += ["", "Spread: RMS over disjoint subsets of k throws (needs at least 2 subsets, so not for k = 4096).",
              "Spectrum spread: largest relative RMS over subsets among the E_nu bins.", ""]

    # ---- D. seed check ------------------------------------------------------
    if any(len(acc.seed_pull[t]) for t in EFF_TYPES):
        lines += ["## D. Seed check: on-axis efficiency vs independent run", "",
                  "| eff | entries | mean delta | mean pull | RMS pull |", "|---|---|---|---|---|"]
        for t in EFF_TYPES:
            p, d = acc.seed_pull[t], acc.seed_delta[t]
            if not len(p):
                continue
            h = ROOT.TH1D("h_seed_pull_" + t, "seed check %s;pull;entries" % t, 100, -10, 10)
            for x in p:
                h.Fill(x)
            h.Write(); keep.append(h)
            c.Clear(); h.Draw(); c.Print(pdf)
            lines.append("| %s | %d | %+.5f | %+.3f | %.3f |" % (t, len(p), d.mean(), p.mean(), p.std()))
        lines += ["", "Pull uses sqrt(2) x the jackknife error of this run for the difference of two independent runs.",
                  "The error has a floor: the binomial error with no passes, sqrt(p(1-p)/N) with p = 0.5/(N+1)",
                  "(~1.8e-4 for 4000 throws). It only matters for efficiencies near 0 or 1.", ""]

    c.Print(pdf + "]")
    rf.Close()
    with open(os.path.join(outdir, "summary.md"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--step1-dir", required=True)
    ap.add_argument("--step2-dir", required=True)
    ap.add_argument("--ref-pairs", help="lines: <study step 2 basename> <reference step 2 path>")
    ap.add_argument("--out", default="output_study_oa")
    ap.add_argument("--max-files", type=int, default=0)
    args = ap.parse_args(argv)

    ref_map = {}
    if args.ref_pairs:
        with open(args.ref_pairs) as f:
            for line in f:
                if line.strip() and not line.startswith("#"):
                    a, b = line.split()
                    ref_map[a] = b
    step2 = sorted(glob.glob(os.path.join(args.step2_dir, "*_MuCombinedEff.root")))
    if args.max_files:
        step2 = step2[:args.max_files]
    acc = Accumulator()
    for f2 in step2:
        f1 = os.path.join(args.step1_dir, os.path.basename(f2)[:-len("_MuCombinedEff.root")] + ".root")
        if not os.path.exists(f1):
            print("no step 1 partner for %s, skipped" % f2, file=sys.stderr)
            continue
        d = read_pair(f1, f2)
        if d is None:
            continue
        ref = None
        if os.path.basename(f2) in ref_map:
            ref = read_ref(ref_map[os.path.basename(f2)], len(d["enu"]))
        acc.add(d, ref)
        print("read %s: %d events" % (os.path.basename(f2), len(d["enu"])))
    if acc.n_files == 0:
        raise SystemExit("no input pairs found")
    acc.finish()
    write_outputs(acc, args.out)


if __name__ == "__main__":
    main()
