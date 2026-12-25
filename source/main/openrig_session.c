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

#include "openrig_session.h"

#include <string.h>

static const uint8_t controller_name[] = "Polar Max V1";

static int openrig_session_send(OpenRigSession* session, uint32_t now_ms, OpenRigSendFn send,
                                void* context, uint8_t command, const uint8_t* payload, size_t length)
{
    if (send(command, payload, length, context) != 0)
        return -1;

    session->sent_count++;
    session->last_tx_ms = now_ms;
    return 0;
}

static uint8_t openrig_session_streams(const OpenRigSession* session)
{
    uint8_t streams = session->tuner_on ? OPENRIG_STREAM_TUNER : 0;

    if (session->looper_subscribed)
        streams |= OPENRIG_STREAM_LOOPER;
    return streams;
}

// Footswitch setup is pedal-wide, so a preset change must not drop an edit of it.
static uint8_t openrig_session_pedal_setting(uint8_t parameter)
{
    return (parameter == OPENRIG_FOOTSWITCH_MODE_PARAMETER_ID) ||
           (parameter == OPENRIG_AB_PRESET_A_PARAMETER_ID) ||
           (parameter == OPENRIG_AB_PRESET_B_PARAMETER_ID) ||
           (parameter == OPENRIG_PEDALBOARD_FOCUS_PARAMETER_ID);
}

static void openrig_session_clear_pending_edits(OpenRigSession* session)
{
    for (uint8_t parameter = 0; parameter < OPENRIG_PARAMETER_COUNT; parameter++)
    {
        if (!openrig_session_pedal_setting(parameter))
            session->parameter_pending[parameter] = 0;
    }
    memset(session->block_enable_pending, 0, sizeof(session->block_enable_pending));
    memset(session->block_parameter_pending, 0, sizeof(session->block_parameter_pending));
}

static uint8_t openrig_session_edit_ready(uint8_t valid, uint32_t last_tx_ms, uint32_t now_ms)
{
    return !valid || ((now_ms - last_tx_ms) >= OPENRIG_SESSION_EDIT_INTERVAL_MS);
}

static void openrig_session_send_pending_edit(OpenRigSession* session, uint32_t now_ms,
                                               OpenRigSendFn send, void* context)
{
    uint8_t payload[3];

    for (uint8_t attempt = 0; attempt < OPENRIG_SESSION_EDIT_COUNT; attempt++)
    {
        uint8_t slot = (uint8_t)((session->edit_cursor + attempt) % OPENRIG_SESSION_EDIT_COUNT);

        if (slot < OPENRIG_SESSION_EDIT_PARAMETER_COUNT)
        {
            uint8_t parameter = (uint8_t)(OPENRIG_FIRST_PARAMETER_ID + slot);
            if (!session->parameter_pending[parameter] ||
                !openrig_session_edit_ready(session->parameter_last_tx_valid[parameter],
                                            session->parameter_last_tx_ms[parameter], now_ms))
                continue;

            payload[0] = parameter;
            payload[1] = session->parameter_value[parameter];
            if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_SET_PARAM,
                                     payload, 2) != 0)
                return;
            session->parameter_pending[parameter] = 0;
            session->parameter_last_tx_ms[parameter] = now_ms;
            session->parameter_last_tx_valid[parameter] = 1;
            session->edit_cursor = (uint8_t)((slot + 1) % OPENRIG_SESSION_EDIT_COUNT);
            return;
        }

        slot = (uint8_t)(slot - OPENRIG_SESSION_EDIT_PARAMETER_COUNT);
        if (slot < OPENRIG_BLOCK_COUNT)
        {
            uint8_t block = slot;
            if (!session->block_enable_pending[block] ||
                !openrig_session_edit_ready(session->block_enable_last_tx_valid[block],
                                            session->block_enable_last_tx_ms[block], now_ms))
                continue;

            payload[0] = block;
            payload[1] = session->block_enable_value[block];
            if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_BLOCK_SET_ENABLE,
                                     payload, 2) != 0)
                return;
            session->block_enable_pending[block] = 0;
            session->block_enable_last_tx_ms[block] = now_ms;
            session->block_enable_last_tx_valid[block] = 1;
            session->edit_cursor = (uint8_t)((OPENRIG_SESSION_EDIT_PARAMETER_COUNT + block + 1) %
                                             OPENRIG_SESSION_EDIT_COUNT);
            return;
        }

        slot = (uint8_t)(slot - OPENRIG_BLOCK_COUNT);
        {
            uint8_t block = (uint8_t)(slot / OPENRIG_BLOCK_PARAMETER_COUNT);
            uint8_t index = (uint8_t)(slot % OPENRIG_BLOCK_PARAMETER_COUNT);
            if (!session->block_parameter_pending[block][index] ||
                !openrig_session_edit_ready(session->block_parameter_last_tx_valid[block][index],
                                            session->block_parameter_last_tx_ms[block][index], now_ms))
                continue;

            payload[0] = block;
            payload[1] = index;
            payload[2] = session->block_parameter_value[block][index];
            if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_BLOCK_SET_PARAM,
                                     payload, 3) != 0)
                return;
            session->block_parameter_pending[block][index] = 0;
            session->block_parameter_last_tx_ms[block][index] = now_ms;
            session->block_parameter_last_tx_valid[block][index] = 1;
            session->edit_cursor = (uint8_t)((OPENRIG_SESSION_EDIT_PARAMETER_COUNT +
                                              OPENRIG_BLOCK_COUNT + slot + 1) %
                                             OPENRIG_SESSION_EDIT_COUNT);
            return;
        }
    }
}

