#pragma once
////////////////////////////////////////////////////////////////////////////////
// GeoEffOscConfig.h -- set oscillation parameters from an fcl table.
//
// Same keys and semantics as ConfigureCalc in CAFAna/PRISM/src/PRISMUtils.cxx
// (keep the two in sync), but applied on top of the calculator passed in
// (ana::DefaultOscCalc() in the step 3 apps) instead of NuFitOscCalc(1).
// A separate copy is needed because the standalone / grid builds do not link
// CAFAnaPRISM.
//
//   th13, ss2th13 : theta13 [rad], or sin^2(2 theta13)
//   dmsq32, dmsq21: mass splittings [eV^2]
//   ssth23, ssth12: sin^2(theta23), sin^2(theta12)
//   deltapi       : delta_CP in units of pi
//   rho           : matter density [g/cm^3]
////////////////////////////////////////////////////////////////////////////////

#include "fhiclcpp/ParameterSet.h"

#include "OscLib/IOscCalc.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>

namespace geoeff {

inline void ApplyOscConfig(fhicl::ParameterSet const &ps,
                           osc::IOscCalcAdjustable *calc) {
  static std::set<std::string> const keys{"th13",   "dmsq32", "ssth23", "deltapi",
                                          "dmsq21", "ssth12", "rho",    "ss2th13"};
  for (std::string const &k : ps.get_names()) {
    if (!keys.count(k)) {
      std::cerr << "[ERROR]: Unexpected key in oscillation configuration: " << k
                << " (allowed: th13 ss2th13 dmsq32 ssth23 deltapi dmsq21 ssth12 rho)"
                << std::endl;
      std::abort();
    }
  }
  auto log = [](char const *k, double v) {
    std::cout << "[GeoEff cfg] osc." << k << " = " << v << std::endl;
  };
  if (ps.has_key("rho"))     { double v = ps.get<double>("rho");     log("rho", v);     calc->SetRho(v); }
  if (ps.has_key("dmsq21"))  { double v = ps.get<double>("dmsq21");  log("dmsq21", v);  calc->SetDmsq21(v); }
  if (ps.has_key("dmsq32"))  { double v = ps.get<double>("dmsq32");  log("dmsq32", v);  calc->SetDmsq32(v); }
  if (ps.has_key("th13"))    { double v = ps.get<double>("th13");    log("th13", v);    calc->SetTh13(v); }
  if (ps.has_key("ssth12"))  { double v = ps.get<double>("ssth12");  log("ssth12", v);  calc->SetTh12(std::asin(std::sqrt(v))); }
  if (ps.has_key("ssth23"))  { double v = ps.get<double>("ssth23");  log("ssth23", v);  calc->SetTh23(std::asin(std::sqrt(v))); }
  if (ps.has_key("ss2th13")) { double v = ps.get<double>("ss2th13"); log("ss2th13", v); calc->SetTh13(std::asin(std::sqrt(v)) / 2); }
  if (ps.has_key("deltapi")) { double v = ps.get<double>("deltapi"); log("deltapi", v); calc->SetdCP(v * M_PI); }
  if (ps.get_names().empty()) {
    std::cout << "[GeoEff cfg] osc = {} (ana::DefaultOscCalc, PDG values)" << std::endl;
  }
}

} // namespace geoeff
