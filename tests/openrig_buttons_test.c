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

// Host test for openrig_buttons.c, with the USB and NVS calls stubbed. From the repository root:
//   cc -std=c11 -Wall -Wextra -Werror -Itests/host -Isource/main tests/openrig_buttons_test.c
//      source/main/openrig_buttons.c source/main/openrig_catalog.c

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "openrig_buttons.h"
#include "openrig_settings.h"
#include "openrig_usb.h"

static char calls[512];
static uint8_t tuner_on;
static uint8_t footswitch_layout;
static uint32_t clock_ms;
static uint8_t blob[64];
static size_t blob_length;
static int blob_saves;

static void record(const char* format, unsigned a, unsigned b, unsigned c)
{
    char text[48];
    snprintf(text, sizeof(text), format, a, b, c);
    strncat(calls, text, sizeof(calls) - strlen(calls) - 1);
}

void openrig_usb_step_preset(int delta) { record("step%d;", (unsigned)delta, 0, 0); }
void openrig_usb_select_preset(uint8_t slot) { record("select%u;", slot, 0, 0); }
void openrig_usb_toggle_tuner(void) { record("tuner;", 0, 0, 0); }
void openrig_usb_set_tuner(uint8_t enabled) { record("set_tuner%u;", enabled, 0, 0); tuner_on = enabled; }
uint8_t openrig_usb_tuner_on(void) { return tuner_on; }
void openrig_usb_toggle_parameter(uint8_t parameter, uint8_t on_value, uint8_t on_threshold)
{
    record("toggle%u/%u/%u;", parameter, on_value, on_threshold);
}
void openrig_usb_tap_tempo(uint8_t controller) { record("tap%u;", controller, 0, 0); }
void openrig_usb_toggle_category(uint8_t category) { record("category%u;", category, 0, 0); }
void openrig_usb_looper(uint8_t op, uint8_t loop, uint8_t value) { record("looper%u/%u/%u;", op, loop, value); }
void openrig_usb_looper_select_next(void) { record("next_loop;", 0, 0, 0); }
uint8_t openrig_usb_forward_midi(uint8_t status, uint8_t data1, uint8_t data2)
{
    record("fwd%02X/%u/%u;", status, data1, data2);
    return 1;
}
uint8_t openrig_settings_footswitch_layout(void) { return footswitch_layout; }

size_t openrig_settings_load_blob(const char* key, void* data, size_t length)
{
    (void)key;
    if (blob_length > length)
        return 0;
    memcpy(data, blob, blob_length);
    return blob_length;
}

void openrig_settings_save_blob(const char* key, const void* data, size_t length)
{
    (void)key;
    assert(length <= sizeof(blob));
    memcpy(blob, data, length);
    blob_length = length;
    blob_saves++;
}

static void reset_calls(void)
{
    calls[0] = 0;
}

static void test_defaults(void)
{
    blob_length = 0;
    openrig_buttons_init();
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_PRESS) == OPENRIG_ACTION_PREVIOUS);
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_HOLD) == OPENRIG_ACTION_NONE);
    assert(openrig_button_action(OPENRIG_BUTTON_FS2_PRESS) == OPENRIG_ACTION_NEXT);
    assert(openrig_button_action(OPENRIG_BUTTON_FS2_HOLD) == OPENRIG_ACTION_TUNER);
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM + 4) == OPENRIG_ACTION_DEFAULT);
    assert(openrig_button_effective_action(OPENRIG_BUTTON_PROGRAM + 4) == OPENRIG_ACTION_PRESET + 4);
    assert(openrig_buttons_hold_seconds() == 3);
    assert(openrig_buttons_tap_cc() == 80);
    assert(blob_saves == 0);
}

static void test_validity(void)
{
    assert(openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_KNOB_LOCK));
    assert(!openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_COMMAND_COUNT));
    assert(openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_PRESET + 15));
    assert(!openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_PRESET + 16));
    assert(openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_EFFECT + 9));
    assert(openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_EFFECT + 33));
    assert(!openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_EFFECT + 0));
    assert(!openrig_action_valid(OPENRIG_BUTTON_FS1_PRESS, OPENRIG_ACTION_EFFECT + 16));
    // "Default" (the preset of the same number) exists for program numbers only.
    assert(!openrig_action_valid(OPENRIG_BUTTON_FS2_HOLD, OPENRIG_ACTION_DEFAULT));
    assert(!openrig_action_valid(OPENRIG_BUTTON_BOTH_HOLD, OPENRIG_ACTION_DEFAULT));
    assert(openrig_action_valid(OPENRIG_BUTTON_PROGRAM, OPENRIG_ACTION_DEFAULT));
    assert(!openrig_action_valid(OPENRIG_BUTTON_COUNT, OPENRIG_ACTION_NONE));
}