void openrig_session_init(OpenRigSession* session)
{
    memset(session, 0, sizeof(*session));
    openrig_protocol_state_init(&session->protocol);
    session->hello_status = OPENRIG_HELLO_NOT_STARTED;
}

uint8_t openrig_session_ready(const OpenRigSession* session)
{
    return session->protocol.hello_received && session->protocol.compatible;
}

uint8_t openrig_session_chain_loading(const OpenRigSession* session)
{
    const OpenRigProtocolState* protocol = &session->protocol;

    return session->chain_waiting &&
           !(protocol->chain_known && (protocol->chain.slot == protocol->active_slot));
}

void openrig_session_on_message(OpenRigSession* session, const uint8_t* message, size_t length)
{
    uint8_t tuner_was_valid = session->protocol.parameter_valid[OPENRIG_TUNER_PARAMETER_ID];
    uint8_t tuner_before = session->protocol.parameters[OPENRIG_TUNER_PARAMETER_ID];
    uint8_t command;

    if (openrig_protocol_parse(&session->protocol, message, length) != OPENRIG_PARSE_OK)
        return;

    session->received_count++;
    command = message[4];

    switch (command)
    {
        case OPENRIG_CMD_HELLO_REPLY:
            session->hello_status = session->protocol.compatible ?
                                    OPENRIG_HELLO_OK : OPENRIG_HELLO_INCOMPATIBLE;
            // Footswitch mode, A/B presets and Pedalboard focus are needed on every screen.
            if (session->protocol.compatible)
                session->params_get_pending = 1;
            break;

        case OPENRIG_CMD_PRESET:
            // The pedal changed preset itself; never override it with an older request.
            session->select_pending = 0;
            openrig_session_clear_pending_edits(session);
            break;

        case OPENRIG_CMD_PARAM:
        case OPENRIG_CMD_PARAMS:
        {
            uint8_t tuner_now = session->protocol.parameters[OPENRIG_TUNER_PARAMETER_ID];

            // An edit not sent yet still wins over the value the pedal reported before it.
            for (uint8_t parameter = OPENRIG_FIRST_PARAMETER_ID; parameter <= OPENRIG_LAST_PARAMETER_ID; parameter++)
            {
                if (session->parameter_pending[parameter])
                    session->protocol.parameters[parameter] = session->parameter_value[parameter];
            }

            // Follow a tuner toggled on the pedal (its own 3-second hold) so the screen matches.
            if (session->protocol.parameter_valid[OPENRIG_TUNER_PARAMETER_ID] &&
                (!tuner_was_valid || (tuner_now != tuner_before)) &&
                !session->tuner_change_pending)
            {
                uint8_t on = tuner_now >= 64;
                if (on != session->tuner_on)
                {
                    session->tuner_on = on;
                    session->subscribe_pending = 1;
                }
            }
        } break;

        case OPENRIG_CMD_TUNER:
            if (!session->protocol.tuner_active && session->tuner_on && !session->tuner_change_pending)
            {
                session->tuner_on = 0;
                session->subscribe_pending = 1;
            }
            break;

        case OPENRIG_CMD_BLOCKS:
            // The pedal pushes BLOCKS after every preset load but never pushes CHAIN.
            if (session->protocol.features & OPENRIG_FEATURE_CHAIN)
            {
                session->chain_get_pending = 1;
                session->chain_waiting = 1;
            }
            break;

        case OPENRIG_CMD_CHAIN:
            if (session->protocol.chain.slot == session->protocol.active_slot)
                session->chain_waiting = 0;
            break;

        default:
            break;
    }
}

