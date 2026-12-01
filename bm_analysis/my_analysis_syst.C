#include <iostream>

#include "duneanaobj/StandardRecord/Proxy/SRProxy.h"
#include "duneanaobj/StandardRecord/Navigate.h"

#include "CAFAna/Core/SpectrumLoader.h"
#include "CAFAna/Core/Spectrum.h"
#include "CAFAna/Core/Binning.h"
#include "CAFAna/Core/Var.h"
#include "CAFAna/Core/Cut.h"
#include "CAFAna/Core/HistAxis.h"
#include "CAFAna/Core/ISyst.h"
#include "CAFAna/Core/Multiverse.h"
#include "CAFAna/Core/EnsembleSpectrum.h"
#include "TGraphAsymmErrors.h"

#include "TFile.h"
#include "TTree.h"
#include "TCanvas.h"
#include "TH1.h"
#include "TH2.h"
#include "TLegend.h"
#include "TRatioPlot.h"
#include "TStyle.h"
#include "TLine.h"
#include "TMath.h"
#include "TROOT.h"

#include <iomanip>
#include <cmath>
#include <fstream>
#include <set>
#include <csignal>

#include "/exp/dune/app/users/gsantoni/beam_monitoring/duneanasel/duneanasel/nd/sand/geometry.h"
#include "/exp/dune/app/users/gsantoni/beam_monitoring/duneanasel/duneanasel/nd/sand/physical_cuts.h"
#include "/exp/dune/app/users/gsantoni/beam_monitoring/duneanasel/duneanasel/nd/sand/truth.h"

using namespace ana;

// parameter index in gl.wgts.flux_params, taken by matching the name

#include <fstream>
#include <iostream>
#include <map>
#include <string>

int FluxParamIndex(const std::string& fname,
                   const std::string& param_name) {

  static std::map<std::string, std::map<std::string, int>> cache;

  // read the json file the first time and store the parameter indices in a map
  if (!cache.count(fname)) {
    std::ifstream file(fname);

    if (!file.is_open()) {
      std::cerr << "Cannot open " << fname << std::endl;
      return -1;
    }

    auto& indices = cache[fname];
    std::string line;
    std::string name;
    while (std::getline(file, line)) {
      if (line.find("\": {") != std::string::npos) {
        size_t start = line.find('"') + 1;
        size_t end = line.find('"', start);
        name = line.substr(start, end - start);
      }
      else if (line.find("\"id\"") != std::string::npos) {
        int id;
        size_t pos = line.find(':');
        id = std::stoi(line.substr(pos + 1));
        indices[name] = id - 3000;
      }
    }
  }

  // each time the function is called, look up the parameter index in the cached map
  const auto& indices = cache.at(fname);
  auto it = indices.find(param_name);

  return (it != indices.end()) ? it->second : -1;
}

// reco -> true matching: true interaction linked to a reco interaction (nullptr if none)
const caf::SRTrueInteractionProxy* MatchedTruth(const caf::SRInteractionProxy* ixn) {
  if (ixn->truth.empty()) return nullptr;
  const caf::SRProxy* top = ixn->Ancestor<caf::SRProxy>();
  if (!top) return nullptr;
  return caf::FindInteraction(top->mc, ixn->truth[0]);
}

class FluxDialSyst : public ISyst {
  public:
    FluxDialSyst(const std::string& shortName, const std::string& longName, int idx) : ISyst(shortName, longName), fIdx(idx) {};
    
    void Shift(double sigma, caf::SRInteractionProxy* ixn,
           double& weight) const override {

      static std::set<double> printed;

      if (printed.insert(sigma).second) {
          std::cout << "FluxDialSyst: sigma = " << sigma << std::endl;
      }

      if (fIdx < 0) {
          std::cerr << "Error: Invalid flux parameter index." << std::endl;
          return;
      }

      const caf::SRTrueInteractionProxy* nu = MatchedTruth(ixn);
      if (!nu) {
          std::cerr << "Error: Could not find matching true interaction." << std::endl;
          return;
      }

      const auto& w = nu->flux_systs[fIdx].weights;
      // take the weight corresponding to the nominal value (w[0]) and apply the shift based on sigma
      weight *= w[0] + sigma * (w[1] - w[0]);

    }
  private:
    int fIdx;
};

// true quantities of the matched true interaction, filled from reco interactions
const Var kMatchedTrueNuEnergy([](const caf::SRInteractionProxy* ixn) -> double {
  const auto* nu = MatchedTruth(ixn); return double(nu->E); });
