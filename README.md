<div align="center">
  <img src="docs/images/icon.png" alt="Beijing Clock Icon" width="96" height="96" />
  <h1>北京时间小助手 · Beijing Timer</h1>
  <p><strong>不用改系统时区，把标准北京时间（GMT+8）无感贴在 Windows 任务栏上的轻量桌面工具。</strong></p>

  <p>
    <img src="https://img.shields.io/badge/version-v1.1.0-48BEF0?style=flat-square" alt="v1.1.0" />
    <img src="https://img.shields.io/badge/platform-Windows%2010%20%2F%2011%20x64-0078D6?style=flat-square" alt="Platform" />
    <img src="https://img.shields.io/badge/C%2B%2B-20%20%2F%20Win32%20Native-2D3748?style=flat-square" alt="C++20 Win32" />
    <img src="https://img.shields.io/badge/dependencies-Zero%20Runtime-38A169?style=flat-square" alt="Zero Dependencies" />
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-green?style=flat-square" alt="MIT License" /></a>
  </p>
  <p>
    <strong><a href="https://github.com/lincong1987/beijing-timer/releases/latest/download/BeijingClock.exe">下载 Windows x64 版</a></strong> ·
    <a href="https://github.com/lincong1987/beijing-timer/releases">历史版本</a> ·
    <a href="CHANGELOG.md">更新日志</a>
  </p>
</div>

---

电脑保留当地时区，任务栏照样显示北京时间。**北京时间小助手（BeijingClock）** 读取系统 UTC 时间，加 8 小时后显示在任务栏右下角。点击时钟就能查农历、节日和周数。整个程序只有一个 `.exe`，离线运行，无需安装第三方运行库。

---

## 界面预览

<table>
  <tr>
    <td align="center" width="48%">
      <strong>月历 · 选日期和翻月</strong><br /><br />
      <picture>
        <source media="(prefers-reduced-motion: reduce)" srcset="docs/images/calendar.png" />
        <img src="docs/images/calendar-motion.gif" alt="月历淡入、选中日期、跨年翻月和切换农历显示的动图" width="320" />
      </picture>
      <br /><sub><a href="docs/images/calendar.png">查看静态月历</a></sub>
    </td>
    <td align="center" width="52%">
      <strong>任务栏 · 北京时间</strong><br /><br />
      <img src="docs/images/taskbar.png" alt="任务栏右下角的北京时间和日期" width="270" />
      <br /><br /><br /><strong>设置 · 点击行为与显示选项</strong><br /><br />
      <img src="docs/images/settings.png" alt="选择时钟点击行为、秒数、农历、节假日和周数" width="370" />
    </td>
  </tr>
</table>

### v1.1.0 新增动效

- **翻月时更容易辨认方向**：打开日历时内容淡入，翻页时日期左右滑动，星期栏和按钮保持原位。
- **区分今天和选中日期**：蓝色实心标记表示选中，蓝色描边表示今天。鼠标移到某一天时，公历与农历一起高亮。
- **开关和时钟有即时反馈**：设置选项平滑滑动，任务栏时钟和悬浮卡片在鼠标移入、移出时渐变高亮。

每次过渡持续 130–190 毫秒，结束后停止动画刷新。喜欢即时切换的话，在 Windows 中关闭「动画效果」即可，程序会自动跟随。

---

## 核心特性

- **任务栏无感覆盖模式（默认开启）**
  - 自动定位 Windows 11（UI Automation）与 Windows 10（`TrayClockWClass`）任务栏时钟区域并严丝合缝覆盖。
  - 自动取样任务栏深/浅色背景，鼠标悬停高亮；任务栏自动隐藏或进入全屏游戏/视频时自动隐藏避让。
  - **同步设置格式**：可开关是否与设置中的日期/时间格式、字体、字号和星期配置同步；文本较长时会自动微调字号，不遮挡旁边图标。
  - **点击行为可选**：支持配置左键点击右下角时间后打开 **「北京时间日历」** 或 **「Windows 系统通知中心」**（托盘图标或右键菜单始终可打开日历）。
- **悬浮吸附小卡片模式**
  - 在右键菜单或设置中关闭「覆盖系统时间」后，可切回自由悬浮小卡片。
  - 拖动到屏幕左、右、上边缘自动吸附；贴边后鼠标移开收成窄条，悬停自动展开。
- **双语月历与完整设置**
  - 内置 1900–2100 年离线农历与常见法定节假日/传统节日数据。
  - 支持 **简体中文 / English**、**深色 / 浅色**主题、星期起始日、相邻月日期、ISO 周数、开机自动启动、Per-Monitor V2 高分屏缩放。

---

## 上手使用

### 1. 下载与升级

