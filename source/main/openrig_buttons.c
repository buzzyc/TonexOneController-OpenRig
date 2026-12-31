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

#include "openrig_buttons.h"

#include <stdio.h>
#include <string.h>

#include "openrig_catalog.h"
#include "openrig_protocol.h"
#include "openrig_settings.h"
#include "openrig_usb.h"

#define OPENRIG_BUTTONS_KEY             "buttons"
#define OPENRIG_BUTTONS_VERSION         2
// Version 1 had no FS1+FS2 buttons: version, 4 footswitch actions, 16 program actions, hold
// time, tap CC.
#define OPENRIG_BUTTONS_V1_FOOTSWITCHES 4
#define OPENRIG_BUTTONS_V1_SIZE         (1 + OPENRIG_BUTTONS_V1_FOOTSWITCHES + OPENRIG_BUTTON_PROGRAM_COUNT + 2)
#define OPENRIG_PARAM_BYPASS            19
#define OPENRIG_PARAM_KNOB_LOCK         44
#define OPENRIG_PRESS_MIN_MS            30
#define OPENRIG_BOTH_WINDOW_MS          80
// A switch must be up this long before a new press of it counts, so contact chatter after a
// release isn't taken as another press.
#define OPENRIG_REARM_MS                50

enum OpenRigFootswitchState
{
    OPENRIG_FOOTSWITCH_IDLE,
    OPENRIG_FOOTSWITCH_HELD,
    OPENRIG_FOOTSWITCH_BOTH,
    OPENRIG_FOOTSWITCH_WAIT_RELEASE
};

// Saved as one blob: version, one action per button, hold time, tap tempo CC.
typedef struct
{
    uint8_t version;
    uint8_t action[OPENRIG_BUTTON_COUNT];
    uint8_t hold_seconds;
    uint8_t tap_cc;
} OpenRigButtonSettings;

typedef struct
{
    uint8_t state;
    uint8_t right;
    uint8_t started;
    uint8_t press_done;
    uint8_t hold_done;
    uint8_t hold_action;
    uint8_t released_mask;          // bit 0 FS1, bit 1 FS2: released at release_ms
    uint32_t press_ms;
    uint32_t release_ms;
} OpenRigFootswitches;

static OpenRigButtonSettings settings;
static OpenRigFootswitches footswitch;
// TRS MIDI input: keeps running status and a message split across reads.
static OpenRigMidiParser midi_parser;
static volatile uint8_t last_button = OPENRIG_BUTTON_NONE;
static volatile uint32_t last_count;
static volatile uint32_t looper_screen_requests;
static volatile uint32_t stage_screen_requests;

static const char* const command_name[OPENRIG_ACTION_COMMAND_COUNT] =
{
    "None", "Previous preset", "Next preset", "Tuner", "Bypass", "Tap tempo", "Looper tap",
    "Looper stop all", "Next loop", "Knob lock", "Looper screen", "Stage screen"
};

static uint8_t openrig_buttons_valid_category(uint8_t category)
{
    return ((category >= 1) && (category <= 15)) || (category == 32) || (category == 33);
}

static void openrig_buttons_defaults(OpenRigButtonSettings* defaults)
{
    memset(defaults, 0, sizeof(*defaults));
    defaults->version = OPENRIG_BUTTONS_VERSION;
    defaults->action[OPENRIG_BUTTON_FS1_PRESS] = OPENRIG_ACTION_PREVIOUS;
    defaults->action[OPENRIG_BUTTON_FS1_HOLD] = OPENRIG_ACTION_NONE;
    defaults->action[OPENRIG_BUTTON_FS2_PRESS] = OPENRIG_ACTION_NEXT;
    defaults->action[OPENRIG_BUTTON_FS2_HOLD] = OPENRIG_ACTION_TUNER;
    for (uint8_t program = 0; program < OPENRIG_BUTTON_PROGRAM_COUNT; program++)
        defaults->action[OPENRIG_BUTTON_PROGRAM + program] = OPENRIG_ACTION_DEFAULT;
    defaults->hold_seconds = OPENRIG_BUTTONS_HOLD_MAX_S;
    defaults->tap_cc = OPENRIG_BUTTONS_DEFAULT_TAP_CC;
}