const Var kMatchedTrueXVertex([](const caf::SRInteractionProxy* ixn) -> double {
  const auto* nu = MatchedTruth(ixn); return double(nu->vtx.x); });
const Var kMatchedTrueZVertex([](const caf::SRInteractionProxy* ixn) -> double {
  const auto* nu = MatchedTruth(ixn); return double(nu->vtx.z); });

const Var kRecoNuEnergy = SIMPLEVAR(Enu.calo);
const Var kRecoXVertex = SIMPLEVAR(vtx.x);
const Var kRecoYVertex = SIMPLEVAR(vtx.y);
const Var kRecoZVertex = SIMPLEVAR(vtx.z);

const RecoPartVar kRecoParticleEnergy = SIMPLEPARTVAR(E);
const RecoPartVar kRecoParticleMomentum([](const caf::SRRecoParticleProxy* recopart)
                  {
                    double p = 0.;
                    p = std::sqrt( (recopart->p.x * recopart->p.x) + (recopart->p.y * recopart->p.y) + (recopart->p.z * recopart->p.z));
                    return p;
                  });

// cuts
const Cut kMatchedNuMuCC([](const caf::SRInteractionProxy* recoint) {
          const auto* nu = MatchedTruth(recoint);
          return nu && isNuMuCC(nu);});
const Cut kTrue_SANDFV([](const caf::SRInteractionProxy* recoint) {
          const auto* nu = MatchedTruth(recoint);
          return nu && inSANDFV(nu);});

const Cut kNuMuCC([](const caf::SRInteractionProxy* recoint) { return HasSandParticles(recoint) && NPrimaryMuons(recoint) == 1;} );
const Cut kNuMuCC_SAND_FV([](const caf::SRInteractionProxy* recoint) { return HasSandParticles(recoint) && NPrimaryMuons(recoint) == 1 && inSANDFV(recoint);} );
const Cut kNuMuCC_SAND_FV_Matched = kMatchedNuMuCC && kTrue_SANDFV;
const RecoPartCut kIsRecoMuon([](const caf::SRRecoParticleProxy* recopart) { return recopart->primary == 1 && abs(recopart->pdg) == 13; });


// ======================================================================
// Helpers for the comparison: varied sample vs reweighted nominal
// ======================================================================

// histograms for one variable
struct CompHists {
  TH1* n = nullptr;          // nominal
  TH1* v = nullptr;          // varied, scaled to the nominal POT
  std::vector<TH1*> us;      // shifted universes (us[0] = universe 1 = -1 sigma)
  TH1* r_v = nullptr;        // varied / nominal: stat. errors of both samples
  std::vector<TH1*> r_us;    // universe / nominal: no errors (same events as nominal)
  TH1* band_u = nullptr;     // universe 1 / nominal with the EXPECTED stat. error of varied/nominal under H1
};

