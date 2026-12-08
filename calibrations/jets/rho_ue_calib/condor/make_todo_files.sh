#!/bin/bash
# Job list of the rho UE calibration from a list of DST files (e.g. HIJING DSTs, full paths),
# one job per file: <listdir>/<run>_<job>.list and <listdir>/todo.txt for rhouecalib.job.
# <job> = 00000, 00001, ...: the segment number of a file name need not be unique in the list.
#   make_todo_files.sh <file list> <listdir> <run number> [files per job, default 1]
# Choose the files per job so that a job runs about 30 minutes.
if [ $# -lt 3 ]; then
  echo "usage: make_todo_files.sh <file list> <listdir> <run number> [files per job]"
  exit 1
fi
FILES=$(readlink -f "$1")
LISTDIR=$2
RUN=$3
PERJOB=${4:-1}
mkdir -p "${LISTDIR}"
LISTDIR=$(readlink -f "${LISTDIR}")
if [ ! -f "${FILES}" ] || [ "$(dirname "${FILES}")" = "${LISTDIR}" ]; then
  echo "Error: no file list $1, or it is inside ${LISTDIR}, whose *.list files are replaced"
  exit 1
fi
find "${LISTDIR}" -maxdepth 1 \( -name '*.list' -o -name 'todo.txt' \) -delete
n=0
njobs=0
list=""
while read -r file; do
  [ -n "${file}" ] || continue
  if [ $((n % PERJOB)) -eq 0 ]; then
    seg=$(printf '%05d' "${njobs}")
    list="${LISTDIR}/${RUN}_${seg}.list"
    : > "${list}"
    echo "${RUN} ${seg} ${list}" >> "${LISTDIR}/todo.txt"
    njobs=$((njobs + 1))
  fi
  echo "${file}" >> "${list}"
  n=$((n + 1))
done < "${FILES}"
echo "${n} files in ${njobs} jobs -> ${LISTDIR}/todo.txt"
