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

#ifndef _OPENRIG_SETTINGS_H
#define _OPENRIG_SETTINGS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What FS1 / FS2 do; set by the UI for the screen on show.
enum OpenRigFootswitchLayout
{
    OPENRIG_FOOTSWITCH_MAPPED,      // the actions of the Buttons page
    OPENRIG_FOOTSWITCH_LOOPER,      // press: FS1 next loop / FS2 stop all loops; holds as mapped
};

// Loads the saved settings (NVS namespace "openrig"); defaults when none are stored.
void openrig_settings_init(void);

// On: the ToneX One footswitch mode follows the screen (saved in NVS).
uint8_t openrig_settings_switch_follows_screen(void);
void openrig_settings_set_switch_follows_screen(uint8_t enabled);

// What Stage shows under the preset and tone bars (saved in NVS).
enum OpenRigStageStyle
{
    OPENRIG_STAGE_PEDALS,       // a tile per effect: tap on / off, hold to edit
    OPENRIG_STAGE_CHAIN,        // the signal chain, with the parallel paths of split presets
    OPENRIG_STAGE_BIG,          // nothing: a bigger preset and tone bars
    OPENRIG_STAGE_STYLE_COUNT
};

uint8_t openrig_settings_stage_style(void);
void openrig_settings_set_stage_style(uint8_t style);

// Runtime only; read by the footswitch task.
uint8_t openrig_settings_footswitch_layout(void);
void openrig_settings_set_footswitch_layout(uint8_t layout);

// For modules that keep their own settings in the same namespace. Load copies at most "length"
// bytes and returns how many were stored (0 when none).
size_t openrig_settings_load_blob(const char* key, void* data, size_t length);
void openrig_settings_save_blob(const char* key, const void* data, size_t length);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