**首次使用**：下载 [BeijingClock.exe](https://github.com/lincong1987/beijing-timer/releases/latest/download/BeijingClock.exe)，放入固定文件夹，双击运行。

**从旧版升级**：右键托盘蓝钟图标，选择「退出」，用新版替换原位置的 `BeijingClock.exe`，再双击启动。原来的格式、主题和显示选项会自动保留。

### 2. 常用操作

| 操作 | 效果 |
| :--- | :--- |
| **左键点击右下角时间** | 根据设置打开 **北京时间日历** 或 **系统通知中心** |
| **左键点击托盘蓝钟图标** | 打开或收起北京时间日历与设置 |
| **右键时间区或托盘图标** | 切换「覆盖系统时间」、选择「点击时间打开」目标、打开设置或退出 |
| **月历窗口操作** | 滚轮或方向键 `←` / `→` 翻月；点击顶部年份/月份可快速跳转；按住顶部日期栏可拖动 |
| **呼出原生系统通知中心** | 任何时候按键盘 `Win + N`，或把「点击时间打开」设为系统通知中心 |

### 3. 日期与时间格式符号

| 符号 | 含义 | 示例 |
| :--- | :--- | :--- |
| `yyyy` / `yy` | 四位 / 两位年份 | `2026` / `26` |
| `MM` / `M` | 补零 / 不补零月份 | `08` / `8` |
| `dd` / `d` | 补零 / 不补零日期 | `05` / `5` |
| `HH` / `H` | 24 小时制小时 | `22` / `9` |
| `hh` / `h` | 12 小时制小时 | `10` / `9` |
| `mm` / `ss` | 分钟 / 秒 | `05` / `30` |

> 示例：`yy-MM-dd` + `HH:mm:ss`；搭配「小卡片显示星期」（不显示 / 简短 / 完整）使用。

---

## 配置与绿色卸载

- 所有配置保存在本地：`%APPDATA%\BeijingClock\settings.ini`
- 若开启了「开机自动启动」，仅在当前用户注册表写入一项：`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\BeijingClock`
- 如需完全清理，关闭开机自启后直接删除程序文件和 `%APPDATA%\BeijingClock` 目录即可。

---

## 从源码编译与测试

### 环境要求
- Windows 10 / 11
- Visual Studio 2022（C++ 桌面开发组件 + Windows SDK）
- CMake >= 3.24

### 编译与单元测试

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

编译产物位于 `build/Release/BeijingClock.exe`。

---

## 目录结构

```text
.
├── CMakeLists.txt              # 构建与统一版本号配置
├── CHANGELOG.md                # 版本更新记录
├── include/
│   ├── app_geometry.h          # 窗口几何、DPI 缩放、贴边与边界防溢出算法
│   ├── calendar_core.h         # GMT+8 时间计算、日期格式化、ISO 周数核心
│   ├── icons.h                 # GDI+ 矢量界面图标绘制
│   ├── lunar_calendar.h        # 离线农历与节假日查询接口
│   ├── resource.h              # Win32 资源 ID 定义
│   ├── taskbar_clock.h         # 任务栏时钟定位、取色与全屏避让接口
│   ├── ui_motion.h             # 动效计时、缓动与中途反向切换
│   └── version.h.in            # CMake 自动生成的版本头文件模板
├── src/
│   ├── app.cpp                 # 主窗口、托盘、日历与设置界面逻辑
│   ├── app.ico / app.rc        # 多分辨率应用图标与 Windows 版本信息资源
│   ├── app.manifest.in         # 应用版本、Per-Monitor V2 DPI 与视觉样式清单模板
│   ├── calendar_core.cpp       # 日历与时间格式化实现
│   ├── icons.cpp               # GDI+ 矢量图标实现
│   ├── lunar_calendar.cpp      # 农历与节假日实现（含 1900–2100 查表数据）
│   └── taskbar_clock.cpp       # UIA / Win32 任务栏时钟定位与外观采样
├── tests/                      # CTest 单元测试（日期、窗口几何与动效）
├── tools/                      # 图标生成、农历表生成与定位验证脚本
└── .github/workflows/build.yml # CI 自动编译、测试与 Tag 发布工作流
```

---

## 版本管理与发布流程

`CMakeLists.txt` 中的版本号用于生成 `version.h` 和 Windows 应用清单，并写入设置页、托盘提示以及程序的文件版本和产品版本。

发布新版本只需三步：
1. 修改 [`CMakeLists.txt`](CMakeLists.txt) 中的 `project(BeijingClock VERSION X.Y.Z ...)` 和 README 版本信息，在 [`CHANGELOG.md`](CHANGELOG.md) 中新增 `## [X.Y.Z] - YYYY-MM-DD` 章节。
2. 完成本地编译和测试，检查并提交本次变更，然后推送主分支：
   ```bash
   git push origin main
   ```
3. 主分支构建通过后，为该提交创建并推送标签。GitHub Actions 会重新构建和测试，核对标签与程序版本，使用对应的更新日志发布附带 `BeijingClock.exe` 的 Release：
   ```bash
   git tag -a vX.Y.Z -m "Release vX.Y.Z"
   git push origin refs/tags/vX.Y.Z
   ```

---

## 开源协议

基于 [MIT License](LICENSE) 开源。
