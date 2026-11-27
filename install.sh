#!/usr/bin/env bash
# Installs (or upgrades) Mint Toolbox from GitHub Releases:
#
#   curl -fsSL https://raw.githubusercontent.com/LingyeNBird/mint-toolbox/HEAD/install.sh | bash
#
# Options (CLI flags or environment variables):
#   --with-fcitx5-theme           also install the matching Fcitx5 Mint Dark Green theme
#   MINT_TOOLBOX_VERSION=1.4.0    a specific version (default: latest release)
#   MINT_TOOLBOX_BIN_DIR=DIR      binary install dir (default: ~/.local/bin)
#   MINT_TOOLBOX_WITH_THEME=1     same as --with-fcitx5-theme
#   MINT_TOOLBOX_FORCE=1          reinstall even if already on the target version
set -euo pipefail

REPO="LingyeNBird/mint-toolbox"
BIN_DIR="${MINT_TOOLBOX_BIN_DIR:-$HOME/.local/bin}"
VERSION="${MINT_TOOLBOX_VERSION:-}"
VERSION="${VERSION#v}"
FORCE="${MINT_TOOLBOX_FORCE:-}"
INSTALL_FCITX5_THEME="${MINT_TOOLBOX_WITH_THEME:-0}"

for arg in "$@"; do
  case "$arg" in
    --with-fcitx5-theme) INSTALL_FCITX5_THEME=1 ;;
    --force) FORCE=1 ;;
    -h|--help)
      sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
  esac
done

say() { printf '%s\n' "$*"; }
die() { printf 'mint-toolbox install: %s\n' "$*" >&2; exit 1; }

[ "$(uname -s)" = Linux ] || die "Mint Toolbox targets Linux (X11 / XWayland / WSLg)."
case "$(uname -m)" in
  x86_64|amd64) arch=amd64 ;;
  aarch64|arm64) arch=arm64 ;;
  *) die "unsupported architecture: $(uname -m) (try ./install-source.sh to build locally)" ;;
esac

command -v curl >/dev/null || die "curl is required"
command -v sha256sum >/dev/null || die "sha256sum is required (coreutils)"
command -v tar >/dev/null || die "tar is required"

installed="$BIN_DIR/mint-toolbox"
target_ver="$VERSION"
if [ -z "$target_ver" ]; then
  eff_url="$(curl -fsSLI --proto '=https' -o /dev/null -w '%{url_effective}' "https://github.com/$REPO/releases/latest" 2>/dev/null || true)"
  case "$eff_url" in
    */releases/tag/v*) target_ver="${eff_url##*/releases/tag/v}" ;;
    */releases/tag/*)  target_ver="${eff_url##*/releases/tag/}" ;;
  esac
fi

if [ -x "$installed" ] && [ -z "$FORCE" ]; then
  cur_ver="$("$installed" --version 2>/dev/null | awk '{print $2}' || true)"
  cur_ver="${cur_ver#v}"
  if [ -n "$cur_ver" ] && [ -n "$target_ver" ] && [ "$cur_ver" = "$target_ver" ]; then
    say "mint-toolbox is already up to date ($cur_ver). Pass --force or MINT_TOOLBOX_FORCE=1 to reinstall."
    exit 0
  fi
fi

asset="mint-toolbox-linux-$arch"
bundle="mint-toolbox-assets.tar.gz"
if [ -n "$VERSION" ]; then
  base="https://github.com/$REPO/releases/download/v$VERSION"
else
  base="https://github.com/$REPO/releases/latest/download"
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

say "[1/4] Downloading $asset${target_ver:+ ($target_ver)} from github.com/$REPO ..."
curl -fL --progress-bar --proto '=https' --retry 3 -o "$tmp/$asset" "$base/$asset" \
  || die "download failed ($base/$asset). If no release is published yet, use ./install-source.sh to build from source."
curl -fsSL --proto '=https' --retry 3 -o "$tmp/$bundle" "$base/$bundle" \
  || die "download failed: $base/$bundle"
