<img src="docs/vesper.svg" width="100%" alt="暮序 Vesper · 离开时渐暗，回来时渐亮。">

# 暮序 Vesper · Windows 11 笔记本 OLED 护屏与自动调光

用 OLED 笔记本写代码，离开座位后，任务栏和编辑器还会停在原处。暮序可以在系统关屏前先调低内屏亮度，缩短静态画面高亮显示的时间。它不能保证避免烧屏，建议保留系统的自动关屏和厂商的 OLED 保护功能。

离开桌面去接一杯水，屏幕慢慢暗下来。回来碰一下触控板，亮度就恢复。把视频放在左半屏、笔记放在右半屏，暮序识别到视频正在播放且画面可见时，也会暂停闲置调暗。

**[↓ 下载 Windows x64 便携版](https://github.com/jackyzzh0099/Vesper/releases/download/v2.1.0/Vesper-Windows-x64.zip)**　·　[版本说明与校验值](https://github.com/jackyzzh0099/Vesper/releases/tag/v2.1.0)　·　[English](#english)　·　[反馈问题](https://github.com/jackyzzh0099/Vesper/issues/new)

**752 KiB** 的单文件程序，原生 C++20 编写。免安装，无广告。调光可离线使用，自动更新会连接 GitHub。通过 Windows WMI 调整内屏真实亮度，不叠加黑色遮罩。

> v2.1.0，适合 Windows 11 x64 笔记本内屏。请先单独试用闲置调暗。自动亮度补偿仍在实验中，暂不支持外接显示器 DDC/CI。

<p align="center"><img src="preview.png" width="48%" alt="暮序基础调光设置"> <img src="docs/settings.png" width="48%" alt="自定义快捷键、测光阈值与视频保护"></p>

## v2.1.0 · 后台下载，退出时更新

启动约 30 秒后，暮序会检查 [GitHub 最新正式版](https://github.com/jackyzzh0099/Vesper/releases/latest)，持续运行时每 24 小时检查一次。发现更高版本后，暮序在后台下载 Windows x64 压缩包，核对 SHA-256、程序名称和版本。

- **想稍后安装**　照常使用。点窗口右上角的 × 只会收进托盘。下载完成后，右键托盘选「退出并安装更新」，装完保持关闭。
- **想马上升级**　点设置左下角的「检查更新」。下载完成后，点「立即重启更新」，新版会回到托盘。原目录会保留旧版程序的备份。
- **从 v2.0.3 或更早版本升级**　这次需要手动下载。先从托盘彻底退出旧版，解压后覆盖原目录里的程序和使用说明。原来的偏好和登录启动项会保留。

## 把亮度锁在当前这一档

**Ctrl + Shift + U** 现在会锁定当前亮度。暮序暂停环境光跟随、补偿和闲置调暗，临时关闭当前电源计划的自适应亮度和超时调暗。锁定期间，手动拖动亮度条也会被调回。再按一次解锁，恢复电源设置并重新测光。托盘可定时锁定 1 小时或 3 小时。

这次也修复了两种可能让屏幕在调暗后又亮起来的情况。同一内屏读取失败后重连，或闲置时亮度读数漂移，暮序会保留闲置状态。实机测试中，亮度从 65% 降到 5% 后，14 秒内短暂波动到 6%，随后回到 5%。

## 视频保护与手动调暗

- **视频保护**会结合播放状态和窗口遮挡判断。支持分屏、画中画等场景，暂停或完全遮挡后重新计时。播放器不提供状态、软件解码或同一浏览器开多个窗口时可能误判，不识别具体标签页。
- **Ctrl + Shift + L** 强制调暗，再按一次按环境光恢复。强制调暗期间移动鼠标不会解除。默认组合键会与部分软件重合，可在「快捷键与场景」修改或清空。
- 托盘右键可直接选「按环境光恢复」。重新测光使用当前光照估算亮度，开启补偿时再计算一次。连续跟随的阈值和检测间隔可调。全屏游戏、全屏音乐和 HDMI 外屏保护可分别开关。

**实机记录**　约 53 lux，同一台笔记本手动调至 18% 后重新测光为 50%，强制调至 5% 后恢复也为 50%。估算曲线以开发机为参考，不同机型的舒适亮度可能不同。鼠标唤醒和遮挡判断通过模拟测试。

## v1.0.1 · 修复闲置调暗后反复亮屏

电池状态更新、插拔电源或重复收到相同的显示状态通知时，暮序保留已累计的闲置时间。屏幕已调暗时，普通电源通知不会再让暮序主动恢复亮度。键鼠输入、全屏播放、熄屏和睡眠唤醒的保护逻辑保持不变。

从托盘右键选择「彻底退出」，解压后用新版 Vesper.exe 和使用说明覆盖原文件，再启动暮序。原有设置及登录启动项会保留。

## v1.0 · 最大化窗口与全屏播放

浏览器最大化、网页内播放时继续正常计时。进入全屏视频或无边框全屏游戏时暂停闲置调暗。退出全屏后重新计时。独占 Direct3D 和 Windows 演示模式也会暂停调暗。其他显示器检查屏幕中心的可见窗口，特殊覆盖层、自绘边框和跨屏窗口可能影响识别。不会截屏或读取网页内容。

升级前请从托盘彻底退出旧版，解压后覆盖原位置的程序和说明，原有设置及登录启动项会保留。

## v0.1.1 · 修复输入后仍停在低亮度的问题

如果你正在使用 v0.1.0，请先从托盘彻底退出旧版，再用新包中的 Vesper.exe 覆盖原文件。设置和登录启动项会保留。若屏幕已卡在暗值且没有恢复记录，请先手动调回舒适亮度。

新版会复查短暂不一致的读数，在设备读写失败时等待重连，并检查恢复指令是否真的生效。键盘和鼠标输入可直接唤醒调光线程。原有的关屏、锁屏和全屏保护仍然保留。

## 让屏幕跟上你的节奏

| 你想解决的问题 | 暮序怎么做 |
| --- | --- |
| 人走开了，屏幕还一直亮着 | 自定义等待时间和目标亮度。比如闲置 60 秒后渐暗到 10%，原本更暗时不会调亮。 |
| 一动鼠标，屏幕突然亮得刺眼 | 调暗和恢复速度独立设置。过渡中检测到输入，会从当前亮度平滑反向恢复。 |
| 看视频、打游戏时不想被打断 | 检测可见视频、全屏应用及演示状态，暂停自身的闲置计时。支持键鼠、触控板和兼容的 HID 手柄输入。 |
| 笔记本随环境光调节后总是偏亮 | 保留 Windows 自动亮度开关，用负值尝试降低亮度。补偿曲线保留 0% 和 100% 两端。 |
| 想保留系统自己的关屏和睡眠策略 | 关闭窗口后驻留系统托盘，可选登录自启动。锁定亮度不会改变 Windows 关屏和睡眠计时。 |

## 用 5 秒试试看

1. 下载并解压 [Vesper-Windows-x64.zip](https://github.com/jackyzzh0099/Vesper/releases/download/v2.1.0/Vesper-Windows-x64.zip)，运行 **Vesper.exe**。首次使用默认关闭调光和自启动。
2. 在普通桌面打开 **闲置调暗**，把等待时间填为 **5 秒**，调暗至 **20%**，速度都选 **舒适**，点击 **应用设置**。测试前请确保当前亮度高于 20%。
3. 启动保护期结束后，松开键鼠等待渐暗，再移动鼠标。满意后把等待时间改成 60 秒或 600 秒。
4. 点窗口右上角的 × 收到托盘。要停止调光，右键托盘里的落日图标，选择 **彻底退出**。

从 70% 调到 10% 时，「舒适」档理论上约需 **3 秒**，恢复只需 **0.3 秒**。实际速度与平滑程度取决于面板档位和驱动响应。

## 常见问题

**开启自动亮度后还是太亮，怎么调？**

确保 Windows 已开启随环境光自动调节亮度。单独打开「自动亮度补偿」，先试 **−0.2**。暮序根据读到的亮度计算补偿，不能直接取得系统内部的原始目标值。手动调整也可能被再次补偿。如果亮度反复变化，请关闭此功能。

**为什么一直没有变暗？**

先看窗口顶部的运行状态。全屏应用、持续上报输入的手柄、其他调光软件或系统正在调暗，都可能让暮序暂停。检测到 Lumos 进程时，暮序会主动让出控制权。

**锁屏、长时间关屏或突然重启后会怎样？**

收到系统调暗、熄屏、锁屏、挂起或关机通知时，暮序停止发起新的调光请求。重新亮屏后先等待约 5 秒，再检查内屏。正常退出时，只有亮度仍与暮序的记录匹配，才尝试还原。异常中断后，下次启动会核对屏幕标识和亮度再尝试恢复。

**目前验证到了哪一步？**

在 ROG Zephyrus G16 上，实测补偿和正常退出为 **67% → 64% → 67%**。调光核心也通过了进程被强制结束后重新启动的恢复测试。另有 10,000 组模拟场景。实际长时间关屏、整机异常重启和不同手柄兼容性仍待更多验证。详见[使用说明与测试记录](使用说明.md)。

## 从源码构建

在 Windows 11 x64 上准备 PowerShell 7、MinGW-w64 GCC 14 和 windres。克隆仓库后运行以下命令。

```powershell
git clone https://github.com/jackyzzh0099/Vesper.git
Set-Location Vesper
.\build.ps1
.\tests.exe --probe
```

可另行运行 `.\update-tests.ps1`，在隔离目录验证安装和回退。构建脚本会生成图标、运行逻辑测试，并输出 Vesper.exe。最后一条命令只读检查内屏。带有 `-test.ps1` 后缀的硬件测试脚本会实际改变亮度，日常使用无需运行。

[亮度恢复与重试](worker.inl) · [调光算法](model.hpp) · [WMI 读写](panel.hpp) · [电源与输入处理](main.cpp) · [界面绘制](appearance.inl)

## English

For OLED laptops, idle dimming reduces the time static content stays bright before the display turns off. Keep your normal screen timeout and panel protection enabled. Dimming cannot guarantee prevention of burn-in.

**Vesper is a portable Windows 11 screen dimmer for laptop displays.** It lowers real display brightness after inactivity and fades back in on input. Set separate dimming and recovery speeds, pause idle dimming during fullscreen games or videos, and optionally start in the system tray at sign-in.

[Download for Windows x64](https://github.com/jackyzzh0099/Vesper/releases/download/v2.1.0/Vesper-Windows-x64.zip) · [Report a compatibility issue](https://github.com/jackyzzh0099/Vesper/issues/new)

Version 2.1.0 downloads newer stable GitHub releases in the background and installs them on explicit tray exit or restart. Older versions require a manual upgrade. Ctrl + Shift + U locks the current brightness and restores ambient light control when pressed again. Video detection is best effort. Vesper uses native C++ and WMI without a dimming overlay. It requires one supported internal display. Adaptive brightness offset is experimental. External DDC/CI monitors are unsupported. The settings interface is currently in Chinese.

遇到兼容性问题，欢迎在 [Issues](https://github.com/jackyzzh0099/Vesper/issues) 留下笔记本型号、Windows 版本、供电状态和复现步骤。请勿上传序列号或包含个人信息的完整系统日志。
