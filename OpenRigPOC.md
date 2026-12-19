# OpenRig proof of concept: Pirate43B / Polar Max V1

OpenRig ToneX One **controller-role** firmware for the Waveshare ESP32-S3 4.3B
board in the DIY Pirate/Polar Max V1 enclosure, based on Builty commit `0a9a0fe`
(V2.5.0.2). Stage remains the default screen and the existing tuner and footswitch
behavior remain unchanged. The screen has four touch-selectable views:

1. **Stage:** current preset number and name (wraps to two lines, then ellipsis),
   plus a read-only strip of the **enabled** blocks in processing order with category
   icons and colours (bypassed blocks are hidden; "All blocks bypassed" if none are on).
   Chips are centred and sized per column count, widening up to the full chip size so
   labels fit. On OpenRig FW 1.3.78+ (v1.5.20), parallel presets are drawn as PRE
   blocks, then Path A above Path B between split and merge nodes, then POST blocks,
   with the split type (Y-split or crossover frequency, and B phase inversion) in the
   caption. Older firmware has no `CHAIN_GET`, so the strip is shown flattened in
   chain order.
2. **Presets:** a 4×4 grid of named slots; tap a filled slot to load it.
3. **Blocks:** the 14 blocks in processing order with category icons and colours;
   tap a block to toggle it, long-press for its four catalog-labelled parameter knobs.
   On parallel presets each card is tagged PRE, A, B or POST and the split type is
   shown above the navigation bar.
