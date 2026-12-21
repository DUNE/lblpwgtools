#!/bin/bash

# NDGEOEFF_OUTDIR (pass it with jobsub_submit -e NDGEOEFF_OUTDIR) overrides it.
export OUTDIR=${NDGEOEFF_OUTDIR:-/pnfs/dune/scratch/users/${GRID_USER}/EtrimAnalysis_FromFDGeoEffinND/CombinedEffWithCAFLikeMuCuts/AllOAPosEtrueProb/NoOsc}
export APP=NtupleOutVetoAndTrimE_AssumeEqualEffAtAllOA_NOOscSpectrumNOCAFAna_FDRateAtND
export DEFAULT_FCL=step3_Etrim_NoOsc.fcl
export OUTPUT_BASENAME=FileWithHistEtrim_MuAndHaddEff_VisEtrim_FDEvRateAtND_NDFV4m_NoOsc_NoCoeffsApplied_2DHistosWithSelectedAndThrownEvents_WithCAFLikeMuCut.root

source "${INPUT_TAR_DIR_LOCAL}/GeoEff/scripts/grid/step3_etrim/run_common.sh"
