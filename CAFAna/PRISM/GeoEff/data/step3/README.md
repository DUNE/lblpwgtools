# Step 3 input/output data

The step 3 executables read several inputs from this directory using paths
relative to `lblpwgtools/CAFAna/PRISM/GeoEff` (for example
`data/step3/FileWithCoeffsNuMu.root` and `data/step3/Splines_FDEventRateAtND.root`),
and write their outputs into the current working directory.
`PRISMPred_*.root` are the standard PRISM predictions used by
`macros/step3_etrim/PlotAllOAPosWithCAFLikeCutClean.C`.

Run them from `lblpwgtools/CAFAna/PRISM/GeoEff` (two levels up), for example:

```bash
cd ../..
build/bin/NtupleOutVetoAndTrimE_AssumeEqualEffAtAllOA_NOOscSpectrumNOCAFAna_FDRateAtND <args>
```

With the full CAFAna build, the executables are on your `PATH` after sourcing
`CAFAnaEnv.sh`, so you can drop the `build/bin/` prefix.

Tracked inputs (force-added; `*.root` is otherwise ignored by `CAFAna/.gitignore`):

| File | Used by |
|---|---|
| `FileWithCoeffsNuMu.root` | step 3 apps with oscillations, AllOAPos (PRISM coefficients) |
| `FileWithCoeffsNuMuNoOscFlatRunPlan.root` | step 3 app without oscillations |
| `Splines_FDEventRateAtND.root` | FD event rate at ND vs off-axis position, in (E_lep, E_had) bins |
| `Splines_FDEventRateAtND_ETrue.root` | the same in true E_nu bins (weight of the main spectra) |
| `FileWithCoeffsNuMuNoOsc.root` | `macros/step3_etrim/PlotCoefficients.C` |
| `PRISMPred_*.root` | reference PRISM predictions for `macros/step3_etrim/PlotAllOAPosWithCAFLikeCutClean.C` |

Any other `*.root` here is a step 3 output and stays untracked. To add a new input,
use `git add -f`.