4. **Global:** pedal-wide settings: Volume, Input Trim (dB), Phones Boost and Output
   Limiter ceiling (dBFS) knobs; Bypass, Volume Source, Trails, Tuner Mute, Delay Kill
   Dry, Limiter and Knob Lock toggles. Limiter controls show N/A on OpenRig older than
   v1.3.60 and Knob Lock (parameter 44) N/A before v1.3.70. Knob Lock sends 64 / 0: on
   FW 1.3.74+ it locks only the four pedal knobs, while 1.3.70–1.3.73 also locked ALT
   and the footswitch at values above 85.
   Volume is only global when Volume Source is KNOB (OpenRig parameter 23, "Volume
   follows the knob"); on PRESET, OpenRig saves Volume per preset, so the Volume knob
   changes the current preset only. The legacy
   Gain/Bass/Mid/Treble parameters are omitted: OpenRig writes them into the Amp 1 and
   EQ block slots, so they are not global and can target the wrong block on split presets.

Block and percentage values match the OpenRig app (raw 0-127 shown as 0-100%).

The tuner is full screen and is opened by holding FS2 for 3 seconds. It shows a
-50..+50 cent arc whose ticks light from centre to the current pitch, a needle, a large
note letter with octave, and arrows pointing the way to tune. Green means within ±3
cents, amber within ±15 and red beyond. The needle eases toward each reading to hide
jitter and snaps when the note changes. Colours follow the OpenRig app theme. The
previous full Phase 1 source is preserved at git tag `openrig-snapshot-pre-poc`.

## Controls

| Action | Result |
|---|---|
| FS1 short press | Previous filled preset (fires after ~30 ms, no release needed) |
| FS2 short press | Next filled preset (fires on release) |
| FS2 held 3 s | Toggle tuner |
| Either FS, or tap screen, while tuner is open | Close tuner (no preset change) |
| Both switches together | Ignored |
| Touch Stage / Presets / Blocks / Global | Switch UI view |
| Presets view | Tap a filled preset to load it |
| Blocks view | Tap a block to toggle it; long-press to edit its parameters |
| Global view | Turn a knob (drag around its ring) or tap a toggle |

## USB traffic

Per the public OpenRig protocol v1, `PRESET`, `PARAMS` and `BLOCKS` are pushed by
the pedal on its own preset changes without any subscription; `SUBSCRIBE` and its
2-second keep-alive only matter for streams such as the tuner. The controller
therefore sends only:

| When | Sent |
|---|---|
| USB connect, until the pedal replies | `HELLO` role 0, streams 0 (retried every 1 s) |
| Once after a compatible `HELLO_REPLY` | `PRESETS_GET` (names and filled slots) |
| On opening Blocks | One `BLOCKS_GET` |
| On Stage, once per connection if blocks are unknown | One `BLOCKS_GET` (chain strip) |
| On opening Global | One `PARAMS_GET` |
| Each received `BLOCKS`, if `HELLO_REPLY` features bit 5 (CHAIN) is set | One `CHAIN_GET` (coalesced, at most one per 100 ms) |
| Each footswitch preset step | `SELECT_PRESET` |
| Preset grid tap | `SELECT_PRESET` |
| Block or Global control change | `BLOCK_SET_ENABLE`, `BLOCK_SET_PARAM`, or `SET_PARAM` |
| Tuner on/off | `SET_PARAM 30` and `SUBSCRIBE` |
| Only while the tuner is open | `SUBSCRIBE` keep-alive every 1.5 s |

No messages are sent while idle, other than the tuner keep-alive while tuning.
Knob changes are coalesced to their latest value and rate-limited per control;
preset changes cancel unsent edits so they cannot leak into the next preset.
Global reads accept older and newer `PARAMS` snapshots, ignoring parameters added
after the controller's supported range.
Nothing received from the pedal causes a request, except that a tuner turned on or
off on the pedal itself is mirrored with one `SUBSCRIBE`, and a received `BLOCKS`
is followed by one `CHAIN_GET` on firmware that supports it (the pedal pushes
`BLOCKS` after every preset load but never pushes `CHAIN`). A `CHAIN` reply never
causes a send. Until routing for the new preset arrives (at most 500 ms) Stage and
Blocks show "Loading", so the flattened layout doesn't flash; without a reply they
fall back to the `BLOCKS` order. Requests queued by the
Builty control task, Wi-Fi config, or the TRS MIDI input are discarded while an
OpenRig pedal is connected. It never sends `PING`, editor role 1, or any private
command. Tap tempo is not included: the public protocol does not document a tap
command or the delay-time-to-milliseconds mapping.

The previous build re-requested `PRESETS`, `BLOCKS` and `PARAMS` after **every**
received message while the tuner stream was always subscribed, producing a
continuous request/reply storm. TRS MIDI Program Change input was also forwarded
as `SELECT_PRESET`. Both paths are removed here.

## Power warning

**Power the Polar from 9 V only. Do not connect a second USB/VBUS power source.
The Polar USB-C host port supplies VBUS to the ToneX One.**

## Build

ESP-IDF v6.0.2, `sdkconfig.pirate43B`, build directory `C:\t\p43` (a short path
avoids a Windows command-length failure). Host tests:

```text
gcc -std=c11 -Wall -Wextra -o session_test tests/openrig_session_test.c source/main/openrig_session.c source/main/openrig_protocol.c
gcc -std=c11 -Wall -Wextra -o protocol_test tests/openrig_protocol_test.c source/main/openrig_protocol.c source/main/openrig_catalog.c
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

1. Power from 9 V only, ToneX One connected. Stage displays the current number and
   name; the tuner still opens on a 3-second FS2 hold.
2. Check FS1 / FS2 previous / next and the ToneX One's own preset switch from
   Stage, Presets, Blocks, and Global views.
3. Open Presets: verify the current slot highlight, empty slots, and touch-select
   behavior.
4. Open Blocks: verify block names and intuitive on/off contrast; toggle several
   blocks and confirm sound changes. Long-press a block, turn one knob, and
   confirm the effect changes.
5. Open Global: values match the OpenRig app; test each knob and toggle.
6. With all views idle, verify no traffic-related pedal LED flicker or preset
   snapback. Recheck tuner entry, tuning display, and exit.
7. On OpenRig FW 1.3.78+ (v1.5.20+), load a preset with Split A/B enabled in the
   OpenRig app. Stage shows PRE, then A over B, then POST, matching the app; Blocks
   tags each card. Step between split and serial presets with FS1 / FS2 and check
   the layout follows without flashing the flattened view. On older firmware the
   strip stays flattened.
8. Toggle Knob Lock on Global, confirm the pedal knobs no longer change sound while
   the footswitch still works, then turn it off.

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
the OpenRig MIT notice for catalog labels taken from the public
`sysex-catalog.json` (OpenRig commit `969ccf5459e603108dfb79a1f564633ab5819fe7`,
v1.5.15, unchanged in v1.5.20-rc.1).
