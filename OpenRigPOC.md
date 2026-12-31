# OpenRig proof of concept: Pirate43B / Polar Max V1

OpenRig ToneX One **controller-role** firmware for the Waveshare ESP32-S3 4.3B
board in the DIY Pirate/Polar Max V1 enclosure, based on Builty commit `0a9a0fe`
(V2.5.0.2). Controller v0.4.4 uses a flat layout in the style of Evo609's
[ToneX Stage Controller](https://github.com/Evo609/ToneX-Stage-Controller): Montserrat
Bold text (SIL OFL 1.1) on flat tiles and a tab bar along the bottom with STAGE,
PRESETS, BLOCKS, LOOPER and PEDAL, then a padlock that locks the touch screen.
Stage is the default screen. The footswitches and MIDI program changes run the
actions set on the Buttons page (see [Controls](#controls)). Each effect family keeps
one colour and icon on every screen.

1. **Stage:** the current preset number in orange, zero-padded ("05"; tap it for
   Presets), grey while the pedal is bypassed; beside it the preset name in the largest
   size that fits, the amp model (both amps joined with "+" on dual-amp presets), and a
   tempo line once tap tempo has been used (see [Controls](#controls)), with BYPASSED in
   amber on the right while bypassed; the amp family icon at the top right, red while
   an amp is on. Five tone bars for OpenRig parameters 14–18 (Gain, Bass, Mid, Treble,
   Volume) run across the whole screen. Tap a tone bar for a slider with − / + and a
   drag bar over the name. It closes on a second tap, on a preset change, or 4 s after
   the last touch. Swiping left / right steps to the next / previous filled preset. The
   rest depends on the Stage style chosen on More:
   - **PEDALS** (default): up to 8 block tiles, the enabled blocks first, in chain
     order, with icon, family name and (with 6 tiles or fewer) model. Tap toggles the
     block; hold opens its editor. Tiles keep their places when a block is turned off,
     until the preset changes.
   - **CHAIN:** the whole chain. On FW 1.3.78+ (v1.5.20) split presets it draws PRE
     blocks, then Path A above Path B between split and mix nodes, then POST blocks,
     with the split type (Y-split or crossover frequency, and B phase inversion).
     Older firmware has no `CHAIN_GET`, so the chain is shown flattened.
   - **BIG:** no blocks or amp icon; a giant number (a 280 px digits-only font), the
     name beside it and taller tone bars.
2. **Presets:** a 4×4 grid of the 16 slots; tap a filled slot to load it. Hold a
   filled slot to set it as the ToneX One's A/B preset A or B (parameters 27 and 28);
   A and B chips mark the current pair. The current preset is highlighted.
3. **Blocks:** all 14 blocks in processing order in two rows of seven, with no
   scrolling. Each tile shows its icon, family and model, and Path A or B on split
   presets; enabled blocks are filled in their family colour and bypassed ones are
   dimmed. A footer shows the routing and how many blocks are on. Tap a tile to toggle
   the block; hold it for the **block editor**:
   a header in the family colour with the full model name, an ON/OFF tile, BACK, and
   one tall fill tile per parameter the model uses (the catalog's
   `parameter_used_mask`), sharing the 800 px width and labelled from OpenRig's
   catalog: four on most models, three on Hard Metal Gate, Tri-Chorus, Pitch Vibrato,
   Rotary Speaker and Dynamic EQ. The multi-band EQs (3-Band Parametric, 10-Band
   Graphic, 5 / 10-Band Parametric, 5-Band Mesa Mark GEQ) use none; their bands are set
   in the OpenRig app, so the editor says so and keeps ON/OFF. When the
   ToneX One's switch is in Pedalboard mode (parameter 26 = 114–127), the focused block
   (parameter 35), the one the pedal's knobs edit, has a white outline. Tapping another
   block moves the focus there (`SET_PARAM 35`); tapping the focused block toggles it.
4. **Looper:** OpenRig's three loops, each with its state (EMPTY, RECORDING, PLAYING or
   MUTED; after STOP ALL, STOPPED until the next tap restarts the loops together),
   length and level, plus the selected loop and loop memory in use (amber from 80%).
   Tap a card to select its loop; its button records, plays or mutes and is labelled
   with what it will do next; hold CLR to clear it. SELECT ALL, STOP ALL and CLEAR ALL
   (hold) act on every loop. Shown only when the pedal's `HELLO_REPLY` advertises the
   looper (feature bit 0); reverse and half-speed states are not shown.
5. **Pedal:** Input Trim (dB), Phones Boost and Output Limiter ceiling (dBFS) fill
   tiles; Bypass, Volume Source, Trails, Tuner Mute, Delay Kill Dry and Limiter tiles;
   a Knob Lock tile; TUNER, MORE and BUTTONS buttons; and a status line with the
   controller and OpenRig versions. Limiter controls show N/A on OpenRig older than
   v1.3.60 and Knob Lock (parameter 44) N/A before v1.3.70. Knob Lock sends 64 / 43: on
   FW 1.3.74+ it locks only the four pedal knobs, while 1.3.70–1.3.73 also locked ALT
   and the footswitch at values above 85. Volume is only global when Volume Source is
   KNOB (parameter 23, "Volume follows the knob"); on PRESET, OpenRig saves Volume per
   preset.
6. **More:** the Stage style (PEDALS, CHAIN, BIG), the ToneX switch setting (AUTO /
   MANUAL, see Controls), the tap tempo CC number (−/+), a diagnostics line (USB,
   HELLO, firmware, TX / RX / error counters, controller version) and the power note.
7. **Buttons:** full screen. Four cells for FS1 press, FS1 hold, FS2 press and FS2
   hold, sixteen for program changes PC1–PC16, a **Hold N s** button (1, 2 or 3 s) and
   **Defaults (hold)**. Tap a cell to pick its action from a full-screen grid of
   commands, the 17 effect families ("Delay on/off") and presets 1–16. The cell of
   the last button used flashes for 1.5 s.

Block and percentage values match the OpenRig app (raw 0-127 shown as 0-100%). Gain,
Bass, Mid and Treble are the pedal parameters the ToneX One's own knobs drive; OpenRig
writes them into specific block slots, so on split presets they can change a
different block than expected.

The tuner is full screen and opens from the Tuner action (FS2 hold by default) or the
TUNER button on Pedal. It shows a -50..+50 cent scale of 41 bars (2.5 cents each) that
light from centre to the current pitch, where a taller full-colour bar marks it, a
large note letter with octave, the cents, FLAT / SHARP / IN TUNE with which way to
tune, the pedal's signal state (NONE, TUNING, LOCKED) and a TUNER MUTE switch
(parameter 32). Green means within ±3 cents, amber within ±15 and red beyond. The
pitch bar eases toward each reading to hide jitter and snaps when the note changes.
The previous full Phase 1 source is preserved at git tag `openrig-snapshot-pre-poc`.

## Controls

FS1, FS2 and FS1+FS2 (both together) each have a press action and a hold action, set
on the Buttons page and saved in NVS (blob version 2; version 1, without FS1+FS2, is
read and kept). Defaults: FS1 press = previous filled preset, FS2 press = next filled
preset, FS2 hold = tuner, FS1 hold and both FS1+FS2 actions = nothing; hold time 3 s.
The logic is `openrig_buttons_footswitch_poll()`, called every 20 ms by the footswitch
task, and host-tested.

| Case | Behaviour |
|---|---|
| No hold action | The press action runs once the switch has been down ~30 ms (80 ms while an FS1+FS2 action is mapped), or on release if it is let go sooner |
| Release | The switch must stay up 50 ms before its next press counts (contact chatter) |
| With a hold action | The press action runs on release; the hold action runs once at the hold time instead |
| Looper view | FS1 = next loop (1, 2, 3, all), FS2 = stop all, on press; hold actions still run |
| Tuner open | Any footswitch or mapped program change only closes the tuner |
| Both switches together, before the first has run anything | FS1+FS2 press / hold, with the same rules |
| Second switch after the first has run its action | Ignored until both are released |
| Screen change while a switch is held | Doesn't change what that press does |

Program changes 1–16 (0–15 on the wire) from Bluetooth MIDI (for example an M-Vave
Chocolate on Builty's BLE client), TRS MIDI IN or USB MIDI, on Builty's MIDI channel,
run the PC1–PC16 actions. By default each loads the preset with the same number.

Every other channel message on that channel goes to the pedal unchanged as a USB-MIDI
event, for the OpenRig app's MIDI map: control changes, notes, pitch bend, pressure,
program changes 17–128 and program changes mapped to None. The one exception is the
tap tempo CC (value 64 or more), which runs Tap tempo so the BPM is counted. TRS MIDI
IN uses a stream parser (`openrig_midi_parser_*`): running status, realtime bytes
anywhere, and messages split across UART reads. Clock, active sensing, SysEx and
system common messages are dropped. Bluetooth and USB MIDI keep Builty's parser, which
only knows program and control changes. Forwarded messages wait in a 32-entry queue
(`openrig_midi_queue_*`) that the USB task sends in order. When it is full, a control
change, pressure or pitch bend replaces the newest waiting one of its kind, so a fast
sweep ends on its last value, and other messages are dropped. More shows
**MIDI in N** and any dropped count. TRS MIDI needs *Wired Midi* on in Builty's web
config.

Actions: Previous / Next preset (filled slots), Tuner, Bypass (parameter 19, 127 /
64), Tap tempo, Looper tap (record / play / overdub the selected loop), Looper stop
all, Next loop, Knob lock (parameter 44, 64 / 43), Looper screen (opens the Looper
page, or on it returns to the screen it was opened from; nothing is sent and the
Buttons page ignores it), Stage screen (shows Stage and closes the editor or slider;
also ignored on Buttons), *Family* on/off (the first block
of that family in chain order), Preset 1–16, and for program changes the default
"Same preset".

**Tap tempo** has no public SysEx command. It is sent as a USB-MIDI control change
(CC 80 by default, set on More) on channel 1: value 127, then 0. OpenRig acts on a
Note / CC / PC only through the user's MIDI map, so map that CC to Tap Tempo once in
the OpenRig app's MIDI settings (channel 1 or Any); until then the pedal ignores it.
Every tap the pedal takes flashes all its lights for 100 ms (`tempo_tap_now`). A Delay
on Free takes the tapped beat as its Time, and synced Delay / Mod blocks follow their
beat division; the pedal then reports the changed blocks with `BLOCK`, so the new Time
shows in the editor. OpenRig sends its BPM only to the editor (in the private `0x73`
dump; `TEMPO 0x4F` has no read), so Stage shows the BPM counted from this
controller's own taps with the pedal's rule (fw `tempo.h`: last 5 taps, a gap over
2 s starts again, gaps between 150 ms and 2 s count, rounded average, 40–240 BPM).
The line appears after the first tap; its dot blinks on the beat from the last tap.
It counts the tap CC arriving on the MIDI input too, but doesn't see tempo set in the
app or by MIDI gear connected to the pedal itself.

With ToneX Switch on AUTO, the ToneX One's own footswitch is also put in the mode
that goes with the view (OpenRig parameter 26), once per view change and only if it
is in a different mode: Stage = Stomp (45), Presets = A/B (0), Blocks = Pedalboard
(127), Looper = Looper (100). Pedal, More and Buttons leave it unchanged. On Stage a
tap of the ToneX One's switch therefore bypasses, whatever mode was set in the OpenRig
app; set ToneX Switch to MANUAL to keep the app's mode on every screen.

| Touch | Result |
|---|---|
| Tab bar | Switch view; tapping the current tab closes its editor, slider or popup |
| Padlock | Lock or unlock touch (only the padlock responds while locked) |
| Stage | Number: Presets. Tone bar: slider. Swipe: step preset. PEDALS tile: tap toggles, hold edits |
| Presets | Tap a filled slot to load it; hold it to set it as A/B preset A or B |
| Blocks | Tap toggles (Pedalboard mode: first tap moves the focus); hold opens the editor |
| Fill tiles | Drag up or down; the change is relative, so a tap never jumps the value |
| Looper | Tap a card to select; loop button records/plays/mutes; hold CLR to clear |
| Pedal / More | Tap a tile to toggle or cycle it |
| Buttons | Tap a cell to choose its action; tap Hold to cycle 1–3 s; hold Defaults |
| Tuner | Any tap closes it, except TUNER MUTE, which sets Tuner Mute |

## USB traffic

Per the public OpenRig protocol v1, `PRESET`, `PARAMS` and `BLOCKS` are pushed by
the pedal on its own preset changes without any subscription; `SUBSCRIBE` and its
2-second keep-alive only matter for streams such as the tuner. The controller
therefore sends only:

| When | Sent |
|---|---|
| USB connect, until the pedal replies | `HELLO` role 0, streams 0 (retried every 1 s) |
| Once after a compatible `HELLO_REPLY` | `PRESETS_GET` (names and filled slots), then `PARAMS_GET` (switch mode, A/B presets, Pedalboard focus, tone values) |
| Once per connection, if blocks are unknown or Blocks is opened | One `BLOCKS_GET` |
| Once per connection, on first opening Pedal or More | One `PARAMS_GET` |
| Each received `BLOCKS`, if `HELLO_REPLY` features bit 5 (CHAIN) is set | One `CHAIN_GET` (coalesced, at most one per 100 ms) |
| View change, reconnect, or ToneX Switch set to AUTO, if the pedal's switch is in another mode | `SET_PARAM 26` (0 A/B, 45 Stomp, 100 Looper, 127 Pedalboard) |
| Preset actions, Stage swipe, preset list tap | `SELECT_PRESET` |
| Preset hold, then A / B | `SET_PARAM 27` or `SET_PARAM 28` |
| *Family* on/off action, block tile tap, editor ON/OFF | `BLOCK_SET_ENABLE` |
| Blocks tap on an unfocused block in Pedalboard mode | `SET_PARAM 35` |
| Tone bar slider, Pedal fill or tile, Bypass or Knob lock action | `SET_PARAM` |
| Editor fill tile | `BLOCK_SET_PARAM` |
| Tap tempo action | USB-MIDI control change (CC 80 by default, channel 1): 127, then 0 |
| MIDI input on the controller's channel, other than PC 1–16 and the tap CC | The same channel message as a USB-MIDI event |
| Tuner on/off | `SET_PARAM 30` and `SUBSCRIBE` |
| TUNER MUTE in the tuner | `SET_PARAM 32` (0 / 127) |
| Opening Looper, if features bit 0 (LOOPER) is set | `SUBSCRIBE` with the looper stream (bit 2) and `LOOPER` 6 (request state) |
| Leaving Looper | `SUBSCRIBE` without the looper stream |
| Looper buttons, footswitches and looper actions | `LOOPER` 1 (select), 4 (stop all), 9 (record/play/mute) or 10 (clear) |
| Only while the tuner or Looper is open | `SUBSCRIBE` keep-alive every 1.5 s |

No messages are sent while idle, other than the keep-alive while the tuner or the
Looper view is open. While subscribed, the pedal streams `LOOPER_STATE` about five
times a second.
Slider changes are coalesced to their latest value and rate-limited per control;
preset changes cancel unsent edits so they cannot leak into the next preset, except
the pedal-wide parameters 26, 27, 28 and 35, which are always sent.
Pedal reads accept older and newer `PARAMS` snapshots, ignoring parameters added
after the controller's supported range.
Nothing received from the pedal causes a request, except that a tuner turned on or
off on the pedal itself is mirrored with one `SUBSCRIBE`, the first `PARAMS` after
connecting can be followed by one `SET_PARAM 26` (ToneX Switch on AUTO), and a
received `BLOCKS` is followed by one `CHAIN_GET` on firmware that supports it (the
pedal pushes `BLOCKS` after every preset load but never pushes `CHAIN`). A `CHAIN`
reply never causes a send. Until routing for the new preset arrives (at most 500 ms)
Stage and Blocks show "Loading", so the flattened layout doesn't flash; without a
reply they fall back to the `BLOCKS` order. While an OpenRig pedal is connected,
MIDI program changes 1–16 run the Buttons page and other MIDI input goes to the
pedal's MIDI map; requests queued by the Builty control task or Wi-Fi config are
discarded. It never sends `PING`,
editor role 1, or any private command.

## Power warning

**Power the Polar from 9 V only. Do not connect a second USB/VBUS power source.
The Polar USB-C host port supplies VBUS to the ToneX One.**

## Build

ESP-IDF v6.0.2, `sdkconfig.pirate43B`, build directory `C:\t\p43` (a short path
avoids a Windows command-length failure). Host tests:

```text
gcc -std=c11 -Wall -Wextra -Werror -Isource/main -o session_test tests/openrig_session_test.c source/main/openrig_session.c source/main/openrig_protocol.c
gcc -std=c11 -Wall -Wextra -Werror -Isource/main -o protocol_test tests/openrig_protocol_test.c source/main/openrig_protocol.c source/main/openrig_catalog.c
gcc -std=c11 -Wall -Wextra -Werror -Itests/host -Isource/main -o buttons_test tests/openrig_buttons_test.c source/main/openrig_buttons.c source/main/openrig_catalog.c source/main/openrig_protocol.c
```

Each flashed application is archived under
`source/build_pirate43B/openrig-poc-<commit>/` with a `SHA256SUMS.txt`; never
overwrite an archived build.

## Flashing (application only)

The bootloader, partition table, OTA data and skins are unchanged from the
existing Builty `V2.5.0.2_PirateMidi_PolarMax` layout in `FirmwareUploading.md`,
so only the application needs writing:

```text
python -m esptool --chip esp32s3 -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x10000 TonexController.bin
```

## Validation checklist

Board only (no pedal):

1. Stage shows `--` and "Plug in the ToneX One" with the power note, and no tone bars.
   All five tabs switch views
   cleanly with no leftover pixels. The padlock closes and opens, and while locked
   only the padlock responds. The Looper view says "Connect ToneX One to use the
   looper".
2. PEDAL → MORE: cycle the Stage style and ToneX switch setting, change the tap CC,
   reboot, and confirm all three were kept.
3. PEDAL → BUTTONS: map FS1 hold and PC1 to other actions, set Hold 2 s, reboot, and
   confirm they were kept. Press each footswitch and check its cell flashes. Hold
   Defaults and check the defaults come back.

With the ToneX One connected (9 V on the Polar only):

4. Stage shows the preset number ("05"), name, amp model, amp icon and the full-width
   tone bars. Turn the ToneX One's
   Gain, Bass, Mid, Treble and Volume knobs and check the bars follow at once. Tap a
   tone bar, use − / + and drag, and hear the change. Swipe left and right. Bypass
   the pedal: the number turns grey and BYPASSED shows in amber.
5. Check each Stage style: PEDALS tiles toggle on tap and open the editor on hold;
   CHAIN shows a split preset as Path A over Path B (FW 1.3.78+); BIG shows the giant
   number and hides the blocks and amp icon.
6. FS1 / FS2 step presets; hold FS2 for 3 s for the tuner; any switch closes it.
   Check the press is instant when no hold action is mapped, and acts on release when
   one is.
7. Blocks: all 14 blocks fit with no scrolling. Toggle several and hear the change.
   Hold one, drag a fill tile, toggle ON/OFF, and press BACK. Check model names and
   parameter names match the OpenRig app. Hold a Tri-Chorus or Rotary block: three
   tiles fill the width. Hold a 3-Band Parametric or 10-Band Graphic EQ: the editor
   says the bands are set in the app and ON/OFF still works.
8. Pedalboard: on Blocks (ToneX Switch AUTO) the focused block has a white outline.
   Tap another block: the outline moves and the pedal's knobs edit it. Pressing the
   ToneX One's switch moves the outline with it.
9. Presets: tap to load; hold, choose A, then another for B; the chips move, and on
   Presets the ToneX One's switch swaps between them.
10. Pedal: values match the OpenRig app; test each fill and tile, including
    Knob Lock.
11. Map FS1 press to *Delay on/off*: it toggles the first Delay block; on a preset with
    no Delay it does nothing.
12. Tap tempo: map CC 80 to Tap Tempo in the OpenRig app (channel 1 or Any), map a
    footswitch to Tap tempo, and tap it in time. Each tap flashes the pedal's lights;
    Stage shows "● N BPM" with the dot blinking in time; a Delay on Free (or a synced
    one) follows, and its Time changes in the block editor.
13. Chocolate: pair it through Builty's Bluetooth MIDI settings, press each button,
    and check the matching PC cell flashes and its action runs. Map one PC to an
    effect toggle and confirm.
14. TRS MIDI: with *Wired Midi* on, send PC 1–16 (Buttons page actions run), then a
    CC mapped in the OpenRig app (for example CC 1 to a block's bypass): the block
    changes on the pedal and on Stage, and **MIDI in** on More counts up. Send CC 80
    at 127 (tap tempo): Stage shows the BPM. A CC on another channel does nothing.
15. Looper: record, play, mute and restart a loop with the loop button, the ToneX
    One's switch (Looper mode) and FS1 / FS2 (next loop, stop all). Hold CLR, then
    CLEAR ALL. With the tuner open, a footswitch press only closes it.
    Map FS1 hold to *Looper screen*: from Stage, holding FS1 opens Looper (the ToneX
    One's switch goes to Looper mode on AUTO); holding it again returns to Stage.
    Map FS1+FS2 press to *Stage screen*: from Blocks with a block editor open, press
    both switches together; Stage shows and neither switch's own action runs.
    Single FS1 / FS2 presses still work as mapped.
16. MANUAL: set ToneX Switch to MANUAL, change the pedal's switch mode in the OpenRig
    app, then change views: the mode no longer changes. Set AUTO again and the mode
    follows the view.
17. With all views idle, verify no traffic-related LED flicker or preset snapback.

## Rollback to stock Builty

```text
cd Releases\V2.5.0.2\TonexController_V2.5.0.2_PirateMidi_PolarMax
python -m esptool --chip esp32s3 -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 bootloader.bin 0x8000 partition-table.bin 0xd000 ota_data_initial.bin 0x10000 TonexController.bin 0x4f2000 skins.bin
```

Stock application SHA-256:
`9EEDB1E3B15ABA5883E5FC79E945C531588752A926D60C2AA6C9A8F1D36462AC`. Do not select
**Erase** for a normal rollback.

## Attribution

Builty source files retain their Apache-2.0 notices. `openrig_catalog.c` retains
the OpenRig MIT notice for catalog labels generated from the public
`sysex-catalog.json` at OpenRig commit `5c9f202be2b4859dd4cc4b8617d523f7af70cb06`.
The flat layout and Buttons page follow ideas from Evo609's ToneX Stage Controller; no
code or artwork is copied. Montserrat and Orbitron are embedded as bitmaps under the
SIL Open Font License 1.1 (`tools/fonts/Montserrat-OFL.txt`,
`tools/fonts/Orbitron-OFL.txt`).