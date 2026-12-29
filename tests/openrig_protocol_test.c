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

#include "../source/main/openrig_protocol.h"
#include "../source/main/openrig_catalog.h"

typedef struct
{
    OpenRigProtocolState state;
    uint32_t message_count;
} ParserContext;

static void parse_message(const uint8_t* message, size_t length, void* arg)
{
    ParserContext* context = arg;
    assert(openrig_protocol_parse(&context->state, message, length) == OPENRIG_PARSE_OK);
    context->message_count++;
}

static void test_frame_and_reassembly(void)
{
    static const uint8_t hello_payload[] =
    {
        1, 0, 0, 1, 3, 46, 16, 2, 14, 0x1F, 0, 1, 0x10
    };
    uint8_t sysex[64];
    uint8_t usb[128];
    size_t sysex_length;
    size_t usb_length;
    OpenRigSysexReassembler reassembler;
    ParserContext parser;

    openrig_reassembler_init(&reassembler);
    openrig_protocol_state_init(&parser.state);
    parser.message_count = 0;

    sysex_length = openrig_protocol_build_sysex(sysex, sizeof(sysex),
                                                 OPENRIG_CMD_HELLO_REPLY,
                                                 hello_payload, sizeof(hello_payload));
    assert(sysex_length == (sizeof(hello_payload) + 6));
    usb_length = openrig_protocol_encode_usb_midi(usb, sizeof(usb), sysex, sysex_length);
    assert((usb_length % 4) == 0);
    assert(openrig_reassembler_feed(&reassembler, usb, 8, parse_message, &parser) == 0);
    assert(openrig_reassembler_feed(&reassembler, &usb[8], usb_length - 8,
                                    parse_message, &parser) == 1);
    assert(parser.message_count == 1);
    assert(parser.state.hello_received);
    assert(parser.state.compatible);
    assert(parser.state.active_slot == 2);
    assert(parser.state.features == 0x1F);
}

static void test_state_messages(void)
{
    OpenRigProtocolState state;
    uint8_t message[360];
    size_t length;
    const uint8_t params[] = { 14, 5, 10, 20, 30, 40, 50, 0x7F };
    const uint8_t preset[] =
    {
        1, 2,
        1, 4, 'T', 'e', 's', 't',
        1, 3, 'N', 'e', 'w'
    };
    const uint8_t preset_change[] = { 2 };
    const uint8_t blocks[] =
    {
        1, 14,
        0, 3, 1, 0, 1, 2, 3, 4,
        1, 1, 2, 3, 5, 6, 7, 8,
        2, 1, 3, 0, 9, 10, 11, 12,
        3, 3, 32, 0, 13, 14, 15, 16,
        4, 3, 32, 1, 17, 18, 19, 20,
        5, 1, 4, 0, 21, 22, 23, 24,
        6, 1, 6, 0, 25, 26, 27, 28,
        7, 1, 9, 0, 29, 30, 31, 32,
        8, 1, 10, 0, 33, 34, 35, 36,
        9, 1, 8, 0, 37, 38, 39, 40,
        10, 1, 5, 0, 41, 42, 43, 44,
        11, 1, 7, 0, 45, 46, 47, 48,
        12, 3, 33, 0, 49, 50, 51, 52,
        13, 3, 33, 1, 53, 54, 55, 56
    };
    static const uint8_t tuner[] = { 1, 69, 70, 1 };

    openrig_protocol_state_init(&state);
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_PARAMS,
                                          params, sizeof(params));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.parameters[14] == 10);
    assert(state.parameters[18] == 50);
    assert(state.parameters_known);

    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_PRESET,
                                          preset_change, sizeof(preset_change));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(!state.parameters_known && !state.blocks_known);

    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_PRESETS,
                                          preset, sizeof(preset));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(strcmp(state.preset[0].name, "Test") == 0);
    assert(strcmp(state.preset[1].name, "New") == 0);
    assert(state.active_slot == 1);
    assert(state.presets_known);

    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_BLOCKS,
                                          blocks, sizeof(blocks));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.block[13].category == 33);
    assert(state.block[13].parameter[3] == 56);
    assert(state.blocks_known);

    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_TUNER,
                                          tuner, sizeof(tuner));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.tuner_note == 69);
    assert(state.tuner_cents == 6);
    assert(state.tuner_locked == 1);

    /* Minor-version extension bytes are ignored. */
    message[length - 1] = 0x01;
    message[length] = 0xF7;
    assert(openrig_protocol_parse(&state, message, length + 1) == OPENRIG_PARSE_OK);
}

