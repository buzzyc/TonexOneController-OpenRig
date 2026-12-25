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

#include "openrig_usb.h"

#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/semphr.h"
#include "usb/midi_host.h"

#define OPENRIG_USB_TX_BUFFER_SIZE           64
#define OPENRIG_USB_ENCODED_BUFFER_SIZE      128
#define OPENRIG_USB_CC_QUEUE_LENGTH          8

static const char *TAG = "openrig_usb";

static midi_dev_hdl_t midi_device;
static QueueHandle_t input_queue;
static SemaphoreHandle_t state_mutex;
static OpenRigSession session;
static OpenRigSysexReassembler reassembler;
static uint8_t connected;
static uint32_t transport_error_count;
// Control changes for the pedal's own MIDI map, sent from the USB task in order.
static uint8_t cc_queue[OPENRIG_USB_CC_QUEUE_LENGTH][2];
static uint8_t cc_queue_head;
static uint8_t cc_queue_count;
static OpenRigTapTempo tap_tempo;
static uint32_t tap_count;
static uint32_t tap_time_ms;

static uint32_t openrig_now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000U);
}

static int openrig_usb_send(uint8_t command, const uint8_t* payload, size_t length, void* context)
{
    uint8_t sysex[OPENRIG_USB_TX_BUFFER_SIZE];
    uint8_t usb[OPENRIG_USB_ENCODED_BUFFER_SIZE];
    size_t sysex_length;
    size_t usb_length;
    esp_err_t result;

    (void)context;
    if (!connected || (midi_device == NULL))
        return -1;

    sysex_length = openrig_protocol_build_sysex(sysex, sizeof(sysex), command, payload, length);
    if (sysex_length == 0)
        return -1;
    usb_length = openrig_protocol_encode_usb_midi(usb, sizeof(usb), sysex, sysex_length);
    if (usb_length == 0)
        return -1;

    result = midi_host_data_tx_blocking(midi_device, usb, usb_length, 50);
    if (result != ESP_OK)
    {
        transport_error_count++;
        ESP_LOGE(TAG, "MIDI transmit failed: %s", esp_err_to_name(result));
        return -1;
    }
    return 0;
}

static void openrig_usb_flush_cc(void)
{
    uint8_t packet[4];
    esp_err_t result;

    while (cc_queue_count > 0)
    {
        // USB-MIDI event: cable 0, CIN 0x0B (control change), channel 1.
        packet[0] = 0x0B;
        packet[1] = 0xB0;
        packet[2] = cc_queue[cc_queue_head][0];
        packet[3] = cc_queue[cc_queue_head][1];
        cc_queue_head = (uint8_t)((cc_queue_head + 1) % OPENRIG_USB_CC_QUEUE_LENGTH);
        cc_queue_count--;

        result = midi_host_data_tx_blocking(midi_device, packet, sizeof(packet), 50);
        if (result != ESP_OK)
        {
            transport_error_count++;
            ESP_LOGE(TAG, "MIDI CC transmit failed: %s", esp_err_to_name(result));
        }
        else
        {
            session.sent_count++;
        }
    }
}

static void openrig_message_callback(const uint8_t* message, size_t length, void* context)
{
    (void)context;

    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    openrig_session_on_message(&session, message, length);
    xSemaphoreGive(state_mutex);
}

static bool openrig_rx_callback(const uint8_t* data, size_t data_length, void* context)
{
    (void)context;
    openrig_reassembler_feed(&reassembler, data, data_length, openrig_message_callback, NULL);
    return true;
}

static void openrig_drain_queue(void)
{
    tUSBMessage message;

    // Proof of concept: only the onboard footswitches drive the pedal. Requests from
    // TRS MIDI, Wi-Fi config or the Builty control task are discarded, not forwarded.
    while ((input_queue != NULL) && (xQueueReceive(input_queue, &message, 0) == pdPASS))
    {
    }
}