void openrig_session_tick(OpenRigSession* session, uint32_t now_ms, OpenRigSendFn send, void* context)
{
    uint8_t payload[5 + sizeof(controller_name) - 1];

    if (!session->protocol.hello_received)
    {
        if (!session->hello_sent || ((now_ms - session->hello_sent_ms) >= OPENRIG_SESSION_HELLO_RETRY_MS))
        {
            payload[0] = OPENRIG_PROTOCOL_MAJOR;
            payload[1] = OPENRIG_PROTOCOL_MINOR;
            payload[2] = OPENRIG_CONTROLLER_ROLE;
            payload[3] = 0;
            payload[4] = sizeof(controller_name) - 1;
            memcpy(&payload[5], controller_name, sizeof(controller_name) - 1);

            if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_HELLO,
                                     payload, sizeof(payload)) == 0)
            {
                if (!session->hello_sent)
                    session->hello_status = OPENRIG_HELLO_WAITING;
                session->hello_sent = 1;
                session->hello_sent_ms = now_ms;
            }
        }
        else if ((now_ms - session->hello_sent_ms) >= OPENRIG_SESSION_HELLO_TIMEOUT_MS)
        {
            session->hello_status = OPENRIG_HELLO_TIMEOUT;
        }
        return;
    }

    if (!session->protocol.compatible)
        return;

    if (!session->presets_requested)
    {
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_PRESETS_GET, NULL, 0) == 0)
            session->presets_requested = 1;
    }

    if (session->select_pending)
    {
        payload[0] = session->select_slot;
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_SELECT_PRESET, payload, 1) == 0)
            session->select_pending = 0;
    }

    if (session->looper_queue_count > 0)
    {
        const uint8_t* command = session->looper_queue[session->looper_queue_head];
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_LOOPER, command, 3) == 0)
        {
            session->looper_queue_head = (uint8_t)((session->looper_queue_head + 1) %
                                                   OPENRIG_SESSION_LOOPER_QUEUE_LENGTH);
            session->looper_queue_count--;
        }
    }

    if (session->blocks_get_pending)
    {
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_BLOCKS_GET, NULL, 0) == 0)
            session->blocks_get_pending = 0;
    }
    if (session->params_get_pending)
    {
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_PARAMS_GET, NULL, 0) == 0)
            session->params_get_pending = 0;
    }

    if (session->chain_get_pending)
    {
        if ((!session->chain_tx_valid ||
             ((now_ms - session->chain_last_tx_ms) >= OPENRIG_SESSION_CHAIN_INTERVAL_MS)) &&
            (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_CHAIN_GET, NULL, 0) == 0))
        {
            session->chain_get_pending = 0;
            session->chain_tx_valid = 1;
            session->chain_last_tx_ms = now_ms;
        }
    }
    else if (session->chain_waiting &&
             ((now_ms - session->chain_last_tx_ms) >= OPENRIG_SESSION_CHAIN_TIMEOUT_MS))
    {
        // No usable reply; the UI falls back to the linear chain from BLOCKS.
        session->chain_waiting = 0;
    }

    if (session->tuner_change_pending)
    {
        payload[0] = OPENRIG_TUNER_PARAMETER_ID;
        payload[1] = session->tuner_on ? 127 : 0;
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_SET_PARAM, payload, 2) == 0)
        {
            session->tuner_change_pending = 0;
            session->subscribe_pending = 1;
        }
    }

    if (session->subscribe_pending ||
        ((openrig_session_streams(session) != 0) &&
         ((now_ms - session->last_tx_ms) >= OPENRIG_SESSION_KEEPALIVE_MS)))
    {
        payload[0] = openrig_session_streams(session);
        if (openrig_session_send(session, now_ms, send, context, OPENRIG_CMD_SUBSCRIBE, payload, 1) == 0)
            session->subscribe_pending = 0;
    }

    openrig_session_send_pending_edit(session, now_ms, send, context);
}

