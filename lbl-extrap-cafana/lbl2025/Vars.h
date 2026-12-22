#ifndef LBL2025_VARS_H
#define LBL2025_VARS_H

#include "duneanaobj/StandardRecord/Proxy/SRProxy.h"
#include "CAFAna/Core/Var.h"
#include <iostream>

namespace lbl2025
{
	const ana::Var kNumuCVNScore = ana::SIMPLEVAR(nuhyp.cvn.numu);
	const ana::Var kNueCVNScore = ana::SIMPLEVAR(nuhyp.cvn.nue);

	// Reco neutrino energy, in GeV, from the calorimetric (all-hits) estimate
	// Enu.calo. This is the only Enu.* estimator currently filled by both the
	// ND (2x2 Pandora) and FD (Pandora) reconstructions in our input CAFs --
	// Enu.lep_calo/mu_range/mu_mcs/e_calo/regcnn are all unfilled (NaN) on the
	// ND side -- so it's the only one usable as a common ND/FD extrapolation
	// axis variable. See Vars.cxx for the ND/FD unit handling.
	extern const ana::Var kRecoEnu_calo;

	const ana::Var kRecoVtxX = ana::SIMPLEVAR(vtx.x);
	const ana::Var kRecoVtxY = ana::SIMPLEVAR(vtx.y);
	const ana::Var kRecoVtxZ = ana::SIMPLEVAR(vtx.z);

	const ana::RecoPartVar kRecoParticleScore = ana::SIMPLEPARTVAR(score);
}

#endif //LBL2025_VARS_H
