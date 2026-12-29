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

#ifndef _OPENRIG_PROTOCOL_H
#define _OPENRIG_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OPENRIG_MANUFACTURER_NONCOMMERCIAL   0x7D
#define OPENRIG_MANUFACTURER_ID_1           0x4E
#define OPENRIG_MANUFACTURER_ID_2           0x32

#define OPENRIG_PROTOCOL_MAJOR               1
#define OPENRIG_PROTOCOL_MINOR               0
#define OPENRIG_CONTROLLER_ROLE             0

#define OPENRIG_PRESET_COUNT                 16
#define OPENRIG_PRESET_NAME_LENGTH           20
#define OPENRIG_BLOCK_COUNT                 14
#define OPENRIG_BLOCK_PARAMETER_COUNT       4
#define OPENRIG_FIRST_PARAMETER_ID          14
#define OPENRIG_LAST_PARAMETER_ID           44
#define OPENRIG_PARAMETER_COUNT             (OPENRIG_LAST_PARAMETER_ID + 1)
#define OPENRIG_MAX_SYSEX_LENGTH            512
#define OPENRIG_LOOP_COUNT                  3
// LOOPER loop argument / LOOPER_STATE selection for "all loops".
#define OPENRIG_LOOP_ALL                    3

enum OpenRigHostCommand
{
    OPENRIG_CMD_LOOPER = 0x0B,
    OPENRIG_CMD_SET_PARAM = 0x26,
    OPENRIG_CMD_SELECT_PRESET = 0x27,
    OPENRIG_CMD_HELLO = 0x28,
    OPENRIG_CMD_SUBSCRIBE = 0x29,
    OPENRIG_CMD_PRESETS_GET = 0x2A,
    OPENRIG_CMD_BLOCKS_GET = 0x2C,
    OPENRIG_CMD_PARAMS_GET = 0x2D,
    OPENRIG_CMD_BLOCK_SET_PARAM = 0x30,
    OPENRIG_CMD_BLOCK_SET_ENABLE = 0x31,
    OPENRIG_CMD_CHAIN_GET = 0x50,
};

enum OpenRigPedalCommand
{
    OPENRIG_CMD_TUNER = 0x49,
    OPENRIG_CMD_CHAIN = 0x4F,
    OPENRIG_CMD_LOOPER_STATE = 0x5C,
    OPENRIG_CMD_PARAM = 0x5D,
    OPENRIG_CMD_PRESET = 0x5E,
    OPENRIG_CMD_ERROR = 0x5F,
    OPENRIG_CMD_HELLO_REPLY = 0x65,
    OPENRIG_CMD_PRESETS = 0x66,
    OPENRIG_CMD_BLOCKS = 0x70,
    OPENRIG_CMD_BLOCK = 0x71,
    OPENRIG_CMD_PARAMS = 0x77,
};

enum OpenRigFeature
{
    OPENRIG_FEATURE_LOOPER = 1U << 0,
    OPENRIG_FEATURE_TUNER = 1U << 1,
    OPENRIG_FEATURE_METERS = 1U << 2,
    OPENRIG_FEATURE_PRESET_NAMES = 1U << 3,
    OPENRIG_FEATURE_BLOCKS = 1U << 4,
    OPENRIG_FEATURE_CHAIN = 1U << 5,
};

enum OpenRigLane
{
    OPENRIG_LANE_PRE,
    OPENRIG_LANE_A,
    OPENRIG_LANE_B,
    OPENRIG_LANE_POST,
    OPENRIG_LANE_COUNT
};

enum OpenRigStream
{
    OPENRIG_STREAM_TUNER = 1U << 0,
    OPENRIG_STREAM_METERS = 1U << 1,
    OPENRIG_STREAM_LOOPER = 1U << 2,
};

// Public LOOPER (0x0B) operations used by the controller (sysex-protocol.md 4.7).
enum OpenRigLooperOp
{
    OPENRIG_LOOPER_SELECT = 1,
    OPENRIG_LOOPER_TAP_SELECTED = 2,
    OPENRIG_LOOPER_STOP_ALL = 4,
    OPENRIG_LOOPER_REQUEST_STATE = 6,
    OPENRIG_LOOPER_TAP = 9,
    OPENRIG_LOOPER_CLEAR = 10,
};

enum OpenRigLoopState
{
    OPENRIG_LOOP_EMPTY,
    OPENRIG_LOOP_RECORDING,
    OPENRIG_LOOP_PLAYING,
    OPENRIG_LOOP_MUTED,
};

enum OpenRigParseResult
{
    OPENRIG_PARSE_OK,
    OPENRIG_PARSE_IGNORED,
    OPENRIG_PARSE_TRUNCATED,
    OPENRIG_PARSE_INVALID,
};

typedef struct
{
    uint8_t flags;
    char name[OPENRIG_PRESET_NAME_LENGTH];
} OpenRigPreset;

typedef struct
{
    uint8_t id;
    uint8_t flags;
    uint8_t category;
    uint8_t model;
    uint8_t parameter[OPENRIG_BLOCK_PARAMETER_COUNT];
} OpenRigBlock;

