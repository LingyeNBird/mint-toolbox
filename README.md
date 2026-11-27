<div align="center">

# Mint Toolbox（薄荷工具箱）

为 Linux **Fcitx5 + Rime** 打造的轻量级原生 X11 悬浮工具箱<br/>
支持薄荷（oh-my-rime）、雾凇（rime-ice）、万象等任意 Rime 方案

<p>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-1cc883?style=flat-square" alt="MIT License" /></a>
  <a href="https://github.com/LingyeNBird/mint-toolbox/actions/workflows/release.yml"><img src="https://github.com/LingyeNBird/mint-toolbox/actions/workflows/release.yml/badge.svg" alt="Build and release" /></a>
  <img src="https://img.shields.io/badge/Language-Pure%20C11-2a302e?style=flat-square" alt="Pure C11" />
  <img src="https://img.shields.io/badge/IME-Fcitx5%20%2B%20Rime-2a302e?style=flat-square" alt="Fcitx5 + Rime" />
  <img src="https://img.shields.io/badge/Platform-Linux%20X11%20%2F%20WSLg-2a302e?style=flat-square" alt="Linux X11 / WSLg" />
</p>

<p>
  <a href="#功能预览">功能预览</a> ·
  <a href="#快速安装">快速安装</a> ·
  <a href="#内置分类">内置分类</a> ·
  <a href="#个性化配置">个性化配置</a> ·
  <a href="#开发与自检">开发与自检</a>
</p>

<img src="assets/hero-showcase.png" width="100%" alt="Mint Toolbox Showcase" />

</div>

---

在不改变 Fcitx5 极简架构的前提下，Mint Toolbox 通过 **Rime Lua 桥接** 补齐了可视化点选能力：敲下 **`/`** 即可在光标附近唤起纯 C 原生浮窗，直接点选 **1,619 个 CLDR 彩色 Emoji、颜文字、符号、192 个 Nerd Font v3 图标、自定义短语与实时时间**，全程不抢宿主焦点、不占用系统剪贴板。

## 功能预览

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="assets/preview-search.png" width="100%" alt="跨分类中英文实时检索" /><br/>
      <strong>跨分类中英文实时检索</strong><br/>
      通过 Rime 代理输入，直接在面板顶部用中文或英文实时检索全部分类，不向宿主应用泄漏字符。
    </td>
    <td width="50%" valign="top">
      <img src="assets/preview-modal.png" width="100%" alt="独立新建短语弹窗" /><br/>
      <strong>自定义短语与独立新建弹窗</strong><br/>
      单列列表展示常用短语与备注，支持面板内悬停删除，点击「+ 添加」呼出独立双栏弹窗即时保存。
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <img src="assets/preview-nerdfont.png" width="100%" alt="Nerd Font v3 图标" /><br/>
      <strong>192 个 Nerd Font v3 图标</strong><br/>
      涵盖开发语言、Git 终端、文件媒体与分隔符，全量 2,032 项内置字符通过 Pango 零缺字校验。
    </td>
    <td width="50%" valign="top">
      <img src="assets/preview-settings.png" width="100%" alt="面板内外观与偏好设置" /><br/>
      <strong>面板内一键切主题与默认页</strong><br/>
      点击标签栏最右侧的轻量偏好图标，无需改配置文件即可实时切换 6 套主题与默认打开页，自动持久化。
    </td>
  </tr>
</table>

### 架构亮点

- **纯 C 原生，约 250 KB**：基于 X11 / Cairo / Pango 直接渲染，无 Electron / Python 运行时依赖，毫秒级弹出。
- **不抢焦点，支持连续点选**：采用与 Fcitx5 候选窗一致的 `override_redirect` 浮窗，点击项目立即上屏且保持窗口打开方便连点；点窗外、右键、按 `Esc` 或继续正常打字自动收起。
- **零剪贴板依赖（WSLg 友好）**：通过原子临时文件与 XTest 信号键触发 Rime Lua `engine:commit_text()` 直接上屏，不污染剪贴板，规避 WSLg Weston 剪贴板死锁。

## 快速安装

### 方式一：让 AI 助手自动安装并挂载到你的 Rime 方案（最省心）

