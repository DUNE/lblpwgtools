
#ifndef POT_SCAN_H
#define POT_SCAN_H

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "TH1.h"
#include "TH1D.h"
#include "TRandom3.h"

#include "CAFAna/Core/Spectrum.h"

namespace potscan{

    struct ScanOpts {
        std::vector<double> pots; // target pot values
        int nToys = 500;          // pseudo-experiments per POT point
        unsigned int seed = 1234; // random seed for pseudo-experiments (reproducible)
        bool runNull = true;      // also run nominal vs nominal (calibration of the tests)
        double alpha = 0.05;      // threshold for the "power" (fraction of toys with p < alpha)
        std::vector<double> pThresholds = {0.05, 0.01}; // POT where the median p (alt) crosses these values
    };

    struct TestResult {
        bool valid = false;
        double pKS = -1, pKSN = -1, pAD = -1;   // pKSN: KS with option "N" (shape + normalization)
        double pChi2 = -1;                      // TH1::Chi2Test, option "UU" (both histograms unweighted)
    };

    // POT at which the median p-value of the alt toys drops below a threshold
    struct Crossing {
        enum Status { kInterpolated, kBelowRange, kNotReached, kNoData };
        double pot = -1;           // kInterpolated: the crossing; kBelowRange: first scan point; kNotReached: last scan point
        Status status = kNoData;
    };

    // result of one POTScan: crossings[test][threshold], tests in the order of testNames
    struct ScanResult {
        std::vector<std::string> testNames = {"KS", "KSN", "AD", "Chi2"};
        std::vector<double> thresholds;
        std::vector<std::vector<Crossing>> crossings;
    };

    constexpr double kPMin = 1e-300;   // floor for p = 0 before taking the log

    // first point where the median p goes below thr; log-log interpolation with the previous point.
    // pts = (pot, median p), any order
    Crossing FindCrossing(std::vector<std::pair<double, double>> pts, double thr){
        Crossing c;
        if (pts.empty()) return c;
        std::sort(pts.begin(), pts.end());
        for (size_t i = 0; i < pts.size(); ++i) {
            if (pts[i].second >= thr) continue;
            if (i == 0) { c.pot = pts[0].first; c.status = Crossing::kBelowRange; return c; }
            const double x0 = std::log(pts[i - 1].first), x1 = std::log(pts[i].first);
            const double y0 = std::log(std::max(pts[i - 1].second, kPMin));
            const double y1 = std::log(std::max(pts[i].second, kPMin));
            c.pot = std::exp(x0 + (std::log(thr) - y0) * (x1 - x0) / (y1 - y0));
            c.status = Crossing::kInterpolated;
            return c;
        }
        c.pot = pts.back().first;
        c.status = Crossing::kNotReached;
        return c;
    }

    // e.g. "1.23e+17", "< 1.00e+15 (below scan range)", "> 7.13e+18 (not reached)"
    std::string FormatCrossing(const Crossing& c){
        if (c.status == Crossing::kNoData) return "no data";
        const std::string v = Form("%.2e", c.pot);
        if (c.status == Crossing::kBelowRange) return "< " + v + " (below scan range)";
        if (c.status == Crossing::kNotReached) return "> " + v + " (not reached)";
        return v;
    }

    // column widths of the output text files
    constexpr int kWType = 5, kWInt = 7, kWNum = 12;

    static int gHistId = 0;

    // expected histogram at the given POT (CAFAna does the rescaling pot / spectrum POT)
    TH1D* MakeExpected(double pot, const ana::Spectrum& spec){
        TH1D* h_scaled = spec.ToTH1(pot);
        h_scaled->SetName(Form("potscan_exp_%d", ++gHistId));
        return h_scaled;
    }

    // independent Poisson fluctuation of each bin (under/overflow included); errors = sqrt(n)
    TH1D* ApplyPoisStats(const TH1* h_exp, TRandom3& rng){
        TH1D* h = (TH1D*)h_exp->Clone(Form("potscan_toy_%d", ++gHistId));
        h->Reset();
        h->Sumw2(kFALSE);       // unweighted histogram, error = sqrt(content)
        const int nb = h->GetNbinsX();
        for(int i = 0; i <= nb + 1; ++i){
            const double mu = h_exp->GetBinContent(i);   // expected value from the template
            h->SetBinContent(i, mu > 0 ? (double)rng.Poisson(mu) : 0.);
        }
        h->SetEntries(h->Integral(0, nb + 1));
        return h;
    }

    // both histograms are Poisson toys (unweighted counts, error = sqrt(n))
    TestResult RunTests(const TH1* h_a, const TH1* h_b){
        TestResult r;
        if (h_a->Integral() <= 0 || h_b->Integral() <= 0) return r;
        r.pKS   = h_a->KolmogorovTest(h_b);
        r.pKSN  = h_a->KolmogorovTest(h_b, "N");   // also compares the total number of events
        r.pAD   = h_a->AndersonDarlingTest(h_b);
        r.pChi2 = h_a->Chi2Test(h_b, "UU");       // homogeneity test: shape only (totals free), ndf = nbins - 1
        r.valid = true;
        return r;
    }

