#pragma once
////////////////////////////////////////////////////////////////////////////////
// step3_config.h -- run configuration shared by the three step 3 apps
// (NtupleOutVetoAndTrimE_*). Each app fills Step3Config with its previously
// hard-coded values and LoadStep3Config overrides them from the fcl
// (fcl/step3_Etrim_*.fcl).
////////////////////////////////////////////////////////////////////////////////

#include "GeoEffConfig.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

struct Step3Config {
  // Input data (paths relative to the working directory, i.e. GeoEff/)
  std::string coefficients_file;
  std::string coefficients_hist = "CoeffPRISMUpTo3mOA";
  std::string splines_lephad    = "data/step3/Splines_FDEventRateAtND.root";
  std::string splines_etrue     = "data/step3/Splines_FDEventRateAtND_ETrue.root";

  std::string output_file;

  // Trees in the step 1 (hadron) and step 2 (muon) outputs
  std::string tree_eff    = "effTreeND";
  std::string tree_values = "effValues";
  std::string tree_pos    = "effPosND";
  std::string tree_muon   = "event_data";

  // CAF-like muon cut: rejected if track length < min or Edep/length > max
  double caf_like_min_track_length_cm = 100.;
  double caf_like_max_dEdx_MeV_per_cm = 3.;
  // Skip events / throws above these energies [GeV]
  double max_lepton_mom_GeV = 20.;
  double max_trim_energy_GeV = 20.;

  // ND detector off-axis positions [m] (AssumeEqualEff apps only)
  std::vector<double> nd_detector_positions_m;

  // Vertex x positions inside ND-LAr, generated as in step 1
  std::vector<std::vector<double>> non_dead_regions_cm = {
      {-203.45, -154.45}, {-151.85, -102.85}, {-101.35, -52.35}, {-49.75, -0.75},
      {0.75, 49.75}, {52.35, 101.35}, {102.85, 151.85}, {154.45, 203.45}};
  double vtx_step_cm = 7.0;
  int vtx_points_per_region = 6;

  // Oscillation parameters (oscillated apps only), see GeoEffOscConfig.h
  fhicl::ParameterSet osc;

  /// First generated vertex x [cm] (start of the first region + one step,
  /// as in step 1). Used to fill the per-event histograms and the CAF-like
  /// weight exactly once per event. Default: -203.45 + 7 = -196.45.
  double ReferenceVtxX() const {
    return non_dead_regions_cm.at(0).at(0) + vtx_step_cm;
  }
  /// Number of vertex x positions per detector position (default 8 * 6 = 48).
  int VtxPerDetectorPosition() const {
    return int(non_dead_regions_cm.size()) * vtx_points_per_region;
  }
  std::vector<std::pair<double, double>> NonDeadRegions() const {
    std::vector<std::pair<double, double>> out;
    for (auto const &r : non_dead_regions_cm) out.emplace_back(r.at(0), r.at(1));
    return out;
  }
};

/// Override the app defaults d with the values in the fcl.
inline Step3Config LoadStep3Config(geoeff::Config const &cfg, Step3Config d,
                                   std::string const &out_override,
                                   bool with_detector_positions, bool with_osc) {
  d.coefficients_file = cfg.Get<std::string>("inputs.coefficients_file", d.coefficients_file);
  d.coefficients_hist = cfg.Get<std::string>("inputs.coefficients_hist", d.coefficients_hist);
  d.splines_lephad    = cfg.Get<std::string>("inputs.splines_lephad", d.splines_lephad);
  d.splines_etrue     = cfg.Get<std::string>("inputs.splines_etrue", d.splines_etrue);
  d.output_file = out_override.empty() ? cfg.Get<std::string>("output_file", d.output_file) : out_override;

  d.tree_eff    = cfg.Get<std::string>("input_trees.eff", d.tree_eff);
  d.tree_values = cfg.Get<std::string>("input_trees.values", d.tree_values);
  d.tree_pos    = cfg.Get<std::string>("input_trees.positions", d.tree_pos);
  d.tree_muon   = cfg.Get<std::string>("input_trees.muon", d.tree_muon);

  d.caf_like_min_track_length_cm = cfg.Get<double>("caf_like_muon_cut.min_track_length_cm", d.caf_like_min_track_length_cm);
  d.caf_like_max_dEdx_MeV_per_cm = cfg.Get<double>("caf_like_muon_cut.max_dEdx_MeV_per_cm", d.caf_like_max_dEdx_MeV_per_cm);
  d.max_lepton_mom_GeV  = cfg.Get<double>("max_lepton_mom_GeV", d.max_lepton_mom_GeV);
  d.max_trim_energy_GeV = cfg.Get<double>("max_trim_energy_GeV", d.max_trim_energy_GeV);

  if (with_detector_positions) {
    d.nd_detector_positions_m = cfg.Get<std::vector<double>>("nd_detector_positions_m", d.nd_detector_positions_m);
  }
  d.non_dead_regions_cm   = cfg.Get<std::vector<std::vector<double>>>("vtx_x.non_dead_regions_cm", d.non_dead_regions_cm);
  d.vtx_step_cm           = cfg.Get<double>("vtx_x.step_cm", d.vtx_step_cm);
  d.vtx_points_per_region = cfg.Get<int>("vtx_x.points_per_region", d.vtx_points_per_region);
  if (with_osc) d.osc = cfg.GetPSet("osc");

  for (auto const &r : d.non_dead_regions_cm) {
    if (r.size() != 2) {
      std::cerr << "[ERROR] vtx_x.non_dead_regions_cm entries must be [start, end] pairs" << std::endl;
      std::exit(1);
    }
  }
  if (d.non_dead_regions_cm.empty() || d.vtx_points_per_region <= 0) {
    std::cerr << "[ERROR] vtx_x needs at least one region and points_per_region > 0" << std::endl;
    std::exit(1);
  }
  std::cout << "[GeoEff cfg] reference vtx x (CAF-like weight) = " << d.ReferenceVtxX()
            << " cm, vtx positions per detector position = " << d.VtxPerDetectorPosition() << std::endl;
  return d;
}