// CHAIN 0x4F routing. lane[] is indexed by block id; the split fields are raw 0..127 values.
typedef struct
{
    uint8_t slot;
    uint8_t order[OPENRIG_BLOCK_COUNT];
    uint8_t lane[OPENRIG_BLOCK_COUNT];
    uint8_t split_enabled;
    uint8_t split_type;
    uint8_t crossover;
    uint8_t level_a;
    uint8_t level_b;
    uint8_t pan_a;
    uint8_t pan_b;
    uint8_t split_flags;
    uint8_t blend;
} OpenRigChain;

typedef struct
{
    uint8_t state;
    uint8_t level;
    uint16_t length_tenths;
} OpenRigLoop;

// Public part of LOOPER_STATE 0x5C; the private bytes after it are not read.
typedef struct
{
    uint8_t selected;
    uint8_t memory_percent;
    // 1 after "stop all": the next press restarts the loops together from the top.
    uint8_t restart;
    OpenRigLoop loop[OPENRIG_LOOP_COUNT];
} OpenRigLooper;

typedef struct
{
    uint8_t hello_received;
    uint8_t compatible;
    uint8_t protocol_major;
    uint8_t protocol_minor;
    uint8_t role;
    uint8_t firmware_major;
    uint8_t firmware_minor;
    uint8_t firmware_patch;
    uint8_t slots;
    uint8_t active_slot;
    uint8_t block_count;
    uint16_t features;
    uint8_t installed;

    OpenRigPreset preset[OPENRIG_PRESET_COUNT];
    uint8_t preset_count;
    uint8_t presets_known;
    OpenRigBlock block[OPENRIG_BLOCK_COUNT];
    uint8_t chain_order[OPENRIG_BLOCK_COUNT];
    uint8_t blocks_known;
    OpenRigChain chain;
    uint8_t chain_known;
    uint8_t parameters[OPENRIG_PARAMETER_COUNT];
    uint8_t parameter_valid[OPENRIG_PARAMETER_COUNT];
    uint8_t parameters_known;

    uint8_t tuner_active;
    uint8_t tuner_note;
    int8_t tuner_cents;
    uint8_t tuner_locked;

    OpenRigLooper looper;
    uint8_t looper_known;

    uint8_t error_command;
    uint8_t error_code;
    uint32_t parse_error_count;
    uint32_t sysex_count;
} OpenRigProtocolState;

typedef struct
{
    uint8_t buffer[OPENRIG_MAX_SYSEX_LENGTH];
    size_t length;
    uint8_t receiving;
    uint32_t overflow_count;
} OpenRigSysexReassembler;

typedef void (*OpenRigSysexCallback)(const uint8_t* message, size_t length, void* context);

void openrig_protocol_state_init(OpenRigProtocolState* state);
void openrig_reassembler_init(OpenRigSysexReassembler* reassembler);
uint32_t openrig_reassembler_feed(OpenRigSysexReassembler* reassembler, const uint8_t* usb_data,
                                   size_t usb_length, OpenRigSysexCallback callback, void* context);
enum OpenRigParseResult openrig_protocol_parse(OpenRigProtocolState* state, const uint8_t* message,
                                               size_t length);

// First block of the category in chain order, or OPENRIG_BLOCK_COUNT when the preset has none.
uint8_t openrig_protocol_find_category_block(const OpenRigBlock block[OPENRIG_BLOCK_COUNT],
                                             const uint8_t order[OPENRIG_BLOCK_COUNT], uint8_t category);

size_t openrig_protocol_build_sysex(uint8_t* output, size_t output_size, uint8_t command,
                                    const uint8_t* payload, size_t payload_length);
size_t openrig_protocol_encode_usb_midi(uint8_t* output, size_t output_size,
                                        const uint8_t* sysex, size_t sysex_length);

// A MIDI 1.0 byte stream, as from a TRS / DIN input: follows running status, ignores realtime
// bytes wherever they fall, keeps a message split across reads, and skips SysEx and system
// common messages. Each complete channel message is passed to the callback (data2 is 0 for
// program change and channel pressure).
typedef struct
{
    uint8_t status;
    uint8_t data[2];
    uint8_t count;
} OpenRigMidiParser;

typedef void (*OpenRigMidiCallback)(uint8_t status, uint8_t data1, uint8_t data2, void* context);

void openrig_midi_parser_init(OpenRigMidiParser* parser);
void openrig_midi_parser_feed(OpenRigMidiParser* parser, const uint8_t* data, size_t length,
                              OpenRigMidiCallback callback, void* context);

// Channel messages waiting to go to the pedal as USB-MIDI events, oldest first.
#define OPENRIG_MIDI_QUEUE_LENGTH            32

typedef struct
{
    uint8_t message[OPENRIG_MIDI_QUEUE_LENGTH][3];
    uint8_t head;
    uint8_t count;
} OpenRigMidiQueue;

void openrig_midi_queue_init(OpenRigMidiQueue* queue);
uint8_t openrig_midi_queue_space(const OpenRigMidiQueue* queue);
// Returns 0 when the message is not a channel message or doesn't fit. With "merge", a full
// queue gives the new value to the newest waiting message of the same kind (the same
// controller for a control change), so a fast pedal sweep still ends on its last value.
uint8_t openrig_midi_queue_push(OpenRigMidiQueue* queue, uint8_t status, uint8_t data1, uint8_t data2,
                                uint8_t merge);
// Takes the oldest message as a USB-MIDI event packet (cable 0); returns 0 when empty.
uint8_t openrig_midi_queue_pop_usb(OpenRigMidiQueue* queue, uint8_t packet[4]);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
