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

#include "openrig_protocol.h"

#include <string.h>

static uint8_t cin_payload_length(uint8_t cin)
{
    static const uint8_t length[16] =
    {
        0, 0, 2, 3, 3, 1, 2, 3,
        3, 3, 3, 3, 2, 2, 3, 1
    };

    return length[cin & 0x0F];
}

void openrig_protocol_state_init(OpenRigProtocolState* state)
{
    if (state != NULL)
    {
        memset(state, 0, sizeof(*state));
        for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
            state->chain_order[index] = index;
    }
}

void openrig_reassembler_init(OpenRigSysexReassembler* reassembler)
{
    if (reassembler != NULL)
    {
        memset(reassembler, 0, sizeof(*reassembler));
    }
}

uint32_t openrig_reassembler_feed(OpenRigSysexReassembler* reassembler, const uint8_t* usb_data,
                                   size_t usb_length, OpenRigSysexCallback callback, void* context)
{
    uint32_t messages = 0;

    if ((reassembler == NULL) || (usb_data == NULL) || (callback == NULL))
        return 0;

    for (size_t offset = 0; (offset + 4) <= usb_length; offset += 4)
    {
        uint8_t cin = usb_data[offset] & 0x0F;
        uint8_t count = cin_payload_length(cin);

        if ((cin < 0x04) || (cin > 0x07))
            continue;

        for (uint8_t index = 0; index < count; index++)
        {
            uint8_t byte = usb_data[offset + 1 + index];

            if (byte == 0xF0)
            {
                reassembler->length = 1;
                reassembler->buffer[0] = byte;
                reassembler->receiving = 1;
                continue;
            }

            if (!reassembler->receiving)
                continue;

            if (reassembler->length >= OPENRIG_MAX_SYSEX_LENGTH)
            {
                reassembler->overflow_count++;
                reassembler->receiving = 0;
                reassembler->length = 0;
                continue;
            }

            reassembler->buffer[reassembler->length++] = byte;

            if (byte == 0xF7)
            {
                callback(reassembler->buffer, reassembler->length, context);
                messages++;
                reassembler->receiving = 0;
                reassembler->length = 0;
            }
        }
    }

    return messages;
}

static int check_openrig_frame(const uint8_t* message, size_t length)
{
    return (length >= 7) &&
           (message[0] == 0xF0) &&
           (message[1] == OPENRIG_MANUFACTURER_NONCOMMERCIAL) &&
           (message[2] == OPENRIG_MANUFACTURER_ID_1) &&
           (message[3] == OPENRIG_MANUFACTURER_ID_2) &&
           (message[length - 1] == 0xF7);
}

