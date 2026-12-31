> 本仓库（[lings03/DS5-Dongle](https://github.com/lings03/DS5-Dongle)）是
> [awalol/DS5Dongle](https://github.com/awalol/DS5Dongle) 的分支，原项目由 awalol 开发。

[English](./README.md)

## 特色功能

本分支在原固件基础上增加的内容：

- **桌面客户端** —— [lings03/DS5-Desktop](https://github.com/lings03/DS5-Desktop) 是一个
  Windows 应用，用来替代浏览器里的配置网页：自动发现适配器（不用每次都授权设备），常驻托盘，可开机自启，
  显示手柄电量，并在连接、断开、电量不足时弹出提示。
- **按游戏切换手柄型号** —— 部分游戏只识别普通 DualSense，不识别 DualSense Edge。把 `controller_mode`
  设为 DualSense 可以解决，但那是永久的：之后每次开机、对每个程序都如此。本分支可以**只在指定游戏运行期间**
  把手柄呈现为另一种型号，其余时间 DualSense 就是 DualSense、Edge 就是 Edge。切换时 USB 设备会重新枚举，
  和“重新连接 USB”一样。
- **按游戏的按键映射和快捷键** —— 指定的游戏或应用处于前台时，使用另一套按键映射和快捷键；已保存的全局映射
  不会被改动。
- **临时状态永不保存** —— 这些运行时配置只存在于内存中，客户端停止续约（退出、崩溃或电脑关机）约 30 秒后
  自动失效，适配器重启后也不会保留。
- **模拟期间的写入保护** —— 当电脑看到的型号与真实手柄不一致时（无论来自运行时配置还是 `controller_mode`），
  适配器不再把主机发来的测试命令和 Edge 配置档特性报文（`0x80`、`0x60`–`0x62`）转发给手柄。这些报文可以写入
  校准和配置档数据，不应由一个以为自己在和另一种型号通信的软件发出。使用校准工具前请先切回真实型号。
- **状态上报** —— 电量、充电状态、真实型号和呈现型号可以通过一条特性报文读取。
  `python tools/config_tool.py status` 可以直接查看；`python tools/config_tool.py runtime ds5 --hold`
  可以在没有客户端的情况下试用运行时配置。
- **始终最新的构建** —— 每次推送都由 GitHub Actions 自动编译；仓库只保留一个
  [latest release](../../releases/latest)，每次构建成功后都会被替换。

**版本号**的格式是 `<上游版本号>-lings.<N>`：前半部分是本分支所基于的原项目版本，`N` 是本分支领先上游的
提交数。例如 `v0.8.1-lings.5` 表示上游 `v0.8.1` 加上我们的 5 个提交。固件上报的就是这个字符串，release 里的
文件也以它命名（`ds5-bridge-v0.8.1-lings.5.uf2`）。

按游戏的功能需要本固件配合桌面客户端使用，其余功能仍可使用原有工具。协议细节见
[docs/runtime-profile.md](docs/runtime-profile.md)。

---

# Pico2W DualSense 5 Bridge

[English](./README.md)

> 将树莓派 Pico2W（或其他兼容开发板）变成 DualSense（DS5）手柄的无线适配器。

***原项目只实现 DS5Dongle 的核心功能——让无线手柄看起来像有线连接。更多功能请参考
[社区分支](#社区分支)***

## 概述

本项目让树莓派 Pico2W（或其他兼容开发板，例如 Waveshare RP2350B-Plus-W）充当 DualSense 手柄的蓝牙桥接器，
在无线连接的同时支持增强的触觉反馈。

## 功能特点

- 🎮 通过 Pico2W（或其他兼容开发板）完整连接 DualSense
- 🔊 支持 HD 震动（高级振动反馈）
- 🎧 耳机音频输出——手柄扬声器和 3.5 mm 接口
- 🎤 耳机麦克风输入——手柄麦克风作为 USB 音频输入设备提供给系统
- 📡 蓝牙无线桥接
- 🔘 用 BOOTSEL 按键管理手柄——配对、重启、进入 BOOTSEL 刷机模式、清除全部配对，都不需要重新插拔
- ⚡ 运行在默认的 150 MHz 主频——无需超频

## 开始使用

### 获取固件

有两种方式：

- **下载编译好的 `.uf2`** —— 从 [latest release](../../releases/latest) 下载
  （`ds5-bridge-<版本号>.uf2`；其他开发板对应 `ds5-bridge-picow-<版本号>.uf2` 和
  `ds5-bridge-waveshare-<版本号>.uf2`；`config_tool.py` 也在其中）。不需要任何工具。
- **自行编译** —— 见下方的[编译说明](#编译说明)（Windows 用户有一键脚本）。

### 刷写固件

1. 按住 Pico2W 上的 BOOTSEL 按键
2. 用 USB 把 Pico2W 连接到电脑
3. 设备会以 USB 存储设备的形式出现
4. 把 .uf2 固件文件拖进去

也可以用 [DS5 Desktop](https://github.com/lings03/DS5-Desktop) 更新。先连接手柄，让桌面端识别适配器。
新版配套固件会报告编译时选用的板型，桌面端可据此选择对应的 UF2，并让适配器自动重启进入 BOOTSEL。
使用原版或旧版固件时，请按桌面端提示确认实际板型并手动进入 BOOTSEL。Pico 2 W 和 Waveshare
RP2350B-Plus-W 都使用 RP2350，单凭刷机盘名称无法区分。刷写过程中不要拔掉适配器。

开发者可用 `python tools/config_tool.py status` 查看板型和升级能力。新版[升级命令](docs/runtime-profile.md#firmware-update)
会核对目标板型。仅本地开发构建（默认 `VERSION=dev`）仍接受 `tools/reboot_bootsel.py` 发送的旧式无参数命令。

### 配对手柄

1. 让 DualSense 手柄进入蓝牙配对模式
2. 等待 Pico2W 发现并连接
3. 连接成功后，设备会出现在主机系统中

***你可能需要在手柄处于配对模式时重新插拔 Pico。***

### 在 DS5 Desktop 管理手柄

连接手柄后打开「手柄管理」，查看当前适配器保存的配对数量（最多 4 只）、蓝牙地址和连接状态。
「断开连接」保留配对，按 PS 键即可重连。「取消绑定」会删除适配器上的配对，向在线手柄发送解绑请求并断开。
对离线手柄使用「删除配对」只清除适配器上的对应记录。再次使用已删除的手柄时，请重新配对。

### BOOTSEL 按键：切换、重启或清除手柄

固件运行时，Pico 的 **BOOTSEL 按键**同时也是手柄管理和复位按键——不需要重新插拔或重新刷机：

- **短按（单击）：**
  - 如果已连接手柄，则断开当前手柄（保留配对，之后可以重新连接）。用来把适配器让给另一只已配对的手柄。
  - 如果没有连接手柄，则开始 30 秒的扫描以配对新手柄。扫描期间让 DualSense 进入配对模式
    （按住 **PS + Create/Share** 直到灯条闪烁）。
- **双击：** **重启 Pico** —— 普通的固件重启：重新进入配对查询，断开当前连接，可用于从偶发故障中恢复。
  （点击会在短暂停顿后生效，以便识别第二、第三次点击。）
- **三击：** **重启进入 BOOTSEL** —— 适配器重新枚举为 USB 大容量存储设备，可以直接拖入新的 `.uf2`，
  不需要在插入时按住 BOOTSEL。
- **长按（约 1.5 秒）：** 断开并**忘记所有已配对的手柄** —— 删除全部已保存的配对并加入黑名单，使它们不会
  悄悄自动重连，断电重启后也是如此。板载 LED 闪烁六次表示确认。要重新使用被忘记的手柄，需要让它重新进入
  **PS + Create/Share** 配对模式。

> 三击是通过软件进入引导程序的方式；你仍然可以用硬件方式——在**插入** Pico 时按住 BOOTSEL（见上面的
> [刷写固件](#刷写固件)）。以上所有操作都是在**固件已经运行时**通过单击 / 双击 / 三击 / 长按触发的。

## 配置

你可以通过网页配置修改 Pico 的设置。

- 用于正式固件：https://ds5.awalol.eu.org
- 用于测试固件：https://ds5-dev.awalol.eu.org

这两个页面由原作者托管，可用于通用设置。本分支的游戏配置和内置扬声器音量可在
[桌面客户端](https://github.com/lings03/DS5-Desktop) 中设置。

**音频输出**（`speaker_select`）设为“自动”时，适配器会跟随游戏或系统明确指定的手柄内置扬声器或立体声耳机。
未指定时，以及请求单声道耳机或耳机与扬声器分流时，仍按耳机插孔状态切换。手动选择“手柄内置”“耳机孔”或“关闭”优先。

**内置扬声器音量**（`speaker_scale`）是适配器保存的全局设置。100% 保持原音量，0% 只静音内置喇叭。
如果游戏把手柄音量开到最大，可以在「适配器 → 音频」先试 30%，点「应用并保存」，也可用
`python tools/config_tool.py set speaker_scale=30`。无需重新连接 USB。Pico W 纯触觉固件不支持此项。

该比例在 Opus 编码前缩放声音信号，不改变耳机、触觉、麦克风或 Windows 音量。
“扬声器增强”（`speaker_gain`）独立控制手柄的额外放大，设为“自动”时由游戏决定。
如果“忽略音量调节”已选 Windows 音量（UAC），可以保留该选项，游戏的 HID 音量和解除静音仍有效。

**忽略音量调节**（`lock_volume`）有三种模式：

- `0`：关闭。
- `1`：游戏/软件——忽略 HID 输出报文中的音量、静音修改，系统 USB Audio 的控制仍然有效。选择此项可能导致部分游戏无法调用手柄扬声器。
- `2`：UAC（系统音量）——忽略通过 USB Audio 进行的音量、静音修改（包括 Windows 的设备音量），
  游戏/软件的 HID 控制仍然有效。

两种忽略模式都覆盖扬声器、耳机和麦克风。请先设置好想要的设备音量和静音状态，再开启忽略 UAC 调节。
USB Audio 的读取会返回最后一次被接受的值。Windows 的滑块可能仍会移动，因为主机会缓存它自己请求的值。
忽略 UAC 调节无法阻止游戏或 Windows 的应用音量混合器在音频到达适配器之前对采样进行衰减。

### 按键正常，但没有声音或触觉

可能是 USB 主控制器的资源用完了，尤其是 Windows 弹出“USB 控制器资源不足”的时候。
游戏打开音频时，Windows 才会预留音频端点，所以按键可能一切正常。预留失败时 Windows 不会通知适配器，固件无法自行检测。

请把适配器，或另一个功能较多的接收器（例如 Steam Controller Puck），换到属于另一个 USB 主控制器的接口，再重新连接手柄。
接 USB 集线器没有帮助，因为它仍占用所接的那个主控制器。在设备管理器中选择“查看 → 依连接排序设备”，可以看到哪些设备共用一个主控制器。

## 社区分支

### 音频自动触觉分支 [loteran/DS5Dongle](https://github.com/loteran/DS5Dongle)

> 根据游戏音频实时生成触觉反馈。Pico 监听音频流，把低音和冲击声转换为 DualSense 的震动——不需要游戏本身
> 支持触觉。

### DS5_Bridge [SundayMoments/DS5_Bridge](https://github.com/SundayMoments/DS5_Bridge)

> 更多自定义功能，例如调节音频、触觉、扳机力度、灯光、按键映射和快捷键。

### OLED 版 [MarcelineVPQ/DS5Dongle-OLED-Edition](https://github.com/MarcelineVPQ/DS5Dongle-OLED-Edition)

> OLED 版是 awalol/DS5Dongle（上游）的分支，增加了可选的 Pico-OLED-1.3 128×64 显示屏扩展，共 11 个页面
> （状态、4 槽位多手柄配对、带收藏和效果预设的灯条取色器、扳机测试、陀螺仪倾斜、触摸板、诊断、CPU/时钟、
> 蓝牙信号强度、音频 VU 表，以及可持久保存的设置菜单），另有通过 DS5 按键组合触发的软重启。

### [artzox/DS5Dongle](https://github.com/artzox/DS5Dongle)

> 在 Awalol 和 Loteran 的工作基础上扩展模拟触觉，并增加原生触觉抗混叠、音频泄漏、扳机震动、扳机阻力、
> 陀螺仪瞄准、自动加载配置等新功能。
> [详细介绍](https://github.com/awalol/DS5Dongle/issues/221)

### DS4Dongle [snipem/DS4Dongle](https://github.com/snipem/DS4Dongle)

> 面向 Raspberry Pi Pico 2 W 的 DualShock 4 固件。受 DS5Dongle 启发，支持耳机、麦克风和配置功能。

### [zurce/DS5Dongle-OLED](https://github.com/zurce/DS5Dongle-OLED)

## 说明

只有在手柄连接之后，系统才会看到 Pico 设备。

部分行为需要重新连接后才会生效。

### 麦克风

手柄麦克风以 USB 音频输入的形式提供——在 Windows 上显示为“Headset Microphone”。把它选为录音设备后，
请在系统里调高它的输入/录制音量：Windows 尤其常把它默认设为 0（或非常低），这会让麦克风看起来没有声音，
其实它在正常工作。

### 低电量 LED 指示

当已连接的 DualSense 上报电量不高于 10%（且未在充电）时，Pico 的板载 LED 会从常亮变为 1 Hz 闪烁，
一眼就能看到提醒。手柄接上电源或上报的电量回升后，LED 会恢复常亮。即使设置了 `disable_pico_led`，
闪烁仍然会出现——这个提醒被视为关键信息，会覆盖关闭 LED 的偏好；电量恢复或开始充电后，LED 回到被禁用
（熄灭）的状态。

如果想在编译时关闭该功能，请使用 `-DENABLE_BATT_LED=OFF` 进行配置。默认开启。

### 游戏外用灯条显示电量

默认开启。触摸板两侧的 RGB 灯条按手柄上报的电量变色，充电时也一样。充满后亮绿灯。

| 剩余电量 | 0–20% | 21–50% | 51–80% | 81–100% |
| --- | --- | --- | --- | --- |
| 灯条颜色 | 红 | 黄 | 蓝 | 绿 |

游戏发来颜色时立即接管灯条，重置灯光时恢复电量色。若游戏没有发送重置指令，
适配器连续 30 秒未收到主机的手柄输出指令，且没有生效中的游戏配置时，也会恢复电量色。
因此，只设色一次后长期不再发送指令的游戏可能提前切回电量色。

在「手柄灯光」中关闭此项，或运行 `python tools/config_tool.py set lightbar_battery=0`，
即可重新使用保存的固定颜色、退出恢复和颜色锁定设置。下方五颗白灯可独立开启。

### 用玩家指示灯显示电量

运行 `python tools/config_tool.py set player_light_battery=1` 开启并保存到 Flash。
触摸板下方的白灯每盏代表约 20% 电量，采用左右对称的灯型：

| 手柄上报电量 | 玩家指示灯（● 亮，○ 灭） |
| --- | --- |
| 0–20% | ○○●○○ |
| 21–40% | ○●○●○ |
| 41–60% | ○●●●○ |
| 61–80% | ●●○●● |
| 81–100% | ●●●●● |

充电时继续显示电量，充满后五灯全亮。开启后游戏不能覆盖电量显示，RGB 灯条不受影响。
设为 `player_light_battery=0`（默认）可恢复游戏对玩家指示灯的控制。

### 触摸板分区映射

在网页的「按键映射 → 触摸板分区」中选择触摸或点击，再选左上、左下、右上或右下，
指定输出按键后保存到 Flash。两种事件共 8 项，默认均未映射。

- **触摸**：手指接触时持续输出所在区域的按键，滑动跨区时切换，抬起时释放。支持双指。
- **点击**：指物理按下触摸板，不是轻点。按住时，已设置的分区点击取代同区触摸和整板点击；
  没有匹配的分区点击时，整板点击仍按原设置输出。触摸坐标仍会传给游戏。
- 「仅鼠标」模式下，鼠标启用时不触发分区映射。按 PS + 触摸板可暂时关闭鼠标。

### Pico W 版本

Pico W 只支持触觉，不支持扬声器。你可以用 `-DPICO_W_BUILD=ON` 编译 Pico W 固件，或者从
[latest release](../../releases/latest) 下载 `ds5-bridge-picow-<版本号>.uf2`。

### Waveshare RP2350B-Plus-W

[Waveshare RP2350B-Plus-W](https://www.waveshare.com/wiki/RP2350B-Plus-W) 是一块基于 RP2350B 的开发板，
带 RM2 无线模块（与 Pico 2 W 相同的 CYW43 芯片）、16 MB QSPI 闪存和 USB-C 接口。编译方法：

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DPICO_SDK_PATH=<sdk> -DWAVESHARE_RP2350B_PLUS_W_BUILD=ON
cmake --build build --target ds5-bridge
```

或者从 [latest release](../../releases/latest) 下载 `ds5-bridge-waveshare-<版本号>.uf2`。

### USB 唤醒功能

PS 键唤醒现在已内置在标准固件中——不再有单独的 `feat/usb-wake` 分支或 `ds5-bridge-wake.uf2` 固件。
该功能**默认关闭**；在[网页配置](#配置)里打开 **Wake PC from sleep on PS button** 开关即可启用。
启用后，适配器会提供一个 HID 键盘接口并声明支持 USB 远程唤醒，这样按手柄按键就能唤醒电脑；
关闭时该接口不会被枚举。设置方法见 [PS 键唤醒](#ps-键唤醒可选)。

建议在使用该功能前阅读 [awalol/DS5Dongle#60](https://github.com/awalol/DS5Dongle/issues/60) 和
[awalol/DS5Dongle#61](https://github.com/awalol/DS5Dongle/issues/61)。

## 已知问题

- ⚠️ 音频可能有轻微卡顿

## 性能

音频路径——libopus 编解码、重采样器，以及热路径上的蓝牙/USB 数据包处理——从 **RAM** 而不是闪存中执行。
这消除了时间敏感的音频循环里的闪存取指（XIP 缓存未命中）停顿，而以前正是这些停顿迫使 RP2350 必须超频
才能跟上音频编码。

因此，固件可以在**默认的 150 MHz 主频下运行完整的音频路径（触觉、扬声器、3.5 mm 输出和麦克风）——
不超频，也不提高核心电压。**

> 早期版本需要 320 MHz @ 1.2 V；现在不再需要超频。如果你为其他开发板编译后无法启动，请在
> `CMakeLists.txt` 里降低 CPU 频率（和/或提高电压）。

## 编译说明

### Windows 11（一条命令，无需 WSL）

你甚至不需要克隆本仓库。只需把 [`tools/build-windows.ps1`](tools/build-windows.ps1) 下载到任意文件夹，
然后在 **PowerShell** 里运行：

```powershell
powershell -ExecutionPolicy Bypass -File .\build-windows.ps1
```

（如果你已经有本地检出，请改为在仓库根目录运行 `tools\build-windows.ps1`——它会识别并使用你的本地检出。）

脚本会安装所有前置工具（CMake、Ninja、Python、Git 和 ARM GNU 工具链——通过 `winget`，`winget` 不可用时
回退到便携版下载），把项目（如果不是在检出目录里运行）以及指定版本的 Pico SDK + TinyUSB 克隆到
`%USERPROFILE%\.ds5-build`，编译固件，并把 `ds5-bridge.uf2` 放到脚本旁边和你的桌面上。脚本可以重复运行；
已安装的工具会被跳过。

要让多个项目共用编译器和 SDK，可把 `DS5_TOOLS_HOME` 设为
`D:\toolchain\embedded` 等目录，或在本次运行中传入
`-ToolsHome D:\toolchain\embedded`。命令行参数优先；两者都未设置时，
才使用 `%USERPROFILE%\.ds5-build`。

脚本优先复用 `PATH` 中的 ARM GCC 14.2.x，以及用于本机工具的 MSVC 或 MinGW。
已有的 SDK 可通过 `-SdkPath <目录>` 或 `PICO_SDK_PATH` 指定；该目录须已包含
指定版本的 Pico SDK 和 TinyUSB，脚本不会修改它的检出状态。

用 `-Repo <url>` / `-Ref <分支|标签>` 可以编译某个分支或指定的引用。单独运行时，脚本默认克隆的是原项目；
要编译本分支，请加上 `-Repo https://github.com/lings03/DS5-Dongle.git`。

用 `-Variant debug` 可以编译调试版本。

### 其他平台

手动从源码编译：

1. 安装 Pico SDK 2.3.1，并把它的 TinyUSB 子模块固定到 `98741b55`——SDK 自带的子模块仍指向
   TinyUSB 0.18.0，版本太旧：

   ```sh
   git -C <sdk>/lib/tinyusb fetch --depth 1 origin 98741b55959564746998d0453c32d87064629d7c
   git -C <sdk>/lib/tinyusb checkout --detach 98741b55959564746998d0453c32d87064629d7c
   ```

2. 初始化本仓库的子模块：`git submodule update --init --recursive`
3. 用标准的 Pico SDK 工具链配置并编译：
   `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_SDK_PATH=<sdk>`
   然后 `cmake --build build --target ds5-bridge`

在 macOS 上，`tools/build-macos.sh` 可以在仓库内准备一份 Pico SDK，提示安装缺少的 Homebrew 构建工具，
初始化子模块，固定 TinyUSB 版本，并编译固件：

```sh
tools/build-macos.sh
```

用 `tools/build-macos.sh --clean` 可以从头重新编译，用 `--sdk-dir <路径>` 可以使用已有的 SDK 检出。
使用 `--sdk-dir` 时，脚本会在把该 SDK 切换到所需的 Pico SDK 和 TinyUSB 版本之前先询问。如果 Homebrew 的
`arm-none-eabi-gcc` 没有附带标准 C 头文件，脚本会询问是否安装完整的 `gcc-arm-embedded` cask，
并让 CMake 使用该工具链。

## 自定义按键组合

按键设置支持最多 9 个自定义快捷键映射。每个映射把一个触发方式对应到一个键盘快捷键、多媒体键或固件动作。

触发方式：

- `Button` —— 单击
- `Button*2` —— 双击；250 ms 内按两次
- `Button1+Button2` —— 两个按键都按住时触发，任一按键松开后可以再次触发
- `Button1+Button2*2` —— 需要组合键形成两次

摇杆方向可以像按键一样用在任何触发方式里：`LeftStickUp`、`LeftStickDown`、`LeftStickLeft`、`LeftStickRight`，
右摇杆同理为 `RightStick…`（简写 `LSUp`、`RSLeft` 等）。推动超过约 63% 视为按下，回到约 44% 以下视为松开，
因此摇杆停在临界位置附近不会反复触发。

如果一个按键同时设置了单击和双击动作，单击动作会延迟到 250 ms 窗口结束后才触发；否则单击会立即触发。

用仓库自带的配置工具可以查看或编辑各个槽位：

```sh
python tools/config_tool.py shortcut
python tools/config_tool.py shortcut 1=PS+Create:Win+PrintScreen
python tools/config_tool.py shortcut 2=PS+UP:VolumeUp
python tools/config_tool.py shortcut 3=PS+DOWN:VolumeDown
python tools/config_tool.py shortcut 5=PS+LeftStickUp:VolumeUp
python tools/config_tool.py shortcut 4=PS:Win+G
python tools/config_tool.py shortcut 6=PS*2:Win+Tab
python tools/config_tool.py shortcut 1=off
```

一条命令里可以同时设置多个槽位。修改默认会保存到按键扇区；加上 `--no-save` 则只更新内存。

动作：

- **键盘** —— 修饰键加一个按键，例如 `Win+Shift+S`、`Win+PrintScreen`、`Win+G` 或 `F13`。
  也接受原始的 HID usage ID，例如 `0x16`。
- **多媒体** —— `VolumeUp`、`VolumeDown`、`Mute`、`PlayPause`、`Next`、`Prev`、`Stop`、`BrightnessUp`
  或 `BrightnessDown`。它们使用 Consumer Control HID 接口，不带修饰键。
- **固件** —— `bt_disconnect` 断开当前连接的手柄。

设置 `enable_keyboard=1` 并重新连接 USB 后，键盘和多媒体动作才可用。固件动作不需要 USB HID 接口。

限制：

- 触发按键**不会被吞掉**。它们仍然会传给游戏，所以使用 **PS** 的组合键可能同时打开 Steam 界面或
  Game Bar。建议选用没有全局绑定的按键。
- 摇杆的移动也**不会被吞掉**：使用摇杆组合键时，游戏仍会看到摇杆输入。
- 同一个摇杆的相反方向（例如 `LeftStickUp+LeftStickDown`）无法组成组合键。
- 两个方向键无法组成组合键，因为手柄同一时间只上报一个方向；工具会拒绝这样的组合。
- 由于 Windows 的限制，音量动作只能调节 DualSense 的音频端点，无法调节当前选中的默认音频设备。

## 触摸板鼠标（可选）

DualSense 的触摸板可以控制电脑光标，没有鼠标也能操作桌面。

| 手势 | 效果 |
|---|---|
| 单指移动 | 移动光标（快速滑动会加速） |
| 双指移动 | 垂直和水平滚动（自然方向） |
| 按下触摸板 | 左键；双指按下为右键。按住并移动可拖动 |
| 轻触 | 左键；双指轻触为右键（可关闭） |
| **PS + 按下触摸板** | 关闭或重新开启鼠标（默认开启） |

启用后重新连接 USB，让系统识别鼠标：

```sh
python tools/config_tool.py set touchpad_mouse=1   # 1：鼠标 + 手柄，2：仅鼠标
python tools/config_tool.py set touchpad_mouse_speed=10   # 1-20，默认 10
```

| 设置 | 取值 |
|---|---|
| `touchpad_mouse` | `0` 关闭（默认），`1` 鼠标 + 手柄，`2` 仅鼠标 |
| `touchpad_mouse_speed` | `1`-`20` 光标速度，默认 `10` |
| `touchpad_mouse_scroll_speed` | `1`-`20` 双指滚动速度，默认 `10` |
| `touchpad_mouse_scroll_invert` | `0` 自然滚动（默认），`1` 传统滚动 |
| `touchpad_mouse_tap_disable` | `0` 轻触点击（默认），`1` 只能按下点击 |
| `touchpad_mouse_accel` | `0`-`10` 光标加速度：快速滑动时移动更远。`0` 关闭，默认 `3` |

- `touchpad_mouse=1` 时触摸板输入仍会发给游戏，Steam 输入或游戏可能同时响应。
- `touchpad_mouse=2` 在鼠标开启期间对游戏隐藏触摸板（触摸和按下）。用 PS + 按下触摸板关闭鼠标，
  即可把触摸板还给游戏。
- PS + 按下触摸板这个组合不会作为触摸板按下传给游戏，但 PS 键会，因此可能打开 Steam 界面或 Game Bar。

鼠标是现有 Consumer Control HID 接口上的一个集合；启用它会像 `enable_keyboard` 一样暴露该接口（以及键盘接口）。
`touchpad_mouse=0`（默认）时不会增加鼠标。

## PS 键唤醒（可选）

在[网页配置](#配置)里打开 **Wake PC from sleep on PS button** 开关后，适配器会额外提供一个引导键盘
HID 接口，并声明支持 USB 远程唤醒。主机挂起时按下手柄按键，适配器会注入一次
**F15** 按键，把电脑从 **S3 睡眠**中唤醒。选择 F15 是因为它在 Windows 和应用里没有默认绑定——误触发时
不会输入字符，也不会触发快捷键。该开关默认关闭，只有启用了唤醒、显式的 `enable_keyboard`
设置或触摸板鼠标时，键盘接口才会被枚举。

适用范围：**仅 S3。** 不支持现代待机（S0ix）。要检查你的机器，运行 `powercfg /a`——可用睡眠状态里
需要列出“待机 (S3)”。

打开开关后（然后**重新连接 USB**，让接口重新枚举）：

1. 打开设备管理器 → 新出现的 **HID Keyboard Device**（以及它的父设备 **USB Composite Device**）→ 属性 →
   电源管理 → 勾选**“允许此设备唤醒计算机”**。
2. 用 `powercfg /devicequery wake_armed` 确认。
3. 让电脑睡眠；按手柄上的任意按键；电脑应在约 1 秒内被唤醒。
4. 唤醒后，`powercfg /lastwake` 应显示唤醒来源是 HID Keyboard Device。

> 唤醒还需要手柄音频接口（`MI_00`）上的 `SelectiveSuspendEnabled = 1`（`REG_DWORD`）。Windows 只在
> 首次安装时写入它，所以运行时才打开开关的话可能需要手动设置。它位于每个设备实例的 `Device Parameters`
> 键下：
>
> ```
> HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_054C&PID_0CE6&MI_00\<instance>\Device Parameters
>     SelectiveSuspendEnabled    (REG_DWORD) = 1
> ```
>
> `PID_0CE6` 是 DualSense（Edge 是 `PID_0DF2`），`<instance>` 与设备/端口有关（例如
> `6&212078ea&1&0000`），所以可能有不止一个节点——每个都要设置。下面这条需要管理员权限的 PowerShell
> 命令可以覆盖所有现有实例：
>
> ```powershell
> Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB\VID_054C&PID_0CE6&MI_00' | ForEach-Object {
>   New-ItemProperty "$($_.PSPath)\Device Parameters" SelectiveSuspendEnabled -Value 1 -PropertyType DWord -Force }
> ```
>
> 然后重新连接 USB 或重启。（重新安装设备——清除它的 Windows 设备缓存并重新插拔——也会让 Windows
> 自己写入该值。）

## 路线图

- 请查看 [DS5Dongle plan](https://github.com/users/awalol/projects/5)

## 社区

- 加入 Discord 服务器：[Discord Server](https://discord.gg/hM4ntchGCa)
- 如果遇到 bug，请改为提交 issue——提交到原项目
  [awalol/DS5Dongle](https://github.com/awalol/DS5Dongle/issues)。本分支新增功能（见[特色功能](#特色功能)）
  的问题不该由原作者处理，请不要报告到那里。

## 参考

- [rafaelvaloto/Pico_W-Dualsense](https://github.com/rafaelvaloto/Pico_W-Dualsense) —— 项目灵感来源
- [egormanga/SAxense](https://apps.sdore.me/SAxense) —— 蓝牙触觉概念验证
- [https://controllers.fandom.com/wiki/Sony_DualSense](https://controllers.fandom.com/wiki/Sony_DualSense) ——
  DualSense 数据报文结构文档
- [Paliverse/DualSenseX](https://github.com/Paliverse/DualSenseX) —— 扬声器数据包报文
- [Nielk1 的研究报告和数据包样本](https://github.com/egormanga/SAxense/issues/1)
