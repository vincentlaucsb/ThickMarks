#!/usr/bin/env bash
set -euo pipefail
base=${1:-https://vincela.com/thickmarks}
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT
for path in '' examples/ ai/ create/ downloads/thickmarks.mjs downloads/cigar-box.thickmarks; do
    echo "Checking $base/$path"
    type=$(curl --fail --silent --show-error --max-time 20 --retry 4 --retry-connrefused -o "$tmp" -w '%{content_type}' "$base/$path")
    file=$path
    if [[ -z $path || $path == */ ]]; then file+=index.html; fi
    cmp "site/$file" "$tmp" || { echo "Live $file differs from tested file" >&2; exit 1; }
    if [[ $path == *.mjs && $type != *javascript* ]]; then
        echo "Wrong module MIME type: $type" >&2
        exit 1
    fi
done
[[ $(curl -sS --max-time 20 -o /dev/null -w '%{http_code}' "$base/missing-website-check") == 404 ]]
