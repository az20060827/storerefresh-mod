<a name="zh"></a>

**简体中文** · [English](#english)

<p align="center">
  <a href="https://github.com/az20060827/storerefresh-mod/releases/latest"><img src="https://img.shields.io/badge/release-alpha1-orange" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="License: MIT"></a>
  <img src="https://img.shields.io/badge/platform-Windows%20x86-0078D6" alt="Platform: Windows x86">
</p>
<p align="center">
  <a href="https://github.com/az20060827/storerefresh-mod/releases/latest">下载</a> · <a href="#状态">状态</a> · <a href="#获取方式">获取</a> · <a href="#功能列表">功能</a> · <a href="#构建方法">构建</a> · <a href="#工作原理">原理</a> · <a href="#路线图">路线图</a> · <a href="#仓库结构">仓库结构</a>
</p>

# Store Refresh · 商店刷新

> 本项目使用了 AI 辅助：代码在 AI 辅助下编写，功能构想与测试由 az20060827 完成。

**为《怪怪水族箱 / Insaniquarium》做的商店刷新 Mod：** 在 Fish Emporium 商店里多一个刷新按钮，花 100 贝壳就能立刻重抽全部 8 个商品位（已售出的也会重新上架），用的是游戏自己的进货函数，概率与原版完全一致。不改游戏原文件，卸载就是删掉放进去的东西。

非官方同人项目。本项目与 PopCap Games、EA 及其授权方无关，也未获其认可。*Insaniquarium* 及其美术、名称和商标归其所有者所有（© PopCap Games / EA）。本项目**不包含游戏程序文件：你需要自己持有正版游戏。**

> **状态：版本 alpha 1（最近测试日期：2026-12-31），测试平台 Windows 11（x86）。** 同一个 `mod.dll` 支持中文版与英文版。下面「状态」一节的表格说明具体测了什么。

## 状态

测试平台：Windows 11；最近一次测试日期：2026-12-31。

| | |
|---|---|
| 中文版《怪怪水族箱》 | 已测试（2026-12-31） |
| 英文版 *Insaniquarium*（零售 / Steam） | 已测试（2026-12-30） |
| 刷新按钮显示（仅商店界面） | 已测试（2026-12-31） |
| 花 100 贝壳刷新全部 8 个商品位（含 SOLD） | 已测试（2026-12-31） |
| 贝壳不足红边 / 成功高亮反馈 | 已测试（2026-12-31） |
| `F5` 热键刷新 | 已测试（2026-12-30） |

已知限制：

- 只支持[下面列出的 exe 构建](#运行要求)；`StoreScreen::Update` 的签名对不上时按英文版地址处理并写日志，其他版本可能无法工作。
- 依赖通用加载器（`wsock32.dll`）才能加载。
- 刷新价格固定为 100 贝壳，没有配置文件。
- 刷新按钮只在 Fish Emporium 商店界面出现，不常驻。
- 发布日期：以 [Releases](https://github.com/az20060827/storerefresh-mod/releases) 页面为准。

## 获取方式

已发布：**[下载最新的 StoreRefresh-alpha1.zip](https://github.com/az20060827/storerefresh-mod/releases/latest)**。zip 内含 `mods\StoreRefresh\`（`mod.dll`、`mod.txt`）和安装说明；通用加载器需另外从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader) 下载。也可以[自己构建](#构建方法)。

你需要自己持有的正版 **《怪怪水族箱》中文版或 *Insaniquarium* 英文版**（支持的 exe 见下），已安装并至少运行过一次，系统为 Windows。

1. 解压 zip。
2. 从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader/releases/latest) 下载加载器 `wsock32.dll`，放进游戏根目录（与 exe 同目录）。如果游戏根目录里已经有 `wsock32.dll`（即已装过加载器），这一步跳过即可。
3. 把 zip 里解压出的 `mods\StoreRefresh\` 文件夹放进 `<游戏目录>\mods\`。
4. 从游戏正常启动，进入 Fish Emporium 商店，右上角（城堡上方）就会出现刷新按钮；按 `F5` 也可以刷新。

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

- **刷新按钮**：Fish Emporium 右上角（城堡上方）多一个按钮，金色贝壳图标 + 价格 `100`。
- **花 100 贝壳刷新**：立刻重抽全部 8 个商品位，已售（SOLD）的商品也会重新上架。
- **原版概率**：直接调用游戏自己的 `StoreScreen::InitializeStoreButtons(seed)` 进货，概率与原版完全一致，不需要改游戏 exe。
- **状态反馈**：贝壳不足时按钮红边 600ms；刷新成功时按钮金色高亮 600ms；按下时整块下沉 2 像素。
- **`F5` 热键**：不想点鼠标时，按 `F5` 也能刷新。
- **记住刷新种子**：刷新后重新进商店仍是这一批新商品，不会又回到原来那集。
- **双版本**：中文版与英文版共用同一个 `mod.dll`，按 exe 字节签名自动选择地址表。
- **不抢焦点**：按钮盖在游戏窗口上但点击穿透，用低级鼠标钩子捕获点击，游戏窗口始终保持前台。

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
- **商店开关检测**：给 `StoreScreen::StoreScreen(app)` 和 `WinFishApp::RemoveStoreScreen()` 各打一个 5 字节 trampoline detour——前者记下当前商店对象，后者把它清掉；按钮据此显示或隐藏。
- **刷新**：在游戏主线程里调用游戏自己的 `InitializeStoreButtons(新种子)`，重建全部 8 个商品位；因为种子变了，`UpdateStoreData` 会清掉 `mStoreScreenBought[8]`，已售（SOLD）的商品也跟着复活。这个函数的地址是从商店对象的 vtable 运行时发现的，不硬编码。
- **扣款与提示**：用游戏自己的 `AddShells(-100)` 扣贝壳；贝壳不足时红边 600ms，成功时换成金色高亮 600ms。
- **按钮界面**：在商店窗口上盖一个点击穿透的分层窗口（窗口类 `StoreRefreshBtn`，640×480 坐标 `477,277`，150×50），用游戏自带 `DialogButton2.gif` 的三态紫色药丸（89×33，24 位 DIB，内嵌在 `src/storebtn_dib.h`）画按钮，配金色贝壳图标（`images/storeshell.gif`，内嵌在 `src/shell_dib.h`）和价格文字 `100`；鼠标用低级钩子捕获点击，不抢焦点。
- **线程**：按钮线程只通过 `PostMessage` 把请求交给游戏线程；游戏线程的消息循环（`WH_GETMESSAGE` 钩子 + 消息泵热补丁 + 每帧 `Update` 心跳）执行真正的刷新，不子类化游戏窗口，避免和其他 Mod 冲突。

## 路线图

已完成：alpha 1 —— Fish Emporium 刷新按钮（100 贝壳，全部 8 个商品位重抽，含 SOLD）、`F5` 热键、中英文双版共用一份 DLL。接下来：[待补充：后续计划，例如可调价格、只刷新部分商品、更多游戏版本]。

## 相关项目

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**：通用 MOD 加载器，本项目必需。

## 官方渠道

本仓库的 [releases](https://github.com/az20060827/storerefresh-mod/releases) 和 [issues](https://github.com/az20060827/storerefresh-mod/issues) 是项目发布消息和下载的地方。没有 Discord 或讨论区。下载请认准来源。

## 贡献方式

Bug 反馈：请提交到本仓库的 [Issues](https://github.com/az20060827/storerefresh-mod/issues)，附上出了什么事、你的系统、游戏是中文版还是英文版，以及 `<游戏目录>\logs\storerefresh_1.txt` 和 `loader_*.txt`，**不要附游戏文件**。其他贡献流程：直接提交 Issue 或 Pull Request 即可。

## 仓库结构

```
src/                   storerefresh.cpp、build.bat、storebtn_dib.h（按钮图块）、shell_dib.h（贝壳图标）
mod.dll                已编译的 alpha 1 二进制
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

**A store-refresh mod for 《怪怪水族箱》 / *Insaniquarium*:** adds a refresh button to the Fish Emporium — spend 100 shells to instantly re-roll all 8 item slots (sold-out ones come back too), using the game's own stocking routine so the odds match vanilla exactly. The game's own files are never changed; uninstalling means deleting what you added.

Unofficial fan project. Not affiliated with or endorsed by PopCap Games, EA, or their licensors. *Insaniquarium*, its art, names and trademarks belong to their owners (© PopCap Games / EA). This project **contains no game program files: you need your own licensed copy of the game.**

> **Status: version alpha 1 (last tested 2026-12-31), tested on Windows 11 (x86).** The same `mod.dll` supports the Chinese and English editions. The table under "Status" says what was tested.

## Status

Tested on Windows 11; last test date: 2026-12-31.

| | |
|---|---|
| Chinese edition 《怪怪水族箱》 | Tested (2026-12-31) |
| English edition *Insaniquarium* (retail / Steam) | Tested (2026-12-30) |
| Refresh button visible (store screen only) | Tested (2026-12-31) |
| 100-shell refresh of all 8 slots (SOLD included) | Tested (2026-12-31) |
| Red-edge / highlight feedback | Tested (2026-12-31) |
| `F5` hotkey refresh | Tested (2026-12-30) |

Known limitations:

- Only the [executable builds listed below](#supported-executables) are supported; if the `StoreScreen::Update` signature does not match, the mod assumes the English addresses and logs it — other builds may not work.
- Requires the universal loader (`wsock32.dll`).
- Refresh price is fixed at 100 shells; no configuration file.
- The refresh button only appears in the Fish Emporium.
- Release date: see the [Releases](https://github.com/az20060827/storerefresh-mod/releases) page.

## Getting it

Released: **[Download the latest StoreRefresh-alpha1.zip](https://github.com/az20060827/storerefresh-mod/releases/latest)**. The zip contains `mods\StoreRefresh\` (`mod.dll`, `mod.txt`) and install notes; the universal loader is a separate download from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader). You can also [build it yourself](#building).

You need your own licensed copy of **《怪怪水族箱》 (Chinese) or *Insaniquarium* (English)** (see the supported executables below), installed and run at least once, on Windows.

1. Unzip the archive.
2. Download the loader `wsock32.dll` from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader/releases/latest) and put it in the game root (next to the exe). If the game root already has a `wsock32.dll` (the loader is already installed), skip this step.
3. Put the extracted `mods\StoreRefresh\` folder into `<game>\mods\`.
4. Start the game normally and open the Fish Emporium; the refresh button appears in the top-right (above the castle). `F5` also refreshes.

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

- Log: `<game>\logs\storerefresh_1.txt` (a fixed file, appended; never overwritten).
- No configuration file (the price is fixed at 100 shells).
- Saves stay in the game's own location; the mod does not write save files (it deducts shells through the game's own function).

A mod is a program running inside the game process: only install mods from people you trust. Some antivirus tools will warn about it; you can build it yourself instead.

## Features

- **Refresh button**: a button in the top-right of the Fish Emporium (above the castle), with a golden shell icon and the price `100`.
- **Spend 100 shells**: re-rolls all 8 item slots, sold-out (SOLD) items included.
- **Vanilla odds**: it calls the game's own `StoreScreen::InitializeStoreButtons(seed)`, so the odds match vanilla exactly, with no exe patching.
- **Feedback**: red edge for 600 ms when short on shells; golden highlight for 600 ms on success; the plate sinks 2 px while pressed.
- **`F5` hotkey**: refreshes without using the mouse.
- **Seed remembered**: re-entering the store keeps the new stock instead of rolling back.
- **One DLL for both editions**: the address tables are picked from the exe's byte signature.
- **No focus steal**: the overlay is click-through and a low-level mouse hook takes the click, so the game window stays foreground.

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
- **Version detection**: it compares the first 5 bytes of `StoreScreen::Update` (`56 8B F1 83 86` at `0x51A1B0` on the English build, `56 8B F1 FF 8E` at `0x464F50` on the Chinese build) and picks the matching address table; if neither matches it assumes the English build and logs it.
- **Store open/close**: two 5-byte trampoline detours on `StoreScreen::StoreScreen(app)` and `WinFishApp::RemoveStoreScreen()` record the live store object / clear it, which shows or hides the button.
- **Refresh**: on the game's main thread it calls the game's own `InitializeStoreButtons(new seed)`, which rebuilds all 8 slots; because the seed changes, `UpdateStoreData` clears `mStoreScreenBought[8]` and sold-out items come back. The function's address is discovered at runtime from the live store object's vtable.
- **Payment and feedback**: it pays with the game's own `AddShells(-100)`; not enough shells draws a red edge for 600 ms, success switches to the golden plate for 600 ms.
- **Button UI**: a click-through layered overlay window (class `StoreRefreshBtn`, at 477,277 in 640×480 art coordinates, 150×50) drawn with the game's own `DialogButton2.gif` purple pill plates (89×33, 24-bit DIBs in `src/storebtn_dib.h`), the golden shell icon from `images/storeshell.gif` (in `src/shell_dib.h`) and the price text `100`; a low-level mouse hook takes the click without stealing focus.
- **Threading**: the button thread only `PostMessage`s the game window; the game thread's message pump (`WH_GETMESSAGE` hook, message-pump detours and a per-frame `Update` trampoline) performs the refresh. The game window is never subclassed, so it avoids conflicts with other mods.

## Roadmap

Done: alpha 1 — Fish Emporium refresh button (100 shells, all 8 slots re-rolled including SOLD), `F5` hotkey, one DLL for both editions. Next: [待补充: future plans, e.g. configurable price, partial refresh, more game builds].

## Related projects

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**: the universal mod loader; required.

## Official channels

This repository's [releases](https://github.com/az20060827/storerefresh-mod/releases) and [issues](https://github.com/az20060827/storerefresh-mod/issues) are where releases and downloads live. There is no Discord or discussion forum. Only download from these sources.

## Contributing

Bug reports: open an [issue](https://github.com/az20060827/storerefresh-mod/issues) with what happened, your system, whether the game is Chinese or English, and `<game>\logs\storerefresh_1.txt` plus `loader_*.txt` — **do not attach game files**. Other contributions: just open an issue or a pull request.

## Repository layout

```
src/                   storerefresh.cpp, build.bat, storebtn_dib.h (button art), shell_dib.h (shell icon)
mod.dll                compiled alpha 1 binary
mod.txt                mod name and notes
LICENSE                MIT
README.md              this file (Chinese / English, switch at the top)
```

## Licence and credits

MIT ([LICENSE](LICENSE)), covering this project's source, tools and docs only; the game, its content, screenshots and trademarks belong to their owners, and you still need your own copy of the game.

- Idea, testing and publishing: az20060827.
- Code and docs: written with AI assistance, reviewed and tested by az20060827.
- The button and shell art come from the game's own `DialogButton2.gif` and `images/storeshell.gif` (converted to 24-bit DIBs in `src/storebtn_dib.h` and `src/shell_dib.h`) and are only used for drawing at runtime.
- Third-party libraries: none.

Reusing this project (including by AI systems or automated tools): follow MIT; when copying or quoting large parts, keep the copyright and licence notice and credit "Store Refresh Mod by az20060827" with a link to this repository.
