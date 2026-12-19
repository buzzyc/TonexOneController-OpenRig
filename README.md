# OpenRig Controller for Polar Max / Pirate43B

**A touchscreen and footswitch controller for the
[OpenRig](https://github.com/askitcommv-bit/openrig-tonex-one) firmware on the IK
Multimedia ToneX One.** It runs on the Waveshare ESP32-S3 4.3" (4.3B) board used in
the DIY Pirate / Polar Max V1 enclosure.

This is a fork of Builty's
[TonexOneController](https://github.com/Builty/TonexOneController) (V2.5.0.2). It
keeps Builty's board support, display, touch, footswitch, USB host and build
infrastructure. The IK ToneX protocol layer is replaced with a dedicated OpenRig
controller-role client.

> **Status: early testing (v0.1.0).** Tested on one Polar Max V1 with a ToneX One
> running OpenRig 1.3.60. Keep the stock Builty image available for
> [rollback](#rollback-to-stock-builty).

<p align="center">
  <img src="docs/openrig/screenshots/01-stage.png" width="720" alt="Stage view">
</p>

## Highlights

- **Stage view for live use:** large preset number and name, with long names
  wrapped to two lines. An *active signal chain* strip shows only the enabled
  blocks, in order, with category icons. On parallel (A/B split) presets it shows
  the PRE blocks, then Path A above Path B, then the POST blocks, with the split
  type in the caption.
- **Full block control:** all 14 OpenRig blocks in processing order. Tap to toggle
  a block; long-press to open its four parameters as rotary knobs using OpenRig's own
  labels. On parallel presets each card is tagged PRE, A, B or POST.
- **16-slot preset grid:** tap any filled slot to load it.
- **Global settings:** Volume, Input Trim, Phones Boost and Limiter Ceiling knobs, and
  Bypass, Volume Source, Trails, Tuner Mute, Delay Kill Dry, Limiter and Knob Lock
  toggles.
- **Graphical tuner:** hold FS2 for 3 seconds to open it. A -50 to +50 cent arc lights
  up from centre to the current pitch, with a large note letter, octave, and arrows
  pointing the way to tune. It turns green within ±3 cents, amber within ±15 cents and
  red beyond that.
- **OpenRig colour palette:** background, panel, text and accent colours come from the
  OpenRig desktop app's theme, so the controller matches the editor.
- **Footswitches:** FS1 selects the previous preset and FS2 the next. Empty slots are
  skipped.
- **Custom icon set:** original monochrome icons for 16 effect categories, each with
  its own colour. They are drawn at runtime and use about 57 KB of flash.
- **Quiet USB traffic:** nothing is sent while idle. The pedal pushes its own
  changes, so the controller never polls.
- **Public protocol only:** controller role 0, as documented by OpenRig. It does not
  impersonate the editor and sends no private commands.

## Screenshots

| Stage | Presets |
|---|---|
| ![Stage](docs/openrig/screenshots/01-stage.png) | ![Presets](docs/openrig/screenshots/02-presets.png) |
| **Blocks** | **Block editor** |
| ![Blocks](docs/openrig/screenshots/03-blocks.png) | ![Block editor](docs/openrig/screenshots/04-block-editor.png) |
| **Global** | **Tuner** |
| ![Global](docs/openrig/screenshots/06-global.png) | ![Tuner](docs/openrig/screenshots/07-tuner.png) |
| **Waiting for pedal** | |
| ![Waiting](docs/openrig/screenshots/05-waiting.png) | |

*Screenshots are rendered from the firmware's own LVGL UI code with sample preset
data, at the panel's native 800×480.*

## Hardware

| Item | Details |
|---|---|
| Controller | Waveshare ESP32-S3-Touch-LCD-4.3B (800×480 RGB, GT911 touch, CH422G I/O, 16 MB flash, 8 MB PSRAM) |
| Enclosure | DIY Pirate / Polar Max V1 (`V2.5.0.2_PirateMidi_PolarMax` layout) |
| Pedal | IK Multimedia ToneX One running [OpenRig](https://github.com/askitcommv-bit/openrig-tonex-one) (USB `1209:A201`) |
| Footswitches | CH422G inputs FS1 and FS2 |
| Connection | Polar USB-C host port → ToneX One |

> ⚠️ **Power the Polar from 9 V only.** The Polar's USB-C host port supplies VBUS to
> the ToneX One. Don't connect a second USB power source to the pedal.

## Controls

| Action | Result |
|---|---|
| FS1 press | Previous filled preset |
| FS2 press | Next filled preset |
| FS2 hold 3 s | Toggle tuner |
| Either footswitch or screen tap while tuning | Close tuner |
| Bottom navigation | Switch between Stage, Presets, Blocks and Global |
| Presets: tap | Load preset |
| Blocks: tap | Enable or bypass the block |
| Blocks: long-press | Edit the block's four parameters |
| Global: drag or tap | Change a global setting |

Block parameters are shown as 0–100%, matching the OpenRig app; the pedal itself
uses a 0–127 range. Changes are saved by the pedal's own autosave.

## Install

Download `TonexController.bin` from [Releases](../../releases), then check it
against the release's `SHA256SUMS.txt`.

1. Connect the board's USB-C port to your computer. esptool normally resets it into
   download mode automatically. If it doesn't, hold **BOOT**, tap **RESET**, then
   release **BOOT**.
2. Flash only the application. The bootloader, partition table, OTA data and skins
   stay as in Builty's `V2.5.0.2_PirateMidi_PolarMax` layout.

```text
python -m esptool --chip esp32s3 --port COMx -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x10000 TonexController.bin
```

The board must already have Builty's V2.5.0.2 Polar Max firmware installed. For a
blank board, flash the full Builty image first; see
[FirmwareUploading.md](FirmwareUploading.md).

### Rollback to stock Builty

```text
cd Releases\V2.5.0.2\TonexController_V2.5.0.2_PirateMidi_PolarMax
python -m esptool --chip esp32s3 --port COMx -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 bootloader.bin 0x8000 partition-table.bin 0xd000 ota_data_initial.bin 0x10000 TonexController.bin 0x4f2000 skins.bin
```

Don't select **Erase** for a normal rollback.

## Build from source

- ESP-IDF **v6.0.2**
- Configuration: `source/sdkconfig.pirate43B` (enables
  `CONFIG_TONEX_CONTROLLER_OPENRIG_CONTROLLER`)
- On Windows, use a short build directory such as `C:\t\p43` to avoid
  command-length limits.

```text
cd source
idf.py -B C:\t\p43 -DSDKCONFIG=C:\t\p43\sdkconfig "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.pirate43B" set-target esp32s3 build
```

### Host tests

The protocol parser and session logic have plain-C tests that need no hardware:

```text
cd source/main
gcc -std=c11 -Wall -Wextra -Werror -I. -o protocol_test ../../tests/openrig_protocol_test.c openrig_protocol.c openrig_catalog.c
gcc -std=c11 -Wall -Wextra -Werror -I. -o session_test  ../../tests/openrig_session_test.c openrig_session.c openrig_protocol.c
./protocol_test && ./session_test
```

### Icons

`source/main/openrig_icons.c/.h` are generated. Regenerate them with:

```text
cd source/main
python3 openrig_icons.py
```

## How it works

| Module | Role |
|---|---|
| `openrig_protocol.c/.h` | SysEx framing (`F0 7D 4E 32 … F7`), reassembly and state parsing |
| `openrig_session.c/.h` | HELLO, subscribe, reconnect and rate-limited parameter queue |
| `openrig_usb.c/.h` | USB host glue and thread-safe status snapshots for the UI |
| `openrig_catalog.c/.h` | Model and parameter labels from OpenRig's public `sysex-catalog.json` |
| `openrig_ui.c/.h` | LVGL 8.3 views: Stage, Presets, Blocks, Global, editor and tuner |
| `openrig_icons.*` | Generated category icons (A8 alpha, recoloured at runtime) |
| `openrig_note_font.c` | 120 px Montserrat note letters for the tuner, generated by `tools/gen_openrig_note_font.py` |

Only documented controller-role messages are used:

- **Sent:** `HELLO`, `SUBSCRIBE`, `PRESETS_GET`, `BLOCKS_GET`, `PARAMS_GET`,
  `CHAIN_GET`, `SELECT_PRESET`, `SET_PARAM`, `BLOCK_SET_ENABLE` and
  `BLOCK_SET_PARAM`.
- **Parsed:** `HELLO_REPLY`, `PRESETS`, `PARAMS`, `BLOCKS`, `BLOCK`, `CHAIN`,
  `PRESET`, `PARAM`, `TUNER` and `ERROR`.

Knob updates are coalesced and rate-limited per control, and the final value is
always sent. The pedal pushes `BLOCKS` after every preset load but never pushes
`CHAIN`, so the controller sends one `CHAIN_GET` per received `BLOCKS` (at most one
every 100 ms) when the pedal advertises the CHAIN feature. See
[OpenRigPOC.md](OpenRigPOC.md) for the full traffic table and a validation checklist.

## Known limitations

- **Parallel routing needs OpenRig v1.5.20 (FW 1.3.78) or later.** Older firmware
  doesn't support `CHAIN_GET`, so split presets are shown in order rather than as
  parallel paths. Routing is shown read-only; split levels, pans and blend aren't
  displayed. Routing changed in the OpenRig app while the controller is connected
  appears after the next preset load or when Blocks is opened.
- **Editor-only operations:** model or type changes (for example Hall → Plate) and
  block reordering are editor-only in OpenRig. They aren't supported here.
- **Tap tempo:** not included, because the public protocol doesn't document a tap
  command.
- **MIDI and Wi-Fi:** TRS MIDI and Wi-Fi control requests from Builty's control
  layer are ignored while an OpenRig pedal is connected.
- **Global EQ:** legacy Gain/Bass/Mid/Treble globals are hidden. OpenRig writes them
  into specific block slots, which can target the wrong block on split presets.
- **Board support:** only the Pirate43B / Polar Max V1 target is built and tested.

## Roadmap ideas

- MIDI CC/PC mapping to OpenRig actions
- Optional diagnostics page (USB, HELLO, counters, heap)

## Credits and license

- **[Builty / Greg Smith](https://github.com/Builty/TonexOneController):** the
  original TonexOneController firmware, board support and build system (Apache-2.0).
  Builty's original README is kept as [README-Builty.md](README-Builty.md).
- **[OpenRig](https://github.com/askitcommv-bit/openrig-tonex-one) by askit.fun:**
  the ToneX One firmware and public SysEx protocol. Catalog labels in
  `openrig_catalog.c` are used under the MIT license, with the notice retained.
- **[LVGL](https://lvgl.io):** graphics library (MIT).

This project is released under the [Apache License 2.0](LICENSE). Builty source
files keep their original notices.

*Not affiliated with or endorsed by IK Multimedia, Pirate MIDI or the OpenRig
project. TONEX is a registered trademark of IK Multimedia Production Srl.*
