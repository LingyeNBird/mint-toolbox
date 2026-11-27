# Mint Toolbox（薄荷工具箱）

为 Linux `Fcitx5 + Rime（薄荷输入法）` 打造的原生 X11 / Cairo / Pango 碧月青风格浮窗工具箱。

## 特性
- **碧月青配色**：与 Fcitx5 碧月青皮肤（`#323232` 底色 + `#1cc883` 薄荷绿高亮）完全一致，支持 32-bit ARGB 抗锯齿圆角。
- **WSLg / Antigravity 友好**：采用与 `Fcitx5 Input Window` 相同的 `override_redirect` + `_NET_WM_WINDOW_TYPE_COMBO` 浮窗属性，自动继承同一 X11/D-Bus 环境，不抢焦点、不在 Windows 任务栏多出窗口。
- **零剪贴板依赖**：点选项目后通过临时文件 + XTest 信号键回调 Rime Lua 的 `engine:commit_text()` 直接原生上屏，彻底规避 WSLg Weston 剪贴板死锁风险，也不污染剪贴板。
- **四大功能页**：彩色 Emoji、常用颜文字、特殊符号、实时快捷日期时间。

## 编译
```bash
make
```
