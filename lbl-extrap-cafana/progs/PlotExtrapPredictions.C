/*
 *  PlotExtrapPredictions.C:
 *
 *    Visualizations of the oscillated FD predictions produced by
 *    MakePredExtrapNumu/MakePredExtrapNue:
 *      1. stacked per-channel reco-energy spectra (signal+background breakdown)
 *      2. oscillated vs. unoscillated total-spectrum comparison
 *      3. RecoReweight/TruthReweight decomposition components for the
 *         primary (survival) channel
 *      4. near-detector/far-detector reweighting objects for the primary channel
 *      5. side-by-side numu & nue total predictions
 *      6. delta_CP sensitivity sweep of the nue-appearance channel
 *
 *  Original author: A. Booth <abooth@fnal.gov>
 *  December 2025
 *
 */

#include "argparse/argparse.hpp"

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TCanvas.h"
#include "TH1.h"
#include "TH2.h"
#include "THStack.h"
#include "TLegend.h"

#ifdef LBL2025_USE_DUNESTYLE
#include "DUNEStyle.h"
#endif

#include "CAFAna/Analysis/CalcsNuFit.h"
#include "CAFAna/Core/LoadFromFile.h"
#include "CAFAna/Core/OscillatableSpectrum.h"
#include "CAFAna/Core/Spectrum.h"
#include "CAFAna/Prediction/IPrediction.h"
#include "CAFAna/Prediction/PredictionExtrap.h"

#include "OscLib/IOscCalc.h"

#include "lbl2025/Util.h"

namespace lbl2025
{
	struct ChannelDef
	{
		std::string key;
		std::string label;
		ana::Flavors::Flavors_t flav;
		ana::Current::Current_t curr;
		ana::Sign::Sign_t sign;
		Color_t color;
	};

	// Full 3-flavor oscillated-channel breakdown; applies to both the numu-
	// and nue-primary extrapolated predictions, since each PredictionExtrap
	// covers the complete set of oscillation channels regardless of which
	// channel was used as the decomposition anchor.
	const std::vector<ChannelDef> kChannels
	{
		{"nue_surv",             "#nu_{e}#rightarrow#nu_{e}",                 ana::Flavors::kNuEToNuE,    ana::Current::kCC, ana::Sign::kNu,     kRed+2},
		{"nue_surv_anti",        "#bar{#nu}_{e}#rightarrow#bar{#nu}_{e}",     ana::Flavors::kNuEToNuE,    ana::Current::kCC, ana::Sign::kAntiNu, kRed-7},
		{"nue_app",              "#nu_{#mu}#rightarrow#nu_{e}",               ana::Flavors::kNuMuToNuE,   ana::Current::kCC, ana::Sign::kNu,     kOrange+7},
		{"nue_app_anti",         "#bar{#nu}_{#mu}#rightarrow#bar{#nu}_{e}",   ana::Flavors::kNuMuToNuE,   ana::Current::kCC, ana::Sign::kAntiNu, kOrange-3},
		{"numu_surv",            "#nu_{#mu}#rightarrow#nu_{#mu}",             ana::Flavors::kNuMuToNuMu,  ana::Current::kCC, ana::Sign::kNu,     kAzure+2},
		{"numu_surv_anti",       "#bar{#nu}_{#mu}#rightarrow#bar{#nu}_{#mu}", ana::Flavors::kNuMuToNuMu,  ana::Current::kCC, ana::Sign::kAntiNu, kBlue+2},
		{"numu_app",             "#nu_{e}#rightarrow#nu_{#mu}",               ana::Flavors::kNuEToNuMu,   ana::Current::kCC, ana::Sign::kNu,     kGreen+2},
		{"numu_app_anti",        "#bar{#nu}_{e}#rightarrow#bar{#nu}_{#mu}",   ana::Flavors::kNuEToNuMu,   ana::Current::kCC, ana::Sign::kAntiNu, kSpring-5},
		{"nutau_from_numu",      "#nu_{#mu}#rightarrow#nu_{#tau}",            ana::Flavors::kNuMuToNuTau, ana::Current::kCC, ana::Sign::kNu,     kViolet+1},
		{"nutau_from_numu_anti", "#bar{#nu}_{#mu}#rightarrow#bar{#nu}_{#tau}",ana::Flavors::kNuMuToNuTau, ana::Current::kCC, ana::Sign::kAntiNu, kViolet-6},
		{"nutau_from_nue",       "#nu_{e}#rightarrow#nu_{#tau}",              ana::Flavors::kNuEToNuTau,  ana::Current::kCC, ana::Sign::kNu,     kMagenta+2},
		{"nutau_from_nue_anti",  "#bar{#nu}_{e}#rightarrow#bar{#nu}_{#tau}",  ana::Flavors::kNuEToNuTau,  ana::Current::kCC, ana::Sign::kAntiNu, kMagenta-9},
		{"nc",                   "NC (#nu)",                                  ana::Flavors::kAll,        ana::Current::kNC, ana::Sign::kNu,     kGray+1},
		{"nc_anti",              "NC (#bar{#nu})",                            ana::Flavors::kAll,        ana::Current::kNC, ana::Sign::kAntiNu, kGray+3},
	};

