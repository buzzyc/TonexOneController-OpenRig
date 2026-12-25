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

#ifndef _OPENRIG_SESSION_H
#define _OPENRIG_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "openrig_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OPENRIG_SESSION_HELLO_TIMEOUT_MS     500
#define OPENRIG_SESSION_HELLO_RETRY_MS       1000
#define OPENRIG_SESSION_KEEPALIVE_MS         1500
#define OPENRIG_SESSION_EDIT_INTERVAL_MS     10
#define OPENRIG_SESSION_CHAIN_INTERVAL_MS    100
#define OPENRIG_SESSION_CHAIN_TIMEOUT_MS     500
#define OPENRIG_SESSION_LOOPER_QUEUE_LENGTH  8
#define OPENRIG_TUNER_PARAMETER_ID           30
// Pedal-wide footswitch setup (sysex-protocol.md 4.3).
#define OPENRIG_FOOTSWITCH_MODE_PARAMETER_ID 26
#define OPENRIG_AB_PRESET_A_PARAMETER_ID     27
#define OPENRIG_AB_PRESET_B_PARAMETER_ID     28
#define OPENRIG_PEDALBOARD_FOCUS_PARAMETER_ID 35
#define OPENRIG_SESSION_EDIT_PARAMETER_COUNT (OPENRIG_LAST_PARAMETER_ID - OPENRIG_FIRST_PARAMETER_ID + 1)
#define OPENRIG_SESSION_EDIT_COUNT           (OPENRIG_SESSION_EDIT_PARAMETER_COUNT + OPENRIG_BLOCK_COUNT + \
                                               (OPENRIG_BLOCK_COUNT * OPENRIG_BLOCK_PARAMETER_COUNT))

enum OpenRigHelloStatus
{
    OPENRIG_HELLO_NOT_STARTED,
    OPENRIG_HELLO_WAITING,
    OPENRIG_HELLO_OK,
    OPENRIG_HELLO_TIMEOUT,
    OPENRIG_HELLO_INCOMPATIBLE
};

// Returns 0 on success. Called for every command the session decides to send.
typedef int (*OpenRigSendFn)(uint8_t command, const uint8_t* payload, size_t length, void* context);

/*
 Minimal controller-role session. The only traffic it generates is:
   - HELLO (streams 0) until HELLO_REPLY arrives
   - one PRESETS_GET and one PARAMS_GET after a compatible HELLO_REPLY (preset
     names; footswitch mode, A/B presets and Pedalboard focus)
   - BLOCKS_GET / PARAMS_GET when the corresponding UI view is opened
   - SELECT_PRESET when a preset change is requested
   - controller edits, coalesced and rate-limited per value
   - SET_PARAM 30 + SUBSCRIBE when the tuner is toggled
   - SUBSCRIBE when the Looper view opens or closes, and LOOPER commands
   - SUBSCRIBE keep-alive, only while the tuner or looper stream is subscribed
   - one CHAIN_GET after each received BLOCKS, when the pedal advertises the
     CHAIN feature (BLOCKS follows every preset load, CHAIN does not)
 The only received messages that cause a send are pedal-side tuner on/off
 changes, which are followed by one SUBSCRIBE so the tuner stream matches,
 and BLOCKS as above. CHAIN and LOOPER_STATE replies never cause a send.
*/
typedef struct
{
    OpenRigProtocolState protocol;
    uint8_t hello_status;
    uint32_t hello_sent_ms;
    uint8_t hello_sent;
    uint8_t presets_requested;
    uint8_t blocks_get_pending;
    uint8_t params_get_pending;
    uint8_t chain_get_pending;
    uint8_t chain_waiting;
    uint8_t chain_tx_valid;
    uint32_t chain_last_tx_ms;

    uint8_t select_pending;
    uint8_t select_slot;

    uint8_t tuner_on;
    uint8_t tuner_change_pending;
    uint8_t looper_subscribed;
    uint8_t subscribe_pending;
    uint32_t last_tx_ms;

    // LOOPER commands in order: <op> <loop> <value>.
    uint8_t looper_queue[OPENRIG_SESSION_LOOPER_QUEUE_LENGTH][3];
    uint8_t looper_queue_head;
    uint8_t looper_queue_count;

    uint8_t parameter_pending[OPENRIG_PARAMETER_COUNT];
    uint8_t parameter_value[OPENRIG_PARAMETER_COUNT];
    uint32_t parameter_last_tx_ms[OPENRIG_PARAMETER_COUNT];
    uint8_t parameter_last_tx_valid[OPENRIG_PARAMETER_COUNT];
    uint8_t block_enable_pending[OPENRIG_BLOCK_COUNT];
    uint8_t block_enable_value[OPENRIG_BLOCK_COUNT];
    uint32_t block_enable_last_tx_ms[OPENRIG_BLOCK_COUNT];
    uint8_t block_enable_last_tx_valid[OPENRIG_BLOCK_COUNT];
    uint8_t block_parameter_pending[OPENRIG_BLOCK_COUNT][OPENRIG_BLOCK_PARAMETER_COUNT];
    uint8_t block_parameter_value[OPENRIG_BLOCK_COUNT][OPENRIG_BLOCK_PARAMETER_COUNT];
    uint32_t block_parameter_last_tx_ms[OPENRIG_BLOCK_COUNT][OPENRIG_BLOCK_PARAMETER_COUNT];
    uint8_t block_parameter_last_tx_valid[OPENRIG_BLOCK_COUNT][OPENRIG_BLOCK_PARAMETER_COUNT];
    uint8_t edit_cursor;

    uint32_t sent_count;
    uint32_t received_count;
} OpenRigSession;