static void test_actions_and_names(void)
{
    char name[32];

    reset_calls();
    openrig_action_run(OPENRIG_ACTION_TAP_TEMPO);
    openrig_action_run(OPENRIG_ACTION_BYPASS);
    openrig_action_run(OPENRIG_ACTION_KNOB_LOCK);
    openrig_action_run(OPENRIG_ACTION_LOOPER_TAP);
    openrig_action_run(OPENRIG_ACTION_EFFECT + 9);
    openrig_action_run(OPENRIG_ACTION_PRESET + 2);
    assert(strcmp(calls, "tap80;toggle19/127/64;toggle44/64/43;looper2/0/0;category9;select2;") == 0);

    openrig_action_name(OPENRIG_ACTION_EFFECT + 9, name, sizeof(name));
    assert(strcmp(name, "Delay on/off") == 0);
    openrig_action_name(OPENRIG_ACTION_PRESET + 4, name, sizeof(name));
    assert(strcmp(name, "Preset 5") == 0);
    openrig_action_name(OPENRIG_ACTION_TAP_TEMPO, name, sizeof(name));
    assert(strcmp(name, "Tap tempo") == 0);

    // Looper screen and Stage screen only ask the UI to change screens; nothing goes to the pedal.
    uint32_t requests = openrig_buttons_looper_screen_requests();
    uint32_t stage_requests = openrig_buttons_stage_screen_requests();
    assert(openrig_action_valid(OPENRIG_BUTTON_FS1_HOLD, OPENRIG_ACTION_LOOPER_SCREEN));
    assert(openrig_action_valid(OPENRIG_BUTTON_BOTH_PRESS, OPENRIG_ACTION_STAGE_SCREEN));
    reset_calls();
    openrig_action_run(OPENRIG_ACTION_LOOPER_SCREEN);
    openrig_action_run(OPENRIG_ACTION_STAGE_SCREEN);
    assert(calls[0] == 0);
    assert(openrig_buttons_looper_screen_requests() == requests + 1);
    assert(openrig_buttons_stage_screen_requests() == stage_requests + 1);
    openrig_action_name(OPENRIG_ACTION_LOOPER_SCREEN, name, sizeof(name));
    assert(strcmp(name, "Looper screen") == 0);
    openrig_action_name(OPENRIG_ACTION_STAGE_SCREEN, name, sizeof(name));
    assert(strcmp(name, "Stage screen") == 0);
}

static void test_programs(void)
{
    uint32_t count;
    uint32_t before;

    (void)openrig_button_last(&before);
    reset_calls();
    assert(openrig_buttons_program(0));
    assert(openrig_button_last(&count) == OPENRIG_BUTTON_PROGRAM);
    assert(count == before + 1);

    openrig_button_set_action(OPENRIG_BUTTON_PROGRAM, OPENRIG_ACTION_EFFECT + 9);
    assert(openrig_buttons_program(0));
    openrig_button_set_action(OPENRIG_BUTTON_PROGRAM + 1, OPENRIG_ACTION_NONE);
    assert(!openrig_buttons_program(1));
    assert(!openrig_buttons_program(16));
    assert(strcmp(calls, "select0;category9;") == 0);

    // A press while the tuner is open only closes it.
    tuner_on = 1;
    reset_calls();
    assert(openrig_buttons_program(0));
    assert(strcmp(calls, "set_tuner0;") == 0);
}

static void test_saved_settings(void)
{
    openrig_button_set_action(OPENRIG_BUTTON_FS1_HOLD, OPENRIG_ACTION_TAP_TEMPO);
    openrig_buttons_set_hold_seconds(1);
    openrig_buttons_set_hold_seconds(4);
    openrig_buttons_set_tap_cc(85);
    openrig_buttons_init();
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_HOLD) == OPENRIG_ACTION_TAP_TEMPO);
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM) == OPENRIG_ACTION_EFFECT + 9);
    assert(openrig_buttons_hold_seconds() == 1);
    assert(openrig_buttons_tap_cc() == 85);

    // An invalid saved action falls back to its default; a blob of another size is ignored.
    blob[1 + OPENRIG_BUTTON_FS2_PRESS] = 0x7E;
    openrig_buttons_init();
    assert(openrig_button_action(OPENRIG_BUTTON_FS2_PRESS) == OPENRIG_ACTION_NEXT);
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_HOLD) == OPENRIG_ACTION_TAP_TEMPO);
    blob_length--;
    openrig_buttons_init();
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_HOLD) == OPENRIG_ACTION_NONE);

    openrig_buttons_reset();
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM) == OPENRIG_ACTION_DEFAULT);
    assert(openrig_buttons_hold_seconds() == 3);
}

