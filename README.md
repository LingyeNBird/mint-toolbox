# Mint Toolbox（薄荷工具箱）

为 Linux `Fcitx5 + Rime（薄荷输入法）` 打造的原生 X11 / Cairo / Pango 碧月青风格浮窗工具箱。

## 特性
- **碧月青配色**：与 Fcitx5 碧月青皮肤（`#323232` 底色 + `#1cc883` 薄荷绿高亮）完全一致，支持 32-bit ARGB 抗锯齿圆角与连续输入点击微闪反馈。
- **WSLg / Antigravity 友好**：采用与 `Fcitx5 Input Window` 相同的 `override_redirect` + `_NET_WM_WINDOW_TYPE_COMBO` 浮窗属性，自动继承同一 X11/D-Bus 环境，不抢焦点、点窗外或继续打字自动关闭。
- **零剪贴板原生上屏**：点选项目后通过临时文件 + XTest 信号键回调 Rime Lua 的 `engine:commit_text()` 直接原生上屏，彻底规避 WSLg Weston 剪贴板死锁风险。
- **六大功能页**：
  - **最近**：自动记录最近使用的 48 个项目并持久化至 `~/.local/share/mint-toolbox/recent.tsv`（支持一键清空）。
  - **Emoji**：收录 1,454 个带中文说明的彩色 Emoji，按 常用 / 表情 / 人物 / 动植物 / 美食 / 出行 / 活动 / 物品 8 大类整理。
  - **颜文字**：开心 / 卖萌 / 无语 / 加油 / 委屈 5 大类。
  - **符号**：常用 / 箭头 / 数学 / 序号 / 括号装饰 5 大类。
  - **Nerd**：收录 192 个 Nerd Font v3 图标（常用 / 开发 / Git终端 / 文件媒体 / 分隔箭头 / 天气生活），使用 `Symbols Nerd Font Mono` 渲染。
  - **时间**：12 种实时刷新的日期时间格式。

## 编译与校验
```bash
make        # 编译 mint-toolbox
make audit  # 检查全量词表在系统字体下是否存在缺字
```
