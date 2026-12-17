# Grid submissions on FNAL machines

All commands below are run from `lblpwgtools/CAFAna/PRISM/GeoEff`. Jobs run from a
prebuilt runtime bundle made by `scripts/grid/make_bundle.sh`; worker nodes do not
compile anything.

Build the runtime files once, with the standalone GeoEff build, in the same
`fnal-wn-sl7` Singularity image used for submission and with the environment the
job will use:

```bash
source scripts/env/setup_step3.sh
cmake -S . -B build-step3
cmake --build build-step3 -j
```

The oscillated apps compile `lblpwgtools/CAFAna/Analysis/Calcs.cxx` statically, so
the binaries only need OscLib/ROOT from CVMFS at run time.

>[!NOTE]
>Do not bundle the binaries from the full CAFAna build: they link the CAFAna
>shared libraries, which are not shipped. `make_bundle.sh` refuses them.

Write input file paths into `.txt` files. Job N reads line N of both lists, so
the lists must pair up: the step 2 output of a step 1 file is
`<step 1 basename>_MuCombinedEff.root`. Build the muon list from the hadron list
so the pairing is guaranteed:

```bash
HAD=/pnfs/dune/persistent/users/path/to/hadron/files
MU=/pnfs/dune/persistent/users/path/to/muon/files
: > myOutputFDGeoEffHadron.txt; : > myOutputFDGeoEffMu.txt
for f in "${HAD}"/*.root; do
  b=$(basename "$f" .root)
  [ -f "${MU}/${b}_MuCombinedEff.root" ] || { echo "no muon file for $b"; continue; }
  echo "$f" >> myOutputFDGeoEffHadron.txt
  echo "${MU}/${b}_MuCombinedEff.root" >> myOutputFDGeoEffMu.txt
done
```

The job copies both files to the worker over the dCache https door before
running the app; older lists with `root://fndca1.fnal.gov:1094/...` URLs are
converted the same way. Reading directly over xrootd fails on current worker
images (the UPS xrootd that ROOT brings cannot authenticate with tokens).

Create the runtime bundle:

```bash
bash scripts/grid/make_bundle.sh step3 TarEtrimAnalysis.tar.gz myOutputFDGeoEffHadron.txt myOutputFDGeoEffMu.txt
```

The bundle contains the step 3 binaries, the `data/step3` files the apps open
(found automatically from the `"data/step3/..."` paths in `app/NtupleOutVetoAndTrimE_*.C`),
the setup scripts, the fcl files, and the input lists.

Each `run_NDEff_autogrid*.sh` wrapper uses its own shipped fcl
(`step3_Etrim_NoOsc.fcl`, `step3_Etrim_Osc.fcl`, `step3_Etrim_AllOAPos.fcl`;
`DEFAULT_FCL` in the wrapper). To change e.g. the oscillation parameters, write an
fcl that includes the matching one and pack it with
`NDGEOEFF_FCL=/path/my.fcl bash scripts/grid/make_bundle.sh step3 ...`; it is used as
`fcl/job.fcl` by whichever wrapper you submit, and the bundled `data/step3` files are
the `inputs.*` it names.

>[!IMPORTANT]
>The `data/step3/*.root` files are ignored by git (`CAFAna/.gitignore`); make sure
>they are present in your working copy, otherwise `make_bundle.sh` stops with
>"Missing required file". Worker jobs do not compile the code or copy the full repository. At run time the job creates a `data` symlink to the bundle so the fixed `data/step3/...` paths continue to work.

Submit jobs:

