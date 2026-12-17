#!/bin/bash

: "${APP:?APP must be set}"
: "${OUTPUT_BASENAME:?OUTPUT_BASENAME must be set}"
: "${DEFAULT_FCL:?DEFAULT_FCL must be set}"
: "${OUTDIR:?OUTDIR must be set}"

echo "Running on $(hostname) at ${GLIDEIN_Site}. GLIDEIN_DUNESite = ${GLIDEIN_DUNESite}"

BUNDLE_DIR="${INPUT_TAR_DIR_LOCAL}/GeoEff"
INPUT_DIR="${BUNDLE_DIR}/inputs"
SETUP_SCRIPT="${BUNDLE_DIR}/scripts/grid/step3_etrim/setupNDEff-grid.sh"

echo "pwd: $(pwd)"
echo "ls -l INPUT_TAR_DIR_LOCAL: ${INPUT_TAR_DIR_LOCAL}"
ls -l "${INPUT_TAR_DIR_LOCAL}"

if [ ! -e "${SETUP_SCRIPT}" ]; then
  echo "Error, setup script not found: ${SETUP_SCRIPT}"
  exit 1
fi
echo "Start to run . ${SETUP_SCRIPT}"
. "${SETUP_SCRIPT}"

setup ifdhc

export IFDH_CP_MAXRETRIES=2
export XRD_CONNECTIONRETRY=32
export XRD_REQUESTTIMEOUT=14400
export XRD_REDIRECTLIMIT=255
export XRD_LOADBALANCERTTL=7200
export XRD_STREAMTIMEOUT=14400

ifdh mkdir_p "${OUTDIR}" || { echo "Error creating or checking ${OUTDIR}"; exit 2; }
echo "Finished checking outdir: ${OUTDIR}"

# Read inputs over the dCache WebDAV door instead of xrootd. The UPS ROOT/xrootd
# that setup_step3.sh brings (xrootd v5_5_5a) cannot load the image token plugin
# (libXrdSecztn v5.7.x), so root:// reads fail with "Auth failed". ifdh runs gfal
# for https with a clean environment. Same helper as step2_muon/run_FDcombEff.sh.
# Accepts root://fndca1..., /pnfs/dune/... and https://... entries.
to_https() {
  local f="$1"
  case "$f" in
    root://fndca1.fnal.gov:1094/pnfs/fnal.gov/usr/*)
      echo "https://fndcadoor.fnal.gov:2880/${f#root://fndca1.fnal.gov:1094/pnfs/fnal.gov/usr/}" ;;
    /pnfs/*)
      echo "https://fndcadoor.fnal.gov:2880/${f#/pnfs/}" ;;
    *)
      echo "$f" ;;
  esac
}

myinfilehadron=""
(( LINE_N = ${PROCESS} + 1 ))

for ifile in $(cat "${INPUT_DIR}/myOutputFDGeoEffHadron.txt" | head -${LINE_N} | tail -1); do
  myinfilehadron=${ifile}
done

myinfilemu=""
for ifile2 in $(cat "${INPUT_DIR}/myOutputFDGeoEffMu.txt" | head -${LINE_N} | tail -1); do
  myinfilemu=${ifile2}
done

echo "Got input file hadron: ${myinfilehadron}"
echo "Got input file mu: ${myinfilemu}"

if [ -z "${myinfilehadron}" ] || [ -z "${myinfilemu}" ]; then
  echo "Error, missing input file for PROCESS=${PROCESS}. Exiting."
  exit 1
fi

# Line N of both lists must be the same event sample: the step 2 output of a
# step 1 file is named <step1 basename>_MuCombinedEff.root. The app itself
# refuses files with different event counts; this only warns early.
hadbase="$(basename "${myinfilehadron}" .root)"
mubase="$(basename "${myinfilemu}" .root)"
case "${mubase}" in
  "${hadbase}"*) ;;
  *) echo "Warning: muon file ${mubase} does not look like the pair of hadron file ${hadbase}" ;;
esac

cd "${_CONDOR_JOB_IWD}"

myinfilehadron="$(to_https "${myinfilehadron}")"
myinfilemu="$(to_https "${myinfilemu}")"
echo "ifdh cp -D ${myinfilehadron} ${myinfilemu} ${_CONDOR_JOB_IWD}"
if ! ifdh cp -D "${myinfilehadron}" "${myinfilemu}" "${_CONDOR_JOB_IWD}"; then
  echo "Error copying input files: ${myinfilehadron} ${myinfilemu}"
  exit 2
fi
localhadron="${_CONDOR_JOB_IWD}/$(basename "${myinfilehadron}")"
localmu="${_CONDOR_JOB_IWD}/$(basename "${myinfilemu}")"
for f in "${localhadron}" "${localmu}"; do
  if [ ! -s "${f}" ]; then
    echo "Error, input file missing after copy: ${f}"
    exit 2
  fi
done
ls -l "${localhadron}" "${localmu}"

if [ -e data ] && [ ! -L data ]; then
  echo "Error, ${_CONDOR_JOB_IWD}/data already exists. Exiting."
  exit 1
fi
ln -sfn "${BUNDLE_DIR}/data" data

# Run configuration: a custom fcl packed by make_bundle.sh (NDGEOEFF_FCL) is
# fcl/job.fcl, otherwise the shipped default for this step.
FCL="${BUNDLE_DIR}/fcl/job.fcl"
[ -f "${FCL}" ] || FCL="${BUNDLE_DIR}/fcl/${DEFAULT_FCL}"
echo "Using fcl: ${FCL}"
echo "${BUNDLE_DIR}/bin/${APP} --fcl ${FCL} --out ${OUTPUT_BASENAME} ${localhadron} ${localmu}"
"${BUNDLE_DIR}/bin/${APP}" --fcl "${FCL}" --out "${OUTPUT_BASENAME}" "${localhadron}" "${localmu}"
echo "Finish ${BUNDLE_DIR}/bin/${APP}"
rm -f "${localhadron}" "${localmu}"

OUTFILE_PREFIX="${OUTFILE_PREFIX:-${OUTPUT_BASENAME%.root}}"
OUTFILE="${OUTFILE_PREFIX}_${CLUSTER}_${PROCESS}.root"

if [ -f "${OUTPUT_BASENAME}" ]; then
  echo "mv ${OUTPUT_BASENAME} ${OUTFILE}"
  mv "${OUTPUT_BASENAME}" "${OUTFILE}"

  ifdh cp -D "${OUTFILE}" "${OUTDIR}"
  IFDH_RESULT=$?
  if [ ${IFDH_RESULT} -ne 0 ]; then
    echo "Error during output copyback. See output logs."
    exit ${IFDH_RESULT}
  fi
else
  echo "Error, output file not found. Exiting."
  exit 1
fi

echo "Completed successfully."
exit 0