	// Decomposition component names + plot labels, per primary channel.
	const std::vector<std::pair<std::string, std::string>> kNumuDecompComps
	{
		{"data_comp",     "ND data (reco)"},
		{"nc_tot_comp",   "NC total"},
		{"nue_comp",      "#nu_{e} CC"},
		{"antinue_comp",  "#bar{#nu}_{e} CC"},
		{"numu_comp",     "#nu_{#mu} CC"},
		{"antinumu_comp", "#bar{#nu}_{#mu} CC"},
		{"notnumu_comp",  "Not #nu_{#mu} CC"},
	};

	const std::vector<std::pair<std::string, std::string>> kNueDecompComps
	{
		{"data_comp",     "ND data (reco)"},
		{"nc_tot_comp",   "NC total"},
		{"nc_comp",       "NC (#nu)"},
		{"nc_anti_comp",  "NC (#bar{#nu})"},
		{"nue_comp",      "#nu_{e} CC"},
		{"antinue_comp",  "#bar{#nu}_{e} CC"},
		{"numu_comp",     "#nu_{#mu} CC"},
		{"antinumu_comp", "#bar{#nu}_{#mu} CC"},
		{"notnue_comp",   "Not #nu_{e} CC"},
	};

	//-----------------------------------------------------------------
	// Plot 1: stacked per-channel reco-energy spectra (signal+background)
	void MakeStackedChannelPlot(ana::IPrediction* pred, osc::IOscCalc* calc,
	                             const std::string& title,
	                             const std::string& plotdir, const std::string& fileStub)
	{
		TCanvas c;
		// THStack/TLegend are drawn directly onto the pad, so they must be
		// heap-allocated: TPad's primitive list takes ownership and deletes
		// them on canvas destruction, which would crash on a stack object.
		THStack* stack = new THStack("stack", (title + ";Reconstructed energy (GeV);Events").c_str());
		TLegend* leg = new TLegend(0.60, 0.35, 0.89, 0.89);
		leg->SetBorderSize(0);
		leg->SetFillStyle(0);
		leg->SetTextSize(0.025);

		std::vector<TH1*> hists;
		for (const auto& ch : kChannels)
		{
			ana::Spectrum s = pred->PredictComponent(calc, ch.flav, ch.curr, ch.sign);
			TH1D* h = s.ToTH1(s.POT());
			h->SetDirectory(nullptr);
			h->SetFillColor(ch.color);
			h->SetLineColor(kBlack);
			h->SetLineWidth(1);
			stack->Add(h);
			leg->AddEntry(h, ch.label.c_str(), "f");
			hists.push_back(h);
		}

		stack->Draw("hist");
		leg->Draw();
		SaveCanvas(c, plotdir + "/" + fileStub + "_StackedChannels");

		// Deliberately not deleting the histograms: this is a short-lived
		// batch program, and ROOT's global cleanup bookkeeping (TROOT's
		// list of cleanups, used by THStack/TCanvas to track their
		// contents) gets corrupted by manually deleting objects that may
		// already have been reclaimed by a previously-destructed canvas,
		// causing crashes. Let process exit reclaim the memory instead.
	}

