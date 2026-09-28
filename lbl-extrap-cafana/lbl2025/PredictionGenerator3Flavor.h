#include "CAFAna/Core/HistAxis.h"
#include "CAFAna/Core/Cut.h"
#include "CAFAna/Core/Weight.h"
#include "CAFAna/Prediction/PredictionExtrap.h"
#include "CAFAna/Prediction/PredictionGenerator.h"

#include "lbl2025/NumuDecomp.h"
#include "lbl2025/NumuExtrap.h"
#include "lbl2025/NueDecomp.h"
#include "lbl2025/NueExtrap.h"


namespace lbl2025
{
  // TODO: Add ND data shifts.
  class NumuExtrapGenerator : public ana::IPredictionGenerator {
    public:
      NumuExtrapGenerator(const ana::HistAxis axis,
                          const ana::Cut cutFD,
                          const ana::Cut cutND,
                          const ana::Weight wei = ana::kUnweighted);

      std::unique_ptr<ana::IPrediction> Generate(ana::Loaders& loaders, const ana::RecoType& ixnRecoType, const ana::SystShifts& shiftMC = ana::kNoShift) const override;

    private:
      const ana::HistAxis fAxis;
      const ana::Cut fCutFD;
      const ana::Cut fCutND;
      const ana::Weight fWei;
  };

  // TODO: Add ND data shifts.
  class NueExtrapGenerator : public ana::IPredictionGenerator {
    public:
      NueExtrapGenerator(const ana::HistAxis axis,
                         const ana::HistAxis axisNumuND,
                         const ana::Cut cutFD,
                         const ana::Cut cutNDNue,
                         const ana::Cut cutNDNumu,
                         const ana::Weight wei = ana::kUnweighted);

      std::unique_ptr<ana::IPrediction> Generate(ana::Loaders& loaders, const ana::RecoType& ixnRecoType, const ana::SystShifts& shiftMC = ana::kNoShift) const override;

    private:
      const ana::HistAxis fAxis;
      const ana::HistAxis fAxisNumuND;
      const ana::Cut fCutFD;
      const ana::Cut fCutNDNue;
      const ana::Cut fCutNDNumu;
      const ana::Weight fWei;
  };
}
