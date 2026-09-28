#pragma once

#include "CAFAna/Core/HistAxis.h"
#include "CAFAna/Core/OscillatableSpectrum.h"
#include "CAFAna/Core/Ratio.h"
#include "CAFAna/Core/SpectrumLoader.h"
#include "CAFAna/Decomp/IDecomp.h"

class TDirectory;
class TH1;

namespace ana
{
  // Simple way to remember what to ask the decomposition for.
  enum class DecompResult {nue, numu, NCtot, NC, NCbar, nuebar, numubar};

  // Base class for component extrapolation.
  class ModularExtrapComponent
  {
    public:
      ModularExtrapComponent() : fCache(OscillatableSpectrum::Uninitialized()), fEvaluated(false) {}
      virtual ~ModularExtrapComponent() {};

      virtual const IDecomp* GetDecomp() const = 0;
      virtual void SaveTo(TDirectory* dir, const std::string& name) const = 0;

      static void SetQuiet(bool quiet = true){fQuiet = quiet;}

      // Interface so that result of Eval() is called only once and cached.
      const OscillatableSpectrum& Return() const;

    protected:
      // Helper function to turn a DecompResult into a string (for storage).
      static std::string DRToString(DecompResult);

      // Core extrapolation math.
      virtual OscillatableSpectrum Eval() const = 0;

      // Form Ratio, but be aware of zero division.
      /** Necessary because root thinks n/0==0, so we lose events when
          low stats cause empty bins. If zero division occurs, ratio is set to
          1 and warning is issued. If numerator is 0 and ratio will be
          multiplied by 0 later, the warning is suppressed. */
      static Ratio FormSmartRatio(
        const Spectrum& num,
        const Spectrum& denom,
        std::string component,
        std::string location,
        const Spectrum& mult
      );

      // Helper function to pick out single Spectrum from a decomposition.
      static Spectrum GetDecompResult(const IDecomp&, DecompResult);

      // Helper function to turn a string into a DecompResult (for loading).
      static DecompResult StringToDR(std::string);

    private:
      mutable OscillatableSpectrum fCache;
      mutable bool fEvaluated;
      static bool fQuiet;

      class DivByZeroCounter
      {
        public:
          DivByZeroCounter(bool quiet = false)
            : fQuiet(quiet)
          {}
          ~DivByZeroCounter();

          std::set<std::tuple<std::string, std::string, int>> fBins;

        private:
          bool fQuiet;
      };
  };

  // "Extrapolates" component by returning FD Monte Carlo.
  class NoReweight: public ModularExtrapComponent
  {
    public:
      NoReweight(IInteractionSource& src,
                 const HistAxis& axis,
                 const Cut& fdcut,
                 const SystShifts& shiftMC,
                 const Weight& weight,
                 const Cut& flavors,
                 IInteractionSource& srcExtra1 = kNullInteractionSource,  // for NC
                 IInteractionSource& srcExtra2 = kNullInteractionSource); // for NC

      OscillatableSpectrum Eval() const override {return fRecoFD;}
      const IDecomp* GetDecomp() const override {return 0;}
      void SaveTo(TDirectory* dir, const std::string& name) const override;

      static std::unique_ptr<NoReweight> LoadFrom(TDirectory* dir, const std::string& name);

    private:
      NoReweight(const OscillatableSpectrum& recoFD) : fRecoFD(recoFD) {}

      OscillatableSpectrum fRecoFD;
  };

  // Extrapolates component using truth-over-truth method.
  class TruthReweight: public ModularExtrapComponent
  {
    public:
      TruthReweight(IInteractionSource& nearDetSrc,
                    const HistAxis& axisFD,
                    const HistAxis& axisND,
                    const Cut& fdcut,
                    const SystShifts& shiftMC,
                    const Weight& weight,
                    std::string label,
                    std::string latex,
                    const Cut& ndcut,
                    const IDecomp& decomp,
                    const DecompResult& decompres,
                    const Cut& ndflavors,
                    IInteractionSource& farDetSrc,
                    const Cut& fdflavors);
      ~TruthReweight();

      OscillatableSpectrum Eval() const override;
      const IDecomp* GetDecomp() const override {return &fDecomp;}
      void SaveTo(TDirectory* dir, const std::string& name) const override;

      static std::unique_ptr<TruthReweight> LoadFrom(TDirectory* dir, const std::string& name);

    private:
      TruthReweight(OscillatableSpectrum recoToTrueND,
                    OscillatableSpectrum trueToRecoFD,
                    const IDecomp& decomp,
                    const DecompResult decompRes,
                    std::string label,
                    std::string latex) 
        : fRecoToTrueND(recoToTrueND),
          fTrueToRecoFD(trueToRecoFD),
          fLabel(label), 
          fLatex(latex),
          fDecomp(decomp), 
          fDecompRes(decompRes) 
      {}

      OscillatableSpectrum fRecoToTrueND;
      OscillatableSpectrum fTrueToRecoFD;
      std::string fLabel;
      std::string fLatex;
      const IDecomp& fDecomp;
      const DecompResult fDecompRes;
      bool fOwnDecomp;
  };

  /// Extrapolates using reco-over-reco method.
  class RecoReweight: public ModularExtrapComponent
  {

    public:
      RecoReweight(
        IInteractionSource& nearDetSrc,
        const HistAxis& axis,
        const Cut& fdcut,
        const SystShifts& shiftMC,
        const Weight& weight,
        std::string label,
        std::string latex,
        const Cut& ndcut,
        const IDecomp& decomposition,
        const DecompResult dr,
        const Cut& ndflavor,
        IInteractionSource& farDetSrc,
        const Cut& fdflavors,
        IInteractionSource& srcExtra1 = kNullInteractionSource, // for NC
        IInteractionSource& srcExtra2 = kNullInteractionSource  // for NC
      );
      ~RecoReweight();
      OscillatableSpectrum Eval() const override;
      void SaveTo(TDirectory* dir, const std::string& name) const override;
      static std::unique_ptr<RecoReweight> LoadFrom(TDirectory* dir, const std::string& name);

      const IDecomp* GetDecomp() const override {return fDecomp;}

    private:
      RecoReweight(
        Spectrum recoND,
        OscillatableSpectrum trueToRecoFD,
        const IDecomp& decomp,
        const DecompResult decompRes,
        std::string label,
        std::string latex
      ) : fRecoND(recoND), fTrueToRecoFD(trueToRecoFD),
          fDecomp(&decomp), fOwnDecomp(false), fDecompRes(decompRes),
          fLabel(label), fLatex(latex) {}

      Spectrum fRecoND;
      OscillatableSpectrum fTrueToRecoFD;
      const IDecomp* fDecomp;
      bool fOwnDecomp;
      const DecompResult fDecompRes;
      std::string fLabel;
      std::string fLatex;

  };
}
