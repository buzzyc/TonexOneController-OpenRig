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

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../source/main/openrig_session.h"

typedef struct
{
    uint8_t command;
    uint8_t payload[32];
    size_t length;
} SentFrame;

static SentFrame sent[64];
static size_t sent_count;
static int fail_sends;

static int capture_send(uint8_t command, const uint8_t* payload, size_t length, void* context)
{
    (void)context;
    if (fail_sends)
        return -1;
    assert(sent_count < (sizeof(sent) / sizeof(sent[0])));
    sent[sent_count].command = command;
    sent[sent_count].length = length;
    if (length > 0)
        memcpy(sent[sent_count].payload, payload, length);
    sent_count++;
    return 0;
}

static void feed(OpenRigSession* session, uint8_t command, const uint8_t* payload, size_t length)
{
    uint8_t frame[400];
    size_t frame_length = openrig_protocol_build_sysex(frame, sizeof(frame), command, payload, length);
    assert(frame_length > 0);
    openrig_session_on_message(session, frame, frame_length);
}

static void tick_range(OpenRigSession* session, uint32_t start_ms, uint32_t end_ms, uint32_t step_ms)
{
    for (uint32_t now = start_ms; now < end_ms; now += step_ms)
        openrig_session_tick(session, now, capture_send, NULL);
}

static void connect_with_features(OpenRigSession* session, uint8_t features)
{
    uint8_t hello_reply[] = { 1, 0, 0, 1, 3, 51, 16, 3, 14, 0x1F, 0, 1 };
    uint8_t presets[2 + 16 * 2 + 8];
    size_t offset = 0;

    hello_reply[9] = features;
    openrig_session_init(session);
    sent_count = 0;
    openrig_session_tick(session, 0, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_HELLO);
    assert(sent[0].payload[2] == OPENRIG_CONTROLLER_ROLE);
    assert(sent[0].payload[3] == 0);

    feed(session, OPENRIG_CMD_HELLO_REPLY, hello_reply, sizeof(hello_reply));
    assert(session->hello_status == OPENRIG_HELLO_OK);
    assert(session->protocol.active_slot == 3);

    sent_count = 0;
    openrig_session_tick(session, 100, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_PRESETS_GET);

    // Slots 0, 1 and 3 hold captures; slot 3 is named "Lead".
    presets[offset++] = 3;
    presets[offset++] = 16;
    for (uint8_t slot = 0; slot < 16; slot++)
    {
        uint8_t filled = (slot == 0) || (slot == 1) || (slot == 3);
        presets[offset++] = filled ? 1 : 0;
        if (slot == 3)
        {
            presets[offset++] = 4;
            memcpy(&presets[offset], "Lead", 4);
            offset += 4;
        }
        else
        {
            presets[offset++] = 0;
        }
    }
    feed(session, OPENRIG_CMD_PRESETS, presets, offset);
    assert(strcmp(session->protocol.preset[3].name, "Lead") == 0);
    sent_count = 0;
}

static void connect(OpenRigSession* session)
{
    connect_with_features(session, 0x1F);
}

static void feed_chain(OpenRigSession* session, uint8_t slot)
{
    uint8_t chain[2 + (2 * OPENRIG_BLOCK_COUNT) + 9] = { slot, OPENRIG_BLOCK_COUNT };

    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        chain[2 + index] = index;
        chain[2 + OPENRIG_BLOCK_COUNT + index] = (uint8_t)(index % OPENRIG_LANE_COUNT);
    }
    chain[2 + (2 * OPENRIG_BLOCK_COUNT)] = 1;
    feed(session, OPENRIG_CMD_CHAIN, chain, sizeof(chain));
    assert(session->protocol.chain_known && session->protocol.chain.slot == slot);
}