// build nominal, varied, the first nUnivToShow shifted universes and their ratios to nominal
// note: ToTH1 already sets the stat. errors correctly when scaling to pot (err = s * sqrt(N_raw))
CompHists MakeCompHists(const std::string& tag, const EnsembleSpectrum& ens, const Spectrum& varied,
                        double pot, unsigned int nUnivToShow)
{
  CompHists c;

  c.n = ens.Nominal().ToTH1(pot, kBlack);
  c.n->SetName(("h_nom_" + tag).c_str());
  c.n->SetLineColor(kBlack);
  c.n->SetLineWidth(1);

  c.v = varied.ToTH1(pot, kRed);
  c.v->SetName(("h_varied_" + tag).c_str());
  c.v->SetLineColor(kRed);
  c.v->SetLineWidth(1);

  const std::vector<int> univ_colors = {kBlue + 1, kGreen + 2}; // -1 sigma, +1 sigma
  for (unsigned int i = 1; i <= nUnivToShow && i < ens.NUniverses(); ++i) {
    const int col = univ_colors[(i - 1) % univ_colors.size()];
    TH1* h = ens.Universe(i).ToTH1(pot, col);
    h->SetName(Form("h_univ%u_%s", i, tag.c_str()));
    h->SetLineColor(col);
    h->SetLineWidth(1);
    c.us.push_back(h);
  }

  // varied / nominal (different samples -> keep the propagated stat. errors)
  c.r_v = (TH1*)c.v->Clone(("ratio_varied_" + tag).c_str());
  c.r_v->Divide(c.n);
  c.r_v->SetMarkerStyle(20);
  c.r_v->SetMarkerSize(0.8);
  c.r_v->SetMarkerColor(kRed + 1);
  c.r_v->SetLineColor(kRed + 1);

  // universe / nominal: same events as nominal, so the statistical errors are
  // fully correlated -> points only, no error bars
  for (auto* h : c.us) {
    TH1* r = (TH1*)h->Clone(Form("ratio_%s", h->GetName()));
    r->Divide(c.n);
    for (int b = 1; b <= r->GetNbinsX(); ++b) r->SetBinError(b, 0);
    r->SetMarkerStyle(21);
    r->SetMarkerSize(0.8);
    r->SetMarkerColor(h->GetLineColor());
    r->SetLineColor(h->GetLineColor());
    c.r_us.push_back(r);
  }

  // expected stat. band under H1: if the varied sample were exactly the nominal reweighted
  // at -1 sigma, varied/nominal would scatter around universe1/nominal with this error.
  //   expected varied counts at `pot` = u  ->  raw counts = u / s_v,  s_v = pot / POT_varied
  //   rel. error^2 = s_v / u (varied, Poisson on the raw counts) + (sigma_n / n)^2 (nominal)
  if (!c.us.empty()) {
    const TH1* h_u = c.us[0];
    const double s_v = pot / varied.POT();
    c.band_u = (TH1*)c.r_us[0]->Clone(("band_h1_" + tag).c_str());
    for (int b = 1; b <= c.band_u->GetNbinsX(); ++b) {
      const double u = h_u->GetBinContent(b), n = c.n->GetBinContent(b);
      if (u <= 0 || n <= 0) { c.band_u->SetBinContent(b, 0); c.band_u->SetBinError(b, 0); continue; }
      const double rel_n = c.n->GetBinError(b) / n;
      c.band_u->SetBinError(b, c.band_u->GetBinContent(b) * std::sqrt(s_v / u + rel_n * rel_n));
    }
    c.band_u->SetFillColorAlpha(kBlue - 9, 0.5);
    c.band_u->SetLineColor(kBlue - 9);
    c.band_u->SetMarkerSize(0);
  }

  return c;
}

// chi2 of the ratio r_v against a model ratio, on bins [bmin, bmax]
//   errors = stat. errors of r_v (event statistics of both samples; beam-sim stat. NOT included)
//   model = nullptr -> ratio = 1 (no effect); scale -> area normalisation of the varied sample
//   bins with empty nominal are skipped
double Chi2Range(const char* label, const TH1* r_v, const TH1* h_n, const TH1* model,
                 double scale, bool normalised, int bmin, int bmax)
{
  double c = 0; int n = 0;
  for (int b = bmin; b <= bmax; ++b) {
    const double e = scale * r_v->GetBinError(b);
    if (e <= 0 || h_n->GetBinContent(b) <= 0) continue;
    const double m = model ? model->GetBinContent(b) : 1.;
    const double d = scale * r_v->GetBinContent(b) - m;
    c += d * d / (e * e); ++n;
  }
  if (normalised) --n;   // area normalisation uses up one degree of freedom
  std::cout << std::left << std::setw(42) << label
            << " chi2/ndf = " << std::setw(8) << c << " / " << n
            << "   p = " << TMath::Prob(c, n) << "\n";
  return c;
}

