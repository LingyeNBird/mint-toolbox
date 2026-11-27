# Mint Toolbox（薄荷工具箱）

<p align="center">
  <img src="assets/hero-showcase.png" width="100%" alt="Mint Toolbox Showcase" />
</p>

一个为 Linux **Fcitx5 + Rime**（薄荷、雾凇、万象等任意方案通用）打造的轻量级原生 X11 浮窗工具箱。

在不改变 Fcitx5 极简架构的前提下，通过 **Rime Lua 桥接** 实现接近搜狗 / 微信输入法的可视化点选体验：**1,600+ 彩色 Emoji、常用颜文字、特殊符号、Nerd Font 图标、自定义短语、实时日期时间**，以及**最近使用记录**。

<p align="center">
  <img src="assets/preview-emoji.png" width="48%" alt="Emoji 深色碧月青预览" />
  <img src="assets/preview-light.png" width="48%" alt="Emoji 浅色碧皓青预览" />
</p>
<p align="center">
  <img src="assets/preview-search.png" width="48%" alt="跨分类中英文实时检索预览" />
  <img src="assets/preview-modal.png" width="48%" alt="独立新建短语弹窗预览" />
</p>
<p align="center">
  <img src="assets/preview-nerdfont.png" width="48%" alt="Nerd Font 图标预览" />
  <img src="assets/preview-phrases.png" width="48%" alt="自定义短语管理预览" />
</p>

## 核心特性

- **极简原生，零重型依赖**：纯 C + X11 / Cairo / Pango 编写，无 Electron / Python 运行时依赖，约 220 KB 单文件、毫秒级弹出；采用 32-bit ARGB 透明通道绘制柔和悬浮阴影、纯平克制表面、下划线导航与无框高密度网格。
- **不抢焦点，支持连续点选**：采用与 `Fcitx5 Input Window` 一致的 `override_redirect` 浮窗机制，自动贴近候选框/光标弹出；点击项目立即上屏并保持窗口打开方便连点，点窗外、点 `×`、右键、按 `Esc` 或直接继续打字均自动关闭。
- **Rime 代理输入（独立跨分类检索 & 独立新建短语弹窗）**：
  - 点击顶栏搜索框，直接利用你的 Rime 输入法输入中文或英文实时检索全部分类；
  - 点击「短语」页「`+ 添加`」弹出独立的**双栏磨砂新建短语弹窗**（短语内容 + 备注说明，支持鼠标点选或 `Tab` 键切换栏位、`Enter` 保存），与搜索栏完全解耦、全程不抢宿主焦点、不向宿主输入框泄漏字符。
- **零剪贴板依赖（WSLg 友好）**：点选内容后通过原子临时文件 + XTest 信号键触发 Rime Lua 的 `engine:commit_text()` **直接原生上屏**，不污染用户剪贴板，彻底规避 WSLg Weston 剪贴板死锁问题。
- **七大功能标签页**：
  - **最近**：自动持久化最近使用的 48 项（`~/.local/share/mint-toolbox/recent.tsv`），支持一键清空。
  - **Emoji**：收录 **1,619** 个 Unicode CLDR 官方中文命名 Emoji（常用 / 表情 / 人物 / 动植物 / 美食 / 出行 / 活动 / 物品）。
  - **颜文字**：开心 / 卖萌 / 无语 / 加油 / 委屈 5 大分类。
  - **符号**：常用 / 箭头 / 数学 / 序号 / 括号装饰 5 大分类。
  - **Nerd**：收录 **192** 个 Nerd Font v3 图标（常用 / 开发 / Git终端 / 文件媒体 / 分隔箭头 / 天气生活）。
  - **短语**：读取 `~/.config/mint-toolbox/phrases.tsv` 自定义常用短语与模板。
  - **时间**：12 种实时刷新的日期、时间、星期、ISO 8601 与时间戳格式。
- **内置 6 套主题 + 全配色自定义**：内置 `mint-dark-green`（碧月青）、`mint-light-green`（碧皓青）、`mint-dark-blue`（黑水鸭）、`mint-light-blue`（蓝水鸭）、`nord`、`mojave-dark`，并支持在 `config.ini` 中覆写任意颜色与字体。
- **附赠配套 Fcitx5 皮肤**：`themes/fcitx5-mint-dark-green/` 提供同款碧月青 Fcitx5 ClassicUI 主题。

## 运行环境要求

