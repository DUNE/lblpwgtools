#ifndef LBL2025_CUTS_H
#define LBL2025_CUTS_H

#include "CAFAna/Core/Cut.h"
#include "CAFAna/Vars/Vars.h"
#include "lbl2025/Vars.h"

namespace lbl2025
{
	inline const ana::Cut kRecoNumuFD = kNumuCVNScore > 0.5;
	inline const ana::Cut kRecoNueFD = kNueCVNScore > 0.5;

	// cribbed from https://indico.fnal.gov/event/58097/contributions/276228/attachments/171330/231102/9_26_23_fdsim_cm.pdf
	// supposedly these are 70cm from the walls
	inline const ana::Cut kRecoVtxInFid =    (kRecoVtxX > -275 && kRecoVtxX < 300)
	                                      && (kRecoVtxY > -550 && kRecoVtxY < 550)
	                                      && (kRecoVtxZ > 50 && kRecoVtxZ < 850);

 // TODO: Currently set to correspond ~ to 2x2.
	inline const ana::Cut kRecoVtxInFidND =    (kRecoVtxX > -60 && kRecoVtxX < 60)
	                                        && (kRecoVtxY > -60 && kRecoVtxY < 60)
	                                        && (kRecoVtxZ > -60 && kRecoVtxZ < 60);

	inline const ana::TruthCut kTrueVtxInFid_NT =    (ana::kTrueVtxX_NT > -300 && ana::kTrueVtxX_NT < 300)
	                                              && (ana::kTrueVtxY_NT > -650 && ana::kTrueVtxY_NT < 650)
	                                              && (ana::kTrueVtxZ_NT > 50 && ana::kTrueVtxZ_NT < 850);
	inline const ana::Cut kTrueVtxInFid = ana::TruthCutToCut(kTrueVtxInFid_NT);

	extern const ana::RecoPartCut kPartIsMuon;

	extern const ana::Cut kHasOverlap;
	// testing duneanaobjsel
	extern const ana::Cut kNumuCCLikeCont;

	// ND numu-like selection based on part.pandora, since part.dlp/part.pida
	// (used by duneanasel's NuMuCCLike/NuMuCCLikeContained) are not populated
	// for pandora-only ND CAF inputs. Passes if any primary reco particle in
	// part.pandora is muon-like (|pdg| == 13).
	extern const ana::Cut kNDHasPrimaryMuonPandora;

	// ND containment cut based on part.pandora: requires every primary reco
	// particle's start AND end positions to lie inside the ND-LAr fiducial box
	// *except* any primary muon-like (|pdg| == 13) particle, which is allowed
	// to exit the detector (c.f. duneanasel's
	// ParticlesNDLArContainedMuonsEscapeDownstream, rewritten against
	// part.pandora). Computed directly from part.pandora[i].start/end
	// positions rather than the part.pandora[i].contained flag, since
	// contained (and walldist) were found to be unfilled (NaN/default) for
	// this ND sample. Uses duneanasel's full-scale sel::beam::ndlar box. Also
	// requires at least one muon candidate to exist.
	extern const ana::Cut kNDAllContainedExceptMuon;

	// Same as kNDAllContainedExceptMuon, but uses duneanasel's sel::beam::twoxtwo
	// box (2x2 demonstrator geometry, empirically derived from the reconstructed
	// vertex distribution in a 2x2 MiniRun CAF file) instead of the full-scale
	// sel::beam::ndlar box.
	extern const ana::Cut kTwoByTwoAllContainedExceptMuon;

	// Fiducial volume cut on the interaction vertex position (sri->vtx),
	// using the same full-scale sel::beam::ndlar box (and margin) as
	// kNDAllContainedExceptMuon.
	extern const ana::Cut kNDVtxInFid;

	// Fiducial volume cut on the interaction vertex position (sri->vtx),
	// using the same sel::beam::twoxtwo box (and margin) as
	// kTwoByTwoAllContainedExceptMuon.
	extern const ana::Cut kTwoByTwoVtxInFid;
}

#endif // LBL2025_CUTS_H
