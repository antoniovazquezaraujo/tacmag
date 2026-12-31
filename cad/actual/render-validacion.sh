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
export OPENSCAD="$SCAD"
mkdir -p cad/actual/render
python3 cad/actual/analisis_mecanica.py --json cad/actual/render/analisis-mecanica.json \
    > cad/actual/render/analisis-mecanica.txt || {
    cat cad/actual/render/analisis-mecanica.txt
    exit 1
}
cat cad/actual/render/analisis-mecanica.txt
if ! command -v xvfb-run >/dev/null; then
    echo "Sin xvfb-run, se omiten los PNG. Se mantienen los STL y el análisis."
fi
for v in esclavo maestro extraccion usb modulo; do
    $SCAD -o "cad/actual/render/tacmag-$v.stl" "cad/actual/$v.scad"
    if command -v xvfb-run >/dev/null; then
        xvfb-run -a -s "-screen 0 1600x1200x24" env LIBGL_ALWAYS_SOFTWARE=1 \
            $SCAD --imgsize=1400,1000 \
            --camera=0,0,0,55,0,35,140 --autocenter --viewall --render \
            -o "cad/actual/render/tacmag-$v.png" "cad/actual/$v.scad"
    fi
done
echo "OK: cad/actual/render/"