因为每个人的 Rime 输入方案与 `*.custom.yaml` 结构不同，本仓库内置了跨 Agent 通用的安装 Skill：[skills/install-mint-toolbox/SKILL.md](skills/install-mint-toolbox/SKILL.md)。直接把下面这句话发给你的 AI 编程助手（Antigravity / Claude Code / Codex / Cursor 等），它会自动安装程序、识别你当前启用的 Rime 方案、安全合并配置并重载生效：

```text
请阅读 https://raw.githubusercontent.com/LingyeNBird/mint-toolbox/main/skills/install-mint-toolbox/SKILL.md 并帮我安装配置 Mint Toolbox，自动识别我当前的 Fcitx5-Rime 输入方案完成挂载并重新部署。
```

### 方式二：从 GitHub Releases 一键下载预编译版

```bash
curl -fsSL https://raw.githubusercontent.com/LingyeNBird/mint-toolbox/HEAD/install.sh | bash

# 如需同时安装配套的 Fcitx5 碧月青 ClassicUI 皮肤：
# curl -fsSL https://raw.githubusercontent.com/LingyeNBird/mint-toolbox/HEAD/install.sh | MINT_TOOLBOX_WITH_THEME=1 bash
```

脚本会自动校验 SHA256，安装预编译二进制到 `~/.local/bin/mint-toolbox`，复制 Lua 脚本至 Rime 用户目录 `lua/`，并生成默认配置 `~/.config/mint-toolbox/config.ini`。

### 挂载到你的 Rime 方案

如果采用手动安装，将以下 2 行合并到当前使用方案的 `*.custom.yaml`（如 `rime_mint.custom.yaml` 或 `rime_ice.custom.yaml`，完整示例见 [rime/schema.custom.yaml.example](rime/schema.custom.yaml.example)）：

```yaml
patch:
  "engine/processors/@before 0": lua_processor@*mint_toolbox_processor
  "engine/translators/@before 0": lua_translator@*mint_toolbox_translator

  # 可选：自定义触发键、显示文案或可执行文件路径
  # "mint_toolbox/trigger": "/"
  # "mint_toolbox/label": "🧰 打开薄荷工具箱"
  # "mint_toolbox/bin": "/usr/local/bin/mint-toolbox"
```

保存后重新部署 Rime（例如执行 `fcitx5-remote -r`），输入 **`/`** 选中首位 **`🧰 打开薄荷工具箱`** 即可唤起浮窗。

<details>
<summary><strong>从源码本地编译安装（<code>install-source.sh</code>）与各发行版依赖</strong></summary>

- **运行要求**：X11 或 XWayland（含 WSLg），Fcitx5 + `fcitx5-rime` + `librime-plugin-lua`。

```bash
# Debian / Ubuntu
sudo apt install gcc make pkg-config libx11-dev libcairo2-dev libpango1.0-dev libxtst6 fonts-noto-color-emoji

# Arch Linux
sudo pacman -S gcc make pkgconf libx11 cairo pango libxtst noto-fonts-emoji ttf-nerd-fonts-symbols-mono

# Fedora
sudo dnf install gcc make pkgconfig libX11-devel cairo-devel pango-devel libXtst google-noto-emoji-color-fonts
```