void openrig_usb_init(class_driver_t* driver_obj, uint16_t vendor_id, uint16_t product_id,
                      uint16_t interface_index, QueueHandle_t comms_queue)
{
    (void)driver_obj;
    midi_host_device_config_t device_config =
    {
        .connection_timeout_ms = 1000,
        .out_buffer_size = 256,
        .in_buffer_size = 512,
        .user_arg = NULL,
        .event_cb = NULL,
        .data_cb = openrig_rx_callback
    };

    if (state_mutex == NULL)
        state_mutex = xSemaphoreCreateMutex();
    if (state_mutex == NULL)
    {
        ESP_LOGE(TAG, "State mutex allocation failed");
        return;
    }

    xSemaphoreTake(state_mutex, portMAX_DELAY);
    openrig_session_init(&session);
    openrig_reassembler_init(&reassembler);
    transport_error_count = 0;
    cc_queue_head = 0;
    cc_queue_count = 0;
    xSemaphoreGive(state_mutex);
    input_queue = comms_queue;

    if (!midi_host_is_installed())
        ESP_ERROR_CHECK(midi_host_install(NULL));

    if (midi_host_open(vendor_id, product_id, interface_index, &device_config, &midi_device) != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to open OpenRig MIDI interface");
        midi_device = NULL;
        return;
    }

    connected = 1;
}

void openrig_usb_deinit(void)
{
    connected = 0;
    if (midi_device != NULL)
        midi_host_close(midi_device);
    midi_device = NULL;

    if (state_mutex != NULL)
    {
        xSemaphoreTake(state_mutex, portMAX_DELAY);
        openrig_session_init(&session);
        xSemaphoreGive(state_mutex);
    }
}

void openrig_usb_handle(class_driver_t* driver_obj)
{
    (void)driver_obj;
    openrig_drain_queue();

    if (!connected || (state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(25)) != pdTRUE))
        return;
    if (midi_device != NULL)
        openrig_usb_flush_cc();
    openrig_session_tick(&session, openrig_now_ms(), openrig_usb_send, NULL);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_step_preset(int delta)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_step_preset(&session, delta);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_select_preset(uint8_t slot)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_select_preset(&session, slot);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_request_blocks(void)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_request_blocks(&session);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_request_parameters(void)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_request_parameters(&session);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_set_parameter(uint8_t parameter, uint8_t value)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_set_parameter(&session, parameter, value);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_toggle_parameter(uint8_t parameter, uint8_t on_value, uint8_t on_threshold)
{
    if ((parameter >= OPENRIG_PARAMETER_COUNT) || (state_mutex == NULL) ||
        (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected && session.protocol.parameter_valid[parameter])
    {
        openrig_session_set_parameter(&session, parameter,
                                      (session.protocol.parameters[parameter] >= on_threshold) ? 0 : on_value);
    }
    xSemaphoreGive(state_mutex);
}

void openrig_usb_send_cc(uint8_t controller, uint8_t value)
{
    uint8_t tail;

    if ((controller > 127) || (value > 127) || (state_mutex == NULL) ||
        (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected && openrig_session_ready(&session) && (cc_queue_count < OPENRIG_USB_CC_QUEUE_LENGTH))
    {
        tail = (uint8_t)((cc_queue_head + cc_queue_count) % OPENRIG_USB_CC_QUEUE_LENGTH);
        cc_queue[tail][0] = controller;
        cc_queue[tail][1] = value;
        cc_queue_count++;
    }
    xSemaphoreGive(state_mutex);
}

void openrig_usb_tap_tempo(uint8_t controller)
{
    uint32_t now = openrig_now_ms();

    if ((controller > 127) || (state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected && openrig_session_ready(&session) && ((cc_queue_count + 2) <= OPENRIG_USB_CC_QUEUE_LENGTH))
    {
        for (uint8_t index = 0; index < 2; index++)
        {
            uint8_t tail = (uint8_t)((cc_queue_head + cc_queue_count) % OPENRIG_USB_CC_QUEUE_LENGTH);

            cc_queue[tail][0] = controller;
            cc_queue[tail][1] = index ? 0 : 127;
            cc_queue_count++;
        }
        (void)openrig_tap_tempo(&tap_tempo, now);
        tap_count++;
        tap_time_ms = now;
    }
    xSemaphoreGive(state_mutex);
}

void openrig_usb_set_block_enabled(uint8_t block, uint8_t enabled)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_set_block_enabled(&session, block, enabled);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_toggle_block_enabled(uint8_t block)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_toggle_block_enabled(&session, block);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_set_block_parameter(uint8_t block, uint8_t index, uint8_t value)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_set_block_parameter(&session, block, index, value);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_set_tuner(uint8_t enabled)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_set_tuner(&session, enabled);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_toggle_tuner(void)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_set_tuner(&session, !session.tuner_on);
    xSemaphoreGive(state_mutex);
}

uint8_t openrig_usb_tuner_on(void)
{
    uint8_t on = 0;

    if ((state_mutex != NULL) && (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(20)) == pdTRUE))
    {
        on = connected && session.tuner_on;
        xSemaphoreGive(state_mutex);
    }
    return on;
}

void openrig_usb_toggle_category(uint8_t category)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        (void)openrig_session_toggle_category(&session, category);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_set_looper_stream(uint8_t enabled)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_set_looper_stream(&session, enabled);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_looper(uint8_t op, uint8_t loop, uint8_t value)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_looper(&session, op, loop, value);
    xSemaphoreGive(state_mutex);
}

