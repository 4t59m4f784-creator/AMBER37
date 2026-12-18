#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p smk/scratch fm1/scratch
for model in "$@"; do
  img="../web/downloads/Amber37-Beta1-$model-FACTORY.fwsc"
  if [ "$model" = fm1 ]; then
    (cd fm1 && clang -std=c11 -O2 -UNDEBUG -Ifirmware/hal -Ifirmware/src ../tests/fm_loader.c -o scratch/fm && scratch/fm "$img" "$img")
  else
    case "$model" in
      elite) name="SMK-37 Elite" ;;
      pro) name="SMK-37 Pro" ;;
      *) exit 1 ;;
    esac
    (cd smk && clang -std=c11 -O2 -UNDEBUG -DBOARD_SMK37=1 "-DSMK_MODEL=\"$name\"" "-DFELUCCA_ID=\"ota-${name}_900\"" -DKONSEQUENT_BOARD=1 -Ifirmware/hal -Ifirmware/src ../tests/factory_loader.c -o scratch/check && scratch/check "$img" "$img")
  fi
done