static void test_extended_parameter_snapshot(void)
{
    OpenRigProtocolState state;
    uint8_t payload[2 + 32] = { 14, 32, 45, 50, 55, 60, 65, 127 };
    uint8_t message[OPENRIG_MAX_SYSEX_LENGTH];
    size_t length;

    /* v1.3.60 Output Limiter (42 / 43), v1.3.70 Knob Lock (44), then an id beyond this
       controller's range. */
    payload[2 + 28] = 127;
    payload[2 + 29] = 117;
    payload[2 + 30] = 64;
    payload[2 + 31] = 99;
    openrig_protocol_state_init(&state);
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_PARAMS,
                                         payload, sizeof(payload) - 1);
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_TRUNCATED);
    assert(!state.parameters_known && !state.parameter_valid[14]);

    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_PARAMS,
                                         payload, sizeof(payload));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.parameters_known);
    for (uint8_t index = 0; index < 6; index++)
    {
        assert(state.parameter_valid[14 + index]);
        assert(state.parameters[14 + index] == payload[2 + index]);
    }
    assert(state.parameter_valid[42] && state.parameters[42] == 127);
    assert(state.parameter_valid[43] && state.parameters[43] == 117);
    assert(state.parameter_valid[44] && state.parameters[44] == 64);
}

static size_t build_chain(uint8_t* message, size_t size, const uint8_t* payload, size_t length)
{
    size_t built = openrig_protocol_build_sysex(message, size, OPENRIG_CMD_CHAIN, payload, length);
    assert(built > 0);
    return built;
}

static void test_chain_routing(void)
{
    /* Reference vector from OpenRig test_controller_proto.c (FW 1.3.77+). */
    static const uint8_t reference[] =
    {
        5, 14,
        0, 1, 9, 10, 2, 4, 3, 12, 13, 5, 6, 11, 7, 8,
        0, 0, 1, 1, 2, 3, 1, 3, 3, 0, 1, 2, 1, 2,
        1, 1, 45, 96, 102, 32, 96, 1, 64
    };
    OpenRigProtocolState state;
    uint8_t payload[sizeof(reference) + 1];
    uint8_t message[OPENRIG_MAX_SYSEX_LENGTH];
    size_t length;

    assert(sizeof(reference) == 39);
    openrig_protocol_state_init(&state);
    state.active_slot = 5;
    length = build_chain(message, sizeof(message), reference, sizeof(reference));
    assert(length == 45);
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.chain_known);
    assert(state.chain.slot == 5);
    assert(memcmp(state.chain.order, &reference[2], 14) == 0);
    assert(memcmp(state.chain_order, &reference[2], 14) == 0);
    assert(state.chain.lane[2] == OPENRIG_LANE_A && state.chain.lane[4] == OPENRIG_LANE_B);
    assert(state.chain.lane[5] == OPENRIG_LANE_POST);
    assert(state.chain.split_enabled == 1 && state.chain.split_type == 1);
    assert(state.chain.crossover == 45);
    assert(state.chain.level_a == 96 && state.chain.level_b == 102);
    assert(state.chain.pan_a == 32 && state.chain.pan_b == 96);
    assert(state.chain.split_flags == 1 && state.chain.blend == 64);
    assert(state.parse_error_count == 0);

    /* Minor-version extension bytes are ignored. A reply for another slot is kept but
       does not replace the active preset's chain order. */
    memcpy(payload, reference, sizeof(reference));
    payload[0] = 6;
    payload[2] = 1;
    payload[3] = 0;
    payload[sizeof(reference)] = 0x22;
    length = build_chain(message, sizeof(message), payload, sizeof(payload));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.chain.slot == 6 && state.chain.order[0] == 1);
    assert(state.chain_order[0] == 0);

    /* Malformed replies leave the stored chain untouched. */
    length = build_chain(message, sizeof(message), reference, sizeof(reference) - 1);
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_TRUNCATED);

    memcpy(payload, reference, sizeof(reference));
    payload[1] = 13;
    length = build_chain(message, sizeof(message), payload, sizeof(reference));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_INVALID);

    memcpy(payload, reference, sizeof(reference));
    payload[3] = 0;
    length = build_chain(message, sizeof(message), payload, sizeof(reference));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_INVALID);

    memcpy(payload, reference, sizeof(reference));
    payload[2 + 14 + 3] = 4;
    length = build_chain(message, sizeof(message), payload, sizeof(reference));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_INVALID);

    memcpy(payload, reference, sizeof(reference));
    payload[0] = 16;
    length = build_chain(message, sizeof(message), payload, sizeof(reference));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_INVALID);

    assert(state.parse_error_count == 5);
    assert(state.chain.slot == 6 && state.chain.order[0] == 1 && state.chain.lane[3] == OPENRIG_LANE_A);
}