```bash
jobsub_submit -G dune -N 9083 --memory=8GB --disk=1GB --expected-lifetime=3h --cpu=1 --resource-provides=usage_model=DEDICATED,OPPORTUNISTIC,OFFSITE --tar_file_name=dropbox:///exp/dune/app/users/amunoz1/test/NDEff/submit2Grid/SubmitEtrimAnalysisJobs/TarEtrimAnalysis.tar.gz --use-cvmfs-dropbox -l '+SingularityImage=\"/cvmfs/singularity.opensciencegrid.org/fermilab/fnal-wn-sl7:latest\"' --append_condor_requirements='(TARGET.HAS_Singularity==true&&TARGET.HAS_CVMFS_dune_opensciencegrid_org==true&&TARGET.HAS_CVMFS_larsoft_opensciencegrid_org==true&&TARGET.CVMFS_dune_opensciencegrid_org_REVISION>=1105&&TARGET.HAS_CVMFS_fifeuser1_opensciencegrid_org==true&&TARGET.HAS_CVMFS_fifeuser2_opensciencegrid_org==true&&TARGET.HAS_CVMFS_fifeuser3_opensciencegrid_org==true&&TARGET.HAS_CVMFS_fifeuser4_opensciencegrid_org==true)' file:///exp/dune/app/users/amunoz1/test/NDEff/submit2Grid/SubmitEtrimAnalysisJobs/run_NDEff_autogrid.sh
```

>[!NOTE]
>To run with oscillation spectrum use `run_NDEff_autogridOscSpectrum.sh`

For all positions use:

```bash
jobsub_submit -G dune -N 9055 --memory=8GB --disk=1GB --expected-lifetime=3h --cpu=1 --resource-provides=usage_model=DEDICATED,OPPORTUNISTIC,OFFSITE --tar_file_name=dropbox:///exp/dune/app/users/amunoz1/test/NDEff/submit2Grid/SubmitEtrimAnalysisAllPosJobs/TarEtrimAnalysis.tar.gz --use-cvmfs-dropbox -l '+SingularityImage=\"/cvmfs/singularity.opensciencegrid.org/fermilab/fnal-wn-sl7:latest\"' --append_condor_requirements='(TARGET.HAS_Singularity==true&&TARGET.HAS_CVMFS_dune_opensciencegrid_org==true&&TARGET.HAS_CVMFS_larsoft_opensciencegrid_org==true&&TARGET.CVMFS_dune_opensciencegrid_org_REVISION>=1105&&TARGET.HAS_CVMFS_fifeuser1_opensciencegrid_org==true&&TARGET.HAS_CVMFS_fifeuser2_opensciencegrid_org==true&&TARGET.HAS_CVMFS_fifeuser3_opensciencegrid_org==true&&TARGET.HAS_CVMFS_fifeuser4_opensciencegrid_org==true)' file:///exp/dune/app/users/amunoz1/test/NDEff/submit2Grid/SubmitEtrimAnalysisAllPosJobs/run_NDEff_autogridOscSpectrum_AllPos.sh
```

>[!CAUTION]
>Modify paths in the submission command and the output path in the selected `run_NDEff_autogrid*.sh` wrapper.

Eventually move output to more permanent location:

```bash
cp /pnfs/dune/scratch/users/amunoz1/test/FDGeoEffinND/Etrim/Osc/* /pnfs/dune/persistent/users/amunoz1/test/FDGeoEffinND/Etrim/Osc
cp /pnfs/dune/scratch/users/amunoz1/test/FDGeoEffinND/Etrim/NoOsc/* /pnfs/dune/persistent/users/amunoz1/test/FDGeoEffinND/Etrim/NoOsc
```

Sum Etrim histos, when you have multiple output files from the previous step:

```bash
root -q 'macros/step3_etrim/SumEtrimHistos.C("/pnfs/dune/persistent/users/path/to/outputs/",{"hist_visEnuFDEnergy", "hist_EnuFDEnergy", "Oschist_EnuFDEnergy", "LepMomTot","hist_FDTotEnergy","hist_muEdep","hist_muTrackLength","AllThrownEventsVsOAPosVsTotalETrim_FDEvt_","SelectedEventsTwoDHisto_FDEvt_"})'
```

## Comparison PRISM prediction

Use the code `macros/step3_etrim/PlotAllOAPosWithCAFLikeCutClean.C` to plot the comparison plots between geometric efficiency method and the standard PRISM prediction. The file containing the standard prediction is `data/step3/PRISMPred_ERecFromDepWithNeutronEnergyAndTrueEmu_NoSysts_NoOsc_FlatRunPlan_AllOAPos_correcPerFileWeight_NDEffVsEreco.root`.
