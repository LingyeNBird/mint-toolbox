#!/usr/bin/env bash
# Questions about published releases (drafts and pre-releases excluded).
#   releases.sh previous VERSION REPO
#   releases.sh latest VERSION REPO
set -euo pipefail

cmd="$1"
version="$2"
repo="$3"

others=$(gh release list --repo "$repo" --exclude-drafts --exclude-pre-releases --limit 1000 \
  --json tagName --jq '.[].tagName' |
  sed -n 's/^v\([0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\)$/\1/p' |
  grep -vxF "$version" || true)

case "$cmd" in
  previous)
    prev=$(printf '%s\n' $others "$version" | sort -V | sed -n "/^${version//./\\.}\$/{x;p;q};h")
    [ -n "$prev" ] && echo "v$prev"
    true
    ;;
  latest)
    top=$(printf '%s\n' $others "$version" | sort -V | tail -n 1)
    [ "$top" = "$version" ] && echo true || echo false
    ;;
  *)
    echo "usage: releases.sh previous|latest VERSION REPO" >&2
    exit 2
    ;;
esac
