#!/usr/bin/env bash
# What a release's page says (28 Dec 2026), written once its files are there: dist/notes.sh TAG "THE WORDS"
# One link for each system, the installer, straight to the file; the zips for who installs by hand; the checksums. (a draft's files have addresses of their own: asked of GitHub)
set -eu
tag="$1"; words="$2"
files="$(gh release view "$tag" --json assets -q '.assets[] | .name + " " + .url')"
at() { printf '%s\n' "$files" | awk -v end="$1" 'substr($1, length($1) - length(end) + 1) == end { print $2; exit }'; }
line() {   # line SYSTEM INSTALLER ZIP
    i="$(at "$2")"; z="$(at "$3")"
    [ -z "$i$z" ] || { printf '%s' "- **$1**: "; [ -z "$i" ] || printf '%s' "[the installer]($i)"; [ -z "$i" ] || [ -z "$z" ] || printf ', or '; [ -z "$z" ] || printf '%s' "[a zip]($z) to copy by hand"; echo; }
}
notes="$(
    line "Windows 10 and 11" -Windows-Setup.exe -Windows.zip
    line "Mac, Apple Silicon and Intel" -Mac.pkg -Mac.zip
    [ -z "$(at SHA256SUMS.txt)" ] || echo "- [The files' SHA-256]($(at SHA256SUMS.txt))"
    echo; echo "Free, and not signed. Windows says \"Windows protected your PC\": More info, then Run anyway. macOS refuses the first time: System Settings > Privacy & Security, Open Anyway, at the bottom. The README inside says more."
    echo; printf '%s\n' "$words")"
[ -n "$(at -Windows-Setup.exe)" ] || { echo "no Windows installer on $tag" >&2; exit 1; }
gh release edit "$tag" --notes "$notes"
