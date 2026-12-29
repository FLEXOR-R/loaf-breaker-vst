#!/usr/bin/env bash
# The installer tried for real, silently, as the workflow's Windows job does (28 Dec 2026): an older copy put there by hand replaced, an update, a DAW that has the plugin open, for one
# person then for everybody, the uninstaller; and what the player has on the PC still there after each.
#   dist/windows/try.sh SETUP.exe NAME LABEL FOLDER README      (the two last: what it was made of; on a PC nobody uses: it installs and takes off)
# Elsewhere than on Windows: RUN (what starts a Windows program), C (the C: drive's folder), ME (the user's folder in it), HOLD (keeps a file open for some seconds).
set -u
setup="$1"; name="$2"; label="$3"; src="$4"; readme="$5"
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
RUN="${RUN:-}"; C="${C:-/c}"; ME="${ME:-$(cygpath -u "${USERPROFILE:-}" 2> /dev/null)}"
hold() { powershell -NoProfile -Command "\$f = [IO.File]::Open('$(cygpath -w "$1")', 'Open', 'Read', 'Read'); Start-Sleep 40" & }
[ -z "${HOLD:-}" ] || hold() { $HOLD "$1" & }
all="$C/Program Files/Common Files/VST3"; mine="$ME/AppData/Local/Programs/Common/VST3"
app="$C/Program Files/$name"; myapp="$ME/AppData/Local/Programs/$name"
link="$C/ProgramData/Microsoft/Windows/Start Menu/Programs/$name.lnk"
fails=0; n=0
ok() { n=$((n + 1)); if "${@:2}"; then :; else echo "FAIL: $1"; fails=$((fails + 1)); fi; }
no() { ! "$@"; }
install() { $RUN "$setup" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- "$@"; }
same() { diff -r "$1" "$2"; }
off() {   # its uninstaller, and the wait for its second half
    $RUN "$1/unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
    for _ in $(seq 60); do [ -e "$1" ] || return 0; sleep 0.5; done; ls -la "$1"; return 1
}
case "$name" in "LOAF BREAKER") id=F205377D-396C-4002-8DD9-8258EE60ECCD ;; *) id=E8EC2B49-9217-442B-9CC3-329EE5A7CCA1 ;; esac   # (setup.iss)
entry() {  # what Windows' list of apps says of it (HKLM: everybody's, HKCU: mine)
    $RUN reg query "$1\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{$id}_is1" /v DisplayVersion /reg:64 2> /dev/null | grep -q "$label"
}
player() { [ "$(cat "$ME/Documents/LOAF BREAKER/Kicks/MINE.lbkick")" = kick ] && [ "$(cat "$ME/AppData/Roaming/LOAF BREAKER/LOAF BREAKER VST.settings")" = skin ]; }

mkdir -p "$ME/Documents/LOAF BREAKER/Kicks" "$ME/AppData/Roaming/LOAF BREAKER"
echo kick > "$ME/Documents/LOAF BREAKER/Kicks/MINE.lbkick"; echo skin > "$ME/AppData/Roaming/LOAF BREAKER/LOAF BREAKER VST.settings"

echo "- over a zip's copies"
for d in "$all" "$all/FLEXOR" "$mine"; do mkdir -p "$d/$name.vst3/Contents/x86_64-win"; echo old > "$d/$name.vst3/Contents/x86_64-win/$name.vst3"; echo old > "$d/$name.vst3/old.txt"; done
mkdir -p "$all/SOMEONE ELSE.vst3"
ok "it installs" install /ALLUSERS
ok "the plugin is whole, nothing of the old one in it" same "$src/VST3/$name.vst3" "$all/$name.vst3"
ok "the copy sorted in a folder is gone, and its folder" no test -e "$all/FLEXOR"
ok "the copy in the user's own folder is gone" no test -e "$mine/$name.vst3"
ok "nothing else is left of them" no compgen -G "$all/*.old" ; ok "someone else's plugin stays" test -d "$all/SOMEONE ELSE.vst3"
for f in "$src/Standalone"/* "$src/THIRD-PARTY.txt"; do ok "$(basename "$f")" cmp "$f" "$app/$(basename "$f")"; done
ok "README.txt" cmp "$readme" "$app/README.txt"
ok "the Start menu" test -e "$link"
ok "Windows' list of apps, its version" entry HKLM
ok "the player's things" player

echo "- while a DAW has it open"
echo mark > "$all/$name.vst3/mark"
hold "$all/$name.vst3/Contents/x86_64-win/$name.vst3"; h=$!; sleep "${WAIT:-10}"
ok "it says no" no install /ALLUSERS
ok "and changed nothing" test -e "$all/$name.vst3/mark" -a ! -e "$all/$name.vst3.old" -a -e "$app/$name.exe"
wait $h

echo "- when it can't finish"
rm "$app/README.txt"; mkdir -p "$app/README.txt/in the way"
ok "it says no" no install /ALLUSERS
ok "and the older plugin is back" test -e "$all/$name.vst3/mark" -a -e "$all/$name.vst3/Contents/x86_64-win/lbcore.dll" -a ! -e "$all/$name.vst3.old"
rm -r "$app/README.txt"

echo "- an update, the plugin alone"
ok "it installs" install /ALLUSERS /COMPONENTS=vst3
ok "the plugin is the new one" same "$src/VST3/$name.vst3" "$all/$name.vst3"
ok "what is unticked goes" test ! -e "$app/$name.exe" -a ! -e "$app/breaks.bank" -a ! -e "$link"

echo "- for one person, with everybody's there"
ok "it says no" no install /CURRENTUSER
ok "and nothing is twice" no test -e "$mine/$name.vst3"

echo "- taken off"
ok "nothing is left" off "$app"
ok "of the plugin either" no test -e "$all/$name.vst3"; ok "nor in Windows' list" no entry HKLM
ok "someone else's plugin stays" test -d "$all/SOMEONE ELSE.vst3"; rmdir "$all/SOMEONE ELSE.vst3"
ok "the player's things" player

echo "- for one person, then for everybody"
ok "it installs" install /CURRENTUSER
ok "in the user's folders" same "$src/VST3/$name.vst3" "$mine/$name.vst3"; ok "the program too" test -e "$myapp/$name.exe"; ok "in the list" entry HKCU
ok "it installs for everybody" install /ALLUSERS
ok "the plugin is everybody's" same "$src/VST3/$name.vst3" "$all/$name.vst3"
ok "the user's is gone" test ! -e "$mine/$name.vst3" -a ! -e "$myapp"; ok "from the list too" no entry HKCU
ok "taken off" off "$app"; ok "the player's things" player
rm -f "${ME:?}/Documents/LOAF BREAKER/Kicks/MINE.lbkick" "${ME:?}/AppData/Roaming/LOAF BREAKER/LOAF BREAKER VST.settings"
echo "the installer: $((n - fails)) ok, $fails FAIL"; [ $fails = 0 ]