static void openrig_buttons_save(void)
{
    openrig_settings_save_blob(OPENRIG_BUTTONS_KEY, &settings, sizeof(settings));
}

void openrig_buttons_init(void)
{
    OpenRigButtonSettings stored;
    uint8_t raw[sizeof(OpenRigButtonSettings)];
    size_t length;

    openrig_buttons_defaults(&settings);
    memcpy(&stored, &settings, sizeof(stored));
    length = openrig_settings_load_blob(OPENRIG_BUTTONS_KEY, raw, sizeof(raw));
    if ((length == sizeof(stored)) && (raw[0] == OPENRIG_BUTTONS_VERSION))
        memcpy(&stored, raw, sizeof(stored));
    else if ((length == OPENRIG_BUTTONS_V1_SIZE) && (raw[0] == 1))
    {
        // The FS1+FS2 buttons came in before the programs; they keep their defaults.
        memcpy(stored.action, &raw[1], OPENRIG_BUTTONS_V1_FOOTSWITCHES);
        memcpy(&stored.action[OPENRIG_BUTTON_PROGRAM], &raw[1 + OPENRIG_BUTTONS_V1_FOOTSWITCHES],
               OPENRIG_BUTTON_PROGRAM_COUNT);
        stored.hold_seconds = raw[OPENRIG_BUTTONS_V1_SIZE - 2];
        stored.tap_cc = raw[OPENRIG_BUTTONS_V1_SIZE - 1];
    }
    else
        return;

    for (uint8_t button = 0; button < OPENRIG_BUTTON_COUNT; button++)
    {
        if (openrig_action_valid(button, stored.action[button]))
            settings.action[button] = stored.action[button];
    }
    if ((stored.hold_seconds >= OPENRIG_BUTTONS_HOLD_MIN_S) && (stored.hold_seconds <= OPENRIG_BUTTONS_HOLD_MAX_S))
        settings.hold_seconds = stored.hold_seconds;
    if (stored.tap_cc <= 127)
        settings.tap_cc = stored.tap_cc;
}

void openrig_buttons_reset(void)
{
    openrig_buttons_defaults(&settings);
    openrig_buttons_save();
}

uint8_t openrig_action_valid(uint8_t button, uint8_t action)
{
    if (button >= OPENRIG_BUTTON_COUNT)
        return 0;
    if (action < OPENRIG_ACTION_COMMAND_COUNT)
        return 1;
    if ((action >= OPENRIG_ACTION_PRESET) && (action < (OPENRIG_ACTION_PRESET + OPENRIG_PRESET_COUNT)))
        return 1;
    if ((action >= OPENRIG_ACTION_EFFECT) && (action <= 0x7F))
        return openrig_buttons_valid_category((uint8_t)(action - OPENRIG_ACTION_EFFECT));
    return (action == OPENRIG_ACTION_DEFAULT) && (button >= OPENRIG_BUTTON_PROGRAM);
}

uint8_t openrig_button_action(uint8_t button)
{
    return (button < OPENRIG_BUTTON_COUNT) ? settings.action[button] : OPENRIG_ACTION_NONE;
}

uint8_t openrig_button_effective_action(uint8_t button)
{
    uint8_t action = openrig_button_action(button);
    uint8_t program;

    if (action != OPENRIG_ACTION_DEFAULT)
        return action;
    program = (uint8_t)(button - OPENRIG_BUTTON_PROGRAM);
    return (program < OPENRIG_PRESET_COUNT) ? (uint8_t)(OPENRIG_ACTION_PRESET + program) : OPENRIG_ACTION_NONE;
}

void openrig_button_set_action(uint8_t button, uint8_t action)
{
    if (!openrig_action_valid(button, action) || (settings.action[button] == action))
        return;
    settings.action[button] = action;
    openrig_buttons_save();
}

uint8_t openrig_buttons_hold_seconds(void)
{
    return settings.hold_seconds;
}