enum OpenRigParseResult openrig_protocol_parse(OpenRigProtocolState* state, const uint8_t* message,
                                               size_t length)
{
    uint8_t command;
    const uint8_t* payload;
    size_t payload_length;

    if ((state == NULL) || (message == NULL))
        return OPENRIG_PARSE_INVALID;

    if (!check_openrig_frame(message, length))
        return OPENRIG_PARSE_IGNORED;

    command = message[4];
    payload = &message[5];
    payload_length = length - 6;

    state->sysex_count++;

    switch (command)
    {
        case OPENRIG_CMD_HELLO_REPLY:
        {
            if (payload_length < 12)
                goto truncated;

            state->protocol_major = payload[0];
            state->protocol_minor = payload[1];
            state->role = payload[2];
            state->firmware_major = payload[3];
            state->firmware_minor = payload[4];
            state->firmware_patch = payload[5];
            state->slots = payload[6];
            state->active_slot = payload[7];
            state->block_count = payload[8];
            state->features = (uint16_t)payload[9] | ((uint16_t)payload[10] << 7);
            state->installed = payload[11];
            state->hello_received = 1;
            state->compatible = (state->protocol_major == OPENRIG_PROTOCOL_MAJOR) ? 1 : 0;
        } break;

        case OPENRIG_CMD_PRESET:
        {
            if (payload_length < 1)
                goto truncated;
            if (payload[0] >= OPENRIG_PRESET_COUNT)
                goto invalid;
            state->active_slot = payload[0];
            state->blocks_known = 0;
            state->parameters_known = 0;
        } break;

        case OPENRIG_CMD_PRESETS:
        {
            size_t offset;
            uint8_t count;

            if (payload_length < 2)
                goto truncated;
            if (payload[0] >= OPENRIG_PRESET_COUNT)
                goto invalid;

            state->active_slot = payload[0];
            count = payload[1];
            offset = 2;
            if (count > OPENRIG_PRESET_COUNT)
                count = OPENRIG_PRESET_COUNT;

            for (uint8_t index = 0; index < count; index++)
            {
                uint8_t name_length;
                uint8_t stored_name_length;

                if ((offset + 2) > payload_length)
                    goto truncated;

                state->preset[index].flags = payload[offset++];
                name_length = payload[offset++];
                if ((offset + name_length) > payload_length)
                    goto truncated;
                stored_name_length = name_length;
                if (stored_name_length > (OPENRIG_PRESET_NAME_LENGTH - 1))
                    stored_name_length = OPENRIG_PRESET_NAME_LENGTH - 1;

                memset(state->preset[index].name, 0, sizeof(state->preset[index].name));
                if (stored_name_length > 0)
                    memcpy(state->preset[index].name, &payload[offset], stored_name_length);
                offset += name_length;
            }
            state->preset_count = count;
            state->presets_known = 1;
        } break;

        case OPENRIG_CMD_PARAM:
        {
            if (payload_length < 2)
                goto truncated;
            if ((payload[0] >= OPENRIG_PARAMETER_COUNT) || (payload[1] > 127))
                goto invalid;
            state->parameters[payload[0]] = payload[1];
            state->parameter_valid[payload[0]] = 1;
        } break;

        case OPENRIG_CMD_PARAMS:
        {
            uint8_t first;
            uint8_t count;

            if (payload_length < 2)
                goto truncated;
            first = payload[0];
            count = payload[1];
            if ((first > 127) || (count == 0) || (count > 127) || ((first + count) > 128))
                goto invalid;
            if (((size_t)count + 2U) > payload_length)
                goto truncated;

            for (uint8_t index = 0; index < count; index++)
            {
                if (payload[index + 2] > 127)
                    goto invalid;
            }

            // New firmware appends parameters to the snapshot. Keep the supported range.
            for (uint8_t index = 0; index < count && (first + index) < OPENRIG_PARAMETER_COUNT; index++)
            {
                state->parameters[first + index] = payload[index + 2];
                state->parameter_valid[first + index] = 1;
            }
            if (first < OPENRIG_PARAMETER_COUNT)
                state->parameters_known = 1;
        } break;

        case OPENRIG_CMD_BLOCK:
        case OPENRIG_CMD_BLOCKS:
        {
            size_t offset = 0;
            uint8_t count = 1;
            uint8_t order[OPENRIG_BLOCK_COUNT] = { 0 };

            if (command == OPENRIG_CMD_BLOCKS)
            {
                if (payload_length < 2)
                    goto truncated;
                if (payload[0] >= OPENRIG_PRESET_COUNT)
                    goto invalid;
                state->active_slot = payload[0];
                count = payload[1];
                offset = 2;
                if (count > OPENRIG_BLOCK_COUNT)
                    count = OPENRIG_BLOCK_COUNT;
            }

            for (uint8_t index = 0; index < count; index++)
            {
                const uint8_t* record;
                uint8_t block_id;

                if ((offset + 8) > payload_length)
                    goto truncated;
                record = &payload[offset];
                block_id = record[0];
                if (block_id >= OPENRIG_BLOCK_COUNT)
                    goto invalid;

                state->block[block_id].id = block_id;
                state->block[block_id].flags = record[1];
                state->block[block_id].category = record[2];
                state->block[block_id].model = record[3];
                memcpy(state->block[block_id].parameter, &record[4], 4);
                if (command == OPENRIG_CMD_BLOCKS)
                    order[index] = block_id;
                offset += 8;
            }
            if (command == OPENRIG_CMD_BLOCKS)
            {
                // BLOCKS lists records in signal-chain order; keep it only when it is a full,
                // duplicate-free permutation of the block ids.
                uint16_t seen = 0;
                for (uint8_t index = 0; index < count; index++)
                    seen |= (uint16_t)(1U << order[index]);
                if ((count == OPENRIG_BLOCK_COUNT) && (seen == ((1U << OPENRIG_BLOCK_COUNT) - 1U)))
                    memcpy(state->chain_order, order, sizeof(state->chain_order));
                state->blocks_known = 1;
            }
        } break;

        case OPENRIG_CMD_CHAIN:
        {
            const size_t split_offset = 2 + (2 * OPENRIG_BLOCK_COUNT);
            const uint8_t* order;
            const uint8_t* lane;
            uint16_t seen = 0;

            if (payload_length < 2)
                goto truncated;
            if ((payload[0] >= OPENRIG_PRESET_COUNT) || (payload[1] != OPENRIG_BLOCK_COUNT))
                goto invalid;
            if (payload_length < (split_offset + 9))
                goto truncated;

            order = &payload[2];
            lane = &payload[2 + OPENRIG_BLOCK_COUNT];
            for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
            {
                if ((order[index] >= OPENRIG_BLOCK_COUNT) || (lane[index] >= OPENRIG_LANE_COUNT))
                    goto invalid;
                seen |= (uint16_t)(1U << order[index]);
            }
            if (seen != ((1U << OPENRIG_BLOCK_COUNT) - 1U))
                goto invalid;

            state->chain.slot = payload[0];
            memcpy(state->chain.order, order, OPENRIG_BLOCK_COUNT);
            memcpy(state->chain.lane, lane, OPENRIG_BLOCK_COUNT);
            state->chain.split_enabled = payload[split_offset] & 1U;
            state->chain.split_type = payload[split_offset + 1] & 1U;
            state->chain.crossover = payload[split_offset + 2];
            state->chain.level_a = payload[split_offset + 3];
            state->chain.level_b = payload[split_offset + 4];
            state->chain.pan_a = payload[split_offset + 5];
            state->chain.pan_b = payload[split_offset + 6];
            state->chain.split_flags = payload[split_offset + 7];
            state->chain.blend = payload[split_offset + 8];
            state->chain_known = 1;
            if (state->chain.slot == state->active_slot)
                memcpy(state->chain_order, order, OPENRIG_BLOCK_COUNT);
        } break;

        case OPENRIG_CMD_TUNER:
        {
            if (payload_length < 4)
                goto truncated;
            state->tuner_active = payload[0] != 0;
            state->tuner_note = payload[1];
            state->tuner_cents = (int8_t)((int)payload[2] - 64);
            state->tuner_locked = payload[3] != 0;
        } break;

        case OPENRIG_CMD_LOOPER_STATE:
        {
            if (payload_length < (3 + (4 * OPENRIG_LOOP_COUNT)))
                goto truncated;
            if (payload[0] > OPENRIG_LOOP_ALL)
                goto invalid;

            state->looper.selected = payload[0];
            state->looper.memory_percent = payload[1];
            state->looper.restart = payload[2] != 0;
            for (uint8_t index = 0; index < OPENRIG_LOOP_COUNT; index++)
            {
                const uint8_t* record = &payload[3 + (4 * index)];
                state->looper.loop[index].state = record[0];
                state->looper.loop[index].level = record[1];
                state->looper.loop[index].length_tenths = (uint16_t)(record[2] | ((uint16_t)record[3] << 7));
            }
            state->looper_known = 1;
        } break;

        case OPENRIG_CMD_ERROR:
        {
            if (payload_length < 2)
                goto truncated;
            state->error_command = payload[0];
            state->error_code = payload[1];
            state->parse_error_count++;
        } break;

        default:
            return OPENRIG_PARSE_IGNORED;
    }

    return OPENRIG_PARSE_OK;

truncated:
    state->parse_error_count++;
    return OPENRIG_PARSE_TRUNCATED;

invalid:
    state->parse_error_count++;
    return OPENRIG_PARSE_INVALID;
}

