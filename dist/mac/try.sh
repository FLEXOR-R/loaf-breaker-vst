#!/usr/bin/env bash
# The Mac's installer tried (28 Dec 2026).
#   dist/mac/try.sh                              anywhere, in a second: the package made by stand-ins for Apple's tools, its scripts and its uninstaller run on a folder that plays the disk
#   dist/mac/try.sh PACKAGE.pkg NAME FOLDER AU   on a Mac nobody uses (GitHub's): installed for everybody, over an old copy, updated, checked by auval (AU: its four letters), taken off
set -u
here="$(cd "$(dirname "$0")" && pwd)"; fails=0; n=0
ok() { n=$((n + 1)); if "${@:2}"; then :; else echo "FAIL: $1"; fails=$((fails + 1)); fi; }
no() { ! "$@"; }
last() { echo "the Mac's installer: $((n - fails)) ok, $fails FAIL"; [ $fails = 0 ]; exit; }
w="$(mktemp -d)"; trap 'rm -rf "${w:?}"' EXIT

if [ $# = 0 ]; then
    N="LOAF BREAKER"; V=Library/Audio/Plug-Ins/VST3; C=Library/Audio/Plug-Ins/Components
    mkdir -p "$w/bin" "$w/src"
    printf '#!/bin/bash\n[ "$1" != --analyze ] || { echo analyzed > "${@: -1}"; exit 0; }\nfor a; do case "$p" in --root) r="$a" ;; --scripts) s="$a" ;; --install-location) l="$a" ;; --component-plist) [ -s "$a" ] || exit 1 ;; esac; p="$a"; done\nmkdir "$a" && cp -R "$r" "$a/root" && cp -R "$s" "$a/scripts" && echo "$l" > "$a/to"\n' > "$w/bin/pkgbuild"
    printf '#!/bin/bash\nmkdir "$7" && cp "$2" "$7/distribution.xml" && cp -R "$4" "$7/pkgs" && cp -R "$6" "$7/res"\n' > "$w/bin/productbuild"
    printf '#!/bin/bash\n[ "$1" = -c ] && [ -s "$3" ]\n' > "$w/bin/PlistBuddy"
    printf '#!/bin/bash\nexit 1\n' | tee "$w/bin/pkgutil" "$w/bin/killall" > /dev/null
    chmod +x "$w/bin"/*; export PATH="$w/bin:$PATH"
    for k in vst3 component app; do mkdir -p "$w/src/$N.$k/Contents/MacOS"; echo "new $k" > "$w/src/$N.$k/Contents/MacOS/$N"; done
    echo licences > "$w/src/THIRD-PARTY.txt"; echo readme > "$w/readme"
    P="$w/out.pkg"; ok "the package is made" "$here/make_pkg.sh" "$N" 0.9.139 "0.9.139 TEST 175" "$w/src" "$w/readme" "$P" > "$w/log"
    for f in vst3 au app docs; do ok "$f.pkg is in it, and named" test -d "$P/pkgs/$f.pkg" -a -n "$(grep ">$f.pkg<" "$P/distribution.xml")"; done
    ok "nothing left to fill in" no grep -rl "@[A-Z]*@" "$P"
    ok "one number everywhere" test "$(grep -o 'version="0[^"]*"' "$P/distribution.xml" | sort -u)" = 'version="0.9.139"'

    export ROOT="$w/disk" WHO=someone HOME_OF="$w/disk/Users/someone" HOME="$w/disk/Users/someone"
    put() {   # put HOME-OR-ROOT: what Apple's Installer does, a part after the other
        for f in vst3 au app docs; do
            bash "$P/pkgs/$f.pkg/scripts/preinstall" "$P" "$1$(cat "$P/pkgs/$f.pkg/to")" "$1" / || return 1
            mkdir -p "$1$(cat "$P/pkgs/$f.pkg/to")"; cp -R "$P/pkgs/$f.pkg/root/." "$1$(cat "$P/pkgs/$f.pkg/to")/"
            bash "$P/pkgs/$f.pkg/scripts/postinstall" "$P" "$1$(cat "$P/pkgs/$f.pkg/to")" "$1" / || return 1
        done
    }
    old() { for f in "$V/$N.vst3" "$C/$N.component" "Applications/$N.app"; do mkdir -p "$1/$f"; echo old > "$1/$f/old"; done; }
    theirs() { [ -e "$HOME/Documents/$N/Kicks/MINE.lbkick" ] && [ -e "$HOME/Library/Application Support/$N/set" ] && [ -d "$ROOT/$V/$N BLACK.vst3" ] && [ -d "$ROOT/$V/SOMEONE ELSE.vst3" ]; }
    whole() { diff -r "$w/src/$N.vst3" "$1/$V/$N.vst3" && diff -r "$w/src/$N.component" "$1/$C/$N.component" && diff -r "$w/src/$N.app" "$1/Applications/$N/$N.app" && [ -x "$1/Applications/$N/Uninstall $N.command" ]; }
    none() { [ -z "$(find "$1/Library/Audio" "$1/Applications" -name "$N.*" -o -name "$N" 2> /dev/null)" ]; }
    mkdir -p "$HOME/Documents/$N/Kicks" "$HOME/Library/Application Support/$N" "$ROOT/$V/$N BLACK.vst3" "$ROOT/$V/SOMEONE ELSE.vst3"; touch "$HOME/Documents/$N/Kicks/MINE.lbkick" "$HOME/Library/Application Support/$N/set"

    old "$HOME"; old "$ROOT"
    ok "for everybody, over old copies" put "$ROOT"; ok "whole, nothing of the old one in it" whole "$ROOT"; ok "the user's own copy is gone" none "$HOME"
    ok "a zip's program is gone from Applications" no test -e "$ROOT/Applications/$N.app"; ok "the player's things, the other plugins" theirs
    ok "for one person, everybody's there: it says no" no put "$HOME" 2> /dev/null; ok "and nothing is twice" none "$HOME"
    un="$ROOT/Applications/$N/Uninstall $N.command"
    ok "the uninstaller asks" grep -q "Nothing was changed" <(echo n | bash "$un"); ok "and no is no" whole "$ROOT"
    ok "taken off" env YES=1 bash "$un" > "$w/log"; ok "nothing is left" none "$ROOT"; ok "the player's things, the other plugins" theirs
    old "$HOME"
    ok "for one person" put "$HOME"; ok "whole" whole "$HOME"; ok "nothing for everybody" none "$ROOT"
    ok "then for everybody" put "$ROOT"; ok "whole" whole "$ROOT"; ok "the user's plugins are gone" test ! -e "$HOME/$V/$N.vst3" -a ! -e "$HOME/$C/$N.component" -a ! -e "$HOME/Applications/$N/$N.app"
    echo mine > "$ROOT/Applications/$N/a song.txt"
    ok "taken off" env YES=1 bash "$un" > "$w/log"; ok "a file put in its folder stays" test "$(ls -A "$ROOT/Applications/$N")" = "a song.txt"
    ok "the player's things, the other plugins" theirs; last
fi

pkg="$1"; name="$2"; src="$3"; au="$4"; V="/Library/Audio/Plug-Ins/VST3/$name.vst3"; C="/Library/Audio/Plug-Ins/Components/$name.component"; A="/Applications/$name"
kick="$HOME/Documents/LOAF BREAKER/Kicks/TRY.lbkick"; mkdir -p "$(dirname "$kick")"; echo kick > "$kick"
whole() { diff -r "$src/$name.vst3" "$V" && diff -r "$src/$name.component" "$C" && diff -r "$src/$name.app" "$A/$name.app"; }
for d in "$HOME" ""; do sudo mkdir -p "$d/Library/Audio/Plug-Ins/VST3/$name.vst3/Contents"; echo old | sudo tee "$d/Library/Audio/Plug-Ins/VST3/$name.vst3/Contents/old" > /dev/null; done
echo "- over old copies"
ok "it installs" sudo installer -pkg "$pkg" -target /
ok "whole, nothing of the old one in it" whole; ok "the user's own copy is gone" no test -e "$HOME$V"
for b in "$V" "$C" "$A/$name.app"; do ok "its signature: $b" codesign --verify --deep --strict "$b"; done
for f in README.txt THIRD-PARTY.txt "Uninstall $name.command"; do ok "$f" test -s "$A/$f"; done
rm -rf "$HOME/Library/Audio/Plug-Ins/Components/$name.component"   # (the check before this one put it there)
check() { "$here/../../.github/within.sh" 400 auval -v aumu "$au" Flxr > "$w/auval" 2>&1 || { tail -20 "$w/auval"; return 1; }; }
sleep 3; ok "Logic's own check, on the one installed" check
echo "- an update"
ok "it installs again" sudo installer -pkg "$pkg" -target /; ok "whole" whole
echo "- taken off"
ok "the uninstaller" env YES=1 bash "$A/Uninstall $name.command"
ok "nothing is left" test ! -e "$V" -a ! -e "$C" -a ! -e "$A"; ok "macOS has forgotten it" test -z "$(pkgutil --pkgs | grep "com.FLEXOR")"
ok "the player's kick" test "$(cat "$kick")" = kick; rm -f "$kick"; last