    // by value: sorting must not modify the caller's vector
    double Quantile(std::vector<double> v, double q){
        if (v.empty()) return -1;
        std::sort(v.begin(), v.end());
        const double idx = q * (v.size() - 1);
        const size_t lo = (size_t)std::floor(idx), hi = (size_t)std::ceil(idx);
        return v[lo] + (idx - lo) * (v[hi] - v[lo]);
    }

    double FracBelow(const std::vector<double>& v, double alpha){
        if (v.empty()) return -1;
        return (double)std::count_if(v.begin(), v.end(), [alpha](double p) { return p < alpha; }) / v.size();
    }

    // aligned header: first column left-aligned (type), the others right-aligned
    void WriteHeader(std::ostream& out, const std::vector<std::string>& cols, const std::vector<int>& widths){
        for (size_t i = 0; i < cols.size(); ++i)
            out << (i == 0 ? std::left : std::right) << std::setw(widths[i]) << cols[i] << (i + 1 < cols.size() ? " " : "");
        out << std::right << '\n';
    }

    // one row of the toys file: type pot toy pKS pKSN pAD pChi2
    void WriteToyRow(std::ostream& out, const std::string& type, double pot, int toy, const TestResult& r){
        out << std::left << std::setw(kWType) << type << std::right << std::scientific << std::setprecision(4)
            << ' ' << std::setw(kWNum) << pot << ' ' << std::setw(kWInt) << toy
            << ' ' << std::setw(kWNum) << r.pKS << ' ' << std::setw(kWNum) << r.pKSN
            << ' ' << std::setw(kWNum) << r.pAD << ' ' << std::setw(kWNum) << r.pChi2 << '\n';
    }

    // one summary row: median p-value and power for each test
    void WriteSummaryRow(std::ostream& out, const std::string& type, double pot, double mu_a, double mu_b,
                        const std::vector<TestResult>& res, int nSkip, double alpha){
        std::vector<double> ks, ksn, ad, chi2;
        for (const auto& r : res) {
            ks.push_back(r.pKS); ksn.push_back(r.pKSN); ad.push_back(r.pAD); chi2.push_back(r.pChi2);
        }
        out << std::left << std::setw(kWType) << type << std::right << std::scientific << std::setprecision(4)
            << ' ' << std::setw(kWNum) << pot << ' ' << std::setw(kWNum) << mu_a << ' ' << std::setw(kWNum) << mu_b
            << ' ' << std::setw(kWInt) << res.size() << ' ' << std::setw(kWInt) << nSkip;
        for (const auto* v : {&ks, &ksn, &ad, &chi2})
            out << ' ' << std::setw(kWNum) << Quantile(*v, 0.5) << ' ' << std::setw(kWNum) << FracBelow(*v, alpha);
        out << '\n';
    }