uint8_t openrig_protocol_find_category_block(const OpenRigBlock block[OPENRIG_BLOCK_COUNT],
                                             const uint8_t order[OPENRIG_BLOCK_COUNT], uint8_t category)
{
    if ((block == NULL) || (order == NULL) || (category == 0))
        return OPENRIG_BLOCK_COUNT;

    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        uint8_t id = order[index];
        if ((id < OPENRIG_BLOCK_COUNT) && (block[id].category == category))
            return id;
    }
    return OPENRIG_BLOCK_COUNT;
}

size_t openrig_protocol_build_sysex(uint8_t* output, size_t output_size, uint8_t command,
                                    const uint8_t* payload, size_t payload_length)
{
    size_t length = 6 + payload_length;

    if ((output == NULL) || (output_size < length) || (payload_length > 0 && payload == NULL) ||
        ((command & 0x80) != 0))
        return 0;

    for (size_t index = 0; index < payload_length; index++)
    {
        if ((payload[index] & 0x80) != 0)
            return 0;
    }

    output[0] = 0xF0;
    output[1] = OPENRIG_MANUFACTURER_NONCOMMERCIAL;
    output[2] = OPENRIG_MANUFACTURER_ID_1;
    output[3] = OPENRIG_MANUFACTURER_ID_2;
    output[4] = command;
    if (payload_length > 0)
        memcpy(&output[5], payload, payload_length);
    output[5 + payload_length] = 0xF7;
    return length;
}

