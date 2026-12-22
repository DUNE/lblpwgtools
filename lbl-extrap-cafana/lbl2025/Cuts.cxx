#include "lbl2025/Cuts.h"
#include <iostream>

#include "duneanaobj/StandardRecord/Proxy/SRProxy.h"

#include "duneanasel/nd/ndlar/Selections.h"

namespace lbl2025
{
	const ana::RecoPartCut kPartIsMuon([](const caf::SRRecoParticleProxy * part)
	{
		return std::abs(part->pdg) == 13;
	});

	const ana::Cut kHasOverlap([](const caf::SRInteractionProxy * sri)
	{
   if(!sri->truthOverlap.size()) return false;
   //std::cout << sri->truthOverlap[0] << std::endl;
		 return !(sri->truthOverlap[0] < 0.5);
	});
	const ana::Cut kNumuCCLikeCont([](const caf::SRInteractionProxy * sr)
	{
		return sel::beam::ndlar::numode::NuMuCCLikeContained(*sr);
	});

	const ana::Cut kNDHasPrimaryMuonPandora([](const caf::SRInteractionProxy * sri)
	{
		for (auto const& p : sri->part.pandora)
		{
			if (p.primary && kPartIsMuon(&p))
				return true;
		}
		return false;
	});

	const ana::Cut kNDAllContainedExceptMuon([](const caf::SRInteractionProxy * sri)
	{
		constexpr float kFidMargin = 25; // cm, matches duneanasel::InFV's margin convention

		bool foundMuon = false;
		for (auto const& p : sri->part.pandora)
		{
			if (!p.primary)
				continue;

			bool isMuonCandidate = kPartIsMuon(&p);
			if (isMuonCandidate)
			{
				foundMuon = true;
				continue; // muon candidate is exempt from the containment requirement
			}

			const bool startContained =
			       p.start.x > (sel::beam::ndlar::NDLArXLo + kFidMargin) && p.start.x < (sel::beam::ndlar::NDLArXHi - kFidMargin)
			    && p.start.y > (sel::beam::ndlar::NDLArYLo + kFidMargin) && p.start.y < (sel::beam::ndlar::NDLArYHi - kFidMargin)
			    && p.start.z > (sel::beam::ndlar::NDLArZLo + kFidMargin) && p.start.z < (sel::beam::ndlar::NDLArZHi - kFidMargin);
			const bool endContained =
			       p.end.x > (sel::beam::ndlar::NDLArXLo + kFidMargin) && p.end.x < (sel::beam::ndlar::NDLArXHi - kFidMargin)
			    && p.end.y > (sel::beam::ndlar::NDLArYLo + kFidMargin) && p.end.y < (sel::beam::ndlar::NDLArYHi - kFidMargin)
			    && p.end.z > (sel::beam::ndlar::NDLArZLo + kFidMargin) && p.end.z < (sel::beam::ndlar::NDLArZHi - kFidMargin);

			if (!startContained || !endContained)
				return false;
		}
		return foundMuon;
	});

	const ana::Cut kTwoByTwoAllContainedExceptMuon([](const caf::SRInteractionProxy * sri)
	{
		// 5cm margin: the 2x2 box (~65cm half-widths) is much smaller than the
		// full-scale ND-LAr box duneanasel::InFV was designed for, so its 25cm
		// margin convention would be too aggressive here.
		constexpr float kFidMargin = 5; // cm

		bool foundMuon = false;
		for (auto const& p : sri->part.pandora)
		{
			if (!p.primary)
				continue;

			bool isMuonCandidate = kPartIsMuon(&p);
			if (isMuonCandidate)
			{
				foundMuon = true;
				continue; // muon candidate is exempt from the containment requirement
			}

			const bool startContained =
			       p.start.x > (sel::beam::twoxtwo::TwoByTwoXLo + kFidMargin) && p.start.x < (sel::beam::twoxtwo::TwoByTwoXHi - kFidMargin)
			    && p.start.y > (sel::beam::twoxtwo::TwoByTwoYLo + kFidMargin) && p.start.y < (sel::beam::twoxtwo::TwoByTwoYHi - kFidMargin)
			    && p.start.z > (sel::beam::twoxtwo::TwoByTwoZLo + kFidMargin) && p.start.z < (sel::beam::twoxtwo::TwoByTwoZHi - kFidMargin);
			const bool endContained =
			       p.end.x > (sel::beam::twoxtwo::TwoByTwoXLo + kFidMargin) && p.end.x < (sel::beam::twoxtwo::TwoByTwoXHi - kFidMargin)
			    && p.end.y > (sel::beam::twoxtwo::TwoByTwoYLo + kFidMargin) && p.end.y < (sel::beam::twoxtwo::TwoByTwoYHi - kFidMargin)
			    && p.end.z > (sel::beam::twoxtwo::TwoByTwoZLo + kFidMargin) && p.end.z < (sel::beam::twoxtwo::TwoByTwoZHi - kFidMargin);

			if (!startContained || !endContained)
				return false;
		}
		return foundMuon;
	});

	const ana::Cut kNDVtxInFid([](const caf::SRInteractionProxy * sri)
	{
		constexpr float kFidMargin = 25; // cm, same convention as kNDAllContainedExceptMuon

		return sri->vtx.x > (sel::beam::ndlar::NDLArXLo + kFidMargin) && sri->vtx.x < (sel::beam::ndlar::NDLArXHi - kFidMargin)
		    && sri->vtx.y > (sel::beam::ndlar::NDLArYLo + kFidMargin) && sri->vtx.y < (sel::beam::ndlar::NDLArYHi - kFidMargin)
		    && sri->vtx.z > (sel::beam::ndlar::NDLArZLo + kFidMargin) && sri->vtx.z < (sel::beam::ndlar::NDLArZHi - kFidMargin);
	});

	const ana::Cut kTwoByTwoVtxInFid([](const caf::SRInteractionProxy * sri)
	{
		constexpr float kFidMargin = 5; // cm, same convention as kTwoByTwoAllContainedExceptMuon

		return sri->vtx.x > (sel::beam::twoxtwo::TwoByTwoXLo + kFidMargin) && sri->vtx.x < (sel::beam::twoxtwo::TwoByTwoXHi - kFidMargin)
		    && sri->vtx.y > (sel::beam::twoxtwo::TwoByTwoYLo + kFidMargin) && sri->vtx.y < (sel::beam::twoxtwo::TwoByTwoYHi - kFidMargin)
		    && sri->vtx.z > (sel::beam::twoxtwo::TwoByTwoZLo + kFidMargin) && sri->vtx.z < (sel::beam::twoxtwo::TwoByTwoZHi - kFidMargin);
	});
}