// Settings saved by v0.4.1 and earlier, before the FS1+FS2 buttons, keep every mapping.
static void test_version1_settings(void)
{
    uint8_t old[23] = { 1, OPENRIG_ACTION_NEXT, OPENRIG_ACTION_LOOPER_SCREEN, OPENRIG_ACTION_PREVIOUS,
                        OPENRIG_ACTION_TUNER };

    for (uint8_t program = 0; program < 16; program++)
        old[5 + program] = OPENRIG_ACTION_DEFAULT;
    old[5] = OPENRIG_ACTION_EFFECT + 9;
    old[5 + 15] = OPENRIG_ACTION_PRESET + 2;
    old[21] = 2;
    old[22] = 85;
    memcpy(blob, old, sizeof(old));
    blob_length = sizeof(old);
    openrig_buttons_init();
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_PRESS) == OPENRIG_ACTION_NEXT);
    assert(openrig_button_action(OPENRIG_BUTTON_FS1_HOLD) == OPENRIG_ACTION_LOOPER_SCREEN);
    assert(openrig_button_action(OPENRIG_BUTTON_FS2_PRESS) == OPENRIG_ACTION_PREVIOUS);
    assert(openrig_button_action(OPENRIG_BUTTON_FS2_HOLD) == OPENRIG_ACTION_TUNER);
    assert(openrig_button_action(OPENRIG_BUTTON_BOTH_PRESS) == OPENRIG_ACTION_NONE);
    assert(openrig_button_action(OPENRIG_BUTTON_BOTH_HOLD) == OPENRIG_ACTION_NONE);
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM) == OPENRIG_ACTION_EFFECT + 9);
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM + 1) == OPENRIG_ACTION_DEFAULT);
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM + 15) == OPENRIG_ACTION_PRESET + 2);
    assert(openrig_buttons_hold_seconds() == 2);
    assert(openrig_buttons_tap_cc() == 85);

    // Saved again in the new layout, which loads back the same.
    openrig_button_set_action(OPENRIG_BUTTON_BOTH_PRESS, OPENRIG_ACTION_STAGE_SCREEN);
    assert(blob_length == 1 + OPENRIG_BUTTON_COUNT + 2);
    openrig_buttons_init();
    assert(openrig_button_action(OPENRIG_BUTTON_BOTH_PRESS) == OPENRIG_ACTION_STAGE_SCREEN);
    assert(openrig_button_action(OPENRIG_BUTTON_PROGRAM + 15) == OPENRIG_ACTION_PRESET + 2);
    assert(openrig_buttons_hold_seconds() == 2);
    openrig_buttons_reset();
}

// The switches stay in one state for "ms", polled every 20 ms as on the device.
static void footswitches(uint8_t fs1, uint8_t fs2, uint32_t ms)
{
    for (uint32_t end = clock_ms + ms; clock_ms < end; clock_ms += 20)
        openrig_buttons_footswitch_poll(fs1, fs2, clock_ms);
}