size_t openrig_protocol_encode_usb_midi(uint8_t* output, size_t output_size,
                                        const uint8_t* sysex, size_t sysex_length)
{
    size_t read = 0;
    size_t written = 0;

    if ((output == NULL) || (sysex == NULL) || (sysex_length == 0))
        return 0;

    while (read < sysex_length)
    {
        size_t remaining = sysex_length - read;
        size_t count = (remaining > 3) ? 3 : remaining;
        uint8_t cin = (remaining > 3) ? 0x04 : (uint8_t)(0x04 + count);

        if (count == 0)
            break;
        if ((written + 4) > output_size)
            return 0;

        output[written++] = cin;
        for (size_t index = 0; index < count; index++)
            output[written++] = sysex[read++];
        while ((written % 4) != 0)
            output[written++] = 0;
    }

    return written;
}

static uint8_t openrig_midi_data_length(uint8_t status)
{
    uint8_t kind = status & 0xF0;

    return ((kind == 0xC0) || (kind == 0xD0)) ? 1 : 2;
}

void openrig_midi_parser_init(OpenRigMidiParser* parser)
{
    memset(parser, 0, sizeof(*parser));
}

void openrig_midi_parser_feed(OpenRigMidiParser* parser, const uint8_t* data, size_t length,
                              OpenRigMidiCallback callback, void* context)
{
    for (size_t index = 0; index < length; index++)
    {
        uint8_t byte = data[index];

        if (byte >= 0xF8)
            continue;
        if (byte >= 0xF0)
        {
            // SysEx and system common: their data bytes are skipped, and running status ends.
            parser->status = 0;
            parser->count = 0;
        }
        else if ((byte & 0x80) != 0)
        {
            parser->status = byte;
            parser->count = 0;
        }
        else if (parser->status != 0)
        {
            parser->data[parser->count++] = byte;
            if (parser->count == openrig_midi_data_length(parser->status))
            {
                if (callback != NULL)
                    callback(parser->status, parser->data[0], (parser->count == 2) ? parser->data[1] : 0, context);
                parser->count = 0;
            }
        }
    }
}

void openrig_midi_queue_init(OpenRigMidiQueue* queue)
{
    memset(queue, 0, sizeof(*queue));
}

uint8_t openrig_midi_queue_space(const OpenRigMidiQueue* queue)
{
    return (uint8_t)(OPENRIG_MIDI_QUEUE_LENGTH - queue->count);
}

uint8_t openrig_midi_queue_push(OpenRigMidiQueue* queue, uint8_t status, uint8_t data1, uint8_t data2,
                                uint8_t merge)
{
    uint8_t kind = status & 0xF0;
    uint8_t* entry;

    if ((status < 0x80) || (status >= 0xF0) || (data1 > 127) || (data2 > 127))
        return 0;
    if (openrig_midi_data_length(status) == 1)
        data2 = 0;

    if (queue->count < OPENRIG_MIDI_QUEUE_LENGTH)
    {
        entry = queue->message[(queue->head + queue->count) % OPENRIG_MIDI_QUEUE_LENGTH];
        entry[0] = status;
        entry[1] = data1;
        entry[2] = data2;
        queue->count++;
        return 1;
    }
    if (!merge || ((kind != 0xB0) && (kind != 0xD0) && (kind != 0xE0)))
        return 0;

    for (uint8_t age = 0; age < queue->count; age++)
    {
        entry = queue->message[(queue->head + queue->count - 1 - age) % OPENRIG_MIDI_QUEUE_LENGTH];
        if ((entry[0] == status) && ((kind != 0xB0) || (entry[1] == data1)))
        {
            entry[1] = data1;
            entry[2] = data2;
            return 1;
        }
    }
    return 0;
}

uint8_t openrig_midi_queue_pop_usb(OpenRigMidiQueue* queue, uint8_t packet[4])
{
    const uint8_t* entry;

    if (queue->count == 0)
        return 0;
    entry = queue->message[queue->head];
    // Cable 0; the code index number of a channel message is its status kind.
    packet[0] = (uint8_t)(entry[0] >> 4);
    packet[1] = entry[0];
    packet[2] = entry[1];
    packet[3] = entry[2];
    queue->head = (uint8_t)((queue->head + 1) % OPENRIG_MIDI_QUEUE_LENGTH);
    queue->count--;
    return 1;
}
