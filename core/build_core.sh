#!/bin/sh
# The firmware's core as a shared library: core/build_core.sh OUT [CC]   (liblbcore.so on Linux, lbcore.dll with
# MinGW-w64's gcc on Windows, liblbcore.dylib with clang on a Mac: arm64 + x86_64). Needs the firmware's generated headers first: (cd firmware && ./build.sh --host), or
# the CI's "gen" artifact (firmware/app/bank_data.h, firmware/app/build/gen/).
set -e
cd "$(dirname "$0")/.."
OUT="$1"; CC="${2:-cc}"
F=firmware; B=$F/base
INC="-Icore -I$B/host -I$B/device -I$B/include -I$B/lib -I$F/app -I$F/app/build/gen -I$F/app/dsp"
FLAGS="-O2 -ffp-contract=off -std=gnu99 -w -DPLAT_HOST -DPLAT_WEB -DPLAT_RFM1 -DFM1B_MIRROR=1 -DLB_BIG=1 -DLB_BIGX=${LB_BIGX:-0} -DAPP_VERSION=\"VST\" -fvisibility=hidden -ffunction-sections -fdata-sections"
SHARED="-shared"
GC="-Wl,--gc-sections"                   # (28 Dec 2026: the simulator's own test code and its 3 MB of scratch stay out)
case "$OUT" in
    *.dll) PIC=""; LIBS="-static -static-libgcc -Wl,-Bstatic -lpthread -lwinmm" ;;
    *.dylib) # macOS: one library for Apple Silicon and Intel, macOS 11 on
        MAC="-arch arm64 -arch x86_64 -mmacosx-version-min=11.0"
        FLAGS="$FLAGS $MAC"; PIC="-fPIC"; LIBS="$MAC"; SHARED="-dynamiclib -install_name @rpath/liblbcore.dylib"; GC="-Wl,-dead_strip" ;;
    *) PIC="-fPIC"; LIBS="-lm" ;;
esac
TMP="$(mktemp -d)"
for f in $F/app/dsp/*.c; do
    $CC $FLAGS $PIC $INC -c "$f" -o "$TMP/$(basename "$f" .c).o" &
done
mkdir "$TMP/ends"                        # (first and last on the link line: where the core's variables begin and end, core/lbtwin.c)
for f in lb_lo lb_hi; do $CC $FLAGS $PIC -c core/$f.c -o "$TMP/ends/$f.o"; done
$CC $FLAGS $PIC $INC -c core/lbcore.c -o "$TMP/lbcore.o"
wait
$CC $SHARED $GC -o "$OUT" "$TMP/ends/lb_lo.o" "$TMP"/*.o "$TMP/ends/lb_hi.o" $LIBS
rm -rf "$TMP"
# Every function of lbcore.h must be found in it by its name, as the plugin does (28 Dec 2026: one written before its header was read stayed inside
# the Mac's library, clang's way: the plugin had no core at all there, and no check of the core's own saw it)
case "$OUT" in
    *.dll) GOT="$("${CC%gcc}objdump" -p "$OUT")" ;;
    *.dylib) GOT="$(nm -gU "$OUT" | sed 's/ _lb_/ lb_/')" ;;
    *) GOT="$(nm -D --defined-only "$OUT")" ;;
esac
for f in $(grep -o '^LB_API [^(]*' core/lbcore.h | awk '{ print $NF }' | tr -d '*'); do
    printf '%s\n' "$GOT" | grep -q "[ 	]$f\$" || { echo "core: $f is not in $OUT"; exit 1; }
done
echo "core: $OUT"