static void test_chain_order(void)
{
    OpenRigProtocolState state;
    uint8_t payload[2 + (OPENRIG_BLOCK_COUNT * 8)] = { 0, OPENRIG_BLOCK_COUNT };
    uint8_t message[OPENRIG_MAX_SYSEX_LENGTH];
    size_t length;

    openrig_protocol_state_init(&state);
    assert(state.chain_order[0] == 0 && state.chain_order[13] == 13);

    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        uint8_t* record = &payload[2 + (index * 8)];
        record[0] = (uint8_t)(OPENRIG_BLOCK_COUNT - 1 - index);
        record[2] = 1;
    }
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_BLOCKS,
                                          payload, sizeof(payload));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.chain_order[0] == 13 && state.chain_order[13] == 0);

    /* A duplicated id is not a valid chain; the previous order is kept. */
    payload[2] = 0;
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_BLOCKS,
                                          payload, sizeof(payload));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.chain_order[0] == 13 && state.chain_order[13] == 0);
}

static void test_invalid_and_non_openrig_messages(void)
{
    OpenRigProtocolState state;
    static const uint8_t not_openrig[] = { 0xF0, 0x43, 0x10, 0x20, 0x00, 0xF7 };
    static const uint8_t truncated[] =
    {
        0xF0, 0x7D, 0x4E, 0x32, OPENRIG_CMD_HELLO_REPLY, 1, 0, 0xF7
    };

    openrig_protocol_state_init(&state);
    assert(openrig_protocol_parse(&state, not_openrig, sizeof(not_openrig)) == OPENRIG_PARSE_IGNORED);
    assert(openrig_protocol_parse(&state, truncated, sizeof(truncated)) == OPENRIG_PARSE_TRUNCATED);
    assert(state.parse_error_count == 1);
}

static void test_catalog_labels(void)
{
    const OpenRigCatalogModel* model = openrig_catalog_find_model(4, 0);
    assert(model != NULL);
    assert(strcmp(model->name, "3-Band Amp Stack") == 0);
    assert(strcmp(model->parameter[0], "Bass") == 0);
    assert(strcmp(model->parameter[3], "Presence") == 0);
    assert(strcmp(openrig_catalog_block_slot(3), "Amp 1") == 0);
    assert(strcmp(openrig_catalog_category_name(32), "Amp") == 0);

    /* Added in OpenRig v1.5.15 (FW 1.3.73). */
    model = openrig_catalog_find_model(10, 7);
    assert(model != NULL && strcmp(model->name, "Shimmer Plate") == 0);
    assert(strcmp(model->parameter[3], "Shimmer") == 0);
    model = openrig_catalog_find_model(15, 0);
    assert(model != NULL && strcmp(model->name, "Dynamic EQ") == 0);
    assert(model->parameter_used_mask == 0x07);
    assert(strcmp(openrig_catalog_category_name(15), "Extended FX") == 0);

    /* Added by FW 1.4.x; short names come from the catalog too. */
    model = openrig_catalog_find_model(9, 8);
    assert(model != NULL && strcmp(model->name, "Twin Echo") == 0);
    assert(strcmp(model->parameter[3], "Mod Depth") == 0);
    assert(strcmp(model->parameter_short[1], "Fdbk") == 0);
    model = openrig_catalog_find_model(2, 0);
    assert(model != NULL && strcmp(model->short_name, "Opto Comp") == 0);
}

