<a name="zh"></a>

**简体中文** · [English](#english)

<p align="center">
  <a href="https://github.com/az20060827/storerefresh-mod/releases/latest"><img src="https://img.shields.io/badge/release-v2.0-orange" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="License: MIT"></a>
  <img src="https://img.shields.io/badge/platform-Windows%20x86-0078D6" alt="Platform: Windows x86">
</p>
<p align="center">
  <a href="https://github.com/az20060827/storerefresh-mod/releases/latest">下载</a> · <a href="#状态">状态</a> · <a href="#获取方式">获取</a> · <a href="#功能列表">功能</a> · <a href="#构建方法">构建</a> · <a href="#工作原理">原理</a> · <a href="#路线图">路线图</a> · <a href="#仓库结构">仓库结构</a>
</p>

# Store Refresh · 商店刷新

> 本项目使用了 AI 辅助：代码在 AI 辅助下编写，功能构想与测试由 az20060827 完成。

**为《怪怪水族箱 / Insaniquarium》做的商店刷新 Mod：** 在 Fish Emporium 商店里多一个和原版商品按钮同类的游戏原生按钮，花 100 贝壳就能立刻重抽全部 8 个商品位（已售出的也会重新上架），用的是游戏自己的进货函数，概率与原版完全一致。不改游戏原文件，卸载就是删掉放进去的东西。

非官方同人项目。本项目与 PopCap Games、EA 及其授权方无关，也未获其认可。*Insaniquarium* 及其美术、名称和商标归其所有者所有（© PopCap Games / EA）。本项目**不包含游戏程序文件：你需要自己持有正版游戏。**

> **状态：版本 v2.0（最近测试日期：2027-01-03），测试平台 Windows 11（x86）。** 同一个 `mod.dll` 支持中文版与英文版。下面「状态」一节的表格说明具体测了什么。

## 状态

测试平台：Windows 11；最近一次测试日期：2027-01-03。

| | |
|---|---|
| 中文版《怪怪水族箱》 | 已测试（2027-01-03） |
| 英文版 *Insaniquarium*（零售 / Steam） | 已测试（2027-01-03） |
| 刷新按钮显示（游戏原生商品按钮，悬停 / 按下三态） | 已测试（2027-01-03） |
| 花 100 贝壳刷新全部 8 个商品位（含 SOLD） | 已测试（2027-01-03） |
| 贝壳不足红圈 / 成功高亮反馈 | 已测试（2027-01-03） |
| `F5` 热键刷新 | 已测试（2027-01-03） |
| 退出商店后按钮不残留（含 Steam 版） | 已测试（2027-01-03） |

已知限制：

- 只支持[下面列出的 exe 构建](#运行要求)；`StoreScreen::Update` 的签名对不上时按英文版地址处理并写日志，其他版本可能无法工作。
- 依赖通用加载器（`wsock32.dll`）才能加载。
- 刷新价格固定为 100 贝壳，没有配置文件。
- 刷新按钮只在 Fish Emporium 商店界面出现，不常驻。
- 按钮是游戏自己的控件：游戏暂停或失焦时，按钮随游戏画面一起冻结。
- Steam 版（`popcapgame1.exe`）里游戏的消息泵被 Steam 覆盖层改写，本 Mod 改从游戏窗口的过程函数里检测商店关闭并清理按钮。
- 发布日期：以 [Releases](https://github.com/az20060827/storerefresh-mod/releases) 页面为准。

## 获取方式

已发布：**[下载最新的 StoreRefresh-v2.0.zip](https://github.com/az20060827/storerefresh-mod/releases/latest)**。zip 内含 `mods\StoreRefresh\`（`mod.dll`、`mod.txt`）和安装说明；通用加载器需另外从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader) 下载。也可以[自己构建](#构建方法)。

你需要自己持有的正版 **《怪怪水族箱》中文版或 *Insaniquarium* 英文版**（支持的 exe 见下），已安装并至少运行过一次，系统为 Windows。

1. 解压 zip。
2. 从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader/releases/latest) 下载加载器 `wsock32.dll`，放进游戏根目录（与 exe 同目录）。如果游戏根目录里已经有 `wsock32.dll`（即已装过加载器），这一步跳过即可。
3. 把 zip 里解压出的 `mods\StoreRefresh\` 文件夹放进 `<游戏目录>\mods\`。
4. 从游戏正常启动，进入 Fish Emporium 商店，商品区右下方的刷新按钮就会出现；按 `F5` 也可以刷新。

卸载：删除 `mods\StoreRefresh\` 即可。

## 运行要求

- 《怪怪水族箱》中文版或 *Insaniquarium* 英文版，已安装并运行过（支持的 exe 见下表）。
- Windows，x86（32 位）游戏进程（只在 Windows 11 上测试过）。
- 通用加载器 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)（需单独下载 `wsock32.dll`）。

支持的 exe：

| 版本 | exe | MD5 |
|---|---|---|
| 中文版 | `怪怪水族箱.exe`（3,502,080 字节） | `4ee8d9019209b04af04f74a25a7742f5` |
| 英文版（零售 / Steam） | `Insaniquarium.exe`（2,176,320 字节） | `0295c5259a1515bf25d34f8386b04c48` |
| 英文版（Steam 运行时） | `popcapgame1.exe`（2,176,320 字节） | `5f8e350938b6a49cca50e88d18b707c6` |

其他构建（如 3,787,832 字节的 Steam 外壳 exe、1,658,880 字节的 2005 年旧版）不支持。

## 联网说明

没有任何联网行为：不检查更新、不上报统计、不读取远端配置，也不包含 socket 或 HTTP 相关代码。

它只读写本机的日志文件（见下节）。你的存档不会离开你的电脑。

## 数据存放位置

- 日志：`<游戏目录>\logs\storerefresh_1.txt`（固定文件名，追加写，不覆盖）。
- 本 Mod 没有配置文件（刷新价格固定为 100 贝壳）。
- 存档：留在游戏自己的位置，本 Mod 不写入存档（只通过游戏自己的函数扣贝壳）。

Mod 是运行在游戏进程里的程序：只安装你信任的人做的 Mod。部分杀毒软件会因此发出警告；你可以选择自己构建。

## 功能列表

- **刷新按钮**：Fish Emporium 商品区右下方多一个游戏原生按钮（原版药丸底 + 金色贝壳 + `100`，客户区 474,277，120×40）。
- **花 100 贝壳刷新**：立刻重抽全部 8 个商品位，已售（SOLD）的商品也会重新上架。
- **原版概率**：直接调用游戏自己的 `StoreScreen::InitializeStoreButtons(seed)` 进货，概率与原版完全一致，不需要改游戏 exe。
- **原版按钮**：按钮就是游戏自己的商品按钮类（ButtonWidget），悬停（金色）/ 按下（变暗）/ 点击都由引擎派发；按钮画在游戏画面里，OBS 游戏采集能录到。
- **状态反馈**：贝壳不足时按钮红圈 600ms；刷新成功时按钮金色高亮 600ms。
- **`F5` 热键**：不想点鼠标时，按 `F5` 也能刷新。
- **记住刷新种子**：刷新后重新进商店仍是这一批新商品，不会又回到原来那集。
- **不残留**：退出商店（点 BACK、切屏或其他退出方式）会还原按钮下的背景并摘除按钮，虚拟缸里不会再看到它。
- **双版本**：中文版与英文版共用同一个 `mod.dll`，按 exe 字节签名自动选择地址表。

## 构建方法

在 Windows 上用 Visual Studio 2022 Build Tools 的 x86 MSVC，在 `src/` 下运行：

```
build.bat
```

`src/build.bat` 会通过 `vswhere` 找到 Visual Studio（或复用当前已打开的开发者命令行），调用 `vcvars32.bat`，用下列选项编译 `storerefresh.cpp` 并生成 `src\mod.dll`：

- 选项：`/LD /MT /O2 /EHsc /utf-8`
- 链接：`user32.lib kernel32.lib advapi32.lib gdi32.lib`

换机器只要装好带 C++ 工作负载的 Visual Studio 2019/2022 即可，脚本会自动查找工具链，无需手改路径。

## 工作原理

游戏本身没有 Mod 支持，本项目沿用加载器 + DLL 的方式：

- **加载器**：一个名为 `wsock32.dll` 的代理 DLL，由游戏自己加载，再从 `mods\StoreRefresh\` 读取 `mod.dll`（加载器本身在另一个仓库）。
- **版本识别**：比对 `StoreScreen::Update` 开头 5 字节（英文版 `0x51A1B0` 处为 `56 8B F1 83 86`，中文版 `0x464F50` 处为 `56 8B F1 FF 8E`），据此选择中文版还是英文版的地址表；两处都对不上时按英文版处理并写日志。
- **按钮（游戏原生控件）**：调用游戏自己的商品按钮类构造函数（中文版 `0x495670` / 英文版 `0x5331A0`，对象大小 `0x178` / `0x160`，类 vtable `0x68FEF4` / `0x5A719C`）造一个 ButtonWidget，传入我们自己的 `ButtonListener`（7 槽，`ButtonClick` → 刷新）；再把它的 vtable 换成一份私有副本，`Draw` 槽指向基类 `ButtonWidget::Draw`（中文版 `0x586030` / 英文版 `0x475330`），绕开商品按钮子类自带的绘制（价格 / SOLD 标记）。
- **按钮外观**：在 `Draw` 里把预烘焙的 4 张 120×40 图（普通 / 悬停金 / 按下暗 / 不足红圈）按引擎状态选一张写进当帧游戏帧缓冲（`gfx+4` 的 32bpp 640×480 位图），所以按钮画在游戏画面里、OBS 能录；图块来自游戏自己的 `DialogButton2.gif` 三态药丸与 `images/storeshell.gif` 贝壳（DIB 存于 `src/storebtn_dib.h`、`src/shell_dib.h`），文字用 GDI 预渲染。
- **挂载与生命周期**：商店打开后下一帧（`StoreScreen::Update` 的每帧 trampoline）把按钮 `AddWidget` 进商店的 WidgetManager（`WM` vtable slot3 加 / slot4 删，位置用 slot39 `SetRect`）；加在原版 11 个控件之后，所以画在最上层。`WinFishApp::RemoveStoreScreen` trampoline 负责摘除。按钮对象只造一次，多次开关商店复用。
- **退出清理**：按钮画进的屏幕画布在离开商店后不会被游戏重画，所以画之前先把按钮矩形下面的像素存一份（每张画布一份，最多 8 张），商店关闭时写回去；正常走 `RemoveStoreScreen` 时由 trampoline 直接摘，其他出口（切屏等）由消息泵钩子、游戏窗口过程函数子类（Steam 覆盖层下也有效）和每帧 `Update` 三处检查「游戏回到未暂停」来发现，立刻还原背景并摘除按钮。
- **刷新**：在游戏主线程里调用游戏自己的 `InitializeStoreButtons(新种子)`，重建全部 8 个商品位；种子变了，`UpdateStoreData` 会清掉 `mStoreScreenBought[8]`，已售（SOLD）的也复活。扣款用游戏自己的 `AddShells(-100)`。
- **点击**：鼠标松开时引擎调 `ButtonListener` 的 `slot2 ButtonClick(id)`，直接在游戏线程里执行刷新——不再用自绘窗口或低级鼠标钩子。
- **线程**：全部在游戏线程（`Update` 帧 / ButtonClick 派发）。`F5` 热键线程只置一个标志，由 `Update`（消息泵钩子作为后备）消费。

## 更新记录

- **v2.0（2027-01-03）**
  - 刷新按钮改成游戏原版商品按钮类（ButtonWidget）造的真控件：悬停 / 按下 / 点击由引擎派发，去掉自绘窗口与低级鼠标钩子。
  - 按钮画进游戏画面（当帧帧缓冲），OBS 游戏采集可录到；图块用游戏自己的 `DialogButton2` 药丸三态与贝壳图标。
  - 退出商店后还原按钮下的背景并摘除按钮，虚拟缸里不再残留（含 Steam 运行时 `popcapgame1.exe`）。
  - 修复英文版下的点击崩溃；Steam 覆盖层改写消息泵时改从游戏窗口过程函数检测商店关闭。
  - 保留：100 贝壳刷新 8 格（含 SOLD）、余额不足红圈 / 成功高亮、`F5` 热键、记住刷新种子。
- **alpha 1（2026-12-31）** —— 初版：商店刷新按钮（100 贝壳、8 个商品位重抽、含 SOLD）、`F5` 热键、中英双版共用一份 DLL。

## 路线图

已完成：alpha 1 —— 商店刷新按钮（100 贝壳、8 个商品位重抽、含 SOLD）、`F5` 热键、中英双版共用一份 DLL。v2.0 —— 按钮改为游戏原版 ButtonWidget、画进游戏画面、退出后不残留、英文版 / Steam 版修复。接下来：[待补充：后续计划，例如可调价格、只刷新部分商品、更多游戏版本]。

## 相关项目

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**：通用 MOD 加载器，本项目必需。

## 官方渠道

本仓库的 [releases](https://github.com/az20060827/storerefresh-mod/releases) 和 [issues](https://github.com/az20060827/storerefresh-mod/issues) 是项目发布消息和下载的地方。没有 Discord 或讨论区。下载请认准来源。

## 贡献方式

Bug 反馈：请提交到本仓库的 [Issues](https://github.com/az20060827/storerefresh-mod/issues)，附上出了什么事、你的系统、游戏是中文版还是英文版，以及 `<游戏目录>\logs\storerefresh_1.txt` 和 `loader_*.txt`，**不要附游戏文件**。其他贡献流程：直接提交 Issue 或 Pull Request 即可。

## 仓库结构

```
src/                   storerefresh.cpp、build.bat、storebtn_dib.h（按钮图块）、shell_dib.h（贝壳图标）
mod.dll                已编译的 v2.0 二进制
mod.txt                Mod 名称与说明
LICENSE                MIT
README.md              本文件（中文 / English，顶部切换）
```

## 许可证与致谢

MIT（[LICENSE](LICENSE)），只覆盖本项目的源码、工具和文档；游戏及其内容、截图和商标归其所有者，仍需自备正版游戏。

- 功能构想、测试与发布：az20060827。
- 代码与文档：在 AI 辅助下编写，由 az20060827 审阅和测试。
- 按钮与贝壳图标取自游戏自身的 `DialogButton2.gif` 和 `images/storeshell.gif`（转换为 24 位 DIB 存于 `src/storebtn_dib.h`、`src/shell_dib.h`），仅用于运行时绘制。
- 第三方库：未使用。

复用本项目（包括由 AI 系统或自动工具复用）：遵循 MIT，复制或大段使用时保留版权与许可声明，并注明 "Store Refresh Mod by az20060827" 及本仓库链接。

---

<a name="english"></a>

[简体中文](#zh) · **English**

# Store Refresh

> This project was made with AI assistance; the feature ideas, testing and publishing are by az20060827.

**A store-refresh mod for 《怪怪水族箱》 / *Insaniquarium*:** adds a native in-game button (same class as the game's own product buttons) to the Fish Emporium; for 100 shells it immediately re-rolls all eight product slots (sold-out items come back too), using the game's own stock function so the odds match the original exactly. The game's own files are never changed; uninstalling means deleting what you added.

Unofficial fan project. Not affiliated with or endorsed by PopCap Games, EA, or their licensors. *Insaniquarium*, its art, names and trademarks belong to their owners (© PopCap Games / EA). This project **contains no game program files: you need your own licensed copy of the game.**

> **Status: version v2.0 (last tested 2027-01-03), tested on Windows 11 (x86).** The same `mod.dll` supports the Chinese and English editions. The table under "Status" says what was tested.

## Status

Tested on Windows 11; last test date: 2027-01-03.

| | |
|---|---|
| Chinese edition 《怪怪水族箱》 | Tested (2027-01-03) |
| English edition *Insaniquarium* (retail / Steam) | Tested (2027-01-03) |
| Refresh button shown (native product button, hover / pressed states) | Tested (2027-01-03) |
| 100 shells re-roll all 8 product slots (including SOLD) | Tested (2027-01-03) |
| Red ring when short of shells / gold highlight on success | Tested (2027-01-03) |
| `F5` hotkey refresh | Tested (2027-01-03) |
| No leftover button after leaving the store (incl. Steam) | Tested (2027-01-03) |

Known limitations:

- Only the [executable builds listed below](#supported-executables) are supported; if the `StoreScreen::Update` signature does not match, the English address table is used and a log line is written — other versions may not work.
- Requires the universal loader (`wsock32.dll`).
- The refresh price is fixed at 100 shells; there is no config file.
- The refresh button only appears on the Fish Emporium screen, not permanently.
- The button is the game's own widget: when the game is paused or unfocused it freezes along with the game frame.
- On the Steam edition (`popcapgame1.exe`) the Steam overlay rewrites the game's message pump; the mod therefore also watches the game window's procedure to detect the store closing and clean up the button.
- Release date: see the [Releases](https://github.com/az20060827/storerefresh-mod/releases) page.

## Getting it

Released: **[Download the latest StoreRefresh-v2.0.zip](https://github.com/az20060827/storerefresh-mod/releases/latest)**. The zip contains `mods\StoreRefresh\` (`mod.dll`, `mod.txt`) and install notes; the universal loader is a separate download from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader). You can also [build it yourself](#building).

You need your own licensed copy of **《怪怪水族箱》 (Chinese) or *Insaniquarium* (English)** (see the supported executables below), installed and run at least once, on Windows.

1. Unzip the archive.
2. Download the loader `wsock32.dll` from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader/releases/latest) and put it in the game root (next to the exe). If the game root already has a `wsock32.dll` (the loader is already installed), skip this step.
3. Put the extracted `mods\StoreRefresh\` folder into `<game>\mods\`.
4. Start the game normally and open the Fish Emporium; the refresh button appears at the lower right of the product area. `F5` also refreshes.

Uninstall: delete `mods\StoreRefresh\`.

## Requirements

- 《怪怪水族箱》 (Chinese) or *Insaniquarium* (English), installed and run at least once (supported executables below).
- Windows, x86 (32-bit game process; only tested on Windows 11).
- Universal loader [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader) (download `wsock32.dll` separately).

<a name="supported-executables"></a>

Supported executables:

| Edition | exe | MD5 |
|---|---|---|
| Chinese | `怪怪水族箱.exe` (3,502,080 bytes) | `4ee8d9019209b04af04f74a25a7742f5` |
| English (retail / Steam) | `Insaniquarium.exe` (2,176,320 bytes) | `0295c5259a1515bf25d34f8386b04c48` |
| English (Steam runtime) | `popcapgame1.exe` (2,176,320 bytes) | `5f8e350938b6a49cca50e88d18b707c6` |

Other builds (such as the 3,787,832-byte Steam wrapper exe or the 1,658,880-byte 2005 release) are not supported.

## What goes online

No network activity at all: no update checks, no telemetry, no remote configuration, and no socket or HTTP code.

It only reads and writes the local log file (next section). Your saves never leave your computer.

## Where your data goes

- Log: `<game>\logs\storerefresh_1.txt` (fixed name, appended, never overwritten).
- No config file (the refresh price is fixed at 100 shells).
- Saves stay in the game's own location; the mod does not write them (shells are spent through the game's own function).

A mod is a program running inside the game process: only install mods from people you trust. Some antivirus tools will warn about it; you can build it yourself instead.

## Features

- **Refresh button**: a native game button (native pill plate + golden shell + `100`, client area 474,277 — 120×40) at the lower right of the Fish Emporium's product area.
- **100 shells to refresh**: immediately re-rolls all eight product slots; sold-out (SOLD) items come back too.
- **Original odds**: calls the game's own `StoreScreen::InitializeStoreButtons(seed)` to restock, so the odds match the original exactly; the game exe is never modified.
- **Native button**: the button is the game's own product-button class (ButtonWidget); hover (gold), pressed (darker) and clicks are all dispatched by the engine. It is drawn into the game frame, so OBS game capture records it.
- **Feedback**: red ring for 600 ms when you cannot afford it; gold highlight for 600 ms on a successful refresh.
- **`F5` hotkey**: refresh without the mouse.
- **Seed remembered**: after refreshing, re-entering the store still shows the re-rolled stock, not the old one.
- **No leftover**: leaving the store (BACK, screen switch or any other exit) restores the background under the button and removes it — it no longer lingers in the virtual tank.
- **One DLL for both editions**: the address tables are picked from the exe's byte signature.

## Building

On Windows, with the x86 MSVC of Visual Studio 2022 Build Tools, run in `src/`:

```
build.bat
```

`src/build.bat` locates Visual Studio via `vswhere` (or reuses an open developer prompt), calls `vcvars32.bat`, and compiles `storerefresh.cpp` into `src\mod.dll` with:

- Options: `/LD /MT /O2 /EHsc /utf-8`
- Link: `user32.lib kernel32.lib advapi32.lib gdi32.lib`

On another machine just install Visual Studio 2019/2022 with the C++ workload; the script finds the toolchain automatically.

## How it works

The game has no mod support, so the project uses the loader + DLL approach:

- **Loader**: a proxy DLL named `wsock32.dll`, loaded by the game itself, which loads `mod.dll` from `mods\StoreRefresh\` (the loader lives in its own repository).
- **Edition detection**: compares the first five bytes of `StoreScreen::Update` (`56 8B F1 83 86` at `0x51A1B0` for English, `56 8B F1 FF 8E` at `0x464F50` for Chinese) to pick the address table; if neither matches, the English table is used and a log line is written.
- **The button (a native game widget)**: it calls the game's own product-button constructor (Chinese `0x495670` / English `0x5331A0`; object size `0x178` / `0x160`; class vtable `0x68FEF4` / `0x5A719C`) to build a ButtonWidget, passing our own `ButtonListener` (7 slots, `ButtonClick` → refresh); the object's vtable is then swapped for a private copy whose `Draw` slot points at the base `ButtonWidget::Draw` (Chinese `0x586030` / English `0x475330`), bypassing the product-button subclass drawing (price / SOLD marks).
- **The look**: in `Draw`, one of four pre-baked 120×40 canvases (normal / hover gold / pressed dark / red ring) is chosen from the engine state and written straight into the current frame's game framebuffer (`gfx+4`, a 32bpp 640×480 bitmap) — that is why it appears inside the game frame and shows up in OBS game capture. The plates come from the game's own `DialogButton2.gif` three-state pills and `images/storeshell.gif` (DIBs stored in `src/storebtn_dib.h`, `src/shell_dib.h`); the label is pre-rendered with GDI.
- **Mounting and lifetime**: one frame after the store opens (the per-frame `StoreScreen::Update` trampoline) the button is `AddWidget`ed into the store's WidgetManager (WM vtable slot3 add / slot4 remove; position via slot39 `SetRect`), after the original 11 widgets so it is topmost. The `WinFishApp::RemoveStoreScreen` trampoline removes it. The button object is created once and reused across store visits.
- **Exit cleanup**: the screen canvas the button is blitted into is not repainted by the game after leaving the store, so the pixels under the button are saved before the first blit (one snapshot per canvas, up to 8) and written back when the store closes. The normal `RemoveStoreScreen` path removes the widget directly; other exits (screen switches) are caught by the message-pump hooks, the subclassed game window procedure (also valid under the Steam overlay) and the per-frame `Update` — all three notice "the game is no longer paused", restore the background and remove the button at once.
- **Refresh**: on the game thread it calls the game's own `InitializeStoreButtons(new seed)`, rebuilding all eight product slots; the new seed makes `UpdateStoreData` clear `mStoreScreenBought[8]`, so sold items come back too. Payment goes through the game's own `AddShells(-100)`.
- **Clicking**: on mouse-up the engine calls `ButtonListener` slot2 `ButtonClick(id)`, which runs the refresh directly on the game thread — no custom window or low-level mouse hook any more.
- **Threading**: everything runs on the game thread (`Update` frames / ButtonClick dispatch). The `F5` hotkey thread only sets a flag; `Update` (with the message-pump hook as a fallback) consumes it.

## Changelog

- **v2.0 (2027-01-03)**
  - The refresh button is now a real widget built from the game's own product-button class (ButtonWidget): hover / pressed / clicks are dispatched by the engine; the custom window and low-level mouse hook are gone.
  - The button is drawn into the game frame (the current frame's framebuffer) and is recordable by OBS game capture; the art uses the game's own `DialogButton2` pills and shell icon.
  - Leaving the store restores the background under the button and removes the button — no more leftover in the virtual tank (also on the Steam runtime `popcapgame1.exe`).
  - Fixed the click crash on the English edition; when the Steam overlay rewrites the message pump, the store close is detected via the game window's procedure.
  - Kept: 100-shell refresh of all 8 slots (incl. SOLD), red ring / gold highlight, `F5` hotkey, seed remembered.
- **alpha 1 (2026-12-31)** — first release: store refresh button (100 shells, re-roll all 8 slots incl. SOLD), `F5` hotkey, one DLL for both editions.

## Roadmap

Done: alpha 1 — store refresh button (100 shells, re-roll 8 slots incl. SOLD), `F5` hotkey, one DLL for both editions. v2.0 — the button became the game's own ButtonWidget, drawn into the game frame, no leftover after leaving the store, English / Steam fixes. Next: [待补充: future plans, e.g. configurable price, partial refresh, more game builds].

## Related projects

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**: the universal mod loader; required.

## Official channels

This repository's [releases](https://github.com/az20060827/storerefresh-mod/releases) and [issues](https://github.com/az20060827/storerefresh-mod/issues) are where releases and downloads live. There is no Discord or discussion forum. Only download from these sources.

## Contributing

Bug reports: open an [issue](https://github.com/az20060827/storerefresh-mod/issues) with what happened, your system, whether the game is Chinese or English, and `<game>\logs\storerefresh_1.txt` plus `loader_*.txt` — **do not attach game files**. Other contributions: just open an issue or a pull request.

## Repository layout

```
src/                   storerefresh.cpp, build.bat, storebtn_dib.h (button art), shell_dib.h (shell icon)
mod.dll                compiled v2.0 binary
mod.txt                mod name and notes
LICENSE                MIT
README.md              this file (Chinese / English, switch at the top)
```

## Licence and credits

MIT ([LICENSE](LICENSE)), covering this project's source, tools and docs only; the game, its content, screenshots and trademarks belong to their owners, and you still need your own copy of the game.

- Idea, testing and publishing: az20060827.
- Code and docs: written with AI assistance, reviewed and tested by az20060827.
- The button and shell art comes from the game's own `DialogButton2.gif` and `images/storeshell.gif` (converted to 24-bit DIBs in `src/storebtn_dib.h`, `src/shell_dib.h`), used only for runtime drawing.
- Third-party libraries: none.

Reusing this project (including by AI systems or automated tools): follow MIT; when copying or quoting large parts, keep the copyright and licence notice and credit "Store Refresh Mod by az20060827" with a link to this repository.
