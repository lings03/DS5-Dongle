> This repository ([lings03/DS5-Dongle](https://github.com/lings03/DS5-Dongle)) is a fork of
> [awalol/DS5Dongle](https://github.com/awalol/DS5Dongle), the original project by awalol.

[中文](./README.CN.md)

## Special features

What this fork adds on top of the original firmware:

- **Desktop client** — [lings03/DS5-Desktop](https://github.com/lings03/DS5-Desktop) is a Windows
  app that replaces the browser page: it finds the dongle by itself (no device prompt every time), lives in the tray,
  can start with Windows, shows the controller's battery, and notifies on connect, disconnect and low battery.
- **Per-game controller model** — some games only recognise a plain DualSense and ignore a DualSense Edge. Setting
  `controller_mode` fixes that permanently, for every program on every boot. This fork can instead present the
  controller as the other model **only while a chosen game is running**; the rest of the time a DualSense is a
  DualSense and an Edge is an Edge. Switching re-enumerates the USB device, like **Reconnect USB**.
- **Per-game button mapping and shortcuts** — a different remap table and different shortcut slots while a chosen game
  or application is in the foreground. The stored (global) mapping is not touched.
- **Nothing temporary is ever saved** — these runtime profiles live in RAM only, are dropped about 30 seconds after
  the client stops renewing them (it exited, crashed, or the PC shut down), and never survive a reboot of the dongle.
- **Guarded writes while emulating** — while the model shown to the PC differs from the real controller (by a runtime
  profile or by `controller_mode`), the host's test-command and Edge-profile feature reports (`0x80`, `0x60`–`0x62`)
  are not forwarded to the controller. They can write calibration and profile data, and software that believes it is
  talking to the other model should not be able to. Switch back to the real model before using calibration tools.
- **Status report** — battery level, charging state, the real and the presented model are readable with one cheap
  feature report. `python tools/config_tool.py status` prints it; `python tools/config_tool.py runtime ds5 --hold`
  tries a runtime profile without the client.
- **Always-current builds** — every push is built by GitHub Actions, and the repository keeps a single
  [latest release](../../releases/latest) that is replaced by each successful build.

**Versions** read `<upstream version>-lings.<N>`: the version of the original project this fork is based on, then the
number of commits this fork is ahead of it — `v0.8.1-lings.5` is upstream `v0.8.1` plus five commits of ours. The
firmware reports that string and the release files are named after it (`ds5-bridge-v0.8.1-lings.5.uf2`).

The per-game features need this firmware together with the desktop client. Everything else keeps working with the
original tools. Protocol details for tool authors: [docs/runtime-profile.md](docs/runtime-profile.md).

---

# Pico2W DualSense 5 Bridge

[中文](./README.CN.md)

> Turn a Raspberry Pi Pico2W (or other compatible board) into a wireless adapter for the DualSense (DS5) controller.

***The original project only implements the core functionality of DS5Dongle — making a wireless controller appear as a wired
connection. For additional features, please refer to [Community Fork](#Community-Fork)***

## Overview

This project enables the Raspberry Pi Pico2W (or other compatible board, e.g. the Waveshare RP2350B-Plus-W) to function as a Bluetooth bridge for the DualSense controller, allowing wireless connectivity with enhanced haptics support.

## Features

- 🎮 Full DualSense connectivity via Pico2W (or other compatible board)
- 🔊 Supports HD haptics (advanced vibration feedback)
- 🎧 Headset audio output — controller speaker and 3.5 mm jack
- 🎤 Headset microphone input — the controller mic is exposed as a USB audio input device
- 📡 Wireless Bluetooth bridging
- 🔘 BOOTSEL-button controller management — pair, reboot, enter BOOTSEL for flashing, or forget all pairings without unplugging
- ⚡ Runs at the stock 150 MHz clock — no overclock required

## Getting Started

### Get the firmware

You have two options:

- **Download a pre-built `.uf2`** — grab it from the
  [latest release](../../releases/latest) (`ds5-bridge-<version>.uf2`; the other
  boards are `ds5-bridge-picow-<version>.uf2` and
  `ds5-bridge-waveshare-<version>.uf2`; `config_tool.py` is attached there
  too). No tools needed.
- **Build it yourself** — see [Build Instructions](#build-instructions)
  below (Windows users get a one-command script).

### Flashing Firmware

1. Hold the BOOTSEL button on the Pico2W
2. Connect the Pico2W to your computer via USB
3. The device will mount as a USB storage device
4. Drag and drop the .uf2 firmware file onto the device

You can also update from [DS5 Desktop](https://github.com/lings03/DS5-Desktop).
Connect the controller first so Desktop can see the dongle. Current companion
firmware reports its build target, letting Desktop select the matching UF2 and
reboot the dongle into BOOTSEL. With upstream or older firmware, follow the
prompts to confirm the board and enter BOOTSEL manually. Pico 2 W and Waveshare
RP2350B-Plus-W both use the RP2350 and share the same boot drive name.
Keep the dongle connected until writing finishes.

Run `python tools/config_tool.py status` to inspect the build target and update
support. The [update command](docs/runtime-profile.md#firmware-update) checks the
target board. Only development builds (default `VERSION=dev`) still accept the
legacy command sent by `tools/reboot_bootsel.py`.

### Pairing the Controller

1. Put the DualSense controller into Bluetooth pairing mode
2. Wait for the Pico2W to detect and connect
3. Once connected, the device will appear on the host system

***You may need to replug the Pico when the controller is in pairing mode.***

### Manage controllers in DS5 Desktop

Connect a controller and open **Controllers** to see this dongle’s saved pairing count
(up to four), Bluetooth addresses and connection status. **Disconnect** keeps the pairing
so PS can reconnect. **Unpair** removes the pairing on the dongle, sends an unpair request
to the connected controller and disconnects it. **Remove pairing** deletes only the selected
offline controller’s record on the dongle. Pair again to use a removed controller.

### BOOTSEL button: switch, reboot, or clear controllers

While the firmware is running, the Pico's **BOOTSEL button** doubles as a
controller and reset control — no unplugging or re-flashing needed:

- **Short press (click):**
  - If a controller is connected, the current one is disconnected (its pairing is
    kept, so it can reconnect later). Use this to free the dongle for a different
    already-paired controller.
  - If nothing is connected, a 30-second scan starts to pair a new controller.
    Put the DualSense into pairing mode (hold **PS + Create/Share** until the
    light bar flashes) while the scan runs.
- **Double click:** **Reboot the Pico** — a normal firmware restart: re-enters
  pairing inquiry, drops the current connection, and recovers from a transient
  glitch. (Clicks register after a brief pause, to allow for a second/third click.)
- **Triple click:** **Reboot into BOOTSEL** — the dongle re-enumerates as a USB
  mass-storage drive so you can drag on a new `.uf2`, without holding BOOTSEL while
  plugging in.
- **Long press (~1.5 s):** Disconnect and **forget every paired controller** — all
  stored pairings are deleted and blacklisted so they won't silently auto-reconnect,
  even across a power cycle. The onboard LED flashes six times to confirm. To use a
  forgotten controller again, put it back into **PS + Create/Share** pairing mode.

> Triple click is a software path into the bootloader; you can also still enter it
> the hardware way by holding BOOTSEL **while plugging in** the Pico (see
> [Flashing Firmware](#flashing-firmware) above). All of these act on
> click / double / triple / long-press **while the firmware is already running**.

## Configuration

You can modify the Pico settings via the web config.

- For release: https://ds5.awalol.eu.org
- For development: https://ds5-dev.awalol.eu.org

These pages are hosted by the original author and cover shared settings. Use the
[desktop client](https://github.com/lings03/DS5-Desktop) for this fork's game profiles and built-in speaker volume.

With **Audio output** (`speaker_select`) set to Auto, the dongle follows explicit requests from the game
or OS for the built-in speaker or stereo headphones. It still uses jack detection when no route is set
or when the host requests mono headphones or split output. A manual output selection takes priority.

**Built-in speaker volume** (`speaker_scale`) applies across games. The default 100% leaves the signal unchanged.
0% silences only the built-in speaker. If a game sets the controller to maximum volume, try 30% in **Dongle →
Audio** and select **Apply & save**, or run `python tools/config_tool.py set speaker_scale=30`. No USB reconnect
is needed. This setting is unavailable on haptics-only Pico W builds.

The dongle scales PCM before Opus encoding. Headphones, haptics, microphone and Windows volume stay unchanged.
**Speaker boost** (`speaker_gain`) separately controls the controller's preamp. Auto lets the game set it.
You can keep **Ignore volume changes** on Windows volume (UAC) and still let the game set volume and unmute over HID.

The **Ignore volume changes** setting (`lock_volume`) has three modes:

- `0`: Off.
- `1`: Game/software — ignore volume and mute changes in HID output reports.
  System USB Audio controls remain available. This may prevent some games from using the controller's built-in speaker.
- `2`: UAC (system volume) — ignore volume and mute changes through USB Audio,
  including Windows device volume. Game/software HID controls remain available.

Both ignore modes cover the speaker, headphones and microphone. Set the desired
device volume and mute state before ignoring UAC changes. USB Audio reads return
the last accepted USB Audio values. The Windows slider may still move because
the host can cache its requested value. Ignoring UAC changes cannot prevent a game or the
Windows per-application mixer from attenuating audio samples before they reach
the dongle.

### Buttons work, but there is no sound or haptics

The USB host controller may be out of resources, especially if Windows shows **Not enough USB controller resources**.
Windows reserves the audio endpoints only when a game opens them, so buttons can keep working without them. It does
not tell the dongle when that fails, so the firmware cannot detect it.

Move the dongle, or another receiver with many functions such as a Steam Controller Puck, to a port on a different USB
host controller. Then reconnect the controller. A USB hub does not help, because it shares the host controller it is
plugged into. **View → Devices by connection** in Device Manager shows which devices share one.

## Community Fork

### Audio Auto Haptics fork [loteran/DS5Dongle](https://github.com/loteran/DS5Dongle)

> Adds real-time haptic feedback generated from game audio.
> The Pico listens to the sound stream and converts bass and impact sounds into DualSense rumble — no game-side haptic
> support needed.

### DS5_Bridge [SundayMoments/DS5_Bridge](https://github.com/SundayMoments/DS5_Bridge)

> More customization features, such as adjusting audio, haptics, trigger strength, lighting, button remapping, and
> shortcuts.

### OLED Edition [MarcelineVPQ/DS5Dongle-OLED-Edition](https://github.com/MarcelineVPQ/DS5Dongle-OLED-Edition)

> OLED Edition is a fork of awalol/DS5Dongle (upstream) that adds an optional Pico-OLED-1.3 128×64 display add-on with
> 11 screens (status, 4-slot multi-controller pairing, lightbar color picker with favorites and effect presets, trigger
> test, gyro tilt, touchpad, diagnostics, CPU/clock, BT signal strength, audio VU meters, and a persistent settings menu),
> plus a DS5 button-combo soft-reboot.

### [artzox/DS5Dongle](https://github.com/artzox/DS5Dongle)

> Building on Awalol's and Loteran's work to expand simulated haptics and add new features like 
> native haptics anti-aliasing, audio-leak, trigger vibrations, trigger resistance, gyro-aiming, automated profile loading.
> [Detail Introduction](https://github.com/awalol/DS5Dongle/issues/221)

### DS4Dongle [snipem/DS4Dongle](https://github.com/snipem/DS4Dongle)

> Firmware for the Raspberry Pi Pico 2 W that works for DualShock 4. Inspired by DS5Dongle with headset and microphone support and configuration abilities.

### [zurce/DS5Dongle-OLED](https://github.com/zurce/DS5Dongle-OLED)

### DS5Dongle-OTS [up2urheadlights/DS5Dongle-OTS](https://github.com/up2urheadlights/DS5Dongle-OTS)

> Ports DS5Dongle to boards that are not RP2350-based: the Maple ESP32S31 Alef and the Haute42 Adapter 4DS (BL616),
> with a Windows flasher for each board.

## Notes

The Pico device will only be visible to the system after the controller is connected

Some behaviors depend on reconnection cycles to take effect

### Microphone

The controller microphone is exposed as a USB audio input — "Headset Microphone"
on Windows. After selecting it as your recording device, raise its input/capture
level in your OS: Windows in particular often defaults it to 0 (or very low),
which makes the mic seem dead even though it is working.

### Low-battery LED indicator

When the connected DualSense reports its battery at or below 10% (and it is not charging), the Pico onboard LED switches
from solid-on to a 1 Hz blink so you can see the warning at a glance. The LED returns to solid-on as soon as the
controller is plugged in or its reported level rises again. The blink also fires when `disable_pico_led` is set — the
warning is treated as critical and overrides the LED-off preference; the LED returns to its disabled (off) state once
the battery recovers or the controller starts charging.

To opt out at build time, configure with `-DENABLE_BATT_LED=OFF`. Default is ON.

### Battery colour outside games

By default the RGB light bar tracks charge, including while plugged in. Full charge is green.

| Charge | 0–20% | 21–50% | 51–80% | 81–100% |
| --- | --- | --- | --- | --- |
| Colour | Red | Yellow | Blue | Green |

A game takes control when it sends a colour. A light reset restores the battery colour.
If the game omits the reset, the dongle falls back after 30 seconds without host output reports
when no runtime profile is active. This can happen during a game that sets a static colour once
and then stops sending output.

Turn this off under Controller lights or run `python tools/config_tool.py set lightbar_battery=0`
to use the saved fixed colour, restore-on-exit and colour lock settings. The five white player
lights work independently.

### Battery level on the controller's player lights

Run `python tools/config_tool.py set player_light_battery=1` to enable the display and save it to flash.
The white lights below the touchpad show one light per 20% of charge, rounded up, with at least one
light on even at 0%. The patterns are symmetric to support controllers with mirrored LEDs.
The display tracks charge while plugged in and lights all five LEDs when full.

This overrides game player numbers without changing the RGB light bar or the Pico's low-battery warning.
Set `player_light_battery=0` (default) to return control to the game.

### Pico W Version

Pico W only has haptics support, no speaker. You can enable Pico W firmware compilation with `-DPICO_W_BUILD=ON`, or
download `ds5-bridge-picow-<version>.uf2` from the [latest release](../../releases/latest).

### Waveshare RP2350B-Plus-W

The [Waveshare RP2350B-Plus-W](https://www.waveshare.com/wiki/RP2350B-Plus-W) is an RP2350B-based board with the RM2 wireless module (same CYW43 silicon as the Pico 2 W), 16 MB QSPI flash, and a USB-C connector. Build with:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DPICO_SDK_PATH=<sdk> -DWAVESHARE_RP2350B_PLUS_W_BUILD=ON
cmake --build build --target ds5-bridge
```

Or download `ds5-bridge-waveshare-<version>.uf2` from the [latest release](../../releases/latest).

### USB Wake Feature

Wake-on-PS is now built into the standard firmware — there is no separate `feat/usb-wake` branch or `ds5-bridge-wake.uf2`
build. It is **disabled by default**; turn it on with the **Wake PC from sleep on PS button** toggle in the
[web config](#configuration). When enabled, the dongle presents a HID keyboard interface and advertises USB remote
wakeup so a controller button can wake the PC; when disabled, that interface is not enumerated. See
[Wake-on-PS](#wake-on-ps-optional) for setup.

It is recommended to read [awalol/DS5Dongle#60](https://github.com/awalol/DS5Dongle/issues/60) and
[awalol/DS5Dongle#61](https://github.com/awalol/DS5Dongle/issues/61) before using this feature.

## Known Issues

- ⚠️ Audio may experience slight stuttering

## Performance

The audio path — libopus encode/decode, the resampler, and the Bluetooth/USB
packet handling on the hot path — executes from **RAM** instead of flash. This
removes flash-fetch (XIP cache miss) stalls from the time-critical audio loop,
which previously forced the RP2350 to be overclocked just to keep up with audio
encoding.

As a result, the firmware runs the **full audio path (haptics, speaker, 3.5 mm
output, and microphone) at the stock 150 MHz clock — no overclock and no
core-voltage bump.**

> Earlier releases required 320 MHz @ 1.2 V; overclocking is no longer needed.
> If you build for a different board and it fails to boot, reduce the CPU
> frequency (and/or raise the voltage) in `CMakeLists.txt`.

## Build Instructions

### Windows 11 (one command, no WSL)

You don't even need to clone this repo. Download just
[`tools/build-windows.ps1`](tools/build-windows.ps1) to any folder and run
it in **PowerShell**:

```powershell
powershell -ExecutionPolicy Bypass -File .\build-windows.ps1
```

(If you already have a checkout, run `tools\build-windows.ps1` from the
repo root instead — it detects and uses your local checkout.)

The script installs every prerequisite (CMake, Ninja, Python, Git and the
ARM GNU toolchain — via `winget`, falling back to portable downloads if
`winget` is unavailable), clones the project (if not run from a checkout)
plus the pinned Pico SDK + TinyUSB into `%USERPROFILE%\.ds5-build`, builds
the firmware, and drops `ds5-bridge.uf2` next to the script and on your
Desktop. It is safe to re-run; already-installed tools are skipped.

To share portable compilers and the SDK across projects, set `DS5_TOOLS_HOME`
to a directory such as `D:\toolchain\embedded`, or pass
`-ToolsHome D:\toolchain\embedded` for one run. The command-line option
takes priority; `%USERPROFILE%\.ds5-build` is used only when neither is set.

An ARM GCC 14.2.x compiler already on `PATH` is reused before the portable
fallback. MSVC or MinGW on `PATH` is also reused for native tools. Select an
existing SDK with `-SdkPath <directory>` or `PICO_SDK_PATH`; it must already
contain the pinned Pico SDK and TinyUSB versions and is left unchanged.

Build a fork or a specific ref with `-Repo <url>` / `-Ref <branch|tag>`. Run standalone, the script clones the
original project by default; pass `-Repo https://github.com/lings03/DS5-Dongle.git` to build this fork.

Build a variant with `-Variant debug`.

### Other platforms

To build from source manually:

1. Install the Pico SDK 2.3.1 and pin its TinyUSB submodule to `98741b55` — the
   SDK's own submodule still points at TinyUSB 0.18.0, which is too old:

   ```sh
   git -C <sdk>/lib/tinyusb fetch --depth 1 origin 98741b55959564746998d0453c32d87064629d7c
   git -C <sdk>/lib/tinyusb checkout --detach 98741b55959564746998d0453c32d87064629d7c
   ```

2. Initialise this repo's submodules: `git submodule update --init --recursive`
3. Configure and build with the standard Pico SDK toolchain:
   `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_SDK_PATH=<sdk>`
   then `cmake --build build --target ds5-bridge`

On macOS, `tools/build-macos.sh` can prepare a repo-local Pico SDK checkout, prompt to install missing Homebrew build
tools, initialize submodules, pin TinyUSB, and build the firmware:

```sh
tools/build-macos.sh
```

Use `tools/build-macos.sh --clean` to rebuild from scratch, or
`--sdk-dir <path>` to use an existing SDK checkout. When using `--sdk-dir`, the script asks before checking that SDK out
to the required Pico SDK and TinyUSB versions. If Homebrew's `arm-none-eabi-gcc` formula is installed without standard C
headers, the script asks to install the complete `gcc-arm-embedded` cask and points CMake at that toolchain.

## Custom button chords

The Button settings support up to 9 custom shortcut mappings. Each mapping assigns a
trigger to a keyboard shortcut, media key, or firmware action.

Triggers:

- `Button` — single tap
- `Button*2` — double tap; two presses within 250 ms
- `Button1+Button2` — fires when both buttons become held, and can fire again after either is released
- `Button1+Button2*2` — requires the chord to be formed twice

Analog stick directions work as buttons in any trigger: `LeftStickUp`, `LeftStickDown`,
`LeftStickLeft`, `LeftStickRight`, and the same for `RightStick…` (short forms `LSUp`, `RSLeft`, …).
A direction counts as pressed past ~63% deflection and released below ~44%, so a stick
resting near the edge does not retrigger.

If a button has both single- and double-tap actions, the single-tap action is delayed
until the 250 ms window closes. Otherwise, a single tap fires immediately.

Use the bundled configuration tool to view or edit the slots:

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

Multiple slot assignments can be passed in one command. Changes are saved to the Button
sector by default; use `--no-save` for a RAM-only update.

Actions:

- **Keyboard** — modifiers plus one key, such as `Win+Shift+S`, `Win+PrintScreen`, `Win+G`, or `F13`. Raw HID usage IDs such as `0x16` are also accepted.
- **Media** — `VolumeUp`, `VolumeDown`, `Mute`, `PlayPause`, `Next`, `Prev`, `Stop`, `BrightnessUp`, or `BrightnessDown`. These use the Consumer Control HID interface and take no modifiers.
- **Firmware** — `bt_disconnect` disconnects the currently connected controller.

Set `enable_keyboard=1` and reconnect USB to enable keyboard and media actions. Firmware
actions do not require the USB HID interfaces.

Limitations:

- Trigger buttons are **not swallowed**. They still reach the game, so a chord using **PS** may also open the Steam overlay or Game Bar. Prefer buttons without a global binding.
- Stick movement is **not swallowed** either: the game still sees the stick while a stick chord is used.
- Opposite directions of the same stick (for example `LeftStickUp+LeftStickDown`) cannot form a chord.
- Two DPad directions cannot form a chord because the controller reports only one DPad direction at a time; the tool rejects such pairs.
- Due to a Windows limitation, volume actions adjust the DualSense audio endpoint only; they cannot adjust the currently selected default audio device.

## Touchpad zone mapping

In **Remap → Touchpad zones**, select Touch or Click, choose a corner, assign an output button
and save to flash. All eight assignments are empty by default.

- **Touch** holds the assigned button while a finger is in the zone. Sliding across the center lines
  changes zones, and lifting releases the button. Both fingers are tracked.
- **Click** means physically pressing the pad, not tapping it. While held, a mapped zone click
  replaces that zone's touch and the whole-pad click. If no zone click matches, the whole-pad mapping
  still applies. The game still receives the touch coordinates.
- Mouse-only mode suppresses zone mappings while the mouse is active. Press PS + touchpad click
  to temporarily turn the mouse off.

## Touchpad as mouse (optional)

The DualSense touchpad can drive the host's cursor, for navigating the desktop without a mouse.

| Gesture | Result |
|---|---|
| One finger moves | Moves the cursor (fast swipes are accelerated) |
| Two fingers move | Scrolls vertically and horizontally (natural direction) |
| Touchpad click | Left click; with two fingers down, right click. Hold the click and move to drag |
| Quick tap | Left click; a two-finger tap is a right click (can be turned off) |
| **PS + touchpad click** | Turns the mouse off or back on (it starts on; modifier button is configurable) |

Enable it and reconnect USB so the mouse is enumerated:

```sh
python tools/config_tool.py set touchpad_mouse=1   # 1: mouse + gamepad, 2: mouse only
python tools/config_tool.py set touchpad_mouse_speed=10   # 1-20, default 10
```

| Setting | Values |
|---|---|
| `touchpad_mouse` | `0` off (default), `1` mouse + gamepad, `2` mouse only |
| `touchpad_mouse_speed` | `1`-`20` cursor speed, `10` default |
| `touchpad_mouse_scroll_speed` | `1`-`20` two-finger scroll speed, `10` default |
| `touchpad_mouse_scroll_invert` | `0` natural scrolling (default), `1` traditional |
| `touchpad_mouse_tap_disable` | `0` tap to click (default), `1` click only |
| `touchpad_mouse_accel` | `0`-`10` pointer acceleration: fast swipes move further. `0` off, `3` default |
| `touchpad_mouse_toggle_button` | Button held with touchpad click to toggle mouse (`20`/`PS` default, `27`/`Disable` turns off shortcut, `21`/`Pad` disallowed) |

- `touchpad_mouse=1` keeps sending the touchpad to games as well, so Steam Input or a game may also react to it.
- `touchpad_mouse=2` hides the touchpad (touches and click) from the gamepad while the mouse is on. Turn the
  mouse off with `<toggle button> + touchpad click` (default: PS + touchpad click) to give the touchpad back to games.
- The toggle chord itself never reaches the game as a touchpad click, but the modifier button press still does; change
  `touchpad_mouse_toggle_button` if the default PS press opens the Steam overlay or Game Bar.

The mouse is a collection on the existing Consumer Control HID interface; enabling it exposes that interface (and the
keyboard one) like `enable_keyboard`. With `touchpad_mouse=0` (the default) the USB descriptors are unchanged.

## Wake-on-PS (optional)

Enabling the **Wake PC from sleep on PS button** toggle in the [web config](#configuration) makes the dongle present an
extra boot keyboard HID interface and advertise USB remote wakeup. A controller button press
while the host is suspended then injects an **F15** keypress, waking the PC from **S3 sleep**. F15 was chosen because it
has no default Windows or app binding — a stray fire never inserts characters or triggers shortcuts. The toggle is off by
default, and the keyboard is only enumerated while wake, the explicit `enable_keyboard` setting or the touchpad mouse is
enabled.

Scope: **S3 only.** Modern Standby (S0ix) is not supported. To check your machine, run `powercfg /a` — you need
"Standby (S3)" listed under available sleep states.

After enabling the toggle (then **Reconnect USB** so the interface re-enumerates):

1. Open Device Manager → the new **HID Keyboard Device** (and its parent **USB Composite Device**) → Properties → Power
   Management → tick **"Allow this device to wake the computer."**
2. Verify with `powercfg /devicequery wake_armed`.
3. Sleep the PC; press any button on the controller; the PC should wake within ~1 s.
4. After a wake, `powercfg /lastwake` should attribute the wake to the HID Keyboard Device.

> Wake also needs `SelectiveSuspendEnabled = 1` (a `REG_DWORD`) on the controller's audio interface (`MI_00`). Windows
> only writes it at first install, so a runtime toggle may need it set manually. It lives under each per-instance
> `Device Parameters` key:
>
> ```
> HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_054C&PID_0CE6&MI_00\<instance>\Device Parameters
>     SelectiveSuspendEnabled    (REG_DWORD) = 1
> ```
>
> `PID_0CE6` is the DualSense (`PID_0DF2` for the Edge), and `<instance>` is device/port-specific (e.g.
> `6&212078ea&1&0000`), so there can be more than one node — set it on every one. An elevated PowerShell one-liner that
> covers all present instances:
>
> ```powershell
> Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB\VID_054C&PID_0CE6&MI_00' | ForEach-Object {
>   New-ItemProperty "$($_.PSPath)\Device Parameters" SelectiveSuspendEnabled -Value 1 -PropertyType DWord -Force }
> ```
>
> Then Reconnect USB or reboot. (Re-installing the device — clearing its Windows device cache and replugging — also
> makes Windows write the value itself.)

## Roadmap

- Please check out [DS5Dongle plan](https://github.com/users/awalol/projects/5)

## Community

- Join the Discord server: [Discord Server](https://discord.gg/hM4ntchGCa)
- If you have a bug, please open an issue instead — in the original project,
  [awalol/DS5Dongle](https://github.com/awalol/DS5Dongle/issues). Problems with the features this fork adds
  (see [Special features](#special-features)) are not the original author's to fix; please do not report them there.

## References

- [rafaelvaloto/Pico_W-Dualsense](https://github.com/rafaelvaloto/Pico_W-Dualsense) — Project inspiration
- [egormanga/SAxense](https://apps.sdore.me/SAxense) — Bluetooth Haptics POC
- [https://controllers.fandom.com/wiki/Sony_DualSense](https://controllers.fandom.com/wiki/Sony_DualSense) - DualSense
  data report structure documentation
- [Paliverse/DualSenseX](https://github.com/Paliverse/DualSenseX) — Speaker report packet
- [Nielk1’s research report and packet samples](https://github.com/egormanga/SAxense/issues/1)