static void test_footswitches(void)
{
    uint32_t stage;
    uint32_t looper;

    openrig_buttons_reset();
    tuner_on = 0;
    footswitch_layout = OPENRIG_FOOTSWITCH_MAPPED;
    clock_ms = 1000;

    // Defaults: FS1 press at once; FS2 press on release, tuner after 3 s; both do nothing.
    reset_calls();
    footswitches(1, 0, 60);
    assert(strcmp(calls, "step-1;") == 0);
    footswitches(0, 0, 60);
    footswitches(0, 1, 200);
    footswitches(0, 0, 60);
    footswitches(0, 1, 3100);
    footswitches(0, 0, 60);
    footswitches(1, 1, 500);
    footswitches(0, 0, 60);
    assert(strcmp(calls, "step-1;step1;tuner;") == 0);

    // FS1+FS2 press mapped: switches landing 40 ms apart are a combination.
    openrig_button_set_action(OPENRIG_BUTTON_BOTH_PRESS, OPENRIG_ACTION_STAGE_SCREEN);
    stage = openrig_buttons_stage_screen_requests();
    reset_calls();
    footswitches(1, 0, 40);
    footswitches(1, 1, 100);
    footswitches(0, 0, 60);
    assert(calls[0] == 0);
    assert(openrig_buttons_stage_screen_requests() == stage + 1);

    // A single press now waits 80 ms for the other switch; once it has run, no combination.
    footswitches(1, 0, 60);
    assert(calls[0] == 0);
    footswitches(1, 0, 40);
    assert(strcmp(calls, "step-1;") == 0);
    footswitches(1, 1, 200);
    footswitches(0, 0, 60);
    assert(strcmp(calls, "step-1;") == 0);
    assert(openrig_buttons_stage_screen_requests() == stage + 1);

    // A tap shorter than the window still runs, on release; chatter just after it is ignored.
    reset_calls();
    footswitches(1, 0, 40);
    assert(calls[0] == 0);
    footswitches(0, 0, 20);
    assert(strcmp(calls, "step-1;") == 0);
    footswitches(1, 0, 20);
    footswitches(0, 0, 60);
    assert(strcmp(calls, "step-1;") == 0);

    // With FS1+FS2 hold mapped, the press runs on release and the hold after the hold time.
    openrig_button_set_action(OPENRIG_BUTTON_BOTH_HOLD, OPENRIG_ACTION_LOOPER_SCREEN);
    looper = openrig_buttons_looper_screen_requests();
    footswitches(1, 1, 500);
    footswitches(0, 0, 60);
    assert(openrig_buttons_stage_screen_requests() == stage + 2);
    assert(openrig_buttons_looper_screen_requests() == looper);
    footswitches(1, 1, 3100);
    footswitches(0, 0, 60);
    assert(openrig_buttons_stage_screen_requests() == stage + 2);
    assert(openrig_buttons_looper_screen_requests() == looper + 1);

    // FS2 waits for release (it has a hold), so FS1 can still join it a second later.
    footswitches(0, 1, 1000);
    footswitches(1, 1, 200);
    footswitches(0, 0, 60);
    assert(openrig_buttons_stage_screen_requests() == stage + 3);
    assert(strcmp(calls, "step-1;") == 0);

    // With the tuner open both switches only close it.
    tuner_on = 1;
    reset_calls();
    footswitches(1, 1, 100);
    footswitches(0, 0, 60);
    assert(strcmp(calls, "set_tuner0;") == 0);
    assert(openrig_button_last(NULL) == OPENRIG_BUTTON_BOTH_PRESS);

    // Looper page: FS1 selects the next loop once the combination window has passed.
    footswitch_layout = OPENRIG_FOOTSWITCH_LOOPER;
    reset_calls();
    footswitches(1, 0, 100);
    footswitches(0, 0, 60);
    assert(strcmp(calls, "next_loop;") == 0);
    footswitch_layout = OPENRIG_FOOTSWITCH_MAPPED;
    openrig_buttons_reset();
}

static void test_midi_input(void)
{
    // Channel 1: a program change, a control change split across reads with a clock byte inside
    // it, running status, a note, a message on channel 2, the tap tempo CC press and release,
    // program 17, a program mapped to None, and a SysEx message followed by stray data bytes.
    static const uint8_t first[] = { 0xC0, 0x01, 0xB0, 0x07 };
    static const uint8_t second[] = { 0xF8, 0x64, 0x0B, 0x20, 0x90, 0x3C, 0x7F, 0xB1, 0x07, 0x10,
                                      0xB0, 0x50, 0x7F, 0x50, 0x00, 0xC0, 0x10, 0xC0, 0x03,
                                      0xF0, 0x7D, 0x01, 0xF7, 0x05, 0x06 };
    static const uint8_t channel2[] = { 0xB1, 0x07, 0x10, 0xB0, 0x07, 0x10 };

    openrig_buttons_reset();
    tuner_on = 0;
    openrig_button_set_action(OPENRIG_BUTTON_PROGRAM + 3, OPENRIG_ACTION_NONE);
    reset_calls();
    openrig_buttons_midi_stream(first, sizeof(first), 0);
    openrig_buttons_midi_stream(second, sizeof(second), 0);
    assert(strcmp(calls, "select1;fwdB0/7/100;fwdB0/11/32;fwd90/60/127;tap80;fwdC0/16/0;fwdC0/3/0;") == 0);

    reset_calls();
    openrig_buttons_midi_stream(channel2, sizeof(channel2), 1);
    assert(strcmp(calls, "fwdB1/7/16;") == 0);
}

int main(void)
{
    test_defaults();
    test_validity();
    test_actions_and_names();
    test_programs();
    test_saved_settings();
    test_version1_settings();
    test_footswitches();
    test_midi_input();
    printf("openrig_buttons_test: ok\n");
    return 0;
}
