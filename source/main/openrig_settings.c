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

#include "openrig_settings.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"

// Kept apart from Builty's "storage" namespace so neither can disturb the other.
#define OPENRIG_SETTINGS_NAMESPACE          "openrig"
#define OPENRIG_SETTINGS_KEY_FOLLOW         "follow_screen"
#define OPENRIG_SETTINGS_KEY_STAGE_STYLE    "stage_style"

static const char* TAG = "openrig_settings";

static volatile uint8_t switch_follows_screen = 1;
static volatile uint8_t stage_style = OPENRIG_STAGE_PEDALS;
static volatile uint8_t footswitch_layout = OPENRIG_FOOTSWITCH_MAPPED;

static void openrig_settings_save(const char* key, uint8_t value)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(OPENRIG_SETTINGS_NAMESPACE, NVS_READWRITE, &handle);

    if (result == ESP_OK)
    {
        result = nvs_set_u8(handle, key, value);
        if (result == ESP_OK)
            result = nvs_commit(handle);
        nvs_close(handle);
    }
    if (result != ESP_OK)
        ESP_LOGE(TAG, "Saving %s failed: %s", key, esp_err_to_name(result));
}

void openrig_settings_init(void)
{
    nvs_handle_t handle;
    uint8_t value;

    // Nothing saved yet on first boot: keep the defaults.
    if (nvs_open(OPENRIG_SETTINGS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
        return;

    if (nvs_get_u8(handle, OPENRIG_SETTINGS_KEY_FOLLOW, &value) == ESP_OK)
        switch_follows_screen = value ? 1 : 0;
    if ((nvs_get_u8(handle, OPENRIG_SETTINGS_KEY_STAGE_STYLE, &value) == ESP_OK) &&
        (value < OPENRIG_STAGE_STYLE_COUNT))
        stage_style = value;
    nvs_close(handle);
}

uint8_t openrig_settings_switch_follows_screen(void)
{
    return switch_follows_screen;
}

void openrig_settings_set_switch_follows_screen(uint8_t enabled)
{
    enabled = enabled ? 1 : 0;
    if (switch_follows_screen == enabled)
        return;

    switch_follows_screen = enabled;
    openrig_settings_save(OPENRIG_SETTINGS_KEY_FOLLOW, enabled);
}

uint8_t openrig_settings_stage_style(void)
{
    return stage_style;
}

void openrig_settings_set_stage_style(uint8_t style)
{
    if ((style >= OPENRIG_STAGE_STYLE_COUNT) || (stage_style == style))
        return;

    stage_style = style;
    openrig_settings_save(OPENRIG_SETTINGS_KEY_STAGE_STYLE, style);
}

uint8_t openrig_settings_footswitch_layout(void)
{
    return footswitch_layout;
}

void openrig_settings_set_footswitch_layout(uint8_t layout)
{
    footswitch_layout = layout;
}

size_t openrig_settings_load_blob(const char* key, void* data, size_t length)
{
    nvs_handle_t handle;
    size_t stored = 0;
    uint8_t buffer[64];

    if (nvs_open(OPENRIG_SETTINGS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
        return 0;
    // An older, shorter blob loads into the start; a newer, longer one is cut.
    if ((nvs_get_blob(handle, key, NULL, &stored) != ESP_OK) || (stored == 0) || (stored > sizeof(buffer)) ||
        (nvs_get_blob(handle, key, buffer, &stored) != ESP_OK))
        stored = 0;
    nvs_close(handle);

    if (stored > length)
        stored = length;
    memcpy(data, buffer, stored);
    return stored;
}

void openrig_settings_save_blob(const char* key, const void* data, size_t length)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(OPENRIG_SETTINGS_NAMESPACE, NVS_READWRITE, &handle);

    if (result == ESP_OK)
    {
        result = nvs_set_blob(handle, key, data, length);
        if (result == ESP_OK)
            result = nvs_commit(handle);
        nvs_close(handle);
    }
    if (result != ESP_OK)
        ESP_LOGE(TAG, "Saving %s failed: %s", key, esp_err_to_name(result));
}
