#!/bin/bash
# Takes @NAME@ off this Mac (28 Dec 2026): the VST3, the Audio Unit, the program and this folder, put there by the installer or by hand.
# Double click it in Applications > @NAME@. YES=1 asks nothing. (ROOT, tests alone: a folder that stands for the whole disk)
R="${ROOT:-}"; n="@NAME@"; H="${HOME:?}"; cd /
bundles=("Library/Audio/Plug-Ins/VST3/$n.vst3" "Library/Audio/Plug-Ins/Components/$n.component" "Applications/$n/$n.app" "Applications/$n.app")
papers=("Applications/$n/README.txt" "Applications/$n/THIRD-PARTY.txt" "Applications/$n/Uninstall $n.command")
all=0; mine=0; list=
for f in "${bundles[@]}" "${papers[@]}"; do
    if [ -e "$R/$f" ]; then all=1; list="$list  $R/$f"$'\n'; fi
    if [ -e "$H/$f" ]; then mine=1; list="$list  $H/$f"$'\n'; fi
done
if [ $all$mine = 00 ]; then echo "$n is not on this Mac."; exit 0; fi
echo "This takes $n off this Mac:"; echo; echo "$list"
echo "Your own things stay: Documents/LOAF BREAKER (kicks, presets, FM-1 backups), your projects and your settings."
echo "Close your DAW first."; echo
if [ -z "${YES:-}" ]; then
    printf "Take it off? Type y, then Enter: "; read -r a
    case "$a" in y | Y | yes | YES) ;; *) echo "Nothing was changed."; exit 0 ;; esac
fi
su=; if [ $all = 1 ] && [ -z "$R" ] && [ "$(id -u)" != 0 ]; then su=sudo; echo "It was installed for everybody: macOS asks for your password (nothing shows as you type it)."; fi

bad=0
off() {   # off PATH [sudo]: only a whole path to one of our own bundles, or to one of the three papers
    [ -e "$1" ] || return 0
    case "$1" in
    /*/"@NAME@.vst3" | /*/"@NAME@.component" | /*/"@NAME@.app") $2 rm -rf -- "${1:?}" || bad=1 ;;
    /*/"@NAME@/README.txt" | /*/"@NAME@/THIRD-PARTY.txt" | /*/"Uninstall @NAME@.command" | /*/"@NAME@/.DS_Store") $2 rm -f -- "${1:?}" || bad=1 ;;
    esac
}
for f in "${bundles[@]}" "${papers[@]}" "Applications/$n/.DS_Store"; do off "$H/$f"; off "$R/$f" $su; done
rmdir "$H/Applications/$n" 2> /dev/null; $su rmdir "$R/Applications/$n" 2> /dev/null   # (its folder, if nothing else was put in it)
for k in vst3 au app docs; do                                                          # (what macOS remembers of the installer)
    if pkgutil --volume "$H" --pkg-info "@ID@.pkg.$k" > /dev/null 2>&1; then pkgutil --volume "$H" --forget "@ID@.pkg.$k" > /dev/null 2>&1; fi
    if pkgutil --pkg-info "@ID@.pkg.$k" > /dev/null 2>&1; then $su pkgutil --forget "@ID@.pkg.$k" > /dev/null 2>&1; fi
done
killall -9 AudioComponentRegistrar 2> /dev/null
if [ $bad = 0 ]; then echo "$n is off this Mac."; else echo "Something could not be taken off: see above."; fi
exit $bad