static void feed_blocks(OpenRigSession* session)
{
    uint8_t blocks[2 + (OPENRIG_BLOCK_COUNT * 8)] = { 3, OPENRIG_BLOCK_COUNT };
    size_t offset = 2;

    for (uint8_t block = 0; block < OPENRIG_BLOCK_COUNT; block++)
    {
        blocks[offset++] = block;
        blocks[offset++] = 1;
        blocks[offset++] = 9;
        blocks[offset++] = 0;
        blocks[offset++] = 10;
        blocks[offset++] = 20;
        blocks[offset++] = 30;
        blocks[offset++] = 40;
    }
    feed(session, OPENRIG_CMD_BLOCKS, blocks, sizeof(blocks));
    assert(session->protocol.blocks_known);
}

static void test_wire_is_quiet_when_idle(void)
{
    OpenRigSession session;
    uint8_t params[2 + 28] = { 14, 28 };
    uint8_t blocks[2 + 14 * 8] = { 3, 14 };
    uint8_t tuner[4] = { 1, 69, 64, 1 };
    uint8_t preset = 1;

    connect(&session);

    // Pedal-originated traffic must never trigger requests from the controller.
    for (int repeat = 0; repeat < 200; repeat++)
    {
        feed(&session, OPENRIG_CMD_PARAMS, params, sizeof(params));
        feed(&session, OPENRIG_CMD_BLOCKS, blocks, sizeof(blocks));
        feed(&session, OPENRIG_CMD_TUNER, tuner, sizeof(tuner));
        feed(&session, OPENRIG_CMD_PRESET, &preset, 1);
        openrig_session_tick(&session, 200 + (uint32_t)repeat * 10, capture_send, NULL);
    }
    tick_range(&session, 2200, 62200, 10);
    assert(sent_count == 0);
    assert(session.protocol.active_slot == 1);
}

static void test_hello_retries_only_until_reply(void)
{
    OpenRigSession session;

    openrig_session_init(&session);
    sent_count = 0;
    tick_range(&session, 0, 3000, 10);
    assert(sent_count == 3);
    assert(session.hello_status == OPENRIG_HELLO_TIMEOUT);
}

static void test_footswitch_steps_skip_empty_slots(void)
{
    OpenRigSession session;

    connect(&session);

    openrig_session_step_preset(&session, 1);
    assert(session.protocol.active_slot == 0);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_SELECT_PRESET);
    assert(sent[0].payload[0] == 0);

    // Two quick presses before the USB task runs still advance twice.
    sent_count = 0;
    openrig_session_step_preset(&session, 1);
    openrig_session_step_preset(&session, 1);
    openrig_session_tick(&session, 1010, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].payload[0] == 3);

    sent_count = 0;
    openrig_session_step_preset(&session, -1);
    openrig_session_tick(&session, 1020, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].payload[0] == 1);

    sent_count = 0;
    tick_range(&session, 1030, 30000, 10);
    assert(sent_count == 0);
}

static void test_pedal_preset_change_cancels_pending_select(void)
{
    OpenRigSession session;
    uint8_t pedal_slot = 1;

    connect(&session);
    openrig_session_step_preset(&session, 1);
    feed(&session, OPENRIG_CMD_PRESET, &pedal_slot, 1);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 0);
    assert(session.protocol.active_slot == 1);
}

static void test_failed_send_is_retried(void)
{
    OpenRigSession session;

    connect(&session);
    openrig_session_step_preset(&session, 1);
    fail_sends = 1;
    openrig_session_tick(&session, 1000, capture_send, NULL);
    fail_sends = 0;
    openrig_session_tick(&session, 1010, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_SELECT_PRESET);
}