// the four tests (H0 / H1, full / shape only) + Delta chi2, in the range [xmin, xmax] of the variable
void Chi2Tests(const std::string& title, const CompHists& c, double xmin, double xmax, const std::string& unit)
{
  if (c.us.empty()) {
    std::cerr << "Chi2Tests(" << title << "): no shifted universe available" << std::endl;
    return;
  }
  const TH1* h_u = c.us[0];     // universe 1 = -1 sigma
  const TH1* r_u = c.r_us[0];

  // bins whose centre is inside [xmin, xmax]
  const int bmin = c.n->GetXaxis()->FindBin(xmin + 1e-6);
  const int bmax = c.n->GetXaxis()->FindBin(xmax - 1e-6);

  // shape only: normalise using the totals INSIDE the range
  const double area   = c.n->Integral(bmin, bmax) / c.v->Integral(bmin, bmax);   // varied -> nominal area
  const double area_u = h_u->Integral(bmin, bmax) / c.v->Integral(bmin, bmax);   // varied -> -1 sigma area

  std::cout << "\nChi2 tests on varied/nominal, " << title << ", "
            << xmin << " - " << xmax << " " << unit << " (bins " << bmin << "-" << bmax << "):\n";
  const double c0  = Chi2Range("H0: no effect (ratio = 1)",          c.r_v, c.n, nullptr, 1.,     false, bmin, bmax);
  const double c1  = Chi2Range("H1: -1 sigma reweight (universe 1)", c.r_v, c.n, r_u,     1.,     false, bmin, bmax);
  const double c0s = Chi2Range("H0, shape only (area normalised)",   c.r_v, c.n, nullptr, area,   true,  bmin, bmax);
  const double c1s = Chi2Range("H1, shape only (area normalised)",   c.r_v, c.n, r_u,     area_u, true,  bmin, bmax);
  std::cout << "Delta chi2 (H0 - H1): full = " << c0 - c1
            << " (~" << std::sqrt(std::max(0., c0 - c1)) << " sigma)"
            << ",  shape only = " << c0s - c1s
            << " (~" << std::sqrt(std::max(0., c0s - c1s)) << " sigma)\n" << std::endl;
}

// axis style in PIXELS (font precision 3), so that text has the same size in pads of different height
void SetPixelAxisStyle(TH1* h, int label = 16, int title = 18)
{
  for (TAxis* a : {h->GetXaxis(), h->GetYaxis()}) {
    a->SetLabelFont(43); a->SetLabelSize(label);
    a->SetTitleFont(43); a->SetTitleSize(title);
  }
}

