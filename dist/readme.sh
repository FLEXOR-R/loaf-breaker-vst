#!/usr/bin/env bash
# The README.txt of a package, on stdout (28 Dec 2026): dist/readme.sh NAME VERSION FIRMWARE windows|mac zip|installer
# INSTALL.txt or INSTALL_MAC.txt, under a line that says what it is; for an installer, how to install by hand gives way to dist/SYSTEM/INSTALLED.txt.
set -eu
cd "$(dirname "$0")/.."
name="$1"; version="$2"; fw="$3"; sys="$4"; how="$5"
case "$sys" in windows) text=INSTALL.txt; next='^WHAT THE PC VERSION HAS' ;; mac) text=INSTALL_MAC.txt; next='^ON A MAC$' ;; *) echo "windows or mac" >&2; exit 1 ;; esac
grep -q "$next" "$text" || { echo "readme.sh: $text has no line \"$next\" any more" >&2; exit 1; }
{
    echo "$name VST $version (the FM-1's firmware inside: $fw)"; echo
    if [ "$how" = installer ]; then
        head -1 "$text"; echo; sed "s/@NAME@/$name/g" "dist/$sys/INSTALLED.txt"; echo
        sed -n "/$next/,\$p" "$text"
    else
        cat "$text"
    fi
    echo; echo "THE LICENCES"; echo "THIRD-PARTY.txt, beside this file: what LOAF BREAKER is made of, and each part's licence."
} | tr -d '\r' | sed -E "s/LOAF BREAKER\\.(vst3|exe|component|app)/$name.\\1/g" | if [ "$sys" = windows ]; then sed 's/$/\r/'; else cat; fi
