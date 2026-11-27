---
name: install-mint-toolbox
description: >-
  Install, configure, and mount Mint Toolbox (薄荷工具箱) into a Linux
  Fcitx5 + Rime setup. Use when the user asks to install Mint Toolbox, attach
  it to their active Rime input schema (oh-my-rime, rime-ice, wanxiang, etc.),
  verify fonts/glyphs, or troubleshoot why `/` does not trigger the toolbox.
---

# Installing & Mounting Mint Toolbox for Fcitx5 + Rime

Follow these steps in order to install **Mint Toolbox** (`LingyeNBird/mint-toolbox`) cleanly without breaking the user's existing Rime schema or Fcitx5 session.

## 1. Check Environment & Prerequisites

Inspect the system before changing any files:

```bash
uname -s -m
echo "DISPLAY=${DISPLAY:-} WAYLAND_DISPLAY=${WAYLAND_DISPLAY:-}"
command -v fcitx5 fcitx5-remote curl tar sha256sum
```

- Mint Toolbox requires **X11 or XWayland** (including WSLg) and **Fcitx5 + `fcitx5-rime` + `librime-plugin-lua`**.
- Check runtime shared libraries (`libX11`, `libcairo`, `libpangocairo`, `libXtst`) and recommended fonts (`Noto Color Emoji`, `Symbols Nerd Font`):
  ```bash
  fc-list : family | grep -iE 'Noto Color Emoji|Symbols Nerd Font|WenQuanYi|Noto Sans CJK' | sort -u
  ```
- If `Noto Color Emoji` or `Symbols Nerd Font` is missing, inform the user (or install `Symbols Nerd Font` into `~/.local/share/fonts/NerdFontsSymbolsOnly/` and run `fc-cache -f`).

## 2. Install Binary & Lua Bridge Scripts

Prefer installing the prebuilt release binary from GitHub Releases:

```bash
curl -fsSL https://raw.githubusercontent.com/LingyeNBird/mint-toolbox/HEAD/install.sh | bash
```

- Pass `MINT_TOOLBOX_WITH_THEME=1` if the user also wants the matching Fcitx5 Mint Dark Green (`mint-dark-green`) theme.
- **Fallback (if no GitHub Release is published yet, or `ldd ~/.local/bin/mint-toolbox` reports incompatible glibc/shared libs):** clone the repo and build locally with `./install-source.sh`:
  ```bash
  git clone https://github.com/LingyeNBird/mint-toolbox.git /tmp/mint-toolbox-src
  cd /tmp/mint-toolbox-src && ./install-source.sh
  ```
- Verify the installed binary and glyphs:
  ```bash
  ~/.local/bin/mint-toolbox --version
  ~/.local/bin/mint-toolbox --audit-glyphs
  ```

## 3. Discover the User's Active Rime Schema

Locate the Rime user directory (usually `~/.local/share/fcitx5/rime`, occasionally `~/.config/fcitx/rime` or `~/.config/ibus/rime`):

```bash
RIME_DIR="$HOME/.local/share/fcitx5/rime"
ls -la "$RIME_DIR"
cat "$RIME_DIR/user.yaml" 2>/dev/null || true
cat "$RIME_DIR/default.custom.yaml" 2>/dev/null || true
```

Determine which schema(s) the user actively uses:
1. Check `var.previously_selected_schema` in `$RIME_DIR/user.yaml` (most reliable indicator of the currently active schema, e.g. `rime_mint`, `rime_ice`, `wanxiang`, `luna_pinyin`).
2. Also inspect `schema_list` in `$RIME_DIR/default.custom.yaml` (or `default.yaml`) in case the user uses multiple schemas.
3. Confirm `$RIME_DIR/lua/mint_toolbox_processor.lua` and `$RIME_DIR/lua/mint_toolbox_translator.lua` exist.

## 4. Safely Mount into `<schema>.custom.yaml`

Always back up `<schema>.custom.yaml` before editing it.

Read `$RIME_DIR/<schema>.custom.yaml` in full, then merge the two Lua components under `patch:`:

```yaml
patch:
  "engine/processors/@before 0": lua_processor@*mint_toolbox_processor
  "engine/translators/@before 0": lua_translator@*mint_toolbox_translator
```

**Important YAML merge rules (avoid breaking existing Rime configs):**
- **Never duplicate the `patch:` key.** Add the entries inside the existing `patch:` block.
- **Check if `engine/processors/@before 0` or `engine/translators/@before 0` already exists** in `<schema>.custom.yaml`:
  - If `@before 0` is already used by another plugin, place Mint Toolbox right beside it using `@before 1` (or convert to `@before 0` while shifting the existing one, keeping Mint Toolbox ahead of `punctuator` and `selector` so `/` triggers the toolbox and proxy input works cleanly).
- **Check if the user already overrides the whole `engine/processors:` list** in `<schema>.custom.yaml`:
  - In that case, prepend `- lua_processor@*mint_toolbox_processor` at the top of that list (and `- lua_translator@*mint_toolbox_translator` at the top of `engine/translators:`) instead of mixing `@before 0` with a full list override.
- Optional overrides (only add if the user asks):
  - `"mint_toolbox/trigger": "/"` (default `"/"`)
  - `"mint_toolbox/label": "🧰 打开薄荷工具箱"`
  - `"mint_toolbox/bin": "/custom/path/to/mint-toolbox"`

## 5. Deploy / Reload Fcitx5-Rime & Verify

Reload Rime without disrupting the user's running desktop apps:

```bash
fcitx5-remote -r
gdbus call --session \
  --dest org.fcitx.Fcitx5 \
  --object-path /controller \
  --method org.fcitx.Fcitx.Controller1.ReloadAddonConfig \
  rime
```

> Note: If `fcitx5` runs inside a separate D-Bus session (e.g., WSLg + tmux `dbus-run-session`), read `DBUS_SESSION_BUS_ADDRESS` from `/proc/$(pgrep -x fcitx5 | head -n1)/environ` before running `fcitx5-remote -r` and `gdbus`.

Verify after deployment:
1. Check `$RIME_DIR/build/<schema>.schema.yaml` contains both `lua_processor@*mint_toolbox_processor` and `lua_translator@*mint_toolbox_translator`.
2. Tell the user to type **`/`** in any input box and select **`1. 🧰 打开薄荷工具箱`** (or click the preference icon on the right end of the tab strip to switch among the 6 built-in themes).
