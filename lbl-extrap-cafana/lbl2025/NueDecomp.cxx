#include "CAFAna/Core/LoadFromRegistry.h"
#include "CAFAna/Core/Ratio.h"
#include "CAFAna/Cuts/TruthCuts.h"

#include "lbl2025/NueDecomp.h"

#include <cassert>
#include <iostream>

#include "TDirectory.h"
#include "TObjString.h"

namespace ana
{
  REGISTER_LOADFROM("NueDecomp", IDecomp, NueDecomp);

  //----------------------------------------------------------------------
  NueDecomp::NueDecomp(IInteractionSource& nearDetMCsrc,
                       IInteractionSource& nearDetDatasrc,
                       const HistAxis& axis,
                       const Cut& cut,
                       const SystShifts& shiftMC,
                       const SystShifts& shiftData,
                       const Weight& weight)
    // TODO: kNoCut is a placeholder mirroring NumuDecomp's current debug state
    // (real cuts don't work with the available reco branches yet). Once that
    // is resolved, this should use the real per-component cuts, matching
    // novasoft's 3FlavorAna/Decomp/NueDecomp.cxx:
    //   fData     : cut
    //   fNCTot    : cut && kIsNC
    //   fNC       : cut && kIsNC && !kIsAntiNu
    //   fNCAnti   : cut && kIsNC &&  kIsAntiNu
    //   fNue      : cut && kIsBeamNue && !kIsAntiNu
    //   fAntiNue  : cut && kIsBeamNue &&  kIsAntiNu
    //   fNumu     : cut && kIsNumuCC  && !kIsAntiNu
    //   fAntiNumu : cut && kIsNumuCC  &&  kIsAntiNu
    //   fNotNue   : cut && !kIsBeamNue && kHasNeutrino
    : fData    (nearDetDatasrc[kNoCut].Shifted(shiftData).Weighted(weight), axis),
      fNCTot   (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fNC      (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fNCAnti  (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fNue     (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fAntiNue (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fNumu    (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fAntiNumu(nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis),
      fNotNue  (nearDetMCsrc[kNoCut].Shifted(shiftMC).Weighted(weight), axis)
  {
  }

  //----------------------------------------------------------------------
  NueDecomp::NueDecomp(Loaders& loaders,
                       const HistAxis& axis,
                       const Cut& cut,
                       const ana::RecoType& ixnRecoType,
                       const SystShifts& shiftMC,
                       const SystShifts& shiftData,
                       const Weight& weight)
    : NueDecomp(loaders.GetSource(DataMC::kMC, caf::Det_t::kNEARDET, SwappingConfig::kNonSwap).Interactions(ixnRecoType),
                // TODO: FUDGE!!! Mirrors NumuDecomp: substitutes MC for data
                // until real ND data is available.
                loaders.GetSource(DataMC::kMC, caf::Det_t::kNEARDET, SwappingConfig::kNonSwap).Interactions(ixnRecoType),
                //loaders.GetSource(DataMC::kData, caf::Det_t::kNEARDET, SwappingConfig::kNonSwap).Interactions(ixnRecoType),
                axis, cut, shiftMC, shiftData, weight)
  {
  }

  //----------------------------------------------------------------------
  Spectrum NueDecomp::NueComponent() const
  {
    // Subtract backgrounds from data using MC, then split into nu/antinu
    // components using MC ratio
    return (fNue/(fNue+fAntiNue))*(fData-fNotNue);
  }

  //----------------------------------------------------------------------
  Spectrum NueDecomp::AntiNueComponent() const
  {
    return (fAntiNue/(fNue+fAntiNue))*(fData-fNotNue);
  }

  //----------------------------------------------------------------------
  void NueDecomp::SaveTo(TDirectory* dir, const std::string& name) const
  {
    TDirectory* tmp = gDirectory;

    dir = dir->mkdir(name.c_str()); // switch to subdir
    dir->cd();

    TObjString("NueDecomp").Write("type");

    fNCTot.SaveTo(dir, "nc_tot_comp");
    fNC.SaveTo(dir, "nc_comp");
    fNCAnti.SaveTo(dir, "nc_anti_comp");
    fData.SaveTo(dir, "data_comp");
    fNue.SaveTo(dir, "nue_comp");
    fAntiNue.SaveTo(dir, "antinue_comp");
    fNumu.SaveTo(dir, "numu_comp");
    fAntiNumu.SaveTo(dir, "antinumu_comp");
    fNotNue.SaveTo(dir, "notnue_comp");

    dir->Write();
    delete dir;

    tmp->cd();
  }

  //----------------------------------------------------------------------
  std::unique_ptr<NueDecomp> NueDecomp::LoadFrom(TDirectory* dir, const std::string& name)
  {
    dir = dir->GetDirectory(name.c_str());
    assert(dir);

    std::unique_ptr<NueDecomp> ret(new NueDecomp);

    ret->fNCTot    = *Spectrum::LoadFrom(dir, "nc_tot_comp");
    ret->fNC       = *Spectrum::LoadFrom(dir, "nc_comp");
    ret->fNCAnti   = *Spectrum::LoadFrom(dir, "nc_anti_comp");
    ret->fData     = *Spectrum::LoadFrom(dir, "data_comp");
    ret->fNue      = *Spectrum::LoadFrom(dir, "nue_comp");
    ret->fAntiNue  = *Spectrum::LoadFrom(dir, "antinue_comp");
    ret->fNumu     = *Spectrum::LoadFrom(dir, "numu_comp");
    ret->fAntiNumu = *Spectrum::LoadFrom(dir, "antinumu_comp");
    ret->fNotNue   = *Spectrum::LoadFrom(dir, "notnue_comp");

    delete dir;

    return ret;
  }
}