	//-----------------------------------------------------------------
	// Plot 2: oscillated vs. unoscillated total spectrum
	void MakeOscVsUnoscPlot(ana::IPrediction* pred, osc::IOscCalc* calc,
	                         const std::string& title,
	                         const std::string& plotdir, const std::string& fileStub)
	{
		ana::Spectrum sOsc = pred->Predict(calc);
		ana::Spectrum sUnOsc = pred->PredictUnoscillated();

		TH1D* hOsc = sOsc.ToTH1(sOsc.POT());
		TH1D* hUnOsc = sUnOsc.ToTH1(sOsc.POT());
		hOsc->SetDirectory(nullptr);
		hUnOsc->SetDirectory(nullptr);

		hUnOsc->SetLineColor(kBlack);
		hUnOsc->SetLineStyle(kDashed);
		hUnOsc->SetLineWidth(2);
		hOsc->SetLineColor(kRed+1);
		hOsc->SetLineWidth(2);

		hUnOsc->SetTitle((title + ";Reconstructed energy (GeV);Events").c_str());
		hUnOsc->SetMaximum(1.2 * std::max(hUnOsc->GetMaximum(), hOsc->GetMaximum()));

		TCanvas c;
		hUnOsc->Draw("hist");
		hOsc->Draw("hist same");

		TLegend* leg = new TLegend(0.55, 0.75, 0.89, 0.89);
		leg->SetBorderSize(0);
		leg->SetFillStyle(0);
		leg->AddEntry(hUnOsc, "No oscillations", "l");
		leg->AddEntry(hOsc, "Oscillated (NuFit central)", "l");
		leg->Draw();

		SaveCanvas(c, plotdir + "/" + fileStub + "_OscVsUnosc");
		// See MakeStackedChannelPlot: deliberately not deleting histograms.
	}

	//-----------------------------------------------------------------
	// Plot 3: RecoReweight/TruthReweight decomposition components
	void MakeDecompComponentPlot(const std::string& predFile, const std::string& channelDir,
	                              const std::vector<std::pair<std::string, std::string>>& comps,
	                              const std::string& plotdir, const std::string& fileStub)
	{
		static const std::vector<Color_t> kPalette {kBlack, kRed+1, kBlue+1, kGreen+2, kMagenta+1, kOrange+7, kCyan+2, kGray+2, kViolet+1};

		TCanvas c;
		TLegend* leg = new TLegend(0.55, 0.55, 0.89, 0.89);
		leg->SetBorderSize(0);
		leg->SetFillStyle(0);

		std::vector<TH1*> hists;
		double ymax = 0;
		for (size_t i = 0; i < comps.size(); ++i)
		{
			const std::string& comp = comps[i].first;
			const std::string& label = comps[i].second;

			auto s = ana::LoadFromFile<ana::Spectrum>(predFile, "pred/extrap/" + channelDir + "/Decomp/" + comp);
			if (!s)
			{
				std::cerr << "Couldn't load decomposition component '" << comp << "' for channel '" << channelDir << "'\n";
				continue;
			}
			TH1D* h = s->ToTH1(s->POT());
			h->SetDirectory(nullptr);
			h->SetLineColor(kPalette[i % kPalette.size()]);
			h->SetLineWidth(2);
			ymax = std::max(ymax, h->GetMaximum());
			hists.push_back(h);
			leg->AddEntry(h, label.c_str(), "l");
		}

		if (hists.empty())
			return;

		hists[0]->SetMaximum(ymax * 1.2);
		hists[0]->SetTitle((channelDir + " decomposition components;Reconstructed energy (GeV);Events").c_str());
		hists[0]->Draw("hist");
		for (size_t i = 1; i < hists.size(); ++i)
			hists[i]->Draw("hist same");
		leg->Draw();

		SaveCanvas(c, plotdir + "/" + fileStub + "_DecompComponents_" + channelDir);
		// See MakeStackedChannelPlot: deliberately not deleting histograms.
	}

