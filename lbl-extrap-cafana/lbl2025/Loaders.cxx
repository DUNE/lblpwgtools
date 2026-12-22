#include "lbl2025/Loaders.h"

namespace lbl2025
{

	const std::map<std::tuple<ana::DataMC, caf::Det_t, ana::SwappingConfig>, std::string> kLoaderPaths_FHC
	{
		// Original FNAL locations (kept for reference / when running on-site):
		// {{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNonSwap},   {"/pnfs/dune/persistent/staging/fardet-vd/6d/35/fardet-vd_mc_list-merge_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000060_final_20241024T024241.root"}},
		// {{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNueSwap},   {"/pnfs/dune/persistent/staging/fardet-vd/72/30/fardet-vd_mc_list-nu_numu2nue_nue2nutau_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000073_final_20241031T172350.root"}},
		// {{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNuTauSwap}, {"/pnfs/dune/persistent/staging/fardet-vd/ac/50/fardet-vd_mc_list-nu_numu2nutau_nue2numu_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000066_final_20241103T203912.root"}},
		// TODO: FHC isn't actually used (see Loaders::Go()); reusing the local RHC files here only
		// so the FHC SpectrumLoaders can be constructed without trying to stat a /pnfs path.
		{{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNonSwap},   {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/fardet-vd_mc_list-anus_vd_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000067_final_20241030T204817.root"}},
		{{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNueSwap},   {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/fardet-vd_mc_list-anu_numu2nue_nue2nutau_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000069_final_20241103T200206.root"}},
		{{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNuTauSwap}, {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/fardet-vd_mc_list-anu_numu2nutau_nue2numu_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000070_final_20241103T202115.root"}},
    };
	const std::map<std::tuple<ana::DataMC, caf::Det_t, ana::SwappingConfig>, std::string> kLoaderPaths_RHC
	{
		// Original FNAL locations (kept for reference / when running on-site):
		// {{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNonSwap},   {"/pnfs/dune/persistent/staging/fardet-vd/8c/4f/fardet-vd_mc_list-anus_vd_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000067_final_20241030T204817.root"}},
		// {{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNueSwap},   {"/pnfs/dune/persistent/staging/fardet-vd/aa/3f/fardet-vd_mc_list-anu_numu2nue_nue2nutau_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000069_final_20241103T200206.root"}},
		// {{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNuTauSwap}, {"/pnfs/dune/persistent/staging/fardet-vd/59/39/fardet-vd_mc_list-anu_numu2nutau_nue2numu_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000070_final_20241103T202115.root"}},
		// {{ana::DataMC::kMC, caf::Det_t::kNEARDET, ana::SwappingConfig::kNonSwap}, {"/exp/dune/data/users/mkramer/prod/MiniRun6.4_1E19_RHC/MiniRun6.4_1E19_RHC.caf_v2/CAF/0000000/MiniRun6.4_1E19_RHC.caf_v2.0000250.CAF.root"}},
		{{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNonSwap},   {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/fardet-vd_mc_list-anus_vd_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000067_final_20241030T204817.root"}},
		{{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNueSwap},   {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/fardet-vd_mc_list-anu_numu2nue_nue2nutau_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000069_final_20241103T200206.root"}},
		{{ana::DataMC::kMC, caf::Det_t::kFARDET, ana::SwappingConfig::kNuTauSwap}, {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/fardet-vd_mc_list-anu_numu2nutau_nue2numu_physics_cafmaker_dunevd10kt_1x8x6_3view_30deg_runreco-nuenergy_geov3_root-tuple_merged_skip000000_lim000070_final_20241103T202115.root"}},
   // TODO: Completely arbitrary files (and 2x2, in an effort to match available reco's near and far) and would ideally be kData.
		{{ana::DataMC::kMC, caf::Det_t::kNEARDET, ana::SwappingConfig::kNonSwap}, {"/LBL/lblpwgtools/lbl-extrap-cafana/inputs/MiniRun6.4_1E19_RHC.caf_v2.0000250.CAF.root"}},
	};

	// -----------------------------------------------------------------------
	Loaders::Loaders(const ana::RecoType & recoType)
		: Loaders({{caf::Det_t::kNEARDET, recoType}, {caf::Det_t::kFARDET, recoType}})
	{}

	// -----------------------------------------------------------------------
	Loaders::Loaders(const std::map<caf::Det_t, ana::RecoType> & recoTypeMap)
		: fFHC(std::make_unique<ana::Loaders>(recoTypeMap)), fRHC(std::make_unique<ana::Loaders>(recoTypeMap))
	{
		// I miss Python
		for (const auto & hcPair : std::map<ana::Loaders*, decltype(kLoaderPaths_FHC)*>{{fFHC.get(), &kLoaderPaths_FHC}, {fRHC.get(), &kLoaderPaths_RHC}})
		{
			for (const auto & configPathPair : *(hcPair.second))
   {
     std::string pathInFile = "cafmaker"; 
     if (std::get<1>(configPathPair.first)==caf::Det_t::kNEARDET) pathInFile = "";
     hcPair.first->AddSource(std::make_unique<ana::SpectrumLoader>(configPathPair.second, pathInFile),
         std::get<0>(configPathPair.first),
         std::get<1>(configPathPair.first),
         std::get<2>(configPathPair.first));
     //std::cout << "    added source: " << &hcPair.first->GetSource(std::get<0>(configPathPair.first),
     //    std::get<1>(configPathPair.first),
     //    std::get<2>(configPathPair.first))
     //  << "\n";
   }
		}
	}

	// -----------------------------------------------------------------------
	ana::Loaders* Loaders::GetLoaders(const ana::FluxType& flux)
	{
		return flux == ana::FluxType::kFHC ? fFHC.get() : fRHC.get();
	}

	// -----------------------------------------------------------------------
	void Loaders::Go()
	{
		// fFHC->Go();
		fRHC->Go();
	}

}
