#include "lbl2025/NueExtrap.h"

#include "CAFAna/Core/Loaders.h"
#include "CAFAna/Core/SpectrumLoaderBase.h"
#include "CAFAna/Core/SystShifts.h"
#include "CAFAna/Cuts/TruthCuts.h"
#include "CAFAna/Decomp/IDecomp.h"

namespace ana
{
  NueExtrap::NueExtrap(IInteractionSource &nearDetSrc,
                       IInteractionSource &farDetMCnonswapSrc,
                       IInteractionSource &farDetMCfluxswapSrc,
                       IInteractionSource &farDetMCtauswapSrc,
                       const IDecomp& nueDecomp,
                       const IDecomp& numuDecomp,
                       const HistAxis& axis,
                       const HistAxis& axisNumuND,
                       const Cut& fdcut,
                       const Cut& nueNDcut,
                       const Cut& numuNDcut,
                       const SystShifts& shiftMC,
                       const Weight& weight)
    : ModularExtrap(farDetMCnonswapSrc,
                    farDetMCfluxswapSrc,
                    farDetMCtauswapSrc,
                    axis,
                    fdcut,
                    shiftMC,
                    weight)
  {
    // mu -> mu (background in nue sample) ----
    fNumuSurv = std::unique_ptr<ModularExtrapComponent>(
       new RecoReweight(nearDetSrc, axis, fdcut, shiftMC, weight,
            "mu -> mu", "#nu_{#mu} #rightarrow #nu_{#mu}",
            nueNDcut, nueDecomp,                         // nue selection in ND
            DecompResult::numu, kIsNumuCC && !kIsAntiNu, // numu truth in ND
            farDetMCnonswapSrc, kIsNumuCC && !kIsAntiNu) // mu->mu in FD
    );

    // mu -> e (signal) ----
    fNueApp = std::unique_ptr<ModularExtrapComponent>(
       new TruthReweight(nearDetSrc, axis, axisNumuND, fdcut, shiftMC, weight,
            "mu -> e", "#nu_{#mu} #rightarrow #nu_{e}",
            numuNDcut, numuDecomp,                       // numu selection in ND
            DecompResult::numu, kIsNumuCC && !kIsAntiNu, // numu truth in ND
            farDetMCfluxswapSrc, kIsNueApp && !kIsAntiNu) // mu->e in FD
    );

    // mubar -> ebar (signal) ----
    fNueAppAnti = std::unique_ptr<ModularExtrapComponent>(
       new TruthReweight(nearDetSrc, axis, axisNumuND, fdcut, shiftMC, weight,
            "mubar -> ebar", "#bar{#nu}_{#mu} #rightarrow #bar{#nu}_{e}",
            numuNDcut, numuDecomp,                         // numu selection in ND
            DecompResult::numubar, kIsNumuCC && kIsAntiNu, // numubar truth in ND
            farDetMCfluxswapSrc, kIsNueApp && kIsAntiNu)   // mubar->ebar in FD
    );

    // NC -> NC (background) ----
    fNC = std::unique_ptr<ModularExtrapComponent>(
       new RecoReweight(nearDetSrc, axis, fdcut, shiftMC, weight,
            "NC -> NC", "NC #rightarrow NC",
            nueNDcut, nueDecomp,                     // nue selection in ND
            DecompResult::NC, kIsNC && !kIsAntiNu,   // NC truth in ND
            farDetMCfluxswapSrc, kIsNC && !kIsAntiNu, // NC->NC in FD
            farDetMCnonswapSrc, farDetMCtauswapSrc)  // extra NC stats
    );

    // NCbar -> NCbar (background) ----
    fNCAnti = std::unique_ptr<ModularExtrapComponent>(
       new RecoReweight(nearDetSrc, axis, fdcut, shiftMC, weight,
            "NCbar -> NCbar", "NC bar #rightarrow NC bar",
            nueNDcut, nueDecomp,                     // nue selection in ND
            DecompResult::NCbar, kIsNC && kIsAntiNu, // NC Anti truth in ND
            farDetMCfluxswapSrc, kIsNC && kIsAntiNu, // NCbar->NCbar in FD
            farDetMCnonswapSrc, farDetMCtauswapSrc)  // extra NCbar stats
    );

    // e -> e (background) ----
    fNueSurv = std::unique_ptr<ModularExtrapComponent>(
       new RecoReweight(nearDetSrc, axis, fdcut, shiftMC, weight,
            "e -> e", "#nu_{e} #rightarrow #nu_{e}",
            nueNDcut, nueDecomp,                         // nue selection in ND
            DecompResult::nue, kIsBeamNue && !kIsAntiNu, // nue truth in ND
            farDetMCnonswapSrc, kIsBeamNue && !kIsAntiNu) // e->e in FD
    );

    // TODO: NCTotal (fNCTot) is left as the base class's NoReweight for now.
    // NueDecomp only splits NC into fNC/fNCAnti (not a combined total), and
    // ModularExtrap::fNCTot is used for the FD-only NC total display/check,
    // not for any of the surv/app oscillation channels above.
  }

  //---------------------------------------------------------------------------
  NueExtrap::NueExtrap(Loaders& loaders,
                       const IDecomp& nueDecomp,
                       const IDecomp& numuDecomp,
                       const HistAxis& axis,
                       const HistAxis& axisNumuND,
                       const Cut& fdcut,
                       const Cut& nueNDcut,
                       const Cut& numuNDcut,
                       ana::RecoType recoIxnType,
                       const SystShifts& shiftMC,
                       const Weight& weight)
      : NueExtrap(loaders.GetSource(DataMC::kMC, caf::Det_t::kNEARDET, SwappingConfig::kNonSwap).Interactions(recoIxnType),
                  loaders.GetSource(DataMC::kMC, caf::Det_t::kFARDET, SwappingConfig::kNonSwap).Interactions(recoIxnType),
                  loaders.GetSource(DataMC::kMC, caf::Det_t::kFARDET, SwappingConfig::kNueSwap).Interactions(recoIxnType),
                  loaders.GetSource(DataMC::kMC, caf::Det_t::kFARDET, SwappingConfig::kNuTauSwap).Interactions(recoIxnType),
                  nueDecomp,
                  numuDecomp,
                  axis,
                  axisNumuND,
                  fdcut,
                  nueNDcut,
                  numuNDcut,
                  shiftMC,
                  weight)
  {
  }
}