void openrig_session_step_preset(OpenRigSession* session, int delta)
{
    uint8_t current;
    uint8_t known = session->protocol.preset_count > 0;

    if (!openrig_session_ready(session) || (delta == 0))
        return;

    current = session->select_pending ? session->select_slot : session->protocol.active_slot;
    if (current >= OPENRIG_PRESET_COUNT)
        current = 0;

    for (uint8_t attempts = 0; attempts < OPENRIG_PRESET_COUNT; attempts++)
    {
        int next = (int)current + ((delta > 0) ? 1 : -1);
        if (next < 0)
            next += OPENRIG_PRESET_COUNT;
        else if (next >= OPENRIG_PRESET_COUNT)
            next -= OPENRIG_PRESET_COUNT;
        current = (uint8_t)next;

        if (!known || ((session->protocol.preset[current].flags & 1U) != 0))
        {
            if (current == session->protocol.active_slot && !session->select_pending)
                return;

            // Controller actions are not echoed, so reflect the selection locally.
            openrig_session_clear_pending_edits(session);
            session->protocol.blocks_known = 0;
            session->protocol.parameters_known = 0;
            session->protocol.active_slot = current;
            session->select_slot = current;
            session->select_pending = 1;
            return;
        }
    }
}

void openrig_session_select_preset(OpenRigSession* session, uint8_t slot)
{
    if (!openrig_session_ready(session) || (slot >= OPENRIG_PRESET_COUNT))
        return;
    if (session->protocol.preset_count > 0 &&
        ((session->protocol.preset[slot].flags & 1U) == 0))
        return;
    if ((slot == session->protocol.active_slot) && !session->select_pending)
        return;

    openrig_session_clear_pending_edits(session);
    session->protocol.blocks_known = 0;
    session->protocol.parameters_known = 0;
    session->protocol.active_slot = slot;
    session->select_slot = slot;
    session->select_pending = 1;
}

void openrig_session_request_blocks(OpenRigSession* session)
{
    if (openrig_session_ready(session) && (session->protocol.features & OPENRIG_FEATURE_BLOCKS))
        session->blocks_get_pending = 1;
}

void openrig_session_request_parameters(OpenRigSession* session)
{
    if (openrig_session_ready(session))
        session->params_get_pending = 1;
}

void openrig_session_set_parameter(OpenRigSession* session, uint8_t parameter, uint8_t value)
{
    if (!openrig_session_ready(session) || (parameter < OPENRIG_FIRST_PARAMETER_ID) ||
        (parameter > OPENRIG_LAST_PARAMETER_ID) || (value > 127))
        return;

    session->protocol.parameters[parameter] = value;
    session->protocol.parameter_valid[parameter] = 1;
    session->parameter_value[parameter] = value;
    session->parameter_pending[parameter] = 1;
}

void openrig_session_set_block_enabled(OpenRigSession* session, uint8_t block, uint8_t enabled)
{
    if (!openrig_session_ready(session) || (block >= OPENRIG_BLOCK_COUNT) ||
        !session->protocol.blocks_known)
        return;

    enabled = enabled ? 1 : 0;
    if (enabled)
        session->protocol.block[block].flags |= 1U;
    else
        session->protocol.block[block].flags &= (uint8_t)~1U;
    session->block_enable_value[block] = enabled;
    session->block_enable_pending[block] = 1;
}

void openrig_session_toggle_block_enabled(OpenRigSession* session, uint8_t block)
{
    uint8_t enabled;

    if (!openrig_session_ready(session) || (block >= OPENRIG_BLOCK_COUNT) ||
        !session->protocol.blocks_known)
        return;

    enabled = ((session->protocol.block[block].flags & 1U) == 0);
    openrig_session_set_block_enabled(session, block, enabled);
}

void openrig_session_set_block_parameter(OpenRigSession* session, uint8_t block, uint8_t index,
                                          uint8_t value)
{
    if (!openrig_session_ready(session) || (block >= OPENRIG_BLOCK_COUNT) ||
        (index >= OPENRIG_BLOCK_PARAMETER_COUNT) || (value > 127) ||
        !session->protocol.blocks_known)
        return;

    session->protocol.block[block].parameter[index] = value;
    session->block_parameter_value[block][index] = value;
    session->block_parameter_pending[block][index] = 1;
}