static void test_looper_state(void)
{
    OpenRigProtocolState state;
    uint8_t message[64];
    size_t length;
    /* Loop 2 selected, 34 % used; loop 1 playing 12.4 s, loop 2 recording 30.0 s, loop 3 empty,
       followed by the private bytes the pedal appends (ignored). */
    uint8_t payload[3 + 12 + 15] =
    {
        1, 34, 0,
        OPENRIG_LOOP_PLAYING, 127, 124, 0,
        OPENRIG_LOOP_RECORDING, 100, 300 & 0x7F, 300 >> 7,
        OPENRIG_LOOP_EMPTY, 127, 0, 0,
    };

    openrig_protocol_state_init(&state);
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_LOOPER_STATE,
                                          payload, sizeof(payload));
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.looper_known);
    assert(state.looper.selected == 1 && state.looper.memory_percent == 34 && !state.looper.restart);
    assert(state.looper.loop[0].state == OPENRIG_LOOP_PLAYING && state.looper.loop[0].length_tenths == 124);
    assert(state.looper.loop[1].level == 100 && state.looper.loop[1].length_tenths == 300);
    assert(state.looper.loop[2].state == OPENRIG_LOOP_EMPTY);

    /* The public part alone (no private bytes) is enough; "all loops" selected after stop all. */
    payload[0] = OPENRIG_LOOP_ALL;
    payload[2] = 1;
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_LOOPER_STATE, payload, 15);
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_OK);
    assert(state.looper.selected == OPENRIG_LOOP_ALL && state.looper.restart);

    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_LOOPER_STATE, payload, 14);
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_TRUNCATED);
    payload[0] = 4;
    length = openrig_protocol_build_sysex(message, sizeof(message), OPENRIG_CMD_LOOPER_STATE, payload, 15);
    assert(openrig_protocol_parse(&state, message, length) == OPENRIG_PARSE_INVALID);
    assert(state.looper.selected == OPENRIG_LOOP_ALL);
}

static void test_find_category_block(void)
{
    OpenRigBlock block[OPENRIG_BLOCK_COUNT];
    uint8_t order[OPENRIG_BLOCK_COUNT];

    memset(block, 0, sizeof(block));
    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        block[index].category = 1;
        order[index] = (uint8_t)(OPENRIG_BLOCK_COUNT - 1 - index);
    }
    block[2].category = 3;
    block[9].category = 3;
    block[5].category = 9;

    /* The first match in chain order wins, not the lowest block id. */
    assert(openrig_protocol_find_category_block(block, order, 3) == 9);
    assert(openrig_protocol_find_category_block(block, order, 9) == 5);
    assert(openrig_protocol_find_category_block(block, order, 10) == OPENRIG_BLOCK_COUNT);
    assert(openrig_protocol_find_category_block(block, order, 0) == OPENRIG_BLOCK_COUNT);
}

typedef struct
{
    uint8_t message[8][3];
    size_t count;
} MidiCapture;

static void capture_midi(uint8_t status, uint8_t data1, uint8_t data2, void* context)
{
    MidiCapture* capture = (MidiCapture*)context;

    assert(capture->count < 8);
    capture->message[capture->count][0] = status;
    capture->message[capture->count][1] = data1;
    capture->message[capture->count][2] = data2;
    capture->count++;
}

