#!/usr/bin/env bash
# The plugin's number, its own (26 Dec 2026, FLEXOR: "Le firmware va théoriquement donc passer en 1.0 mais les vst non").
# Until 0.9.136 it was the firmware's. Read by .github/workflows/build.yml, by the Windows job then the Mac's: the first
# makes the release and its tag, the second finds that tag on its commit, so both have one number.
#   ./version.sh             this commit's: its vst-vA.B.C tag's; none: the last one's patch + 1, or ./VERSION if higher
#   ./version.sh next [N..]  the next after these numbers
#   ./version.sh firmware    the firmware inside: the submodule's loaf-vA.B.C; none: FW_VERSIONS'; none: dev-1234567
# (0.9.138 first: the firmware had a 0.9.137, and 0.9.138 never went out there)
set -eu
cd "$(dirname "$0")"

# (awk alone: Windows has a sort of its own)
highest() { printf '%s\n' "$@" | awk -F. '/^[0-9]+\.[0-9]+\.[0-9]+$/ { k = $1 * 1e12 + $2 * 1e6 + $3; if (k >= m) { m = k; v = $0 } } END { if (v != "") print v }'; }

next() {
    from="$(tr -d '[:space:]' < VERSION)"; last="$(highest "$@")"
    if [ -n "$last" ]; then highest "$from" "${last%.*}.$((10#${last##*.} + 1))"; else echo "$from"; fi
}

case "${1:-}" in
next)
    shift; next "$@" ;;
firmware)
    fw="$(git ls-tree HEAD firmware | awk '{print $3}')"
    v="$(git ls-remote --tags https://github.com/FLEXOR-R/loaf-breaker.git 'refs/tags/loaf-v*' \
         | sed -n "s|^$fw.*refs/tags/loaf-v||p" | sed 's|\^{}$||' | head -1)"
    [ -n "$v" ] || v="$(awk -v c="$fw" '$1 == c { print $2; exit }' FW_VERSIONS)"
    echo "${v:-dev-${fw:0:7}}" ;;
"")
    tags="$(git ls-remote --tags origin 'refs/tags/vst-v*' | sed 's|\^{}$||')"
    v="$(printf '%s\n' "$tags" | sed -n "s|^$(git rev-parse HEAD).*refs/tags/vst-v||p" | head -1)"
    [ -n "$v" ] || v="$(next $(printf '%s\n' "$tags" | sed -n 's|.*refs/tags/vst-v||p'))"
    echo "$v" ;;
*)
    sed -n '2,8p' "$0" >&2; exit 1 ;;
esac
