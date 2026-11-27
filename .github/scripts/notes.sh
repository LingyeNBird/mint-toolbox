#!/usr/bin/env bash
# Prints release notes for vVERSION built from COMMIT.
#   notes.sh VERSION COMMIT REPO
set -euo pipefail

version="$1"
commit="$2"
repo="$3"
tag="v$version"
repo_url="${GITHUB_SERVER_URL:-https://github.com}/$repo"

prev=$(bash "$(dirname "$0")/releases.sh" previous "$version" "$repo")
if [ -n "$prev" ] && git rev-parse -q --verify "refs/tags/$prev^{commit}" >/dev/null; then
  from="$prev"
  range="$prev..$commit"
  since="since $prev"
else
  [ -n "$prev" ] && echo "::warning::Previous release $prev has no tag here; listing all commits" >&2
  from=$(git rev-list --max-parents=0 "$commit" | tail -n 1)
  range="$commit"
  since="since the first commit"
fi

cat <<EOF
Mint Toolbox $version — native X11 floating toolbox for Linux Fcitx5 + Rime.

### Quick Install (Prebuilt Binary)

\`\`\`bash
curl -fsSL https://raw.githubusercontent.com/$repo/HEAD/install.sh | bash
\`\`\`

Pass \`MINT_TOOLBOX_WITH_THEME=1\` to also install the matching Fcitx5 Mint Dark Green theme.
\`SHA256SUMS\` lists the checksum of every file.

### Changes $since

EOF
git log --no-merges --format='- %s (%h)' "$range"
echo
echo "**Full Changelog**: $repo_url/compare/$from...$tag"
