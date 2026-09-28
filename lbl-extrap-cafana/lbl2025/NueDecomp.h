#pragma once

#include "CAFAna/Decomp/IDecomp.h"

#include "CAFAna/Core/Loaders.h"

namespace ana
{
  // Uses MC for NC and \f$ \nu_\mu \f$ CC components, assigns remainder of data to \f$ \nu_e \f$ CC.
  // Proportional-decomposition analogue of NumuDecomp, but for the nue-selected ND sample
  // (novasoft's counterpart is 3FlavorAna/Decomp/NueDecomp, which we mirror here rather than
  // the more sophisticated MichelDecomp).
  class NueDecomp: public IDecomp
  {
  public:
    NueDecomp(IInteractionSource& nearDetMCsrc,
              IInteractionSource& nearDetDatasrc,
              const HistAxis& axis,
              const Cut& cut,
              const SystShifts& shiftMC = kNoShift,
              const SystShifts& shiftData = kNoShift,
              const Weight& wei = kUnweighted);

    NueDecomp(Loaders& loaders,
              const HistAxis& axis,
              const Cut& cut,
              const ana::RecoType& ixnRecoType,
              const SystShifts& shiftMC = kNoShift,
              const SystShifts& shiftData = kNoShift,
              const Weight& wei = kUnweighted);

    Spectrum Data_Component () const override {return fData;}
    Spectrum NumuComponent() const override {return fNumu;}
    Spectrum AntiNumuComponent() const override {return fAntiNumu;}

    Spectrum NueComponent() const override;
    Spectrum AntiNueComponent() const override;
    Spectrum NCTotalComponent() const override {return fNCTot;}
    Spectrum NCComponent() const override {return fNC;}
    Spectrum NCAntiComponent() const override {return fNCAnti;}

    Spectrum MC_NumuComponent() const override      {return fNumu;}
    Spectrum MC_AntiNumuComponent() const override  {return fAntiNumu;}
    Spectrum MC_NueComponent() const override        {return fNue;}
    Spectrum MC_AntiNueComponent() const override    {return fAntiNue;}
    Spectrum MC_NCTotalComponent() const override    {return fNCTot;}
    Spectrum MC_NCComponent() const override         {return fNC;}
    Spectrum MC_NCAntiComponent() const override     {return fNCAnti;}

    void SaveTo(TDirectory* dir, const std::string& name) const override;

    static std::unique_ptr<NueDecomp> LoadFrom(TDirectory* dir, const std::string& name);

  protected:
    NueDecomp()
      : fData(Spectrum::Uninitialized()),
        fNCTot(Spectrum::Uninitialized()),
        fNC(Spectrum::Uninitialized()),
        fNCAnti(Spectrum::Uninitialized()),
        fNue(Spectrum::Uninitialized()),
        fAntiNue(Spectrum::Uninitialized()),
        fNumu(Spectrum::Uninitialized()),
        fAntiNumu(Spectrum::Uninitialized()),
        fNotNue(Spectrum::Uninitialized())
    {};

    Spectrum fData;
    Spectrum fNCTot;
    Spectrum fNC;
    Spectrum fNCAnti;
    Spectrum fNue;
    Spectrum fAntiNue;
    Spectrum fNumu;
    Spectrum fAntiNumu;
    Spectrum fNotNue;
  };
}