static void test_midi_parser(void)
{
    /* Active sensing, a control change split across reads with a clock byte inside it, running
       status for control and program changes, SysEx with its data skipped, pitch bend, and a
       note off whose status arrives in one read and data in the next. */
    static const uint8_t first[] = { 0xFE, 0xB2, 0x07 };
    static const uint8_t second[] = { 0x64, 0xF8, 0x0B, 0x7F, 0xC2, 0x05, 0x06, 0xF0, 0x01, 0xF7,
                                      0x02, 0xE0, 0x00, 0x40, 0x80 };
    static const uint8_t third[] = { 0x3C, 0x00 };
    static const uint8_t expected[6][3] = { { 0xB2, 7, 100 }, { 0xB2, 11, 127 }, { 0xC2, 5, 0 },
                                            { 0xC2, 6, 0 }, { 0xE0, 0, 64 }, { 0x80, 60, 0 } };
    OpenRigMidiParser parser;
    MidiCapture capture;

    memset(&capture, 0, sizeof(capture));
    openrig_midi_parser_init(&parser);
    openrig_midi_parser_feed(&parser, first, sizeof(first), capture_midi, &capture);
    assert(capture.count == 0);
    openrig_midi_parser_feed(&parser, second, sizeof(second), capture_midi, &capture);
    openrig_midi_parser_feed(&parser, third, sizeof(third), capture_midi, &capture);
    assert(capture.count == 6);
    assert(memcmp(capture.message, expected, sizeof(expected)) == 0);
}

static void test_midi_queue(void)
{
    OpenRigMidiQueue queue;
    uint8_t packet[4];
    static const uint8_t note[4] = { 0x09, 0x90, 60, 100 };
    static const uint8_t program[4] = { 0x0C, 0xC0, 5, 0 };

    openrig_midi_queue_init(&queue);
    assert(openrig_midi_queue_push(&queue, 0x90, 60, 100, 0));
    assert(openrig_midi_queue_push(&queue, 0xC0, 5, 99, 0));
    assert(!openrig_midi_queue_push(&queue, 0xF8, 0, 0, 0));
    assert(!openrig_midi_queue_push(&queue, 0x7F, 0, 0, 0));
    assert(!openrig_midi_queue_push(&queue, 0xB0, 128, 0, 0));
    for (uint8_t value = 0; value < (OPENRIG_MIDI_QUEUE_LENGTH - 2); value++)
        assert(openrig_midi_queue_push(&queue, 0xB0, 1, value, 1));
    assert(openrig_midi_queue_space(&queue) == 0);

    /* Full: a sweep keeps its final value; nothing else fits. */
    assert(!openrig_midi_queue_push(&queue, 0xB0, 1, 127, 0));
    assert(openrig_midi_queue_push(&queue, 0xB0, 1, 127, 1));
    assert(!openrig_midi_queue_push(&queue, 0xB0, 2, 5, 1));
    assert(!openrig_midi_queue_push(&queue, 0x90, 61, 1, 1));

    assert(openrig_midi_queue_pop_usb(&queue, packet) && (memcmp(packet, note, 4) == 0));
    assert(openrig_midi_queue_pop_usb(&queue, packet) && (memcmp(packet, program, 4) == 0));
    for (uint8_t value = 0; value < (OPENRIG_MIDI_QUEUE_LENGTH - 2); value++)
    {
        assert(openrig_midi_queue_pop_usb(&queue, packet));
        assert((packet[0] == 0x0B) && (packet[1] == 0xB0) && (packet[2] == 1));
        assert(packet[3] == ((value == (OPENRIG_MIDI_QUEUE_LENGTH - 3)) ? 127 : value));
    }
    assert(!openrig_midi_queue_pop_usb(&queue, packet));
    assert(openrig_midi_queue_space(&queue) == OPENRIG_MIDI_QUEUE_LENGTH);
}

int main(void)
{
    test_frame_and_reassembly();
    test_state_messages();
    test_extended_parameter_snapshot();
    test_chain_routing();
    test_chain_order();
    test_invalid_and_non_openrig_messages();
    test_catalog_labels();
    test_looper_state();
    test_find_category_block();
    test_midi_parser();
    test_midi_queue();
    puts("openrig_protocol_test: ok");
    return 0;
}