	//-----------------------------------------------------------------
	// Plot 4: near-detector/far-detector reweighting objects (reco-vs-true-like
	// 2D histograms used internally by the TruthReweight extrapolation step)
	void MakeReweightObjPlot(const std::string& predFile, const std::string& channelDir, const std::string& objName,
	                          const std::string& plotdir, const std::string& fileStub)
	{
		auto s = ana::LoadFromFile<ana::OscillatableSpectrum>(predFile, "pred/extrap/" + channelDir + "/" + objName);
		if (!s)
		{
			std::cerr << "Couldn't load '" << objName << "' for channel '" << channelDir << "'\n";
			return;
		}

		TH2D* h2 = s->ToTH2(s->POT());

		TCanvas c;
		c.SetRightMargin(0.15);
		h2->Draw("colz");
		SaveCanvas(c, plotdir + "/" + fileStub + "_" + objName + "_" + channelDir);
		// See MakeStackedChannelPlot: deliberately not deleting histograms.
	}

	//-----------------------------------------------------------------
	// Plot 5: side-by-side numu & nue total predictions
	void MakeCombinedTotalsPlot(ana::IPrediction* predNumu, ana::IPrediction* predNue, osc::IOscCalc* calc,
	                             const std::string& plotdir)
	{
		ana::Spectrum sNumu = predNumu->Predict(calc);
		ana::Spectrum sNue = predNue->Predict(calc);

		TH1D* hNumu = sNumu.ToTH1(sNumu.POT());
		TH1D* hNue = sNue.ToTH1(sNue.POT());
		hNumu->SetDirectory(nullptr);
		hNue->SetDirectory(nullptr);

		hNumu->SetLineColor(kAzure+2);
		hNumu->SetLineWidth(2);
		hNumu->SetTitle("MakePredExtrapNumu total prediction;Reconstructed energy (GeV);Events");

		hNue->SetLineColor(kRed+1);
		hNue->SetLineWidth(2);
		hNue->SetTitle("MakePredExtrapNue total prediction;Reconstructed energy (GeV);Events");

		TCanvas c("c_combined", "", 1200, 600);
		c.Divide(2, 1);
		c.cd(1);
		hNumu->Draw("hist");
		c.cd(2);
		hNue->Draw("hist");

		SaveCanvas(c, plotdir + "/Combined_NumuNue_Totals");
		// See MakeStackedChannelPlot: deliberately not deleting histograms.
	}

	//-----------------------------------------------------------------
	// Plot 6: delta_CP sensitivity sweep of the nue-appearance channel
	void MakeDeltaCPSweepPlot(ana::IPrediction* pred, osc::IOscCalcAdjustable* calc,
	                           const std::string& plotdir, const std::string& fileStub)
	{
		const std::vector<double> dcps {-M_PI / 2, 0.0, M_PI / 2, M_PI};
		const std::vector<std::string> dcpLabels {"#delta_{CP} = -#pi/2", "#delta_{CP} = 0", "#delta_{CP} = +#pi/2", "#delta_{CP} = #pi"};
		const std::vector<Color_t> colors {kBlue+1, kBlack, kRed+1, kGreen+2};

		const double origDcp = calc->GetdCP();

		TCanvas c;
		TLegend* leg = new TLegend(0.55, 0.65, 0.89, 0.89);
		leg->SetBorderSize(0);
		leg->SetFillStyle(0);

		std::vector<TH1*> hists;
		double ymax = 0;
		for (size_t i = 0; i < dcps.size(); ++i)
		{
			calc->SetdCP(dcps[i]);
			ana::Spectrum s = pred->PredictComponent(calc, ana::Flavors::kNuMuToNuE, ana::Current::kCC, ana::Sign::kNu);
			TH1D* h = s.ToTH1(s.POT());
			h->SetDirectory(nullptr);
			h->SetLineColor(colors[i]);
			h->SetLineWidth(2);
			ymax = std::max(ymax, h->GetMaximum());
			hists.push_back(h);
			leg->AddEntry(h, dcpLabels[i].c_str(), "l");
		}

		calc->SetdCP(origDcp);

		hists[0]->SetMaximum(ymax * 1.2);
		hists[0]->SetTitle((fileStub + ": #nu_{#mu}#rightarrow#nu_{e} vs #delta_{CP};Reconstructed energy (GeV);Events").c_str());
		hists[0]->Draw("hist");
		for (size_t i = 1; i < hists.size(); ++i)
			hists[i]->Draw("hist same");
		leg->Draw();

		SaveCanvas(c, plotdir + "/" + fileStub + "_DeltaCP_Sweep_NueApp");
		// See MakeStackedChannelPlot: deliberately not deleting histograms.
	}
}  // namespace lbl2025