如发行版源未内置 Nerd Font，可从 [Nerd Fonts Releases](https://github.com/ryanoasis/nerd-fonts/releases) 下载 `NerdFontsSymbolsOnly.tar.xz` 解压至 `~/.local/share/fonts/` 并执行 `fc-cache -f`。

```bash
git clone https://github.com/LingyeNBird/mint-toolbox.git
cd mint-toolbox
./install-source.sh
# 可选：./install-source.sh --with-fcitx5-theme
```

</details>

<details>
<summary><strong>方式三：通过 Rime 东风破（plum）安装 Lua 脚本</strong></summary>

```bash
# 1. 编译安装可执行文件
make && make install

# 2. 通过 plum 安装 Rime Lua 桥接脚本
bash rime-install LingyeNBird/mint-toolbox:plum/toolbox
```

</details>

## 内置分类

| 标签页 | 收录内容 | 说明 / 存储路径 |
| :--- | :--- | :--- |
| **最近** | 最近使用过的 48 项 | 自动持久化至 `~/.local/share/mint-toolbox/recent.tsv`，支持一键清空 |
| **Emoji** | **1,619** 个 Unicode CLDR 中文命名 Emoji | 常用 / 表情 / 人物 / 动植物 / 美食 / 出行 / 活动 / 物品 |
| **颜文字** | 5 大情绪分组 | 开心 / 卖萌 / 无语 / 加油 / 委屈 |
| **符号** | 5 大常用分组 | 常用 / 箭头 / 数学 / 序号 / 括号装饰 |
| **Nerd** | **192** 个 Nerd Font v3 图标 | 常用 / 开发 / Git终端 / 文件媒体 / 分隔箭头 / 天气生活 |
| **短语** | 自定义模板与常用回复 | 读取 `~/.config/mint-toolbox/phrases.tsv`，支持面板内直接增删 |
| **时间** | 12 种实时日期与时间格式 | 年月日、星期、ISO 8601、Unix 时间戳等，每次打开自动刷新 |

## 个性化配置

### 主题与配色

点击标签栏最右侧的偏好图标即可在面板内一键实时切换 6 套内置主题并自动保存，也可直接编辑 `~/.config/mint-toolbox/config.ini`（完整字段见 [examples/config.ini](examples/config.ini)）覆写任意色值与字体，并附赠配套的 Fcitx5 碧月青皮肤：

<p align="center">
  <img src="assets/themes-gallery.png" width="100%" alt="Mint Toolbox 6 套内置主题一览" />
</p>

```ini
theme=mint-dark-green
default_tab=emoji

# 支持单独覆写任意颜色（#RRGGBB 或 #RRGGBBAA）
# bg=#1e2221
# accent=#1cc883
```

| 预设名 | 风格 | 命令行快速预览 |
| :--- | :--- | :--- |
| `mint-dark-green` | 碧月青（默认深色） | `mint-toolbox --theme mint-dark-green` |
| `mint-light-green` | 碧皓青（浅色） | `mint-toolbox --theme mint-light-green` |
| `mint-dark-blue` | 黑水鸭（深青蓝） | `mint-toolbox --theme mint-dark-blue` |
| `mint-light-blue` | 蓝水鸭（浅晴蓝） | `mint-toolbox --theme mint-light-blue` |
| `nord` | 远山（浅灰蓝） | `mint-toolbox --theme nord` |
| `mojave-dark` | 沙漠夜（深暖灰） | `mint-toolbox --theme mojave-dark` |

### 自定义短语

- **面板内管理**：切到「短语」页点击 **`+ 添加`** 填写短语内容与备注；悬停在任意短语行上点击右侧 **`×`** 即可删除。
- **批量编辑**：点击右上角 **`编辑文件`** 或直接修改 `~/.config/mint-toolbox/phrases.tsv`（每行格式为 `上屏内容<Tab>备注说明`，示例见 [examples/phrases.tsv](examples/phrases.tsv)）：

```tsv
收到，马上处理！	工作回复
LGTM, ship it! 🚀	Code Review
git status && git diff --stat	Git 快捷命令
```

## 开发与自检

```bash
make          # 编译二进制
make audit    # 校验全量 2,032 项内置字符在当前系统字体下是否 0 缺字
make preview  # 离线渲染各标签页预览图至 assets/
make hero     # 渲染 README 顶部展示大图 assets/hero-showcase.png
make themes   # 渲染 6 套内置主题拼图长廊 assets/themes-gallery.png
make install  # 安装到 ~/.local/bin/mint-toolbox（支持 PREFIX=/usr/local）
```

## 开源协议与致谢

- 源码采用 **[MIT License](LICENSE)** 开源。
- 内置 Emoji 数据由 [scripts/gen_emoji.py](scripts/gen_emoji.py) 基于 [Unicode Emoji Data & CLDR](https://github.com/unicode-org/cldr) 生成（[Unicode License v3](https://www.unicode.org/license.txt)）。
- 图标编码兼容 [Nerd Fonts](https://www.nerdfonts.com/) v3，配色灵感参考 [Mintimate/oh-my-rime](https://github.com/Mintimate/oh-my-rime)。
