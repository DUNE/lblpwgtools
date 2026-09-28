#pragma once

#include "CAFAna/Extrap/ModularExtrap.h"

#include "CAFAna/Core/Cut.h"
#include "CAFAna/Core/HistAxis.h"
#include "CAFAna/Core/IRecordSource.h"
#include "CAFAna/Core/Loaders.h"
#include "CAFAna/Core/SystShifts.h"
#include "CAFAna/Core/Var.h"
#include "CAFAna/Core/Weight.h"

namespace ana
{
  class IDecomp;

  // Nue extrapolation:
  //    use ND numu candidates (numuDecomp) to extrapolate signal (mu->e, mubar->ebar)
  //    and ND nue candidates (nueDecomp) to extrapolate background components
  //    (mu->mu, e->e, NC, NCbar).
  class NueExtrap : public ModularExtrap
  {
    public:
      NueExtrap(IInteractionSource &nearDetSrc,
                IInteractionSource &farDetMCnonswapSrc,
                IInteractionSource &farDetMCfluxswapSrc,
                IInteractionSource &farDetMCtauswapSrc,
                const IDecomp &nueDecomp,
                const IDecomp &numuDecomp,
                const HistAxis &axis,
                const HistAxis &axisNumuND,
                const Cut &fdcut,
                const Cut &nueNDcut,
                const Cut &numuNDcut,
                const SystShifts &shiftMC = kNoShift,
                const Weight &weight = kUnweighted);

      NueExtrap(Loaders &loaders,
                const IDecomp &nueDecomp,
                const IDecomp &numuDecomp,
                const HistAxis &axis,
                const HistAxis &axisNumuND,
                const Cut &fdcut,
                const Cut &nueNDcut,
                const Cut &numuNDcut,
                ana::RecoType recoIxnType,
                const SystShifts &shiftMC = kNoShift,
                const Weight &weight = kUnweighted);
  };
}
