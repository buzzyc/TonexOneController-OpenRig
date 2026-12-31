/*
 Copyright (C) 2026  buzzyc (fork of TonexOneController by Greg Smith)

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
*/

// What the Polar footswitches and the program changes of a MIDI controller (an M-Vave
// Chocolate, for example) do. The idea of a Buttons page follows Evo609's ToneX Stage
// Controller (https://github.com/Evo609/ToneX-Stage-Controller); this is a separate
// implementation that sends only public OpenRig controller commands.

#ifndef _OPENRIG_BUTTONS_H
#define _OPENRIG_BUTTONS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OPENRIG_BUTTON_PROGRAM_COUNT    16
#define OPENRIG_BUTTON_NONE             0xFF
#define OPENRIG_BUTTONS_HOLD_MIN_S      1
#define OPENRIG_BUTTONS_HOLD_MAX_S      3
#define OPENRIG_BUTTONS_DEFAULT_TAP_CC  80

// Program numbers are 0..15 on the wire, shown as 1..16.
enum OpenRigButton
{
    OPENRIG_BUTTON_FS1_PRESS,
    OPENRIG_BUTTON_FS1_HOLD,
    OPENRIG_BUTTON_FS2_PRESS,
    OPENRIG_BUTTON_FS2_HOLD,
    OPENRIG_BUTTON_BOTH_PRESS,      // FS1 and FS2 pressed together
    OPENRIG_BUTTON_BOTH_HOLD,
    OPENRIG_BUTTON_PROGRAM,
    OPENRIG_BUTTON_COUNT = OPENRIG_BUTTON_PROGRAM + OPENRIG_BUTTON_PROGRAM_COUNT
};

// Saved in flash: only append.
enum OpenRigAction
{
    OPENRIG_ACTION_NONE = 0,
    OPENRIG_ACTION_PREVIOUS,
    OPENRIG_ACTION_NEXT,
    OPENRIG_ACTION_TUNER,
    OPENRIG_ACTION_BYPASS,
    OPENRIG_ACTION_TAP_TEMPO,       // CC tap_cc 127 then 0, for the pedal's MIDI map
    OPENRIG_ACTION_LOOPER_TAP,      // record / play / overdub the selected loop
    OPENRIG_ACTION_LOOPER_STOP_ALL,
    OPENRIG_ACTION_LOOPER_NEXT,     // loop 1 -> 2 -> 3 -> all
    OPENRIG_ACTION_KNOB_LOCK,
    OPENRIG_ACTION_LOOPER_SCREEN,   // opens the Looper page; on it, back to the screen before
    OPENRIG_ACTION_STAGE_SCREEN,    // shows Stage, closing what is open over it
    OPENRIG_ACTION_COMMAND_COUNT,
    OPENRIG_ACTION_PRESET = 0x20,   // + slot
    OPENRIG_ACTION_EFFECT = 0x40,   // + block category: first block of it on / off
    OPENRIG_ACTION_DEFAULT = 0xFF   // program numbers only: the preset of the same number
};

// Loads the saved actions (or the defaults); call after openrig_settings_init().
void openrig_buttons_init(void);
void openrig_buttons_reset(void);

uint8_t openrig_action_valid(uint8_t button, uint8_t action);
// The action as saved; programs may return OPENRIG_ACTION_DEFAULT.
uint8_t openrig_button_action(uint8_t button);
// What the button does now: DEFAULT resolved to its preset.
uint8_t openrig_button_effective_action(uint8_t button);
void openrig_button_set_action(uint8_t button, uint8_t action);

// 1..3 s.
uint8_t openrig_buttons_hold_seconds(void);
void openrig_buttons_set_hold_seconds(uint8_t seconds);
uint8_t openrig_buttons_tap_cc(void);
void openrig_buttons_set_tap_cc(uint8_t controller);

// "Bypass", "Preset 5", "Delay on/off"...
void openrig_action_name(uint8_t action, char* text, size_t size);

void openrig_action_run(uint8_t action);
// Runs the button's action and remembers it as the last one used.
void openrig_button_run(uint8_t button);
// Remembers the button as used without running its action (the Looper page's own layout).
void openrig_button_mark(uint8_t button);
// A program change from a MIDI controller. Returns 0 when nothing is mapped for it.
uint8_t openrig_buttons_program(uint8_t program);
// A channel message from MIDI input on the controller's MIDI channel. Program changes 1..16
// run the Buttons page; the tap tempo CC (value 64 or more) works like the Tap tempo action;
// everything else, including program changes mapped to None, goes to the pedal unchanged for
// its own MIDI map.
void openrig_buttons_midi_message(uint8_t status, uint8_t data1, uint8_t data2);
// Raw bytes from the TRS MIDI input; messages on other channels (0-based) are ignored.
void openrig_buttons_midi_stream(const uint8_t* data, size_t length, uint8_t channel);

// The button used last, or OPENRIG_BUTTON_NONE; "count" changes with every use.
uint8_t openrig_button_last(uint32_t* count);

// Change each time the Looper screen or Stage screen action runs; the UI switches screens
// when they change.
uint32_t openrig_buttons_looper_screen_requests(void);
uint32_t openrig_buttons_stage_screen_requests(void);

// Called every poll with the state of FS1 and FS2 (1 = down). Runs the Buttons page actions:
// - With no hold action, the press action runs as soon as the switch is down.
// - With a hold action, the press action runs on release before the hold time, and the hold
//   action once the switch has been held for it (1 to 3 s).
// - FS1 and FS2 down together run the FS1+FS2 actions in the same way, if the first switch
//   has not run anything yet. While an FS1+FS2 action is mapped a single press waits 80 ms
//   for the other switch, instead of 30 ms; a tap released sooner still runs, on release.
// - A switch must be up for 50 ms before its next press counts (contact chatter).
// On the Looper page the presses select the next loop (FS1) and stop all loops (FS2) at once,
// for timing; holds stay as mapped. While the tuner is open a press only closes it.
void openrig_buttons_footswitch_poll(uint8_t fs1_down, uint8_t fs2_down, uint32_t now_ms);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
