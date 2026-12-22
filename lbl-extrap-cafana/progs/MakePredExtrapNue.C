/*
 *  MakePredExtrapNue.C:
 *
 *  Demonstration prediction generation using NueDecomp/NumuDecomp and NueExtrap for a proof-of-principle LBL analysis w/ FD VD 2024 files.
 *
 *  Original authors: A. Booth <abooth@fnal.gov> & J. Wolcott <jwolcott@fnal.gov>
 *  October 2025
 *
 */

#include "argparse/argparse.hpp"

#include "TFile.h"

#include "lbl2025/Axes.h"
#include "lbl2025/Cuts.h"
#include "lbl2025/Loaders.h"
#include "lbl2025/PredictionGenerator3Flavor.h"


void MakePredExtrapNue(TFile & outfile);

int main(int argc, char **argv)
{
	argparse::ArgumentParser program("MakePredExtrapNue");

	program.add_argument("outfile")
		   .help("Path to file where prediction objects should be stored");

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

	TFile outfile(program.get<std::string>("outfile").c_str(), "recreate");
    if (outfile.IsZombie())
    {
      std::cerr << "Designated output file '" << outfile.GetName() << "' cannot be opened.  Abort.\n";
    	return 1;
    }

	MakePredExtrapNue(outfile);
	return 0;
}


void MakePredExtrapNue(TFile & outfile)
{
  lbl2025::Loaders loaders({{caf::Det_t::kNEARDET, ana::RecoType::kPandora}, {caf::Det_t::kFARDET, ana::RecoType::kPandora}});

  // ND selection: the Pandora-based muon/containment/vtx-FV cuts verified against the
  // local 2x2 MiniRun CAF file (same cuts wired into MakePredExtrapNumu.C). Used for
  // both the nue- and numu-selected ND samples since no nue-specific ND selection has
  // been developed yet; same single axis (ax_RecoEnu) is used for both the FD/nue-ND
  // and numu-ND histograms for now, for simplicity.
  lbl2025::NueExtrapGenerator predGen(lbl2025::ax_RecoEnu, lbl2025::ax_RecoEnu,
                                      lbl2025::kRecoVtxInFid && lbl2025::kRecoNueFD,
                                      lbl2025::kHasOverlap && lbl2025::kTwoByTwoVtxInFid && lbl2025::kTwoByTwoAllContainedExceptMuon,
                                      lbl2025::kHasOverlap && lbl2025::kTwoByTwoVtxInFid && lbl2025::kTwoByTwoAllContainedExceptMuon);
  std::unique_ptr<ana::IPrediction> pred = predGen.Generate(*loaders.GetLoaders(ana::FluxType::kRHC), ana::RecoType::kPandora);

  loaders.Go();

  pred->SaveTo(&outfile, "pred");
}
