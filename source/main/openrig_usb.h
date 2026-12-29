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

#ifndef _OPENRIG_USB_H
#define _OPENRIG_USB_H

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "usb_comms.h"
#include "openrig_protocol.h"
#include "openrig_session.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint8_t connected;
    uint8_t hello_status;
    uint8_t firmware_major;
    uint8_t firmware_minor;
    uint8_t firmware_patch;
    uint8_t active_slot;
    uint8_t presets_known;
    uint8_t blocks_known;
    uint8_t parameters_known;
    char preset_name[OPENRIG_PRESET_NAME_LENGTH];
    OpenRigPreset preset[OPENRIG_PRESET_COUNT];
    OpenRigBlock block[OPENRIG_BLOCK_COUNT];
    uint8_t chain_order[OPENRIG_BLOCK_COUNT];
    uint8_t chain_supported;
    uint8_t chain_known;
    uint8_t chain_loading;
    OpenRigChain chain;
    uint8_t parameters[OPENRIG_PARAMETER_COUNT];
    uint8_t parameter_valid[OPENRIG_PARAMETER_COUNT];
    uint8_t tuner_on;
    uint8_t tuner_active;
    uint8_t tuner_note;
    int8_t tuner_cents;
    uint8_t tuner_locked;
    uint8_t looper_supported;
    uint8_t looper_known;
    OpenRigLooper looper;
    uint32_t sent_count;
    uint32_t received_count;
    uint32_t transport_error_count;
    // Tempo counted from the controller's own tap tempo presses (0 = none yet); tap_count
    // changes with every tap sent, tap_time_ms is when the last one was sent.
    uint8_t tap_bpm;
    uint32_t tap_count;
    uint32_t tap_time_ms;
    // Channel messages from MIDI input queued for the pedal, and those dropped because the
    // queue was full.
    uint32_t midi_forward_count;
    uint32_t midi_drop_count;
} OpenRigStatus;

void openrig_usb_init(class_driver_t* driver_obj, uint16_t vendor_id, uint16_t product_id,
                      uint16_t interface_index, QueueHandle_t comms_queue);
void openrig_usb_deinit(void);
void openrig_usb_handle(class_driver_t* driver_obj);

void openrig_usb_step_preset(int delta);
void openrig_usb_select_preset(uint8_t slot);
void openrig_usb_request_blocks(void);
void openrig_usb_request_parameters(void);
void openrig_usb_set_parameter(uint8_t parameter, uint8_t value);
// Sets the parameter to 0 when it is at least on_threshold, otherwise to on_value. Nothing
// happens until the pedal has reported the parameter.
void openrig_usb_toggle_parameter(uint8_t parameter, uint8_t on_value, uint8_t on_threshold);
// Queues a control change on MIDI channel 1 for the pedal's own MIDI map (it is not part of the
// SysEx protocol, so the pedal acts on it only when the user has mapped it).
void openrig_usb_send_cc(uint8_t controller, uint8_t value);
// Queues a channel message from MIDI input for the pedal's own MIDI map, unchanged (its channel
// included). Returns 0 when no pedal session is ready or the queue is full.
uint8_t openrig_usb_forward_midi(uint8_t status, uint8_t data1, uint8_t data2);
// A tap tempo press: the control change at 127 then 0, as a momentary switch mapped to Tap Tempo
// sends, and the tap counted for the tempo shown on screen.
void openrig_usb_tap_tempo(uint8_t controller);
void openrig_usb_set_block_enabled(uint8_t block, uint8_t enabled);
void openrig_usb_toggle_block_enabled(uint8_t block);
void openrig_usb_set_block_parameter(uint8_t block, uint8_t index, uint8_t value);
void openrig_usb_set_tuner(uint8_t enabled);
void openrig_usb_toggle_tuner(void);
uint8_t openrig_usb_tuner_on(void);
void openrig_usb_toggle_category(uint8_t category);
void openrig_usb_set_looper_stream(uint8_t enabled);
void openrig_usb_looper(uint8_t op, uint8_t loop, uint8_t value);
void openrig_usb_looper_select_next(void);
uint8_t openrig_usb_get_status(OpenRigStatus* status);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
