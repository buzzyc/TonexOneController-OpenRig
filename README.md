# OpenRig Controller for Waveshare 4.3B

**A touchscreen and footswitch controller for the
[OpenRig](https://github.com/askitcommv-bit/openrig-tonex-one) firmware on the IK
Multimedia ToneX One.** It runs on the Waveshare ESP32-S3 4.3" (4.3B) board used in
DIY or Polar Max V1 enclosures.

This is a fork of Builty's
[TonexOneController](https://github.com/Builty/TonexOneController) (V2.5.0.2). It
keeps Builty's board support, display, touch, footswitch, USB host and build
infrastructure. The IK ToneX protocol layer is replaced with a dedicated OpenRig
controller-role client.

> **Status: early testing (v0.4.4).** Tested on one Polar Max V1 with a ToneX One
> running OpenRig. Keep the stock Builty
> image available for [rollback](#rollback-to-stock-builty).

<p align="center">
  <img src="docs/openrig/screenshots/01-stage.png" width="720" alt="Stage view">
</p>

## Highlights

- **Clean, flat screens for live use:** big Montserrat Bold text on flat tiles, with
  a tab bar for STAGE, PRESETS, BLOCKS, LOOPER and PEDAL. The look follows
  Evo609's [ToneX Stage Controller](https://github.com/Evo609/ToneX-Stage-Controller)
  (see [Credits](#credits-and-license)). Everything is still pushed by the pedal, so
  a knob turned on the ToneX One shows on screen straight away.
- **Stage view:** the preset number in large orange digits (tap it for Presets), the
  preset name beside it, the amp model (both amps on dual-amp presets), a tempo line
  once you have used tap tempo, and an amp icon at the top right. Five tone bars run
  across the whole screen: Gain, Bass, Mid, Treble and Volume. Tap a tone bar for a
  large slider with − and + buttons; it closes after 4 seconds. While the pedal is
  bypassed, the number turns grey and BYPASSED shows in amber. Swipe left or right to
  step presets. Choose one of three styles on More:
  - **PEDALS:** up to eight large block tiles (the enabled blocks first). Tap a tile
    to turn its block on or off; hold it to edit the block.
  - **CHAIN:** the whole signal chain. On parallel (A/B split) presets Path A is drawn
    above Path B between the split and mix, with the split type.
  - **BIG:** no pedals; a giant preset number, the name beside it and taller tone bars.
- **All 14 blocks on one screen:** Blocks shows every OpenRig block in two rows of
  seven, so nothing needs scrolling. Tiles show the effect family and the catalog
  model name, and Path A or B on split presets. Tap a tile to turn the block on or
  off; hold it to open the block editor. The editor shows the parameters the model
  uses as large fill tiles that share the screen width, named from OpenRig's catalog
  (for example *Input*, *Ratio*, *Release*, *Output* on the FET compressor), plus an
  ON/OFF tile. Most models have four; Tri-Chorus, Pitch Vibrato, Rotary, Hard Metal
  Gate and Dynamic EQ have three. The multi-band EQs (3-Band Parametric, 10-Band
  Graphic, 5/10-Band Parametric, Mesa 5-Band) have none: their bands are set in the
  OpenRig app, and the editor says so and keeps ON/OFF.
- **Pedalboard focus:** when the ToneX One's switch is in Pedalboard mode, the block
  its knobs edit has a white outline. Tap another block to move the focus there, so
  the pedal's knobs edit that block; tap the focused block to turn it on or off.
- **Buttons page (footswitch and Chocolate mapping):** choose what FS1, FS2 and both
  together (FS1+FS2) do on a press and on a hold, and what MIDI program changes 1–16
  do, for example from an M-Vave Chocolate. Each one can step presets, open the
  tuner, bypass, send tap tempo, run the looper, open the Looper page, go to Stage,
  toggle Knob Lock, turn the first block
  of an effect family on
  or off (for example *Delay on/off*), or load a preset. The hold time is 1–3 s. The
  cell of the last button used flashes, so you can check a mapping by pressing it.
- **Wired MIDI in:** TRS MIDI IN takes every channel message. Program changes 1–16 run
  the Buttons page. Control changes, notes, other program changes and the rest go
  straight to the ToneX One, where the OpenRig app's MIDI map decides what they do.
  See [Wired MIDI](#wired-midi).
- **16-slot preset list:** tap a filled preset to load it. Hold one to make it the
  ToneX One's A/B preset A or B; A and B chips show the current pair.
- **Looper page:** OpenRig's three loops with their state, length and level, and the
  loop memory in use. Each loop has a record/play/mute button and a hold-to-clear
  button, plus SELECT ALL, STOP ALL and CLEAR ALL (hold).
- **Pedal page:** Input Trim, Phones Boost and Limiter Ceiling fills; Bypass, Volume
  Source, Trails, Tuner Mute, Delay Kill Dry and Limiter tiles; a Knob Lock tile; and
  buttons for the tuner, More and Buttons. More holds the Stage style, the ToneX
  switch setting, the tap tempo CC and connection diagnostics.
- **Graphical tuner:** a −50 to +50 cent bar scale that lights from the centre to the
  current pitch, with a large note letter, octave, the cents, which way to tune, the
  pedal's signal lock and a Tuner Mute switch. It turns green within ±3 cents, amber
  within ±15 cents and red beyond that.
- **Screen lock:** the padlock in the tab bar locks the touch screen. The footswitches
  and MIDI still work.
- **The ToneX switch follows the screen:** with ToneX Switch on AUTO, the pedal's own
  footswitch changes mode with the screen: Stomp on Stage (a tap bypasses), A/B on
  Presets, Pedalboard on Blocks and Looper on the Looper page. Other screens leave it
  as it is. To keep the mode set in the OpenRig app on every screen, set ToneX Switch
  to MANUAL on More.
- **Quiet USB traffic:** nothing is sent while idle, and the controller never polls.
  The only repeating message is a subscription keep-alive every 1.5 s while the tuner
  or the Looper page is open.
- **Public protocol only:** controller role 0, as documented by OpenRig. It doesn't
  impersonate the editor or send private commands. Tap tempo and MIDI input are sent
  as plain MIDI messages for the pedal's own MIDI mapping.

## Screenshots

| Stage (PEDALS) | Stage (BIG) |
|---|---|
| ![Stage](docs/openrig/screenshots/01-stage.png) | ![Stage, BIG style](docs/openrig/screenshots/10-stage-big.png) |
| **Stage (CHAIN), split preset** | **Stage tone slider** |
| ![Stage chain with a split preset](docs/openrig/screenshots/09-stage-chain-split.png) | ![Stage tone slider](docs/openrig/screenshots/14-stage-slider.png) |
| **Blocks** | **Blocks, split preset** |
| ![Blocks](docs/openrig/screenshots/03-blocks.png) | ![Blocks with a split preset](docs/openrig/screenshots/16-blocks-split.png) |
| **Block editor** | **Block editor, three parameters** |
| ![Block editor](docs/openrig/screenshots/04-block-editor.png) | ![Block editor with three parameters](docs/openrig/screenshots/11-editor-three.png) |
| **Presets** | **Looper** |
| ![Presets](docs/openrig/screenshots/02-presets.png) | ![Looper](docs/openrig/screenshots/08-looper.png) |
| **Buttons** | **Choosing an action** |
| ![Buttons](docs/openrig/screenshots/12-buttons.png) | ![Action picker](docs/openrig/screenshots/13-action-picker.png) |
| **Pedal** | **More** |
| ![Pedal](docs/openrig/screenshots/06-pedal.png) | ![More](docs/openrig/screenshots/15-more.png) |
| **Tuner** | **Waiting for pedal** |
| ![Tuner](docs/openrig/screenshots/07-tuner.png) | ![Waiting](docs/openrig/screenshots/05-waiting.png) |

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

### Footswitches

FS1 and FS2 do what the Buttons page says (PEDAL → BUTTONS). The defaults are:

| Switch | Press | Hold (3 s by default; 1–3 s on the Buttons page) |
|---|---|---|
| FS1 | Previous filled preset | Nothing |
| FS2 | Next filled preset | Tuner |
| FS1+FS2 | Nothing | Nothing |

- A switch with no hold action acts as soon as it is pressed. A switch with a hold
  action acts on release, or runs the hold action once held for the hold time.
- FS1+FS2 works the same way when both switches go down together, before the first
  one has done anything. While an FS1+FS2 action is mapped, a single press waits
  80 ms (instead of 30 ms) for the other switch before it acts. A quicker tap still
  counts and acts on release.
- After a release, a switch must stay up for 50 ms before its next press counts, so
  contact chatter isn't taken as a second press.
- On the Looper page, FS1 selects the next loop (1, 2, 3, all) and FS2 stops all
  loops, on press. Their hold actions still work.
- While the tuner is open, any footswitch or mapped program change only closes it.

### Bluetooth and USB MIDI (M-Vave Chocolate)

Program changes 1–16 from Bluetooth or USB MIDI, on Builty's MIDI channel, run the
Buttons page, as they do from TRS. Their control changes and other program changes go
to the pedal, as described in [Wired MIDI](#wired-midi). These inputs use Builty's
parser, so only program and control changes are passed on, and Bluetooth control
changes follow Builty's *Midi CC on BT* setting. A Chocolate connects through Builty's
Bluetooth MIDI client, as with stock firmware.

### Actions

| Action | What it does |
|---|---|
| Previous / Next preset | Steps to the previous or next filled preset |
| Tuner | Opens or closes the tuner |
| Bypass | Bypasses the whole pedal, or turns it back on |
| Tap tempo | Sends the tap tempo CC (see [Tap tempo](#tap-tempo)) |
| Looper tap | Records, plays or overdubs the selected loop |
| Looper stop all / Next loop | Stops all loops, or selects loop 1, 2, 3, all |
| Knob lock | Locks or unlocks the ToneX One's four knobs |
| Looper screen | Opens the Looper page; on the Looper page, goes back to the screen it was opened from. Does nothing on the Buttons page |
| Stage screen | Goes to Stage from any screen, closing the block editor or a slider. Does nothing on the Buttons page |
| *Family* on/off | Turns the first block of that effect family on or off (for example Delay) |
| Preset 1–16 | Loads that preset |
| Same preset (program changes only) | Loads the preset with the same number as the program change |

### Tap tempo

OpenRig's public protocol has no tap command, so tap tempo is sent as MIDI control
change 80 (127, then 0) on channel 1. **The pedal ignores it until you map it:** in
the OpenRig app's MIDI settings, map CC 80 to **Tap Tempo** (channel 1 or Any). The
CC number can be changed on More.

- Each tap that reaches the pedal flashes all its lights for 0.1 s. No flash means the
  mapping is missing.
- The pedal needs two taps for a tempo. It averages the last five, and a gap of more
  than 2 s starts a new count.
- A Delay set to Free takes the tapped beat as its Time (a quarter note). Delay and
  Mod blocks synced to the tempo follow their beat division. The new Time shows in
  the block editor, because the pedal reports the changed block.
- Stage shows a tempo line once you tap, for example **● 120 BPM**, with the dot
  blinking on the beat. OpenRig doesn't report its BPM to controllers, so this is
  counted from this controller's own taps (footswitch, button or the tap CC on its
  MIDI input), by the same rule the pedal uses. It doesn't see a tempo typed or tapped
  in the OpenRig app or on other MIDI gear connected to the pedal, and it shows even
  when the CC isn't mapped.

### Touch

| Touch | Result |
|---|---|
| Tab bar | Open Stage, Presets, Blocks, Looper or Pedal |
| Padlock in the tab bar | Lock or unlock the touch screen |
| Stage: swipe left / right | Next / previous filled preset |
| Stage: tap the preset number | Open Presets |
| Stage: tap a tone bar | Open its slider: drag the bar or tap − / +; tap the tone bar again to close |
| Stage (PEDALS): tap / hold a tile | Turn the block on or off / edit it |
| Presets: tap / hold | Load the preset / set it as A/B preset A or B |
| Blocks: tap | Turn the block on or off. In Pedalboard mode, the first tap moves the pedal's focus to it |
| Blocks: hold | Edit the block's parameters; BACK closes the editor |
| Fill tiles (editor, Pedal) | Drag up or down to change the value; a tap never jumps it |
| Looper: tap a loop card | Select that loop |
| Looper: loop button | Record, play or mute; the label shows what it will do |
| Looper: hold CLR | Clear that loop; hold CLEAR ALL to clear every loop |
| Pedal: tap a tile | Toggle that setting |
| More: Stage view | Cycle PEDALS, CHAIN and BIG |
| More: ToneX switch mode | AUTO lets the pedal's switch follow the screen; MANUAL leaves it alone |
| Buttons: tap a cell | Choose its action; hold **Defaults** to restore the defaults |
| Tuner: TUNER MUTE | Set the pedal's Tuner Mute |

Block parameters are shown as 0–100%, matching the OpenRig app; the pedal itself
uses a 0–127 range. Changes are saved by the pedal's own autosave. The Buttons
mapping, hold time, tap CC, Stage style and ToneX switch setting are saved on the
controller.

## Wired MIDI

The Polar's TRS MIDI IN works fully with OpenRig. Program changes 1–16 run the
Buttons page. Control changes, notes and everything else go to the ToneX One, where
the OpenRig app's MIDI map decides what they do. You can use any MIDI controller with
a TRS (or DIN-to-TRS) output.

### Set it up

1. **Connect** your MIDI controller's output to the Polar's TRS MIDI IN.
2. **Turn on Wired Midi** in Builty's web config:
   1. Power up the Polar. Within 60 s, join the Wi-Fi network `TonexConfig`
      (password `12345678`) from a phone or computer.
   2. Open `http://tonex.local` in a browser.
   3. In the **Midi** section, turn on **Wired Midi**, choose the **Midi Channel** your
      controller sends on, and press **Save and Reboot**.

   The setting is kept when you update with `TonexController.bin`. A full image resets
   it to on, channel 1.
3. **Map the Buttons page** for program changes 1–16, if you want something other than
   the default (each loads the preset with the same number).
4. **Map everything else in the OpenRig app.** In its MIDI settings, map each CC, note
   or program change above 16 to what it should do, on the same channel as your
   controller (or Any). For example, map CC 1 to a block's bypass or CC 7 to a
   parameter. OpenRig has no built-in CC map, so an unmapped message does nothing.
5. **Check it** on Pedal → More. **MIDI in N** counts the messages passed to the
   pedal. Program changes that run the Buttons page aren't counted.

### What each message does

The controller listens only on its MIDI channel. While an OpenRig pedal is connected:

| Message | What happens |
|---|---|
| Program change 1–16 (0–15 on the wire) | Runs the action mapped on the Buttons page |
| Program change mapped to **None** on the Buttons page | Goes to the pedal |
| Program change 17–128 | Goes to the pedal |
| The tap tempo CC (80 by default, set on More), value 64 or more | Runs Tap tempo, so the BPM shows on Stage. Map that CC to **Tap Tempo** in the OpenRig app (channel 1 or Any) |
| Any other control change | Goes to the pedal |
| Note on / off, pitch bend, pressure | Go to the pedal |
| Clock, active sensing, SysEx | Ignored |
| Anything on another channel | Ignored |

What goes to the pedal is passed on unchanged, channel included, as a USB-MIDI
message. The input copes with running status and with messages split across reads,
as fast expression-pedal sweeps often send them. Messages wait in a 32-message
queue. If a sweep fills it, a control change keeps its newest value, so the pedal
always ends on the last position. More then also shows how many were dropped.

Nothing is sent while the ToneX One isn't connected. Program changes still run
Builty's stock handling then.

### Troubleshooting

- **Nothing works, not even program changes:** Wired Midi is off, the Midi Channel
  doesn't match your controller, or the cable is wrong. TRS MIDI comes in two wiring
  types (A and B), so try the other adapter if your controller offers both.
- **Program changes work, MIDI in counts up, but the pedal does nothing:** the message
  isn't mapped in the OpenRig app, or it's mapped on a different channel.
- **MIDI in stays at 0 for CCs:** check that the controller sends on the channel set in
  the web config.
- **The web config page doesn't open:** the Wi-Fi network is only up for the first 60 s
  after power-up. Power-cycle the Polar and join it again.

## Install

Each [release](../../releases) has two images. Check them against the release's
`SHA256SUMS.txt`.

| File | Use it for | Flash at |
|---|---|---|
| `OpenRig_PolarMax_vX.Y.Z_full.bin` | A first install, a blank board, or a board running stock Builty | `0x0` |
| `TonexController.bin` | Updating a board that already runs this firmware | `0x10000` |

The full image holds Builty's V2.5.0.2 Polar Max bootloader, partition table, OTA data
and skins with this firmware's app, so Builty's release isn't needed. It **resets the
saved settings** (Builty's settings, Bluetooth pairing and the Buttons mapping). The
app-only update keeps them.

Connect the board's USB-C port to your computer. If it isn't detected for flashing,
hold **BOOT**, tap **RESET**, then release **BOOT**.

### Flash from a browser (step by step)

No software to install. Works in **Chrome or Edge** on Windows, macOS or Linux
(Firefox and Safari can't talk to serial ports).

1. From the [latest release](../../releases/latest), download
   `OpenRig_PolarMax_vX.Y.Z_full.bin` for a first install, or `TonexController.bin` to
   update a board that already runs this firmware.
2. Connect the board to the computer with a USB-C **data** cable.
3. Open the [Espressif ESP Tool web flasher](https://espressif.github.io/esptool-js/).
4. Under **Program**, set **Baudrate** to `460800` and press **Connect**. Pick the
   board's serial port and press **Connect** in the browser's pop-up. If you aren't
   sure which port it is, unplug the board and see which one disappears.
5. In **Flash Address**, enter `0x0` for the full image or `0x10000` for
   `TonexController.bin`, then choose the file next to it.
6. Press **Program** and wait for it to reach 100%. The full image takes about two
   minutes.
7. Press **RESET** on the board, or unplug and reconnect it. The controller starts
   on Stage and waits for the ToneX One.

If something goes wrong:

- **No port or Connect fails:** try another cable (some are charge-only), close
  anything else using the port (Arduino IDE, esptool, a serial monitor), then hold
  **BOOT**, tap **RESET**, release **BOOT** and press **Connect** again.
- **Erase Flash** isn't needed. If you pressed it, flash the full image at `0x0`.
- **Blank or frozen screen after an update:** flash the full image at `0x0`, or
  [roll back to stock Builty](#rollback-to-stock-builty).

### Flash with esptool

```text
python -m esptool --chip esp32s3 --port COMx -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 OpenRig_PolarMax_vX.Y.Z_full.bin
python -m esptool --chip esp32s3 --port COMx -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x10000 TonexController.bin
```

Use the first line for the full image or the second for an app-only update.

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

The protocol parser, session logic and button mapping have plain-C tests that need no
hardware. From the repository root:

```text
gcc -std=c11 -Wall -Wextra -Werror -Isource/main -o protocol_test tests/openrig_protocol_test.c source/main/openrig_protocol.c source/main/openrig_catalog.c
gcc -std=c11 -Wall -Wextra -Werror -Isource/main -o session_test tests/openrig_session_test.c source/main/openrig_session.c source/main/openrig_protocol.c
gcc -std=c11 -Wall -Wextra -Werror -Itests/host -Isource/main -o buttons_test tests/openrig_buttons_test.c source/main/openrig_buttons.c source/main/openrig_catalog.c source/main/openrig_protocol.c
./protocol_test && ./session_test && ./buttons_test
```

### Catalog

`source/main/openrig_catalog.c` is generated from OpenRig's public
`tonex-one/nam-a2/docs/sysex-catalog.json`:

```text
python3 tools/gen_openrig_catalog.py <path to sysex-catalog.json> <OpenRig commit>
```

### Icons

`source/main/openrig_icons.c/.h` are generated. Regenerate them with:

```text
cd source/main
python3 openrig_icons.py
```

### Fonts

`source/main/openrig_bold_font.c` (Montserrat Bold, used for all text) and
`source/main/openrig_display_font.c` (Orbitron, the tuner's note) are generated from
the fonts in `tools/fonts/` (needs Pillow). Regenerate them with:

```text
python3 tools/gen_openrig_display_font.py
```

## How it works

| Module | Role |
|---|---|
| `openrig_protocol.c/.h` | SysEx framing (`F0 7D 4E 32 … F7`), reassembly and state parsing, plus the MIDI input parser and the queue of MIDI messages for the pedal |
| `openrig_session.c/.h` | HELLO, subscribe, reconnect and rate-limited parameter queue |
| `openrig_usb.c/.h` | USB host glue and thread-safe status snapshots for the UI |
| `openrig_catalog.c/.h` | Model and parameter labels from OpenRig's public `sysex-catalog.json`, generated by `tools/gen_openrig_catalog.py` |
| `openrig_ui.c/.h` | LVGL 8.3 views: Stage, Presets, Blocks, Looper, Pedal, More, Buttons, block editor and tuner |
| `openrig_buttons.c/.h` | What FS1, FS2, FS1+FS2 and program changes 1–16 do (the Buttons page), saved in NVS, the footswitch press / hold / combination logic, and where MIDI input goes |
| `openrig_settings.c/.h` | Controller settings kept in NVS (Stage style, ToneX Switch AUTO/MANUAL, the Buttons mapping) and the active footswitch layout |
| `openrig_icons.*` | Generated category icons (A8 alpha, recoloured at runtime) |
| `openrig_bold_font.c` | Montserrat Bold in the sizes the UI uses, generated by `tools/gen_openrig_display_font.py` from `tools/fonts/` |
| `openrig_display_font.c` | Orbitron tuner note, generated by the same script |

Only documented controller-role messages are used:

- **Sent:** `HELLO`, `SUBSCRIBE`, `PRESETS_GET`, `BLOCKS_GET`, `PARAMS_GET`,
  `CHAIN_GET`, `SELECT_PRESET`, `SET_PARAM`, `BLOCK_SET_ENABLE`, `BLOCK_SET_PARAM`
  and `LOOPER`.
- **Parsed:** `HELLO_REPLY`, `PRESETS`, `PARAMS`, `BLOCKS`, `BLOCK`, `CHAIN`,
  `PRESET`, `PARAM`, `TUNER`, `LOOPER_STATE` and `ERROR`.
- **Tap tempo and MIDI input** are the exception: standard USB-MIDI channel messages,
  which the pedal routes through the user's own MIDI mappings.

Slider updates are coalesced and rate-limited per control, and the final value is
always sent. The pedal pushes `BLOCKS` after every preset load but never pushes
`CHAIN`, so the controller sends one `CHAIN_GET` per received `BLOCKS` (at most one
every 100 ms) when the pedal advertises the CHAIN feature. The looper state stream is
subscribed only while the Looper page is open. The ToneX One's switch mode, A/B
presets and Pedalboard focus are OpenRig parameters 26, 27, 28 and 35, set with
`SET_PARAM`. See [OpenRigPOC.md](OpenRigPOC.md) for the full traffic table and a
validation checklist.

## Known limitations

- **Parallel routing needs OpenRig v1.5.20 (FW 1.3.78) or later.** Older firmware
  doesn't support `CHAIN_GET`, so split presets are shown in order rather than as
  parallel paths. Routing is shown read-only; split levels, pans and blend aren't
  displayed. Routing changed in the OpenRig app while the controller is connected
  appears after the next preset load or when Blocks is opened.
- **Editor-only operations:** model or type changes (for example Hall → Plate) and
  block reordering are editor-only in OpenRig. They aren't supported here.
- **Four knob settings per block at most.** The public block record and
  `BLOCK_SET_PARAM` cover each block's four knob settings (fewer on some models). The
  extra settings the OpenRig app shows, such as a block's output level, a delay's
  wet cuts and ducking, or a model's own extras, need the editor role to change, and
  the catalog doesn't name them, so they aren't shown.
- **NAM captures:** OpenRig doesn't send the name of the loaded `.nam` capture to
  controllers. The amp line shows the model, *NAM A2-Lite Capture (.nam / .namb)*;
  name the preset after the capture in the OpenRig app to see it on Stage.
- **Presets:** only the first 16 slots are shown and mapped. Paged access to the 150
  slots of newer OpenRig firmware isn't supported yet.
- **Tone bars** use OpenRig's pedal parameters 14–18 (Gain, Bass, Mid, Treble,
  Volume), the same ones the ToneX One's knobs drive. OpenRig writes them into
  specific block slots, so on split presets they can change a different block than
  you expect. Volume is per preset unless Volume Source is KNOB.
- **Tap tempo** needs the one-time MIDI mapping described in [Tap tempo](#tap-tempo),
  and the BPM on Stage is counted from this controller's taps. Audio Freeze isn't
  offered as a button action.
- **Looper:** needs OpenRig firmware that reports looper support; otherwise the
  Looper page says so. Reverse and half-speed loop states aren't shown. The pedal
  ignores looper commands until its loop memory is ready.
- **ToneX Switch AUTO** changes the pedal's own footswitch mode whenever you change
  screen, and only if the pedal is in a different mode. A mode you pick on the pedal
  stays until the next screen change. Set MANUAL on More to manage it yourself.
- **Pedalboard outline** appears only while the pedal reports Pedalboard mode and its
  focused block (parameters 26 and 35). **A/B chips** need parameters 27 and 28.
- **MIDI and Wi-Fi:** while an OpenRig pedal is connected, program changes 1–16 run
  the Buttons page and other MIDI messages go to the pedal's MIDI map (Bluetooth and
  USB MIDI: program and control changes only). Control changes don't run Buttons page
  actions, except the tap tempo CC. Wi-Fi control requests from Builty's control
  layer are ignored.
- **Amp images:** a generic amp icon is shown; there are no amp photos.
- **Board support:** only the Pirate43B / Polar Max V1 target is built and tested.

## Roadmap ideas

- Paged presets for OpenRig's 150 slots
- MIDI CC mapping to the Buttons page actions (CCs now go to the pedal's own MIDI map)
- Optional diagnostics page (heap, reset reason)

## Credits and license

- **[Builty / Greg Smith](https://github.com/Builty/TonexOneController):** the
  original TonexOneController firmware, board support and build system (Apache-2.0).
  Builty's original README is kept as [README-Builty.md](README-Builty.md).
- **[OpenRig](https://github.com/askitcommv-bit/openrig-tonex-one) by askit.fun:**
  the ToneX One firmware and public SysEx protocol. Catalog labels in
  `openrig_catalog.c` come from OpenRig commit `5c9f202` and are used under the MIT
  license, with the notice retained.
- **[Evo609 / ToneX Stage Controller](https://github.com/Evo609/ToneX-Stage-Controller):**
  the clean flat layout, the Stage layout (orange preset number, full-width tone bars,
  BIG/PEDALS styles), the idea of a Buttons page for remapping the footswitches and
  Chocolate buttons, and the one-file installer idea. This is a separate
  implementation; no code or artwork is copied. Thanks, Evo!
- **[LVGL](https://lvgl.io):** graphics library (MIT).
- **[Montserrat](https://github.com/JulietaUla/Montserrat) by The Montserrat.Git
  Project Authors:** UI font, embedded as generated bitmaps under the SIL Open Font
  License 1.1 ([tools/fonts/Montserrat-OFL.txt](tools/fonts/Montserrat-OFL.txt)).
- **[Orbitron](https://github.com/theleagueof/orbitron) by The Orbitron Project
  Authors:** tuner note font, embedded as generated bitmaps under the SIL Open Font
  License 1.1 ([tools/fonts/Orbitron-OFL.txt](tools/fonts/Orbitron-OFL.txt)).
- The CHAIN style's split layout was first inspired by the Hotone Ampero II Stomp. No
  Hotone artwork or assets are used.

This project is released under the [Apache License 2.0](LICENSE). Builty source
files keep their original notices.

*Not affiliated with or endorsed by IK Multimedia, Pirate MIDI, Evo609 or the OpenRig
project. TONEX is a registered trademark of IK Multimedia Production Srl. Hotone and
Ampero are trademarks of their owner.*