    // generates nToys pseudo-experiments per POT point (nominal and varied both fluctuated),
    // runs KS, KS with option "N", AD and chi2 ("UU") on each and writes (aligned columns):
    //   <outPrefix>_toys.txt    -> one row per toy (type pot toy pKS pKSN pAD pChi2)
    //   <outPrefix>_summary.txt -> one row per (type, POT) with median p-value and power of each test
    //   <outPrefix>_crossings.txt -> POT where the median p (alt) crosses each opt.pThresholds value
    ScanResult POTScan(const ana::Spectrum& s_n, const ana::Spectrum& s_v, const ScanOpts& opt, const std::string& outPrefix){
        ScanResult res;
        res.thresholds = opt.pThresholds;
        std::vector<std::vector<std::pair<double, double>>> medPts(res.testNames.size());   // (pot, median p) per test

        TRandom3 rng(opt.seed);
        const double potMC = std::min(s_n.POT(), s_v.POT());

        std::ofstream ftoys(outPrefix + "_toys.txt");
        std::ofstream fsum(outPrefix + "_summary.txt");
        if (!ftoys || !fsum) {
            std::cerr << "[POTScan] cannot open output files with prefix " << outPrefix << std::endl;
            return res;
        }
        WriteHeader(ftoys, {"type", "pot", "toy", "pKS", "pKSN", "pAD", "pChi2"},
                    {kWType, kWNum, kWInt, kWNum, kWNum, kWNum, kWNum});
        WriteHeader(fsum, {"type", "pot", "mu_n", "mu_v", "nValid", "nSkip",
                           "medKS", "powKS", "medKSN", "powKSN", "medAD", "powAD", "medChi2", "powChi2"},
                    {kWType, kWNum, kWNum, kWNum, kWInt, kWInt, kWNum, kWNum, kWNum, kWNum, kWNum, kWNum, kWNum, kWNum});

        for (double pot : opt.pots) {
            if (pot > potMC * 1.0001)
                std::cerr << "[POTScan] WARNING: POT " << pot << " > MC POT " << potMC
                          << ": the MC template fluctuations are not negligible" << std::endl;

            TH1D* e_n = MakeExpected(pot, s_n);
            TH1D* e_v = MakeExpected(pot, s_v);
            const double mu_n = e_n->Integral(0, e_n->GetNbinsX() + 1);
            const double mu_v = e_v->Integral(0, e_v->GetNbinsX() + 1);

            std::vector<TestResult> alt, null;
            int skipAlt = 0, skipNull = 0;

            for (int t = 0; t < opt.nToys; ++t) {
                // nominal vs varied
                TH1D* t_n = ApplyPoisStats(e_n, rng);
                TH1D* t_v = ApplyPoisStats(e_v, rng);
                const TestResult r = RunTests(t_n, t_v);
                if (r.valid) {
                    alt.push_back(r);
                    WriteToyRow(ftoys, "alt", pot, t, r);
                } else ++skipAlt;
                delete t_n;
                delete t_v;

                // nominal vs nominal (null hypothesis)
                if (opt.runNull) {
                    TH1D* t_a = ApplyPoisStats(e_n, rng);
                    TH1D* t_b = ApplyPoisStats(e_n, rng);
                    const TestResult r0 = RunTests(t_a, t_b);
                    if (r0.valid) {
                        null.push_back(r0);
                        WriteToyRow(ftoys, "null", pot, t, r0);
                    } else ++skipNull;
                    delete t_a;
                    delete t_b;
                }
            }

            WriteSummaryRow(fsum, "alt", pot, mu_n, mu_v, alt, skipAlt, opt.alpha);
            if (opt.runNull) WriteSummaryRow(fsum, "null", pot, mu_n, mu_n, null, skipNull, opt.alpha);

            std::vector<double> ks, ksn, ad, chi2;
            for (const auto& r : alt) {
                ks.push_back(r.pKS); ksn.push_back(r.pKSN); ad.push_back(r.pAD); chi2.push_back(r.pChi2);
            }
            if (!alt.empty()) {
                medPts[0].emplace_back(pot, Quantile(ks, 0.5));
                medPts[1].emplace_back(pot, Quantile(ksn, 0.5));
                medPts[2].emplace_back(pot, Quantile(ad, 0.5));
                medPts[3].emplace_back(pot, Quantile(chi2, 0.5));
            }
            std::cout << std::scientific << std::setprecision(2)
                      << "[POTScan] POT=" << pot << "  <N_n>=" << mu_n << "  <N_v>=" << mu_v
                      << "  valid toys=" << alt.size() << "/" << opt.nToys
                      << "  median p: KS=" << Quantile(ks, 0.5)
                      << "  KS(N)=" << Quantile(ksn, 0.5)
                      << "  AD="   << Quantile(ad, 0.5)
                      << "  chi2=" << Quantile(chi2, 0.5)
                      << std::defaultfloat << std::endl;

            delete e_n;
            delete e_v;
        }

        // POT where the median p-value (nominal vs varied) crosses each threshold
        std::ofstream fcross(outPrefix + "_crossings.txt");
        WriteHeader(fcross, {"test", "p_thr", "pot", "status"}, {kWType, kWNum, kWNum, kWInt});
        const char* statusName[] = {"interp", "below", "notReached", "noData"};
        std::cout << "[POTScan] POT where the median p-value (nominal vs varied) crosses the thresholds:" << std::endl;
        for (size_t t = 0; t < res.testNames.size(); ++t) {
            res.crossings.emplace_back();
            for (double thr : res.thresholds) {
                const Crossing c = FindCrossing(medPts[t], thr);
                res.crossings[t].push_back(c);
                fcross << std::left << std::setw(kWType) << res.testNames[t] << std::right << std::scientific
                       << std::setprecision(4) << ' ' << std::setw(kWNum) << thr << ' ' << std::setw(kWNum) << c.pot
                       << ' ' << std::setw(kWInt) << statusName[c.status] << '\n';
                std::cout << "           " << std::left << std::setw(4) << res.testNames[t] << std::right
                          << "  p = " << std::defaultfloat << thr << "  ->  POT " << FormatCrossing(c) << std::endl;
            }
        }
        return res;
    }

    // table of the crossings of several scans, e.g. one per observable
    void PrintCrossingsTable(const std::vector<std::pair<std::string, ScanResult>>& scans){
        if (scans.empty() || scans[0].second.crossings.empty()) return;
        const auto& tests = scans[0].second.testNames;
        const auto& thrs  = scans[0].second.thresholds;
        size_t wName = 10;
        for (const auto& s : scans) wName = std::max(wName, s.first.size());
        const int wCell = 30;

        std::cout << "\n=== POT needed for median p-value < threshold (nominal vs varied, Poisson toys) ===\n";
        for (size_t k = 0; k < thrs.size(); ++k) {
            std::cout << "\n  p < " << thrs[k] << "\n  " << std::left << std::setw(wName) << "observable";
            for (const auto& t : tests) std::cout << "  " << std::setw(wCell) << t;
            std::cout << '\n';
            for (const auto& s : scans) {
                std::cout << "  " << std::setw(wName) << s.first;
                for (size_t t = 0; t < tests.size(); ++t)
                    std::cout << "  " << std::setw(wCell) << FormatCrossing(s.second.crossings[t][k]);
                std::cout << '\n';
            }
        }
        std::cout << std::right << std::endl;
    }

} // namespace potscan

#endif // POT_SCAN_H