- **显示环境**：X11 或 XWayland（包括 **WSLg**；暂不支持纯 Wayland 无 XWayland 环境）
- **输入法**：Fcitx5 + `fcitx5-rime` + `librime-plugin-lua`
- **编译与运行依赖**：
  - **Debian / Ubuntu**：
    ```bash
    sudo apt install gcc make pkg-config libx11-dev libcairo2-dev libpango1.0-dev libxtst6 fonts-noto-color-emoji
    ```
  - **Arch Linux**：
    ```bash
    sudo pacman -S gcc make pkgconf libx11 cairo pango libxtst noto-fonts-emoji ttf-nerd-fonts-symbols-mono
    ```
  - **Fedora**：
    ```bash
    sudo dnf install gcc make pkgconfig libX11-devel cairo-devel pango-devel libXtst google-noto-emoji-color-fonts
    ```
  - **Nerd Font 图标字体（推荐）**：如发行版源未提供，可从 [Nerd Fonts Releases](https://github.com/ryanoasis/nerd-fonts/releases) 下载 `NerdFontsSymbolsOnly.tar.xz` 解压到 `~/.local/share/fonts/` 并执行 `fc-cache -f`。

## 快速安装

### 方式一：一键脚本安装（推荐）

```bash
git clone https://github.com/<your-username>/mint-toolbox.git
cd mint-toolbox
./install.sh
# 如需同时安装配套的 Fcitx5 碧月青皮肤：
# ./install.sh --with-fcitx5-theme
```

脚本会自动编译并安装 `mint-toolbox` 到 `~/.local/bin/mint-toolbox`，复制 Lua 脚本到你的 Rime 用户目录 `lua/`，并生成默认配置 `~/.config/mint-toolbox/config.ini`。

### 方式二：配合 Rime 东风破（plum）安装 Lua 脚本

```bash
# 1. 编译安装可执行文件
make && make install

# 2. 通过 plum 安装 Rime Lua 桥接脚本
bash rime-install <your-username>/mint-toolbox:plum/toolbox
```

### 挂载到你的 Rime 输入方案

将 [rime/schema.custom.yaml.example](rime/schema.custom.yaml.example) 中的配置合并到你当前使用方案的 `*.custom.yaml`（如 `rime_mint.custom.yaml` 或 `rime_ice.custom.yaml`）：

```yaml
patch:
  "engine/processors/@before 0": lua_processor@*mint_toolbox_processor
  "engine/translators/@before 0": lua_translator@*mint_toolbox_translator

  # 可选：自定义触发键、显示文案或可执行文件路径
  # "mint_toolbox/trigger": "/"
  # "mint_toolbox/label": "🧰 打开薄荷工具箱"
  # "mint_toolbox/bin": "/usr/local/bin/mint-toolbox"
```

保存后重新部署 Rime（例如执行 `fcitx5-remote -r` 或在托盘点击重新部署），输入 **`/`** 后点击或按空格选中首位 **`🧰 打开薄荷工具箱`** 即可弹出浮窗。

## 个性化配置

### 1. 自定义皮肤与默认标签页

编辑 `~/.config/mint-toolbox/config.ini`（完整示例见 [examples/config.ini](examples/config.ini)）：

```ini
# 预设：mint-dark-green | mint-light-green | mint-dark-blue | mint-light-blue | nord | mojave-dark
theme=mint-dark-green
default_tab=emoji

# 也可只覆盖局部颜色（#RRGGBB 或 #RRGGBBAA）
# bg=#2f3132
# accent=#1cc883
```

也可以通过命令行临时预览不同主题：

```bash
mint-toolbox --theme nord
mint-toolbox --theme mint-light-green --tab nerdfont
```

### 2. 自定义短语（独立弹窗新建 & 悬停删除）

- **独立弹窗新建**：切到「短语」页点击 **`+ 添加`**，打开磨砂双栏弹窗——先填写「短语内容（必填）」，按 **`Tab`** 或点击切至「备注说明（可选）」，按 **`Enter`** 或点击 **`保存短语`** 即可立即生效。
- **面板内删除**：鼠标悬停在短语卡片上，点击右上角 **`×`** 即可删除。
- **批量编辑**：点击「短语」页右上角 **`编辑文件`**，或直接编辑 `~/.config/mint-toolbox/phrases.tsv`（示例见 [examples/phrases.tsv](examples/phrases.tsv)），每行格式为 `上屏内容<Tab>说明`：

```tsv
收到，马上处理！	工作回复
LGTM, ship it! 🚀	Code Review
git status && git diff --stat	Git 快捷命令
```

切换至「短语」标签页即可实时加载并点选上屏，无需重新编译。

### 3. 开发与自检命令

```bash
make          # 编译二进制
make audit    # 校验全量 2,000+ 项在当前系统字体下是否 0 缺字
make preview  # 离线渲染各标签页展示图至 assets/
make hero     # 渲染 README 顶部高清合成展示大图 assets/hero-showcase.png
make install  # 安装到 ~/.local/bin/mint-toolbox（支持 PREFIX=/usr/local）
```

## 开源协议与致谢

- 本项目源码采用 **[MIT License](LICENSE)** 开源。
- 内置 Emoji 数据由 [scripts/gen_emoji.py](scripts/gen_emoji.py) 基于 [Unicode Emoji Data & CLDR](https://github.com/unicode-org/cldr) 生成（[Unicode License v3](https://www.unicode.org/license.txt)）。
- 图标编码兼容 [Nerd Fonts](https://www.nerdfonts.com/) v3，配色灵感参考 [Mintimate/oh-my-rime](https://github.com/Mintimate/oh-my-rime)。