curl -fsSL --proto '=https' --retry 3 -o "$tmp/SHA256SUMS" "$base/SHA256SUMS" \
  || die "download failed: $base/SHA256SUMS"

(cd "$tmp" && grep -E "[[:space:]]\*?($asset|$bundle)\$" SHA256SUMS | sha256sum -c --quiet -) \
  || die "SHA256 checksum mismatch"

mkdir -p "$BIN_DIR"
install -m 0755 "$tmp/$asset" "$BIN_DIR/.mint-toolbox.new"
mv -f "$BIN_DIR/.mint-toolbox.new" "$BIN_DIR/mint-toolbox"
say "  -> Installed $("$BIN_DIR/mint-toolbox" --version 2>/dev/null || echo mint-toolbox) to $BIN_DIR/mint-toolbox"

mkdir -p "$tmp/assets"
tar -xzf "$tmp/$bundle" -C "$tmp/assets"

say "[2/4] Installing Rime Lua bridge scripts..."
RIME_DIR=""
for d in "$HOME/.local/share/fcitx5/rime" "$HOME/.config/fcitx/rime" "$HOME/.config/ibus/rime"; do
  if [ -d "$d" ]; then
    RIME_DIR="$d"
    break
  fi
done

if [ -n "$RIME_DIR" ]; then
  mkdir -p "$RIME_DIR/lua"
  cp -f "$tmp/assets/lua/mint_toolbox_processor.lua" "$RIME_DIR/lua/"
  cp -f "$tmp/assets/lua/mint_toolbox_translator.lua" "$RIME_DIR/lua/"
  say "  -> Installed Lua scripts to $RIME_DIR/lua/"
else
  say "  -> No Rime user directory detected; download lua/*.lua from github.com/$REPO manually."
fi

say "[3/4] Checking user config directory..."
mkdir -p "$HOME/.config/mint-toolbox"
if [ ! -f "$HOME/.config/mint-toolbox/config.ini" ]; then
  cp "$tmp/assets/examples/config.ini" "$HOME/.config/mint-toolbox/config.ini"
  say "  -> Created default ~/.config/mint-toolbox/config.ini"
fi

if [ "$INSTALL_FCITX5_THEME" = "1" ]; then
  say "[4/4] Installing Fcitx5 Mint Dark Green theme..."
  mkdir -p "$HOME/.local/share/fcitx5/themes/mint-dark-green"
  cp -f "$tmp/assets/themes/fcitx5-mint-dark-green/"* "$HOME/.local/share/fcitx5/themes/mint-dark-green/"
  say "  -> Installed Fcitx5 theme to ~/.local/share/fcitx5/themes/mint-dark-green"
else
  say "[4/4] Done! (Set MINT_TOOLBOX_WITH_THEME=1 or pass --with-fcitx5-theme to also install the matching Fcitx5 theme)"
fi

if command -v ldd >/dev/null 2>&1; then
  missing="$(ldd "$BIN_DIR/mint-toolbox" 2>/dev/null | grep 'not found' || true)"
  if [ -n "$missing" ]; then
    say ""
    say "Warning: missing shared libraries detected:"
    say "$missing"
    say "Install runtime deps (e.g. Debian/Ubuntu: sudo apt install libx11-6 libcairo2 libpango-1.0-0 libpangocairo-1.0-0 libxtst6)"
  fi
fi

say ""
say "Next steps:"
say "  1. Ensure '$BIN_DIR' is in your PATH (or rely on ~/.local/bin auto-detection)."
say "  2. Merge the 2 Lua lines into your active Rime schema's *.custom.yaml:"
say "       patch:"
say "         \"engine/processors/@before 0\": lua_processor@*mint_toolbox_processor"
say "         \"engine/translators/@before 0\": lua_translator@*mint_toolbox_translator"
say "  3. Deploy / reload Fcitx5-Rime (e.g. fcitx5-remote -r), then type '/'."