// three pads:
//   upper: nominal, universes, varied
//   middle: ratios to nominal + expected stat. band under H1
//   lower: pulls of varied/nominal w.r.t. H1, (r_v - r_u) / sigma_band
void PlotWithRatio(const std::string& tag, CompHists& c, const std::string& xtitle, const std::string& outfile,
                   double rmin = 0.9, double rmax = 1.1)
{
  // batch mode while the canvas exists: otherwise ROOT shrinks the window to the screen height
  // and the saved PNG is cropped at the bottom (x-axis title of the pull pad lost)
  const bool wasBatch = gROOT->IsBatch();
  gROOT->SetBatch(kTRUE);
  auto canv = std::make_unique<TCanvas>(("c_" + tag).c_str(), ("c_" + tag).c_str(), 800, 1000);
  auto pu = new TPad(("pu_" + tag).c_str(), "", 0, 0.45, 1, 1.00);
  auto pm = new TPad(("pm_" + tag).c_str(), "", 0, 0.25, 1, 0.45);
  auto pp = new TPad(("pp_" + tag).c_str(), "", 0, 0.00, 1, 0.25);
  for (auto* p : {pu, pm, pp}) { p->SetLeftMargin(0.13); p->SetRightMargin(0.04); }
  pu->SetBottomMargin(0.02);
  pm->SetTopMargin(0.03); pm->SetBottomMargin(0.03);
  pp->SetTopMargin(0.03); pp->SetBottomMargin(0.35);
  pu->Draw(); pm->Draw(); pp->Draw();

  const double xlo = c.n->GetXaxis()->GetXmin(), xhi = c.n->GetXaxis()->GetXmax();

  // ---- upper pad
  pu->cd();
  for (TH1* h : {c.n, c.v}) h->SetLineWidth(2);
  for (auto* h : c.us) h->SetLineWidth(2);
  double ymax = std::max(c.n->GetMaximum(), c.v->GetMaximum());
  for (auto* h : c.us) ymax = std::max(ymax, h->GetMaximum());
  c.n->SetMaximum(ymax * 1.3);
  c.n->SetMinimum(0);
  SetPixelAxisStyle(c.n);
  c.n->GetXaxis()->SetLabelSize(0);
  c.n->GetXaxis()->SetTitleSize(0);
  c.n->GetYaxis()->SetTitle("Events");
  c.n->GetYaxis()->SetTitleOffset(1.8);

  c.n->Draw("HIST");
  for (auto* h : c.us) h->Draw("HIST SAME");
  c.n->Draw("HIST SAME");   // redraw so nominal is on top
  c.v->Draw("HIST SAME");

  const std::vector<double> universe_sigma = {0., -1., +1.};
  auto leg = std::make_unique<TLegend>(0.50, 0.55, 0.94, 0.90);
  leg->SetBorderSize(0);
  leg->SetFillStyle(0);
  leg->SetTextFont(43);
  leg->SetTextSize(17);
  leg->AddEntry(c.n, Form("Nominal (%.0f)", c.n->Integral()), "l");
  leg->AddEntry(c.v, Form("Varied, horn current neg (%.0f)", c.v->Integral()), "l");
  for (unsigned int i = 1; i <= c.us.size(); ++i)
    leg->AddEntry(c.us[i - 1], Form("Universe %u (%+.0f#sigma, %.0f)", i, universe_sigma[i], c.us[i - 1]->Integral()), "l");
  if (c.band_u) leg->AddEntry(c.band_u, "Expected stat. #pm1#sigma under H1", "f");
  leg->Draw();

  // ---- middle pad: ratios + band + line at 1
  pm->cd();
  TH1* frame = (TH1*)c.n->Clone(("frame_ratio_" + tag).c_str());
  frame->Reset();
  frame->SetMinimum(rmin);
  frame->SetMaximum(rmax);
  SetPixelAxisStyle(frame);
  frame->GetXaxis()->SetLabelSize(0);
  frame->GetXaxis()->SetTitleSize(0);
  frame->GetYaxis()->SetTitle("Ratio to nominal");
  frame->GetYaxis()->SetTitleOffset(1.8);
  frame->GetYaxis()->SetNdivisions(505);
  frame->Draw("AXIS");

  if (c.band_u) {
    c.band_u->SetFillColorAlpha(kBlue - 9, 0.30);   // lighter, so line and points stay visible
    c.band_u->Draw("E2 SAME");                      // drawn first (behind everything)
  }
  auto l1 = std::make_unique<TLine>(xlo, 1., xhi, 1.);
  l1->SetLineStyle(2);
  l1->Draw();                                       // on top of the band
  for (auto* r : c.r_us) r->Draw("P SAME");         // markers only
  c.r_v->Draw("E1 X0 SAME");                        // markers + vertical stat. error, no x bar

  // ---- lower pad: pulls w.r.t. H1
  pp->cd();
  TH1* pframe = (TH1*)c.n->Clone(("frame_pull_" + tag).c_str());
  pframe->Reset();
  pframe->SetMinimum(-4.5);
  pframe->SetMaximum(4.5);
  SetPixelAxisStyle(pframe);
  pframe->GetXaxis()->SetTitle(xtitle.c_str());
  pframe->GetXaxis()->SetTitleOffset(1.7);
  pframe->GetYaxis()->SetTitle("Pull vs H1");
  pframe->GetYaxis()->SetTitleOffset(1.8);
  pframe->GetYaxis()->SetNdivisions(505);
  pframe->Draw("AXIS");

  auto l0  = std::make_unique<TLine>(xlo,  0., xhi,  0.);
  auto lp2 = std::make_unique<TLine>(xlo,  2., xhi,  2.);
  auto lm2 = std::make_unique<TLine>(xlo, -2., xhi, -2.);
  l0->SetLineStyle(2);
  for (auto* l : {lp2.get(), lm2.get()}) { l->SetLineStyle(3); l->SetLineColor(kGray + 2); }
  for (auto* l : {l0.get(), lp2.get(), lm2.get()}) l->Draw();

  // only bins with a band (empty bins are not drawn, instead of showing up as pull = 0)
  auto pull = new TGraph();
  pull->SetName(("pull_h1_" + tag).c_str());
  if (c.band_u) {
    for (int b = 1; b <= c.band_u->GetNbinsX(); ++b) {
      const double s = c.band_u->GetBinError(b);
      if (s <= 0) continue;
      pull->SetPoint(pull->GetN(), c.band_u->GetBinCenter(b),
                     (c.r_v->GetBinContent(b) - c.band_u->GetBinContent(b)) / s);
    }
  }
  pull->SetMarkerStyle(20);
  pull->SetMarkerSize(0.8);
  pull->SetMarkerColor(kRed + 1);
  if (pull->GetN() > 0) pull->Draw("P SAME");

  canv->Update();
  canv->SaveAs(outfile.c_str());
  canv.reset();               // delete the canvas before restoring the batch state
  gROOT->SetBatch(wasBatch);
}


