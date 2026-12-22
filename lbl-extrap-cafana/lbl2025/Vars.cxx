#include "lbl2025/Vars.h"

#include <iostream>
#include <ostream>

namespace lbl2025
{
  const ana::Var kRecoEnu_calo([](const caf::SRInteractionProxy* sri) {
      // Enu.calo is filled in MeV by the ND (2x2 Pandora) reconstruction but
      // in GeV by the FD (Pandora) reconstruction. Normalise everything to
      // GeV here so that a single axis/binning (in GeV) can be used for both
      // detectors. Detect which convention applies via the detector-enabled
      // flags in meta: FD samples have meta.fd_hd/fd_vd enabled, ND samples
      // do not.
      // FIXME: this unit mismatch should ideally be fixed upstream in the
      // CAF production so this conversion isn't needed here.
      const caf::SRProxy * sr = sri->Ancestor<caf::SRProxy>();
      auto val = sri->Enu.calo;
      if ( !(sr->meta.fd_hd.enabled || sr->meta.fd_vd.enabled)  )
        val *= 1e-3; // MeV -> GeV (ND only)
      return val;
      });
}