void openrig_buttons_set_hold_seconds(uint8_t seconds)
{
    if ((seconds < OPENRIG_BUTTONS_HOLD_MIN_S) || (seconds > OPENRIG_BUTTONS_HOLD_MAX_S) ||
        (settings.hold_seconds == seconds))
        return;
    settings.hold_seconds = seconds;
    openrig_buttons_save();
}

uint8_t openrig_buttons_tap_cc(void)
{
    return settings.tap_cc;
}

void openrig_buttons_set_tap_cc(uint8_t controller)
{
    if ((controller > 127) || (settings.tap_cc == controller))
        return;
    settings.tap_cc = controller;
    openrig_buttons_save();
}

void openrig_action_name(uint8_t action, char* text, size_t size)
{
    if (action < OPENRIG_ACTION_COMMAND_COUNT)
        snprintf(text, size, "%s", command_name[action]);
    else if ((action >= OPENRIG_ACTION_PRESET) && (action < (OPENRIG_ACTION_PRESET + OPENRIG_PRESET_COUNT)))
        snprintf(text, size, "Preset %u", (unsigned)(action - OPENRIG_ACTION_PRESET + 1));
    else if ((action >= OPENRIG_ACTION_EFFECT) && (action <= 0x7F))
        snprintf(text, size, "%s on/off", openrig_catalog_category_name((uint8_t)(action - OPENRIG_ACTION_EFFECT)));
    else if (action == OPENRIG_ACTION_DEFAULT)
        snprintf(text, size, "Default");
    else
        snprintf(text, size, "?");
}

void openrig_action_run(uint8_t action)
{
    switch (action)
    {
        case OPENRIG_ACTION_PREVIOUS:
            openrig_usb_step_preset(-1);
            break;
        case OPENRIG_ACTION_NEXT:
            openrig_usb_step_preset(1);
            break;
        case OPENRIG_ACTION_TUNER:
            openrig_usb_toggle_tuner();
            break;
        case OPENRIG_ACTION_BYPASS:
            openrig_usb_toggle_parameter(OPENRIG_PARAM_BYPASS, 127, 64);
            break;
        case OPENRIG_ACTION_TAP_TEMPO:
            openrig_usb_tap_tempo(settings.tap_cc);
            break;
        case OPENRIG_ACTION_LOOPER_TAP:
            openrig_usb_looper(OPENRIG_LOOPER_TAP_SELECTED, 0, 0);
            break;
        case OPENRIG_ACTION_LOOPER_STOP_ALL:
            openrig_usb_looper(OPENRIG_LOOPER_STOP_ALL, 0, 0);
            break;
        case OPENRIG_ACTION_LOOPER_NEXT:
            openrig_usb_looper_select_next();
            break;
        case OPENRIG_ACTION_KNOB_LOCK:
            // FW 1.3.74+ reports 0 or 64; see the Knob Lock tile in openrig_ui.c.
            openrig_usb_toggle_parameter(OPENRIG_PARAM_KNOB_LOCK, 64, 43);
            break;
        case OPENRIG_ACTION_LOOPER_SCREEN:
            // Runs on the footswitch or MIDI task; the screen is changed by the UI task.
            looper_screen_requests++;
            break;
        case OPENRIG_ACTION_STAGE_SCREEN:
            stage_screen_requests++;
            break;
        default:
            if ((action >= OPENRIG_ACTION_PRESET) && (action < (OPENRIG_ACTION_PRESET + OPENRIG_PRESET_COUNT)))
                openrig_usb_select_preset((uint8_t)(action - OPENRIG_ACTION_PRESET));
            else if ((action >= OPENRIG_ACTION_EFFECT) && (action <= 0x7F))
                openrig_usb_toggle_category((uint8_t)(action - OPENRIG_ACTION_EFFECT));
            break;
    }
}

void openrig_button_mark(uint8_t button)
{
    if (button >= OPENRIG_BUTTON_COUNT)
        return;
    last_button = button;
    last_count++;
}

void openrig_button_run(uint8_t button)
{
    if (button >= OPENRIG_BUTTON_COUNT)
        return;
    openrig_button_mark(button);
    openrig_action_run(openrig_button_effective_action(button));
}