void openrig_session_init(OpenRigSession* session);
void openrig_session_on_message(OpenRigSession* session, const uint8_t* message, size_t length);
void openrig_session_tick(OpenRigSession* session, uint32_t now_ms, OpenRigSendFn send, void* context);

uint8_t openrig_session_ready(const OpenRigSession* session);
// True while routing for the active preset has been requested but not received yet.
uint8_t openrig_session_chain_loading(const OpenRigSession* session);
void openrig_session_step_preset(OpenRigSession* session, int delta);
void openrig_session_select_preset(OpenRigSession* session, uint8_t slot);
void openrig_session_request_blocks(OpenRigSession* session);
void openrig_session_request_parameters(OpenRigSession* session);
void openrig_session_set_parameter(OpenRigSession* session, uint8_t parameter, uint8_t value);
void openrig_session_set_block_enabled(OpenRigSession* session, uint8_t block, uint8_t enabled);
void openrig_session_toggle_block_enabled(OpenRigSession* session, uint8_t block);
void openrig_session_set_block_parameter(OpenRigSession* session, uint8_t block, uint8_t index,
                                          uint8_t value);
void openrig_session_set_tuner(OpenRigSession* session, uint8_t enabled);
// Toggles the first block of the category in chain order. Returns its id, or
// OPENRIG_BLOCK_COUNT when the current preset has no such block.
uint8_t openrig_session_toggle_category(OpenRigSession* session, uint8_t category);
// Subscribes to LOOPER_STATE (and asks for it once) while the Looper view is open.
void openrig_session_set_looper_stream(OpenRigSession* session, uint8_t enabled);
void openrig_session_looper(OpenRigSession* session, uint8_t op, uint8_t loop, uint8_t value);
// Selects loop 1 -> 2 -> 3 -> all -> 1, like ALT in the pedal's Looper mode.
void openrig_session_looper_select_next(OpenRigSession* session);

// Tap tempo has no public read-back, so the controller counts its own taps with the rule the
// pedal documents for its tap counter (OpenRig fw/tempo.h): the last five taps, a gap over 2 s
// starts again, gaps between 0.15 and 2 s count, and their average gives a whole BPM, 40-240.
#define OPENRIG_TAP_COUNT       5
#define OPENRIG_TAP_RESET_MS    2000
#define OPENRIG_TAP_MIN_GAP_MS  150
#define OPENRIG_TAP_MIN_BPM     40
#define OPENRIG_TAP_MAX_BPM     240

typedef struct
{
    uint32_t time_ms[OPENRIG_TAP_COUNT];
    uint8_t count;
    // 0 until two taps give a tempo; a single tap keeps the last one.
    uint8_t bpm;
} OpenRigTapTempo;

// Counts a tap and returns the tempo after it (0 while there is none yet).
uint8_t openrig_tap_tempo(OpenRigTapTempo* tap, uint32_t now_ms);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