int main(int argc, char **argv)
{
	argparse::ArgumentParser program("PlotExtrapPredictions");

	program.add_argument("--numufile")
	       .required()
	       .help("Path to the MakePredExtrapNumu output ROOT file");

	program.add_argument("--nuefile")
	       .required()
	       .help("Path to the MakePredExtrapNue output ROOT file");

	program.add_argument("--plotdir")
	       .required()
	       .help("Directory where output plots should go");

	try
	{
		program.parse_args(argc, argv);
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << "\n";
		std::cerr << program << "\n";
		return 1;
	}

	auto numufile = program.get<std::string>("--numufile");
	auto nuefile = program.get<std::string>("--nuefile");
	auto plotdir = program.get<std::string>("--plotdir");

	if (!std::filesystem::is_directory(plotdir))
	{
		std::cerr << "Output plot directory '" << plotdir << "' is not a directory\n";
		return 1;
	}

#ifdef LBL2025_USE_DUNESTYLE
	dunestyle::SetDuneStyle();
#endif

	// PredictionExtrap doesn't self-register with the generic IPrediction
	// LoadFromRegistry, so load it as its own concrete type instead.
	auto predNumu = ana::LoadFromFile<ana::PredictionExtrap>(numufile, "pred");
	auto predNue = ana::LoadFromFile<ana::PredictionExtrap>(nuefile, "pred");

	// NuFit 4.0 central values, normal hierarchy, upper octant -- just a
	// reasonable fixed oscillation point for visualization purposes.
	std::unique_ptr<osc::IOscCalcAdjustable> calc(ana::NuFitOscCalc(1, 1, 0));

	lbl2025::MakeStackedChannelPlot(predNumu.get(), calc.get(), "MakePredExtrapNumu channel breakdown", plotdir, "Numu");
	lbl2025::MakeStackedChannelPlot(predNue.get(), calc.get(), "MakePredExtrapNue channel breakdown", plotdir, "Nue");

	lbl2025::MakeOscVsUnoscPlot(predNumu.get(), calc.get(), "MakePredExtrapNumu total prediction", plotdir, "Numu");
	lbl2025::MakeOscVsUnoscPlot(predNue.get(), calc.get(), "MakePredExtrapNue total prediction", plotdir, "Nue");

	lbl2025::MakeDecompComponentPlot(numufile, "numu_surv", lbl2025::kNumuDecompComps, plotdir, "Numu");
	lbl2025::MakeDecompComponentPlot(nuefile, "nue_surv", lbl2025::kNueDecompComps, plotdir, "Nue");

	lbl2025::MakeReweightObjPlot(numufile, "numu_surv", "RecoToTrueND", plotdir, "Numu");
	lbl2025::MakeReweightObjPlot(numufile, "numu_surv", "TrueToRecoFD", plotdir, "Numu");
	// The Nue-primary decomposition names its near-detector reweight object
	// "RecoND" rather than "RecoToTrueND" (see ana::NueDecomp vs NumuDecomp).
	lbl2025::MakeReweightObjPlot(nuefile, "nue_surv", "RecoND", plotdir, "Nue");
	lbl2025::MakeReweightObjPlot(nuefile, "nue_surv", "TrueToRecoFD", plotdir, "Nue");

	lbl2025::MakeCombinedTotalsPlot(predNumu.get(), predNue.get(), calc.get(), plotdir);

	lbl2025::MakeDeltaCPSweepPlot(predNumu.get(), calc.get(), plotdir, "Numu");

	// All plots are written by this point. Skip running the complex
	// PredictionExtrap/ModularExtrapComponent destructor chain on exit --
	// it triggers an unrelated crash inside ROOT/CAFAna's internal
	// diagnostics during static teardown that doesn't affect correctness
	// here, and the OS reclaims all resources on process exit anyway.
	std::cout.flush();
	std::_Exit(0);
}
