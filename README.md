<div align="center">
  <img src="docs/images/icon.png" width="80" alt="" />
  <h1>北京时间小助手 · Beijing Timer</h1>
  <p>电脑保留当地时区，任务栏显示北京时间。想同时看两地时间？把北京时间放到桌面上就好。</p>
  <p><strong><a href="https://github.com/lincong1987/beijing-timer/releases/latest/download/BeijingClock.exe">下载 BeijingClock.exe</a></strong> · <a href="https://github.com/lincong1987/beijing-timer/releases">历史版本</a> · <a href="CHANGELOG.md">更新日志</a></p>
  <p>Windows 10 / 11（x64） · 免安装 · 可离线使用</p>
  <img src="docs/images/taskbar.png" width="290" alt="任务栏右下角显示的北京时间和日期" />
</div>

## 第一次使用

1. 把下载的 `BeijingClock.exe` 放在一个固定的文件夹里，双击运行。
2. 看看任务栏右下角，原来显示当地时间的位置现在显示北京时间。点一下时间，就能打开月历查农历和节日。
3. 如果想**同时看当地时间和北京时间**，右键点击托盘里的蓝色时钟图标，取消勾选「覆盖系统时间」。任务栏会恢复当地时间，北京时间则显示在一张可以拖动的小卡片上。

小卡片拖到屏幕左侧、右侧或顶部就能贴边。鼠标移开时，卡片收成一条窄边；把鼠标移回去，就能看时间。

## 看日历，改设置

点击托盘里的蓝色时钟图标打开月历，再点右上角的齿轮进入设置。改好后点击「保存设置」。

| 想做什么 | 怎么操作 |
| --- | --- |
| 翻到上个月或下个月 | 在月历上滚动鼠标滚轮，或按 `←` / `→`。点击年份或月份可以快速跳转。 |
| 看农历、节日或第几周 | 在月历下方打开「农历」「节日」或「周数」。蓝色实心表示选中的日期，蓝色描边表示今天。 |
| 点击任务栏时间时打开通知中心 | 右键蓝色时钟图标，选择「点击时间打开」→「系统通知中心」。仍可通过蓝色图标打开月历。 |
| 在任务栏显示秒数 | 在设置里打开「同步设置格式」和「时间显示秒」。 |
| 登录 Windows 后自动运行 | 在设置里打开「开机自动启动」。 |

<p align="center">
  <img src="docs/images/calendar.png" width="340" alt="北京时间月历" />
  <img src="docs/images/settings.png" width="340" alt="设置页中的日期格式、字体和显示选项" />
</p>

[查看月历翻页动效](docs/images/calendar-motion.gif)。如果更喜欢直接切换，可以在 Windows 中关闭「动画效果」。

<details>
<summary>自定义时间格式、字体和主题</summary>

例如，日期填 `yyyy-MM-dd`，时间填 `HH:mm`，就可以显示为 **2026-08-05** 和 **09:05**。注意：大写 `MM` 表示月份，小写 `mm` 表示分钟。

| 符号 | 含义 | 示例 |
| :--- | :--- | :--- |
| `yyyy` / `yy` | 四位 / 两位年份 | `2026` / `26` |
| `MM` / `M` | 补零 / 不补零月份 | `08` / `8` |
| `dd` / `d` | 补零 / 不补零日期 | `05` / `5` |
| `HH` / `H` | 24 小时制小时 | `22` / `9` |
| `hh` / `h` | 12 小时制小时 | `10` / `9` |
| `mm` / `ss` | 分钟 / 秒 | `05` / `30` |

可以分别设置日期和时间的字体、字号，选择星期的显示方式（周一、星期一或不显示）。打开「同步设置格式」，任务栏时钟也会使用这些设置。

设置里还可以切换简体中文和 English、深色和浅色主题，指定每周从哪一天开始，以及是否显示相邻月份的日期。

</details>

## 常见问题

**会影响电脑的时区或其他软件吗？**

不会。小助手读取电脑的 UTC 时间，加上 8 小时来显示北京时间。比如北京已经是周一凌晨，当地还是周日，点开小助手看到的「今天」就是周一。其他软件仍按原来的系统设置运行。

**为什么全屏时看不到时钟？**

在任务栏模式下，时钟会随任务栏隐藏，也会在全屏播放视频或玩游戏时让出屏幕。退出全屏并显示任务栏后，就能再次看到它。

**怎样升级并保留设置？**

右键托盘里的蓝色时钟图标，选择「退出北京时间」。用下载的新版替换原位置的 `BeijingClock.exe`，再双击运行。设置保存在 `%APPDATA%\BeijingClock\settings.ini`。

**怎样卸载？**

先在设置里关闭「开机自动启动」并保存，再退出程序，删除 `BeijingClock.exe`。若还想清除设置，按 `Win + R`，输入 `%APPDATA%`，回车后删除其中的 `BeijingClock` 文件夹。

## 开发与发布

<details>
<summary>从源码编译和运行测试（C++20 / Win32）</summary>

在 Windows 10 或 11 上安装 Visual Studio 2022（「使用 C++ 的桌面开发」和 Windows SDK）及 CMake 3.24 或更高版本，然后在项目根目录运行：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

编译产物位于 `build/Release/BeijingClock.exe`。

</details>

<details>
<summary>源码目录</summary>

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

</details>

<details>
<summary>发布新版本</summary>

`CMakeLists.txt` 中的版本号用于生成 `version.h` 和 Windows 应用清单，并写入设置页、托盘提示以及程序的文件版本和产品版本。

发布新版本只需三步：
1. 修改 [`CMakeLists.txt`](CMakeLists.txt) 中的 `project(BeijingClock VERSION X.Y.Z ...)`，在 [`CHANGELOG.md`](CHANGELOG.md) 中新增 `## [X.Y.Z] - YYYY-MM-DD` 章节。
2. 完成本地编译和测试，检查并提交本次变更，然后推送主分支：
   ```bash
   git push origin main
   ```
3. 主分支构建通过后，为该提交创建并推送标签。GitHub Actions 会重新构建和测试，核对标签与程序版本，使用对应的更新日志发布附带 `BeijingClock.exe` 的 Release：
   ```bash
   git tag -a vX.Y.Z -m "Release vX.Y.Z"
   git push origin refs/tags/vX.Y.Z
   ```

</details>

本项目采用 [MIT 许可证](LICENSE)。