void my_analysis_syst()
{
  // TRint (created by cafe) installs a SIGWINCH handler that calls setenv()/malloc
  // inside the signal handler: resizing the terminal while the loader is filling
  // can deadlock the process on the malloc lock. Restore the default (ignore).
  std::signal(SIGWINCH, SIG_DFL);

  // const std::string fname_n = "/pnfs/dune/persistent/users/gsantoni/beam_monitoring/data/fast_reco/nominal/sand_events_nominal_FHC.caffluxsyst.sand.full.sandstt1.0000001.CAF.flat.root";
  const std::string fname_n = "/pnfs/dune/persistent/users/gsantoni/beam_monitoring/data/sandreco_v1.2.1/nominal/CAF_fluxsyst.flat/0000000/*.root";
  const std::string fname_v = "/pnfs/dune/persistent/users/gsantoni/beam_monitoring/data/sandreco_v1.2.1/horn_current_neg/CAF.flat/0000000/*.root";
  
  // extrapolate the index of the systematics
  const std::string syst_name = "HornCurrent";
  const std::string json_file = "/exp/dune/app/users/gsantoni/beam_monitoring/lblpwgtools/bm_analysis/flux_systs.json";
  const int idx = FluxParamIndex(json_file, syst_name);
  if (idx < 0) {
    std::cerr << "Error: " << syst_name << " parameter not found in flux_params." << std::endl;
    return;
  }
  std::cout << syst_name << " parameter index: " << idx << std::endl;

  // build the systematics object in CAFAna
  const FluxDialSyst* kHornCurrentSyst = new FluxDialSyst("HornCurrent", "Horn Current", idx);
  std::vector<const ISyst*> systs = {kHornCurrentSyst};
  const Multiverse& cross = Multiverse::Hypercross(systs, 1);

  SpectrumLoader loader_n(fname_n);
  SpectrumLoader loader_v(fname_v);

  // truth (matched to the selected reco interactions, so the flux syst can be applied)
  const HistAxis axTrueNuEnergy("True Nu Energy (GeV)", Binning::Simple(50,0,20), kMatchedTrueNuEnergy);
  const HistAxis axTrueZVtx("True Nu Z (cm)", Binning::Simple(100,2000,2900), kMatchedTrueZVertex);
  const HistAxis axTrueXVtx("True Nu X (cm)", Binning::Simple(100,-500, 500), kMatchedTrueXVertex);

  // reco
  const HistAxis axRecoNuEnergy("Reco Nu Energy (GeV)", Binning::Simple(50,0,20), kRecoNuEnergy);
  const HistAxis axRecoZVtx("Reco Nu Z (cm)", Binning::Simple(100,2000,2900), kRecoZVertex);
  const HistAxis axRecoXVtx("Reco Nu X (cm)", Binning::Simple(100,-250, 250), kRecoXVertex);
  const RecoPartHistAxis axRecoMuonMomentum("Reco Muon Momentum (GeV)", Binning::Simple(50,0,20), kRecoParticleMomentum);
  const RecoPartHistAxis axRecoMuonEnergy("Reco Muon Energy (GeV)", Binning::Simple(50,0,20), kRecoParticleEnergy);

  // truth (matched)
  EnsembleSpectrum sTrueMuonEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV_Matched].Ensemble(cross), axTrueNuEnergy);
  EnsembleSpectrum sTrueZVertexEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV_Matched].Ensemble(cross), axTrueZVtx);
  EnsembleSpectrum sTrueXVertexEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV_Matched].Ensemble(cross), axTrueXVtx);
  Spectrum sMuonTrueNuEnergyVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV_Matched], axTrueNuEnergy);
  Spectrum sTrueZVertexVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV_Matched], axTrueZVtx);
  Spectrum sTrueXVertexVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV_Matched], axTrueXVtx);

  // reco
  EnsembleSpectrum sMuonEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV].Ensemble(cross), axRecoNuEnergy);
  EnsembleSpectrum sRecoZVertexEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC].Ensemble(cross), axRecoZVtx);
  EnsembleSpectrum sRecoXVertexEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC].Ensemble(cross), axRecoXVtx);
  EnsembleSpectrum sRecoMuonMomentumEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV].Ensemble(cross).RecoParticles(RecoType::kSandreco)[kIsRecoMuon], axRecoMuonMomentum);
  EnsembleSpectrum sRecoMuonEnergyEnsembleX(loader_n.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV].Ensemble(cross).RecoParticles(RecoType::kSandreco)[kIsRecoMuon], axRecoMuonEnergy);
  Spectrum sMuonRecoNuEnergyVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV], axRecoNuEnergy);
  Spectrum sRecoZVertexVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC], axRecoZVtx);
  Spectrum sRecoXVertexVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC], axRecoXVtx);
  Spectrum sRecoMuonMomentumVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV].RecoParticles(RecoType::kSandreco)[kIsRecoMuon], axRecoMuonMomentum);
  Spectrum sRecoMuonEnergyVaried(loader_v.Interactions(RecoType::kSandreco)[kNuMuCC_SAND_FV].RecoParticles(RecoType::kSandreco)[kIsRecoMuon], axRecoMuonEnergy);

  loader_n.Go();
  loader_v.Go();

  const double pot_n = sMuonEnsembleX.POT();
  std::cout << "POT nominal " << pot_n << '\n';
  std::cout << "POT varied " << sMuonRecoNuEnergyVaried.POT() << '\n';

  const auto n_universes = sMuonEnsembleX.NUniverses();
  std::cout<< "nr universes: " << sMuonEnsembleX.NUniverses() << std::endl;

  // merge all spectra from all systematics
  std::vector<ana::Spectrum> specs;
  for (unsigned int i = 0; i < n_universes; ++i) {   // MergeSpectra needs ALL universes of `cross`
    specs.push_back(sMuonEnsembleX.Universe(i));
  }
  auto ensemble = EnsembleSpectrum::MergeSpectra(specs, &cross);

  gStyle->SetOptStat(0);

  // only universe 1 (= -1 sigma) is drawn and tested, to compare with horn_current_neg
  const unsigned int nUnivToShow = 1;

  // truth
  CompHists cE_true = MakeCompHists("enu_true",  sTrueMuonEnsembleX,    sMuonTrueNuEnergyVaried, pot_n, nUnivToShow);
  CompHists cZ_true = MakeCompHists("zvtx_true", sTrueZVertexEnsembleX, sTrueZVertexVaried,      pot_n, nUnivToShow);
  CompHists cX_true = MakeCompHists("xvtx_true", sTrueXVertexEnsembleX, sTrueXVertexVaried,      pot_n, nUnivToShow);


  // reco
  CompHists cE = MakeCompHists("enu",  sMuonEnsembleX,        sMuonRecoNuEnergyVaried, pot_n, nUnivToShow);
  CompHists cZ = MakeCompHists("zvtx", sRecoZVertexEnsembleX, sRecoZVertexVaried,      pot_n, nUnivToShow);
  CompHists cX = MakeCompHists("xvtx", sRecoXVertexEnsembleX, sRecoXVertexVaried,      pot_n, nUnivToShow);
  CompHists cP = MakeCompHists("p", sRecoMuonMomentumEnsembleX, sRecoMuonMomentumVaried,      pot_n, nUnivToShow);
  CompHists cEmu = MakeCompHists("emu", sRecoMuonEnergyEnsembleX, sRecoMuonEnergyVaried,    pot_n, nUnivToShow);

  // TRUTH
  // ---- normalisation check: raw event ratio vs POT ratio (same selection for all variables)
  const double pot_n_true   = sTrueMuonEnsembleX.POT();
  const double pot_v_true   = sMuonTrueNuEnergyVaried.POT();
  const double n_n_raw_true = cE_true.n->Integral();                                   // nominal already at its own POT
  const double n_v_raw_true = sMuonTrueNuEnergyVaried.ToTH1(pot_v_true)->Integral();  // varied at its own POT
  std::cout << "******** TRUE (matched) ********" << '\n';
  std::cout << "\nPOT ratio   varied/nominal = " << pot_v_true / pot_n_true << "\n"
            << "Event ratio varied/nominal = " << n_v_raw_true / n_n_raw_true
            << "  (raw: " << n_v_raw_true << " / " << n_n_raw_true << ")\n"
            << "Events after POT scaling: varied/nominal = " << cE_true.v->Integral() / cE_true.n->Integral() << "\n";

  // RECO
  // ---- normalisation check: raw event ratio vs POT ratio (same selection for all variables)
  const double pot_v   = sMuonRecoNuEnergyVaried.POT();
  const double n_n_raw = cE.n->Integral();                                   // nominal already at its own POT
  const double n_v_raw = sMuonRecoNuEnergyVaried.ToTH1(pot_v)->Integral();  // varied at its own POT
  std::cout << "******** RECO ********" << '\n';
  std::cout << "\nPOT ratio   varied/nominal = " << pot_v / pot_n << "\n"
            << "Event ratio varied/nominal = " << n_v_raw / n_n_raw
            << "  (raw: " << n_v_raw << " / " << n_n_raw << ")\n"
            << "Events after POT scaling: varied/nominal = " << cE.v->Integral() / cE.n->Integral() << "\n";

  // TRUTH
  // ---- chi2 tests
  // energy: sensitive range of the horn-current effect
  Chi2Tests(syst_name + ", true Enu", cE_true, 2., 8., "GeV");
  // vertices: full axis range (no restriction)
  Chi2Tests(syst_name + ", true vtx Z", cZ_true, cZ_true.n->GetXaxis()->GetXmin(), cZ_true.n->GetXaxis()->GetXmax(), "cm");
  Chi2Tests(syst_name + ", true vtx X", cX_true, cX_true.n->GetXaxis()->GetXmin(), cX_true.n->GetXaxis()->GetXmax(), "cm");

  // ---- plots
  PlotWithRatio("enu_true",  cE_true, "True Nu Energy (GeV)", "workspace/systematics/true/energy_true_systs_weights_varied.png");
  PlotWithRatio("zvtx_true", cZ_true, "True Nu Z (cm)",       "workspace/systematics/true/z_true_vertices_systs_weights_varied.png");
  PlotWithRatio("xvtx_true", cX_true, "True Nu X (cm)",       "workspace/systematics/true/x_true_vertices_systs_weights_varied.png");

  // RECO
  // ---- chi2 tests
  // energy: sensitive range of the horn-current effect
  Chi2Tests(syst_name + ", reco Enu", cE, 2., 8., "GeV");
  // falling edge of the focusing peak, where varied/nominal looks slightly deeper than the -1 sigma reweight
  Chi2Tests(syst_name + ", reco Enu (falling edge)", cE, 4., 6., "GeV");
  // vertices: full axis range (no restriction)
  Chi2Tests(syst_name + ", reco vtx Z", cZ, cZ.n->GetXaxis()->GetXmin(), cZ.n->GetXaxis()->GetXmax(), "cm");
  Chi2Tests(syst_name + ", reco vtx X", cX, cX.n->GetXaxis()->GetXmin(), cX.n->GetXaxis()->GetXmax(), "cm");
  Chi2Tests(syst_name + ", reco Muon Momentum", cP, cP.n->GetXaxis()->GetXmin(), cP.n->GetXaxis()->GetXmax(), "GeV");
  Chi2Tests(syst_name + ", reco Muon Energy", cEmu, cEmu.n->GetXaxis()->GetXmin(), cEmu.n->GetXaxis()->GetXmax(), "GeV");

  // ---- plots
  PlotWithRatio("enu",  cE, "Reco Nu Energy (GeV)", "workspace/systematics/error_band/energy_reco_systs_weights_varied.png");
  PlotWithRatio("zvtx", cZ, "Reco Nu Z (cm)",       "workspace/systematics/error_band/z_vertices_systs_weights_varied.png");
  PlotWithRatio("xvtx", cX, "Reco Nu X (cm)",       "workspace/systematics/error_band/x_vertices_systs_weights_varied.png");
  PlotWithRatio("p", cP, "Reco Muon Momentum (GeV)",       "workspace/systematics/error_band/muon_momentum_systs_weights_varied.png");
  PlotWithRatio("emu", cEmu, "Reco Muon Energy (GeV)",      "workspace/systematics/error_band/muon_energy_systs_weights_varied.png");
}



  // // Spazio per tutti gli istogrammi
  // double ymax = h1_n->GetMaximum();
  // for (auto* h : hs) ymax = std::max(ymax, h->GetMaximum());
  // h1_n->SetMaximum(ymax * 1.3);

  // // Disegno + legenda
  // auto leg = std::make_unique<TLegend>(0.65, 0.50, 0.89, 0.89);
  // leg->SetBorderSize(0);
  // leg->AddEntry(h1_n, "Nominal", "l");

  // h1_n->Draw("HIST");
  // for (unsigned int i = 1; i < n_universes; ++i) {
  //   hs[i - 1]->Draw("HIST SAME");
  //   leg->AddEntry(hs[i - 1], Form("Universe %u", i), "l");
  // }
  // leg->Draw();

  // c1_n->SaveAs("workspace/energy_reco_systs.png");

