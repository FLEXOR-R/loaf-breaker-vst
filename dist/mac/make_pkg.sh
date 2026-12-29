#!/usr/bin/env bash
# LOAF BREAKER VST for the Mac: the installer (28 Dec 2026), made by Apple's own pkgbuild and productbuild, not signed.
#   dist/mac/make_pkg.sh NAME NUMBER LABEL FOLDER README OUT.pkg      (FOLDER: what the zip is made of: NAME.vst3, NAME.component, NAME.app, THIRD-PARTY.txt)
# Three things to tick, for everybody on the Mac (the folders every DAW reads) or for one person (their own ~/Library); and in Applications a folder with the program without a DAW,
# the README, the licences and the uninstaller. The bundles go in as they are, with their ad hoc signatures. dist/mac/try.sh tries it.
set -eu; PATH="$PATH:/usr/libexec"
here="$(cd "$(dirname "$0")" && pwd)"
name="$1"; number="$2"; label="$3"; src="$(cd "$4" && pwd)"; readme="$5"; out="$6"
case "$name" in "LOAF BREAKER") id=com.FLEXOR.LoafBreaker ;; *) id=com.FLEXOR.LoafBreakerBlack ;; esac   # (CMakeLists.txt's LB_BUNDLE; never to change: an update finds the older one by it)
w="$(mktemp -d)"; trap 'rm -rf "${w:?}"' EXIT
fill() { sed -e "s/@NAME@/$name/g" -e "s/@ID@/$id/g" -e "s/@NUMBER@/$number/g" -e "s/@LABEL@/$label/g" "$1"; }

part() {   # part KIND WHERE: what is in $w/root/KIND, as a package of its own
    mkdir -p "$w/scripts/$1" "$w/pkgs"
    for s in preinstall postinstall; do fill "$here/$s" | sed "s/@KIND@/$1/g" > "$w/scripts/$1/$s"; chmod 755 "$w/scripts/$1/$s"; done
    set -- "$1" "$2" --root "$w/root/$1" --identifier "$id.pkg.$1" --version "$number" --install-location "$2" --scripts "$w/scripts/$1" --ownership recommended
    if [ "$1" != docs ]; then
        # it goes where it is said, even if the player moved a copy elsewhere (relocatable), and an older number may take a newer one's place (version checked)
        pkgbuild --analyze --root "$w/root/$1" "$w/$1.plist" > /dev/null
        for k in BundleIsRelocatable BundleIsVersionChecked; do
            PlistBuddy -c "Set :0:$k false" "$w/$1.plist" || PlistBuddy -c "Add :0:$k bool false" "$w/$1.plist"
        done
        set -- "$@" --component-plist "$w/$1.plist"
    fi
    kind="$1"; shift 2
    pkgbuild "$@" "$w/pkgs/$kind.pkg"
}
mkdir -p "$w/root/vst3" "$w/root/au" "$w/root/app/$name" "$w/root/docs/$name" "$w/res"
cp -R "$src/$name.vst3" "$w/root/vst3/"
cp -R "$src/$name.component" "$w/root/au/"
cp -R "$src/$name.app" "$w/root/app/$name/"
cp "$readme" "$w/root/docs/$name/README.txt"; cp "$src/THIRD-PARTY.txt" "$w/root/docs/$name/"
fill "$here/uninstall.sh" > "$w/root/docs/$name/Uninstall $name.command"; chmod 755 "$w/root/docs/$name/Uninstall $name.command"
part vst3 "/Library/Audio/Plug-Ins/VST3"
part au "/Library/Audio/Plug-Ins/Components"
part app "/Applications"
part docs "/Applications"

for f in welcome conclusion; do fill "$here/$f.html" > "$w/res/$f.html"; done
fill "$here/distribution.xml" > "$w/distribution.xml"
productbuild --distribution "$w/distribution.xml" --package-path "$w/pkgs" --resources "$w/res" "$out"
echo "the installer: $out"