void openrig_session_set_tuner(OpenRigSession* session, uint8_t enabled)
{
    if (!openrig_session_ready(session))
        return;

    enabled = enabled ? 1 : 0;
    if (enabled == session->tuner_on && !session->tuner_change_pending)
        return;

    session->tuner_on = enabled;
    session->tuner_change_pending = 1;
    if (!enabled)
        session->protocol.tuner_active = 0;
}

uint8_t openrig_session_toggle_category(OpenRigSession* session, uint8_t category)
{
    uint8_t block;

    if (!openrig_session_ready(session) || !session->protocol.blocks_known)
        return OPENRIG_BLOCK_COUNT;

    block = openrig_protocol_find_category_block(session->protocol.block, session->protocol.chain_order,
                                                 category);
    if (block < OPENRIG_BLOCK_COUNT)
        openrig_session_toggle_block_enabled(session, block);
    return block;
}

static uint8_t openrig_session_looper_ready(const OpenRigSession* session)
{
    return openrig_session_ready(session) && ((session->protocol.features & OPENRIG_FEATURE_LOOPER) != 0);
}

void openrig_session_set_looper_stream(OpenRigSession* session, uint8_t enabled)
{
    if (!openrig_session_looper_ready(session))
        return;

    enabled = enabled ? 1 : 0;
    if (enabled != session->looper_subscribed)
    {
        session->looper_subscribed = enabled;
        session->subscribe_pending = 1;
    }
    // The stream only runs once the looper's memory is ready; this answers either way.
    if (enabled)
        openrig_session_looper(session, OPENRIG_LOOPER_REQUEST_STATE, 0, 0);
}

void openrig_session_looper(OpenRigSession* session, uint8_t op, uint8_t loop, uint8_t value)
{
    uint8_t* command;

    if (!openrig_session_looper_ready(session) || (op == 0) || (op > 127) || (loop > 127) ||
        (value > 127) || (session->looper_queue_count >= OPENRIG_SESSION_LOOPER_QUEUE_LENGTH))
        return;

    command = session->looper_queue[(session->looper_queue_head + session->looper_queue_count) %
                                    OPENRIG_SESSION_LOOPER_QUEUE_LENGTH];
    command[0] = op;
    command[1] = loop;
    command[2] = value;
    session->looper_queue_count++;

    // The pedal answers with LOOPER_STATE; reflect the selection now so quick presses step on.
    if ((op == OPENRIG_LOOPER_SELECT) && (loop <= OPENRIG_LOOP_ALL))
        session->protocol.looper.selected = loop;
}

void openrig_session_looper_select_next(OpenRigSession* session)
{
    uint8_t next = 0;

    if (session->protocol.looper_known)
        next = (uint8_t)((session->protocol.looper.selected + 1) % (OPENRIG_LOOP_ALL + 1));
    openrig_session_looper(session, OPENRIG_LOOPER_SELECT, next, 0);
}

uint8_t openrig_tap_tempo(OpenRigTapTempo* tap, uint32_t now_ms)
{
    uint32_t total = 0;
    uint32_t gaps = 0;
    uint32_t bpm;

    if ((tap->count > OPENRIG_TAP_COUNT) ||
        ((tap->count > 0) && ((uint32_t)(now_ms - tap->time_ms[tap->count - 1]) > OPENRIG_TAP_RESET_MS)))
        tap->count = 0;
    if (tap->count == OPENRIG_TAP_COUNT)
    {
        memmove(&tap->time_ms[0], &tap->time_ms[1], (OPENRIG_TAP_COUNT - 1) * sizeof(tap->time_ms[0]));
        tap->count--;
    }
    tap->time_ms[tap->count++] = now_ms;

    for (uint8_t index = 1; index < tap->count; index++)
    {
        uint32_t gap = tap->time_ms[index] - tap->time_ms[index - 1];

        if ((gap > OPENRIG_TAP_MIN_GAP_MS) && (gap < OPENRIG_TAP_RESET_MS))
        {
            total += gap;
            gaps++;
        }
    }
    if (gaps == 0)
        return tap->bpm;

    bpm = ((60000U * gaps) + (total / 2U)) / total;
    if (bpm < OPENRIG_TAP_MIN_BPM)
        bpm = OPENRIG_TAP_MIN_BPM;
    if (bpm > OPENRIG_TAP_MAX_BPM)
        bpm = OPENRIG_TAP_MAX_BPM;
    tap->bpm = (uint8_t)bpm;
    return tap->bpm;
}