static void test_tuner_keepalive_only_while_open(void)
{
    OpenRigSession session;

    connect(&session);
    openrig_session_set_tuner(&session, 1);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 2);
    assert(sent[0].command == OPENRIG_CMD_SET_PARAM);
    assert(sent[0].payload[0] == 30 && sent[0].payload[1] == 127);
    assert(sent[1].command == OPENRIG_CMD_SUBSCRIBE);
    assert(sent[1].payload[0] == OPENRIG_STREAM_TUNER);

    // Keep-alive at least every 2 s while open.
    sent_count = 0;
    tick_range(&session, 1010, 7000, 10);
    assert(sent_count >= 3);
    for (size_t index = 0; index < sent_count; index++)
        assert(sent[index].command == OPENRIG_CMD_SUBSCRIBE);

    sent_count = 0;
    openrig_session_set_tuner(&session, 0);
    openrig_session_tick(&session, 7000, capture_send, NULL);
    assert(sent_count == 2);
    assert(sent[0].command == OPENRIG_CMD_SET_PARAM);
    assert(sent[0].payload[1] == 0);
    assert(sent[1].command == OPENRIG_CMD_SUBSCRIBE);
    assert(sent[1].payload[0] == 0);

    sent_count = 0;
    tick_range(&session, 7010, 60000, 10);
    assert(sent_count == 0);
}

static void test_pedal_side_tuner_is_followed(void)
{
    OpenRigSession session;
    uint8_t tuner_on[2] = { 30, 127 };
    uint8_t tuner_stream_off[4] = { 0, 0, 64, 0 };

    connect(&session);
    feed(&session, OPENRIG_CMD_PARAM, tuner_on, sizeof(tuner_on));
    assert(session.tuner_on);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_SUBSCRIBE);
    assert(sent[0].payload[0] == OPENRIG_STREAM_TUNER);

    sent_count = 0;
    feed(&session, OPENRIG_CMD_TUNER, tuner_stream_off, sizeof(tuner_stream_off));
    assert(!session.tuner_on);
    openrig_session_tick(&session, 1010, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].payload[0] == 0);
}

static void test_view_requests_are_on_demand(void)
{
    OpenRigSession session;

    connect(&session);
    openrig_session_request_blocks(&session);
    openrig_session_request_parameters(&session);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 2);
    assert(sent[0].command == OPENRIG_CMD_BLOCKS_GET);
    assert(sent[1].command == OPENRIG_CMD_PARAMS_GET);

    sent_count = 0;
    tick_range(&session, 1010, 60000, 10);
    assert(sent_count == 0);
}

static void test_parameter_edits_coalesce_and_rate_limit(void)
{
    OpenRigSession session;

    connect(&session);
    openrig_session_set_parameter(&session, 14, 20);
    openrig_session_set_parameter(&session, 14, 30);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_SET_PARAM);
    assert(sent[0].payload[0] == 14 && sent[0].payload[1] == 30);

    sent_count = 0;
    openrig_session_set_parameter(&session, 14, 50);
    openrig_session_tick(&session, 1005, capture_send, NULL);
    assert(sent_count == 0);
    openrig_session_tick(&session, 1010, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].payload[1] == 50);
}

static void test_block_edits_use_current_state_and_final_value(void)
{
    OpenRigSession session;

    connect(&session);
    feed_blocks(&session);
    openrig_session_toggle_block_enabled(&session, 0);
    openrig_session_toggle_block_enabled(&session, 0);
    openrig_session_set_block_parameter(&session, 0, 1, 25);
    openrig_session_set_block_parameter(&session, 0, 1, 55);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_BLOCK_SET_ENABLE);
    assert(sent[0].payload[0] == 0 && sent[0].payload[1] == 1);
    assert((session.protocol.block[0].flags & 1U) != 0);

    openrig_session_tick(&session, 1010, capture_send, NULL);
    assert(sent_count == 2);
    assert(sent[1].command == OPENRIG_CMD_BLOCK_SET_PARAM);
    assert(sent[1].payload[0] == 0 && sent[1].payload[1] == 1 &&
           sent[1].payload[2] == 55);
}

static void test_preset_switch_cancels_pending_edits(void)
{
    OpenRigSession session;

    connect(&session);
    openrig_session_set_parameter(&session, 14, 95);
    openrig_session_select_preset(&session, 1);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_SELECT_PRESET);
    assert(sent[0].payload[0] == 1);
    assert(!session.parameter_pending[14]);
}