uint8_t openrig_buttons_program(uint8_t program)
{
    uint8_t button;

    if (program >= OPENRIG_BUTTON_PROGRAM_COUNT)
        return 0;
    button = (uint8_t)(OPENRIG_BUTTON_PROGRAM + program);
    if (openrig_button_effective_action(button) == OPENRIG_ACTION_NONE)
    {
        openrig_button_mark(button);
        return 0;
    }

    // As with the footswitches, a button pressed while the tuner is open only closes it.
    if (openrig_usb_tuner_on())
    {
        openrig_button_mark(button);
        openrig_usb_set_tuner(0);
        return 1;
    }
    openrig_button_run(button);
    return 1;
}

void openrig_buttons_midi_message(uint8_t status, uint8_t data1, uint8_t data2)
{
    uint8_t kind = status & 0xF0;

    if ((kind == 0xC0) && openrig_buttons_program(data1))
        return;
    if ((kind == 0xB0) && (data1 == settings.tap_cc))
    {
        // Counted here so the tempo shows on screen; the release is not needed, the tap sends
        // its own.
        if (data2 >= 64)
            openrig_usb_tap_tempo(settings.tap_cc);
        return;
    }
    (void)openrig_usb_forward_midi(status, data1, data2);
}

static void openrig_buttons_midi_stream_message(uint8_t status, uint8_t data1, uint8_t data2, void* context)
{
    if ((status & 0x0F) == *(const uint8_t*)context)
        openrig_buttons_midi_message(status, data1, data2);
}

void openrig_buttons_midi_stream(const uint8_t* data, size_t length, uint8_t channel)
{
    openrig_midi_parser_feed(&midi_parser, data, length, openrig_buttons_midi_stream_message, &channel);
}

uint8_t openrig_button_last(uint32_t* count)
{
    if (count != NULL)
        *count = last_count;
    return last_button;
}

uint32_t openrig_buttons_looper_screen_requests(void)
{
    return looper_screen_requests;
}

uint32_t openrig_buttons_stage_screen_requests(void)
{
    return stage_screen_requests;
}

static void openrig_footswitch_begin(void)
{
    uint8_t press_button = footswitch.right ? OPENRIG_BUTTON_FS2_PRESS : OPENRIG_BUTTON_FS1_PRESS;
    uint8_t hold_button = footswitch.right ? OPENRIG_BUTTON_FS2_HOLD : OPENRIG_BUTTON_FS1_HOLD;

    footswitch.started = 1;
    footswitch.hold_action = openrig_button_effective_action(hold_button);

    if (openrig_usb_tuner_on())
    {
        openrig_button_mark(press_button);
        openrig_usb_set_tuner(0);
        footswitch.press_done = 1;
        footswitch.hold_done = 1;
        return;
    }

    if (openrig_settings_footswitch_layout() == OPENRIG_FOOTSWITCH_LOOPER)
    {
        openrig_button_mark(press_button);
        openrig_action_run(footswitch.right ? OPENRIG_ACTION_LOOPER_STOP_ALL : OPENRIG_ACTION_LOOPER_NEXT);
        footswitch.press_done = 1;
        return;
    }

    if (footswitch.hold_action == OPENRIG_ACTION_NONE)
    {
        footswitch.press_done = 1;
        openrig_button_run(press_button);
    }
}

static void openrig_footswitch_begin_both(uint32_t now_ms)
{
    footswitch.state = OPENRIG_FOOTSWITCH_BOTH;
    footswitch.press_ms = now_ms;
    footswitch.hold_action = openrig_button_effective_action(OPENRIG_BUTTON_BOTH_HOLD);

    if (openrig_usb_tuner_on())
    {
        openrig_button_mark(OPENRIG_BUTTON_BOTH_PRESS);
        openrig_usb_set_tuner(0);
        footswitch.state = OPENRIG_FOOTSWITCH_WAIT_RELEASE;
    }
    else if (footswitch.hold_action == OPENRIG_ACTION_NONE)
    {
        openrig_button_run(OPENRIG_BUTTON_BOTH_PRESS);
        footswitch.state = OPENRIG_FOOTSWITCH_WAIT_RELEASE;
    }
}

