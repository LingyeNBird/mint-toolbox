#!/usr/bin/env bash
# Builds Mint Toolbox locally from source and installs it.
# Usage: ./install-source.sh [--with-fcitx5-theme]
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${PREFIX:-$HOME/.local}"
INSTALL_FCITX5_THEME=0

for arg in "$@"; do
  case "$arg" in
    --with-fcitx5-theme) INSTALL_FCITX5_THEME=1 ;;
    -h|--help)
      echo "Usage: ./install-source.sh [--with-fcitx5-theme]"
      echo "  Compiles mint-toolbox from local source, installs to \$PREFIX/bin (default ~/.local/bin),"
      echo "  and copies Rime Lua bridge scripts to your Rime user directory."
      exit 0
      ;;
  esac
done

echo "[1/4] Building mint-toolbox from source..."
make -C "$SCRIPT_DIR"
make -C "$SCRIPT_DIR" PREFIX="$PREFIX" install

echo "[2/4] Installing Rime Lua scripts..."
RIME_DIR=""
for d in "$HOME/.local/share/fcitx5/rime" "$HOME/.config/fcitx/rime" "$HOME/.config/ibus/rime"; do
  if [ -d "$d" ]; then
    RIME_DIR="$d"
    break
  fi
done

if [ -n "$RIME_DIR" ]; then
  mkdir -p "$RIME_DIR/lua"
  cp -f "$SCRIPT_DIR/lua/mint_toolbox_processor.lua" "$RIME_DIR/lua/"
  cp -f "$SCRIPT_DIR/lua/mint_toolbox_translator.lua" "$RIME_DIR/lua/"
  echo "  -> Installed Lua scripts to $RIME_DIR/lua/"
else
  echo "  -> No Rime user directory detected; copy lua/*.lua manually."
fi

echo "[3/4] Checking user config directory..."
mkdir -p "$HOME/.config/mint-toolbox"
if [ ! -f "$HOME/.config/mint-toolbox/config.ini" ]; then
  cp "$SCRIPT_DIR/examples/config.ini" "$HOME/.config/mint-toolbox/config.ini"
  echo "  -> Created default ~/.config/mint-toolbox/config.ini"
fi

if [ "$INSTALL_FCITX5_THEME" -eq 1 ]; then
  echo "[4/4] Installing Fcitx5 Mint Dark Green theme..."
  mkdir -p "$HOME/.local/share/fcitx5/themes/mint-dark-green"
  cp -f "$SCRIPT_DIR/themes/fcitx5-mint-dark-green/"* "$HOME/.local/share/fcitx5/themes/mint-dark-green/"
  echo "  -> Installed Fcitx5 theme to ~/.local/share/fcitx5/themes/mint-dark-green"
else
  echo "[4/4] Done! (Pass --with-fcitx5-theme to also install the matching Fcitx5 Mint Dark Green theme)"
fi

echo ""
echo "Next steps:"
echo "  1. Ensure '$PREFIX/bin' is in your PATH (or rely on ~/.local/bin auto-detection)."
echo "  2. Merge rime/schema.custom.yaml.example into your schema's *.custom.yaml."
echo "  3. Deploy / reload Fcitx5-Rime (e.g. fcitx5-remote -r)."
