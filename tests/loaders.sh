#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p smk/scratch fm1/scratch
for target in smk fm1; do
  smk_board=0
  if [ "$target" = smk ]; then smk_board=1; fi
  clang -std=c11 -O2 -UNDEBUG -DBOARD_SMK37=$smk_board tests/fm_screen.c -o "$target/scratch/check-screen"
  "$target/scratch/check-screen" > "$target/scratch/update-screen.ppm"
done
cmp smk/scratch/update-screen.ppm fm1/scratch/update-screen.ppm
for model in "$@"; do
  img="../web/downloads/Amber37-Beta4-$model-FACTORY.fwsc"
  old="../web/downloads/Amber37-Beta${FROM_BETA:-3}-$model-FACTORY.fwsc"
  new="../web/downloads/Amber37-Beta4-$model-UPDATE.fwsc"
  flags="-std=c11 -O2 -UNDEBUG -DAMBER_UPDATE=1 -Ifirmware/hal -Ifirmware/src"
  if [ "$model" = fm1 ]; then
    (cd fm1 && clang -std=c11 -O2 -UNDEBUG -Ifirmware/hal -Ifirmware/src ../tests/fm_loader.c -o scratch/fm && scratch/fm "$img" "$img")
    (cd fm1 && clang $flags ../tests/fm_loader.c -o scratch/update && scratch/update "$old" "$new")
  else
    case "$model" in
      elite) flags="$flags -DAMBER_ELITE=1"; name="SMK-37 Elite" ;;
      pro) name="SMK-37 Pro" ;;
      *) exit 1 ;;
    esac
    (cd smk && clang -std=c11 -O2 -UNDEBUG -DBOARD_SMK37=1 "-DSMK_MODEL=\"$name\"" "-DFELUCCA_ID=\"ota-${name}_900\"" -DKONSEQUENT_BOARD=1 -Ifirmware/hal -Ifirmware/src ../tests/factory_loader.c -o scratch/check && scratch/check "$img" "$img")
    (cd smk && clang $flags -DBOARD_SMK37=1 "-DSMK_MODEL=\"$name\"" "-DFELUCCA_ID=\"ota-${name}_900\"" -DKONSEQUENT_BOARD=1 -DOBV_VOICE_HW=1 ../tests/update_loader.c -o "scratch/update-$model" && "scratch/update-$model" "$old" "$new")
  fi
done