static void openrig_footswitch_released(uint8_t mask, uint32_t now_ms)
{
    footswitch.state = OPENRIG_FOOTSWITCH_IDLE;
    footswitch.released_mask = mask;
    footswitch.release_ms = now_ms;
}

void openrig_buttons_footswitch_poll(uint8_t fs1_down, uint8_t fs2_down, uint32_t now_ms)
{
    uint32_t held = now_ms - footswitch.press_ms;
    uint32_t hold_ms = (uint32_t)settings.hold_seconds * 1000U;

    switch (footswitch.state)
    {
        case OPENRIG_FOOTSWITCH_IDLE:
            if ((fs1_down || fs2_down) &&
                ((((fs1_down ? 1U : 0U) | (fs2_down ? 2U : 0U)) & footswitch.released_mask) != 0) &&
                ((now_ms - footswitch.release_ms) < OPENRIG_REARM_MS))
            {
                // Chatter of a switch just released: wait until it is really up.
                footswitch.state = OPENRIG_FOOTSWITCH_WAIT_RELEASE;
            }
            else if (fs1_down && fs2_down)
                openrig_footswitch_begin_both(now_ms);
            else if (fs1_down || fs2_down)
            {
                footswitch.state = OPENRIG_FOOTSWITCH_HELD;
                footswitch.right = fs2_down;
                footswitch.press_ms = now_ms;
                footswitch.started = 0;
                footswitch.press_done = 0;
                footswitch.hold_done = 0;
            }
            break;

        case OPENRIG_FOOTSWITCH_HELD:
        {
            uint8_t down = footswitch.right ? fs2_down : fs1_down;
            uint8_t other = footswitch.right ? fs1_down : fs2_down;

            if (other)
            {
                if (!footswitch.press_done && !footswitch.hold_done)
                    openrig_footswitch_begin_both(now_ms);
                else
                    footswitch.state = OPENRIG_FOOTSWITCH_WAIT_RELEASE;
            }
            else if (down)
            {
                uint8_t both_mapped = (settings.action[OPENRIG_BUTTON_BOTH_PRESS] != OPENRIG_ACTION_NONE) ||
                                      (settings.action[OPENRIG_BUTTON_BOTH_HOLD] != OPENRIG_ACTION_NONE);

                if (!footswitch.started && (held >= (both_mapped ? OPENRIG_BOTH_WINDOW_MS : OPENRIG_PRESS_MIN_MS)))
                    openrig_footswitch_begin();

                if (footswitch.started && !footswitch.hold_done &&
                    (footswitch.hold_action != OPENRIG_ACTION_NONE) && (held >= hold_ms))
                {
                    footswitch.hold_done = 1;
                    footswitch.press_done = 1;
                    openrig_button_run(footswitch.right ? OPENRIG_BUTTON_FS2_HOLD : OPENRIG_BUTTON_FS1_HOLD);
                }
            }
            else
            {
                // Released: a tap shorter than the press window is still a press, as the other
                // switch didn't join it.
                if (!footswitch.started)
                    openrig_footswitch_begin();
                if (!footswitch.press_done)
                    openrig_button_run(footswitch.right ? OPENRIG_BUTTON_FS2_PRESS : OPENRIG_BUTTON_FS1_PRESS);
                openrig_footswitch_released(footswitch.right ? 2U : 1U, now_ms);
            }
        } break;

        case OPENRIG_FOOTSWITCH_BOTH:
            if (!fs1_down || !fs2_down)
            {
                openrig_button_run(OPENRIG_BUTTON_BOTH_PRESS);
                if (!fs1_down && !fs2_down)
                    openrig_footswitch_released(3U, now_ms);
                else
                    footswitch.state = OPENRIG_FOOTSWITCH_WAIT_RELEASE;
            }
            else if (held >= hold_ms)
            {
                openrig_button_run(OPENRIG_BUTTON_BOTH_HOLD);
                footswitch.state = OPENRIG_FOOTSWITCH_WAIT_RELEASE;
            }
            break;

        case OPENRIG_FOOTSWITCH_WAIT_RELEASE:
        default:
            if (!fs1_down && !fs2_down)
                openrig_footswitch_released(3U, now_ms);
            break;
    }
}