void openrig_usb_looper_select_next(void)
{
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(100)) != pdTRUE))
        return;
    if (connected)
        openrig_session_looper_select_next(&session);
    xSemaphoreGive(state_mutex);
}

uint8_t openrig_usb_get_status(OpenRigStatus* status)
{
    const OpenRigProtocolState* protocol = &session.protocol;

    memset(status, 0, sizeof(*status));
    if ((state_mutex == NULL) || (xSemaphoreTake(state_mutex, pdMS_TO_TICKS(20)) != pdTRUE))
        return 0;

    status->connected = connected;
    status->hello_status = session.hello_status;
    status->firmware_major = protocol->firmware_major;
    status->firmware_minor = protocol->firmware_minor;
    status->firmware_patch = protocol->firmware_patch;
    status->active_slot = protocol->active_slot;
    status->presets_known = protocol->presets_known;
    status->blocks_known = protocol->blocks_known;
    status->parameters_known = protocol->parameters_known;
    memcpy(status->preset, protocol->preset, sizeof(status->preset));
    memcpy(status->block, protocol->block, sizeof(status->block));
    memcpy(status->chain_order, protocol->chain_order, sizeof(status->chain_order));
    status->chain_supported = (protocol->features & OPENRIG_FEATURE_CHAIN) != 0;
    status->chain_known = protocol->chain_known;
    status->chain_loading = openrig_session_chain_loading(&session);
    status->chain = protocol->chain;
    memcpy(status->parameters, protocol->parameters, sizeof(status->parameters));
    memcpy(status->parameter_valid, protocol->parameter_valid, sizeof(status->parameter_valid));
    if (protocol->active_slot < OPENRIG_PRESET_COUNT)
        memcpy(status->preset_name, protocol->preset[protocol->active_slot].name, sizeof(status->preset_name));
    status->tuner_on = session.tuner_on;
    status->tuner_active = protocol->tuner_active;
    status->tuner_note = protocol->tuner_note;
    status->tuner_cents = protocol->tuner_cents;
    status->tuner_locked = protocol->tuner_locked;
    status->looper_supported = (protocol->features & OPENRIG_FEATURE_LOOPER) != 0;
    status->looper_known = protocol->looper_known;
    status->looper = protocol->looper;
    status->sent_count = session.sent_count;
    status->received_count = session.received_count;
    status->transport_error_count = transport_error_count;
    status->tap_bpm = tap_tempo.bpm;
    status->tap_count = tap_count;
    status->tap_time_ms = tap_time_ms;
    xSemaphoreGive(state_mutex);
    return 1;
}
