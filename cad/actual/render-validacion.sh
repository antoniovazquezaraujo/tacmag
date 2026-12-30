#!/bin/sh
# Regenera STL/PNG de validación mecánica y sondas de intersección.
# OpenSCAD se busca en tools/openscad/ (AppImage, sin tocar el sistema)
# o en el PATH. PNG necesita X (Xvfb) + render software.
set -eu
cd "$(dirname "$0")/../.."
if [ -x tools/openscad/OpenSCAD-2021.01-x86_64.AppImage ]; then
    SCAD="tools/openscad/OpenSCAD-2021.01-x86_64.AppImage --appimage-extract-and-run"
else
    SCAD="openscad"
fi
mkdir -p cad/actual/render/probes
for v in rigido rigido-3x3 explotada; do
    $SCAD -D "variant=\"$v\"" -o "cad/actual/render/tacmag-$v.stl" cad/actual/tacmag.scad
    xvfb-run -a -s "-screen 0 1600x1200x24" env LIBGL_ALWAYS_SOFTWARE=1 \
        $SCAD -D "variant=\"$v\"" --imgsize=1400,1000 \
        --camera=0,0,0,55,0,35,140 --autocenter --viewall --render \
        -o "cad/actual/render/tacmag-$v.png" cad/actual/tacmag.scad
done
for p in pixel-rigido carcasa-esclavo inter-ew inter-ns inter-diag \
         inter-ew-gap001 inter-ew-gap010 inter-ew-gap050 \
         inter-macho-macho inter-hembra-hembra; do
    rm -f "cad/actual/render/probes/$p.stl"  # sonda vacía = sin fichero, no STL viejo
    $SCAD -D "probe=\"$p\"" -o "cad/actual/render/probes/$p.stl" \
        cad/actual/validacion-mecanica-probes.scad || \
        echo "sonda $p vacía (sin intersección)"
done
python3 cad/actual/analisis_mecanica.py > cad/actual/render/analisis-mecanica.txt
echo "OK: cad/actual/render/ (STL, PNG, probes/, analisis-mecanica.json/.txt)"