static void test_chain_requested_once_per_blocks(void)
{
    OpenRigSession session;

    connect_with_features(&session, 0x3F);
    assert(!openrig_session_chain_loading(&session));

    // BLOCKS follows every preset load; the routing is fetched once for it.
    feed_blocks(&session);
    assert(openrig_session_chain_loading(&session));
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_CHAIN_GET && sent[0].length == 0);

    // The reply itself never causes traffic.
    feed_chain(&session, 3);
    assert(!openrig_session_chain_loading(&session));
    sent_count = 0;
    tick_range(&session, 1010, 61010, 10);
    assert(sent_count == 0);

    // Back-to-back BLOCKS coalesce into one request, spaced at least 100 ms apart.
    feed_blocks(&session);
    feed_blocks(&session);
    openrig_session_tick(&session, 70000, capture_send, NULL);
    assert(sent_count == 1);
    feed_blocks(&session);
    openrig_session_tick(&session, 70010, capture_send, NULL);
    openrig_session_tick(&session, 70099, capture_send, NULL);
    assert(sent_count == 1);
    openrig_session_tick(&session, 70100, capture_send, NULL);
    assert(sent_count == 2);
    assert(sent[1].command == OPENRIG_CMD_CHAIN_GET);

    // A routing reply for the current slot is kept while a new one is fetched.
    assert(!openrig_session_chain_loading(&session));

    // A burst of pushed BLOCKS stays bounded by the request spacing.
    sent_count = 0;
    for (uint32_t now = 80000; now < 82000; now += 10)
    {
        feed_blocks(&session);
        openrig_session_tick(&session, now, capture_send, NULL);
    }
    assert(sent_count <= 21);
    for (size_t index = 0; index < sent_count; index++)
        assert(sent[index].command == OPENRIG_CMD_CHAIN_GET);
}

static void test_chain_waits_for_active_slot_then_times_out(void)
{
    OpenRigSession session;

    connect_with_features(&session, 0x3F);
    feed_blocks(&session);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);

    // A reply for a slot the pedal has since left does not end the wait.
    feed_chain(&session, 7);
    assert(openrig_session_chain_loading(&session));
    tick_range(&session, 1010, 1500, 10);
    assert(openrig_session_chain_loading(&session));

    // Without a usable reply the UI falls back to the BLOCKS order; nothing is re-sent.
    openrig_session_tick(&session, 1500, capture_send, NULL);
    assert(!openrig_session_chain_loading(&session));
    tick_range(&session, 1510, 30000, 10);
    assert(sent_count == 1);
}

static void test_knob_lock_is_settable(void)
{
    OpenRigSession session;

    connect(&session);
    openrig_session_set_parameter(&session, 44, 64);
    openrig_session_tick(&session, 1000, capture_send, NULL);
    assert(sent_count == 1);
    assert(sent[0].command == OPENRIG_CMD_SET_PARAM);
    assert(sent[0].payload[0] == 44 && sent[0].payload[1] == 64);

    // Ids beyond the public table are never sent.
    sent_count = 0;
    openrig_session_set_parameter(&session, 45, 64);
    tick_range(&session, 1010, 2000, 10);
    assert(sent_count == 0);
}

int main(void)
{
    test_hello_retries_only_until_reply();
    test_wire_is_quiet_when_idle();
    test_footswitch_steps_skip_empty_slots();
    test_pedal_preset_change_cancels_pending_select();
    test_failed_send_is_retried();
    test_tuner_keepalive_only_while_open();
    test_pedal_side_tuner_is_followed();
    test_view_requests_are_on_demand();
    test_parameter_edits_coalesce_and_rate_limit();
    test_block_edits_use_current_state_and_final_value();
    test_preset_switch_cancels_pending_edits();
    test_chain_requested_once_per_blocks();
    test_chain_waits_for_active_slot_then_times_out();
    test_knob_lock_is_settable();
    printf("openrig session tests passed\n");
    return 0;
}
