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

#include "sdkconfig.h"

#if CONFIG_TONEX_CONTROLLER_OPENRIG_CONTROLLER

#include "openrig_ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_timer.h"
#include "lvgl.h"

#include "openrig_catalog.h"
#include "openrig_icons.h"
#include "openrig_usb.h"

LV_FONT_DECLARE(openrig_font_note);

#define OPENRIG_UI_REFRESH_MS       40
// Palette taken from the OpenRig desktop app theme (openrig-core theme.rs).
#define OPENRIG_UI_COLOR_BG         0x121418
#define OPENRIG_UI_COLOR_PANEL      0x1A1D23
#define OPENRIG_UI_COLOR_ACCENT     0x4BD7EB
#define OPENRIG_UI_COLOR_TEXT       0xE6E8EC
#define OPENRIG_UI_COLOR_MUTED      0x8A919E
#define OPENRIG_UI_COLOR_IN_TUNE    0x4CD17A
#define OPENRIG_UI_COLOR_WARN       0xF2B13C
#define OPENRIG_UI_COLOR_ERR        0xEF5B5B
#define OPENRIG_UI_COLOR_ON         0x1C3940
#define OPENRIG_UI_COLOR_OFF        0x22262E
#define OPENRIG_UI_COLOR_EMPTY      0x181A1F
#define OPENRIG_UI_COLOR_ICON_OFF   0x4A505C
#define OPENRIG_UI_COLOR_LINE       0x333843
#define OPENRIG_UI_COLOR_NAV_ACTIVE 0x2A2F39
#define OPENRIG_UI_STAGE_NAME_WIDTH 520
#define OPENRIG_UI_BLOCK_NAME_WIDTH 96
#define OPENRIG_UI_CHAIN_CHIP_WIDTH 48
#define OPENRIG_UI_CHAIN_CHIP_STEP  53
#define OPENRIG_UI_CHAIN_WIDE_WIDTH 64
#define OPENRIG_UI_CHAIN_WIDE_STEP  72
// Parallel layout: PRE/POST chips sit on the centre line, Path A above it and Path B below.
#define OPENRIG_UI_CHAIN_PANEL_Y    240
#define OPENRIG_UI_CHAIN_PANEL_H    128
#define OPENRIG_UI_CHAIN_MID_Y      64
#define OPENRIG_UI_CHAIN_ROW_A_Y    31
#define OPENRIG_UI_CHAIN_ROW_B_Y    97
#define OPENRIG_UI_CHAIN_SPLIT_CHIP 58
#define OPENRIG_UI_CHAIN_NODE_GAP   30
#define OPENRIG_UI_LANE_A_COLOR     0x4BD7EB
#define OPENRIG_UI_LANE_B_COLOR     0xF2B13C
#define OPENRIG_UI_CHAIN_SPLIT_LINES 6
#define OPENRIG_UI_NO_LANE          0xFF
#define OPENRIG_UI_TUNER_CX         400
#define OPENRIG_UI_TUNER_CY         450
#define OPENRIG_UI_TUNER_RADIUS     330
#define OPENRIG_UI_TUNER_SWEEP      100
#define OPENRIG_UI_TUNER_NEEDLE_IN  268
#define OPENRIG_UI_TUNER_NEEDLE_OUT 312
#define OPENRIG_UI_CENTS_RANGE      50
#define OPENRIG_UI_IN_TUNE_CENTS    3
#define OPENRIG_UI_CLOSE_CENTS      15
#define OPENRIG_UI_KNOB_SIZE        136
#define OPENRIG_UI_GLOBAL_KNOB_SIZE 128
#define OPENRIG_UI_VIEW_COUNT       4
#define OPENRIG_UI_PRESET_NAME_WIDTH 116
#define OPENRIG_UI_GLOBAL_SLIDER_COUNT 4
#define OPENRIG_UI_GLOBAL_TOGGLE_COUNT 7
#define OPENRIG_UI_GLOBAL_TOGGLE_COLUMNS 4
#define OPENRIG_PARAM_VOLUME        18
#define OPENRIG_PARAM_BYPASS        19
#define OPENRIG_PARAM_VOL_FOLLOWS_KNOB 23
#define OPENRIG_PARAM_HP_BOOST      24
#define OPENRIG_PARAM_INPUT_TRIM    25
#define OPENRIG_PARAM_TRAILS        29
#define OPENRIG_PARAM_TUNER_MUTE    32
#define OPENRIG_PARAM_KILL_DRY      36
#define OPENRIG_PARAM_LIMITER       42
#define OPENRIG_PARAM_LIMITER_CEIL  43
#define OPENRIG_PARAM_KNOB_LOCK     44

enum OpenRigView
{
    OPENRIG_VIEW_STAGE,
    OPENRIG_VIEW_PRESETS,
    OPENRIG_VIEW_BLOCKS,
    OPENRIG_VIEW_GLOBAL
};

enum OpenRigSliderKind
{
    OPENRIG_SLIDER_BLOCK,
    OPENRIG_SLIDER_GLOBAL
};

enum OpenRigGlobalFormat
{
    OPENRIG_FORMAT_PERCENT,
    OPENRIG_FORMAT_INPUT_TRIM,
    OPENRIG_FORMAT_LIMITER_CEILING
};

typedef struct
{
    uint8_t parameter;
    uint8_t format;
    const char* name;
} OpenRigGlobalSlider;

typedef struct
{
    uint8_t parameter;
    // Value sent to switch on, and the lowest value the pedal treats as on.
    uint8_t on_value;
    uint8_t on_threshold;
    const char* name;
    const char* on_text;
    const char* off_text;
} OpenRigGlobalToggle;

typedef struct
{
    uint8_t id;
    uint8_t kind;
} OpenRigSliderContext;

typedef struct
{
    uint8_t id;
    uint8_t long_pressed;
} OpenRigBlockContext;

static const char* const note_name[12] =
{
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

static const char* const view_name[OPENRIG_UI_VIEW_COUNT] =
{
    LV_SYMBOL_HOME "  STAGE", LV_SYMBOL_LIST "  PRESETS", LV_SYMBOL_AUDIO "  BLOCKS",
    LV_SYMBOL_SETTINGS "  GLOBAL"
};

typedef struct
{
    uint8_t category;
    uint8_t icon;
    uint32_t color;
    const char* short_name;
} OpenRigCategoryStyle;

// One colour per effect family, so a block reads the same on Stage, Blocks and in the editor.
static const OpenRigCategoryStyle category_style[] =
{
    { 1, OPENRIG_ICON_GATE, 0x9AA5B1, "Gate" },
    { 2, OPENRIG_ICON_COMP, 0x2EC4B6, "Comp" },
    { 3, OPENRIG_ICON_DRIVE, 0xF5A524, "Drive" },
    { 4, OPENRIG_ICON_EQ, 0x8B9DFF, "EQ" },
    { 5, OPENRIG_ICON_FILTER, 0x7ED957, "Filter" },
    { 6, OPENRIG_ICON_MOD1, 0xB46CFF, "Mod" },
    { 7, OPENRIG_ICON_MOD2, 0xD36CFF, "Mod" },
    { 8, OPENRIG_ICON_PITCH, 0xFF6FB5, "Pitch" },
    { 9, OPENRIG_ICON_DELAY, 0x2FA8FF, "Delay" },
    { 10, OPENRIG_ICON_REVERB, 0x5B7CFF, "Reverb" },
    { 11, OPENRIG_ICON_ACOUSTIC, 0xD8B26E, "Acous" },
    { 12, OPENRIG_ICON_FREEZE, 0x9EE7FF, "Freeze" },
    { 13, OPENRIG_ICON_BOOST, 0xFF7A45, "Boost" },
    { 14, OPENRIG_ICON_FEEDBACK, 0xFF5C8A, "Fdbk" },
    { 15, OPENRIG_ICON_EQ, 0xE8D84D, "DynEQ" },
    { 32, OPENRIG_ICON_AMP, 0xFF4D4D, "Amp" },
    { 33, OPENRIG_ICON_CAB, 0xC08457, "Cab" },
};

static const OpenRigCategoryStyle unknown_category_style =
{
    0, OPENRIG_ICON_UNKNOWN, OPENRIG_UI_COLOR_MUTED, "?"
};

// Pedal-wide settings from the public OpenRig parameter table (sysex-protocol.md 4.3).
static const OpenRigGlobalSlider global_slider_def[OPENRIG_UI_GLOBAL_SLIDER_COUNT] =
{
    { OPENRIG_PARAM_VOLUME, OPENRIG_FORMAT_PERCENT, "Volume" },
    { OPENRIG_PARAM_INPUT_TRIM, OPENRIG_FORMAT_INPUT_TRIM, "Input Trim" },
    { OPENRIG_PARAM_HP_BOOST, OPENRIG_FORMAT_PERCENT, "Phones Boost" },
    { OPENRIG_PARAM_LIMITER_CEIL, OPENRIG_FORMAT_LIMITER_CEILING, "Limiter Ceiling" },
};

static const OpenRigGlobalToggle global_toggle_def[OPENRIG_UI_GLOBAL_TOGGLE_COUNT] =
{
    { OPENRIG_PARAM_BYPASS, 127, 64, "Bypass", "BYPASSED", "ACTIVE" },
    // Off: Volume is saved per preset. On: Volume follows the pedal knob for every preset.
    { OPENRIG_PARAM_VOL_FOLLOWS_KNOB, 127, 64, "Volume Source", "KNOB", "PRESET" },
    { OPENRIG_PARAM_TRAILS, 127, 64, "Trails", "ON", "OFF" },
    { OPENRIG_PARAM_TUNER_MUTE, 127, 64, "Tuner Mute", "ON", "OFF" },
    { OPENRIG_PARAM_KILL_DRY, 127, 64, "Delay Kill Dry", "ON", "OFF" },
    { OPENRIG_PARAM_LIMITER, 127, 64, "Limiter", "ON", "OFF" },
    // FW 1.3.74+ locks the four knobs at 43..127 and reports 0 or 64. 1.3.70..1.3.73 also
    // locked ALT and the footswitch at higher values, so 64 is sent rather than 127.
    { OPENRIG_PARAM_KNOB_LOCK, 64, 43, "Knob Lock", "LOCKED", "OFF" },
};

static lv_obj_t* stage_panel;
static lv_obj_t* preset_panel;
static lv_obj_t* blocks_panel;
static lv_obj_t* global_panel;
static lv_obj_t* nav_button[OPENRIG_UI_VIEW_COUNT];
static lv_obj_t* nav_label[OPENRIG_UI_VIEW_COUNT];
static lv_obj_t* preset_number_label;
static lv_obj_t* preset_name_label;
static lv_obj_t* status_label;
static lv_obj_t* preset_card[OPENRIG_PRESET_COUNT];
static lv_obj_t* preset_grid_name_label[OPENRIG_PRESET_COUNT];
static lv_obj_t* block_card[OPENRIG_BLOCK_COUNT];
static lv_obj_t* block_icon[OPENRIG_BLOCK_COUNT];
static lv_obj_t* block_category_label[OPENRIG_BLOCK_COUNT];
static lv_obj_t* block_model_label[OPENRIG_BLOCK_COUNT];
static lv_obj_t* chain_panel;
static lv_obj_t* chain_line;
static lv_obj_t* chain_message_label;
static lv_obj_t* chain_caption_label;
static lv_obj_t* chain_chip[OPENRIG_BLOCK_COUNT];
static lv_obj_t* chain_icon[OPENRIG_BLOCK_COUNT];
static lv_obj_t* chain_label[OPENRIG_BLOCK_COUNT];
static lv_obj_t* chain_split_line[OPENRIG_UI_CHAIN_SPLIT_LINES];
static lv_obj_t* chain_lane_label[2];
static lv_obj_t* block_editor_icon;
static lv_obj_t* block_loading_label;
static lv_obj_t* block_hint_label;
static lv_obj_t* global_knob[OPENRIG_UI_GLOBAL_SLIDER_COUNT];
static lv_obj_t* global_value_label[OPENRIG_UI_GLOBAL_SLIDER_COUNT];
static lv_obj_t* global_unit_label[OPENRIG_UI_GLOBAL_SLIDER_COUNT];
static lv_obj_t* global_toggle[OPENRIG_UI_GLOBAL_TOGGLE_COUNT];
static lv_obj_t* global_toggle_state[OPENRIG_UI_GLOBAL_TOGGLE_COUNT];
static lv_obj_t* block_editor_panel;
static lv_obj_t* block_editor_title;
static lv_obj_t* block_editor_card[OPENRIG_BLOCK_PARAMETER_COUNT];
static lv_obj_t* block_editor_parameter_label[OPENRIG_BLOCK_PARAMETER_COUNT];
static lv_obj_t* block_editor_knob[OPENRIG_BLOCK_PARAMETER_COUNT];
static lv_obj_t* block_editor_face[OPENRIG_BLOCK_PARAMETER_COUNT];
static lv_obj_t* block_editor_value_label[OPENRIG_BLOCK_PARAMETER_COUNT];
static lv_obj_t* tuner_panel;
static lv_obj_t* tuner_meter;
static lv_meter_indicator_t* tuner_lit_ticks;
static lv_obj_t* tuner_needle;
static lv_point_t tuner_needle_points[2];
static lv_obj_t* tuner_note_label;
static lv_obj_t* tuner_sharp_label;
static lv_obj_t* tuner_octave_label;
static lv_obj_t* tuner_cents_label;
static lv_obj_t* tuner_flat_arrow;
static lv_obj_t* tuner_sharp_arrow;
static int16_t tuner_shown_x16;
static uint32_t tuner_shown_color;
static uint8_t tuner_shown_note;
static uint32_t last_refresh_ms;
static uint8_t initialized;
static uint8_t current_view;
static uint8_t editor_block;
static uint8_t ui_updating;
static uint8_t blocks_request_sent;
static uint8_t parameters_request_sent;
// Block id and lane shown on each Blocks card, so taps resolve to what is on screen.
static uint8_t blocks_shown_order[OPENRIG_BLOCK_COUNT];
static uint8_t blocks_shown_lane[OPENRIG_BLOCK_COUNT];
static uint8_t blocks_shown_valid;

static uint8_t preset_slot_context[OPENRIG_PRESET_COUNT];
static enum OpenRigView view_context[OPENRIG_UI_VIEW_COUNT];
static OpenRigBlockContext block_context[OPENRIG_BLOCK_COUNT];
static OpenRigSliderContext global_slider_context[OPENRIG_UI_GLOBAL_SLIDER_COUNT];
static uint8_t global_toggle_context[OPENRIG_UI_GLOBAL_TOGGLE_COUNT];
static OpenRigSliderContext editor_slider_context[OPENRIG_BLOCK_PARAMETER_COUNT];
static char editor_parameter_name[OPENRIG_BLOCK_PARAMETER_COUNT][32];

static OpenRigStatus shown;
static uint8_t shown_valid;

static uint32_t openrig_ui_now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000U);
}

static lv_obj_t* openrig_ui_label(lv_obj_t* parent, const lv_font_t* font, uint32_t color,
                                  lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_text_align_t align)
{
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, width);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_text_align(label, align, LV_PART_MAIN);
    lv_label_set_text(label, "");
    return label;
}

static void openrig_ui_set_text_if_changed(lv_obj_t* label, const char* text)
{
    if (strcmp(lv_label_get_text(label), text) != 0)
        lv_label_set_text(label, text);
}

static lv_obj_t* openrig_ui_box(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                                lv_coord_t height, uint32_t color, lv_coord_t radius)
{
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, width, height);
    lv_obj_set_style_bg_color(box, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(box, radius, LV_PART_MAIN);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return box;
}

static void openrig_ui_set_card_style(lv_obj_t* card, uint8_t active, uint8_t empty)
{
    uint32_t color = empty ? OPENRIG_UI_COLOR_EMPTY :
                     (active ? OPENRIG_UI_COLOR_ON : OPENRIG_UI_COLOR_OFF);
    lv_obj_set_style_bg_color(card, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_border_width(card, active ? 2 : 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(card,
                                  lv_color_hex(active ? OPENRIG_UI_COLOR_ACCENT : OPENRIG_UI_COLOR_PANEL),
                                  LV_PART_MAIN);
}

static void openrig_ui_refresh_tuner(const OpenRigStatus* status);
static void openrig_ui_show_view(enum OpenRigView view);
static void openrig_ui_tuner_tapped(lv_event_t* event);

static const OpenRigCategoryStyle* openrig_ui_category(uint8_t category)
{
    for (size_t index = 0; index < (sizeof(category_style) / sizeof(category_style[0])); index++)
    {
        if (category_style[index].category == category)
            return &category_style[index];
    }
    return &unknown_category_style;
}

static lv_obj_t* openrig_ui_icon(lv_obj_t* parent, const lv_img_dsc_t* image, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t* icon = lv_img_create(parent);
    lv_img_set_src(icon, image);
    lv_obj_set_pos(icon, x, y);
    lv_obj_set_style_img_recolor_opa(icon, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_img_recolor(icon, lv_color_hex(OPENRIG_UI_COLOR_ICON_OFF), LV_PART_MAIN);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    return icon;
}

// On: tinted card, category-coloured border and icon. Off: neutral card and dimmed icon.
static void openrig_ui_style_block(lv_obj_t* card, lv_obj_t* icon, const OpenRigCategoryStyle* style,
                                   uint8_t on)
{
    lv_color_t accent = lv_color_hex(style->color);
    lv_color_t base = lv_color_hex(OPENRIG_UI_COLOR_OFF);

    lv_obj_set_style_bg_color(card, on ? lv_color_mix(accent, base, 56) : base, LV_PART_MAIN);
    lv_obj_set_style_border_width(card, on ? 2 : 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(card, on ? accent : lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_img_recolor(icon, on ? accent : lv_color_hex(OPENRIG_UI_COLOR_ICON_OFF),
                                 LV_PART_MAIN);
}

// Wraps text onto at most two lines of a fixed two-line label and centres a single line
// vertically. Padding is set before the text because LVGL places "..." using the content
// height at the moment the text is set.
static void openrig_ui_set_wrapped_text(lv_obj_t* label, const lv_font_t* font, lv_coord_t width,
                                        const char* text)
{
    lv_coord_t line_height = lv_font_get_line_height(font);
    lv_point_t size;

    if (strcmp(lv_label_get_text(label), text) == 0)
        return;
    lv_txt_get_size(&size, text, font, 0, 0, width, LV_TEXT_FLAG_NONE);
    lv_obj_set_style_pad_top(label, (size.y <= line_height) ? (line_height / 2) : 0, LV_PART_MAIN);
    lv_label_set_text(label, text);
}

static lv_obj_t* openrig_ui_wrapped_label(lv_obj_t* parent, const lv_font_t* font, uint32_t color,
                                          lv_coord_t x, lv_coord_t y, lv_coord_t width,
                                          lv_text_align_t align)
{
    lv_obj_t* label = openrig_ui_label(parent, font, color, x, y, width, align);
    lv_obj_set_height(label, 2 * lv_font_get_line_height(font));
    return label;
}

static void openrig_ui_show_view(enum OpenRigView view)
{
    lv_obj_t* panels[OPENRIG_UI_VIEW_COUNT] =
    {
        stage_panel, preset_panel, blocks_panel, global_panel
    };

    if ((view >= OPENRIG_UI_VIEW_COUNT) || (current_view == view))
        return;

    current_view = view;
    // The block editor is a modal overlay on Blocks; leaving the view closes it.
    lv_obj_add_flag(block_editor_panel, LV_OBJ_FLAG_HIDDEN);
    for (uint8_t index = 0; index < OPENRIG_UI_VIEW_COUNT; index++)
    {
        if (index == (uint8_t)view)
            lv_obj_clear_flag(panels[index], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(panels[index], LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_style_bg_color(nav_button[index],
                                  lv_color_hex(index == (uint8_t)view ?
                                               OPENRIG_UI_COLOR_NAV_ACTIVE : OPENRIG_UI_COLOR_PANEL),
                                  LV_PART_MAIN);
        lv_obj_set_style_border_width(nav_button[index], index == (uint8_t)view ? 3 : 0, LV_PART_MAIN);
        lv_obj_set_style_text_color(nav_label[index],
                                    lv_color_hex(index == (uint8_t)view ?
                                                 OPENRIG_UI_COLOR_ACCENT : OPENRIG_UI_COLOR_MUTED),
                                    LV_PART_MAIN);
    }

    if (view == OPENRIG_VIEW_BLOCKS)
        blocks_request_sent = 0;
    else if (view == OPENRIG_VIEW_GLOBAL)
        parameters_request_sent = 0;
}

static void openrig_ui_nav_event(lv_event_t* event)
{
    enum OpenRigView* view = lv_event_get_user_data(event);
    openrig_ui_show_view(*view);
}

static void openrig_ui_preset_event(lv_event_t* event)
{
    uint8_t* slot = lv_event_get_user_data(event);
    uint8_t preset_slot = *slot;

    if (shown_valid && shown.presets_known &&
        ((shown.preset[preset_slot].flags & 1U) != 0))
        openrig_usb_select_preset(preset_slot);
}

static void openrig_ui_block_event(lv_event_t* event)
{
    OpenRigBlockContext* context = lv_event_get_user_data(event);
    lv_event_code_t code = lv_event_get_code(event);
    uint8_t block;

    if (!shown_valid || !shown.blocks_known || !blocks_shown_valid)
        return;
    // Cards are laid out in processing order; resolve the card position to its block id.
    block = blocks_shown_order[context->id];

    if (code == LV_EVENT_PRESSED)
    {
        context->long_pressed = 0;
    }
    else if (code == LV_EVENT_LONG_PRESSED)
    {
        context->long_pressed = 1;
        editor_block = block;
        lv_obj_clear_flag(block_editor_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(block_editor_panel);
    }
    else if ((code == LV_EVENT_CLICKED) && !context->long_pressed)
    {
        openrig_usb_toggle_block_enabled(block);
    }
}

static unsigned openrig_ui_percent(uint8_t value)
{
    return ((unsigned)value * 100U) / 127U;
}

static void openrig_ui_format_global(char* text, size_t size, const char** unit, uint8_t index,
                                     uint8_t value)
{
    int tenths;

    switch (global_slider_def[index].format)
    {
        case OPENRIG_FORMAT_INPUT_TRIM:
            // OpenRig maps 0..64..127 to -15..0..+15 dB.
            tenths = (value <= 64) ? (((int)value - 64) * 150) / 64 : (((int)value - 64) * 150) / 63;
            snprintf(text, size, "%c%d.%d", tenths < 0 ? '-' : '+', abs(tenths) / 10, abs(tenths) % 10);
            *unit = "dB";
            break;

        case OPENRIG_FORMAT_LIMITER_CEILING:
            // 0..127 maps to -12.7..0.0 dBFS in 0.1 dB steps.
            tenths = 127 - (int)value;
            snprintf(text, size, "%s%d.%d", tenths ? "-" : "", tenths / 10, tenths % 10);
            *unit = "dBFS";
            break;

        default:
            snprintf(text, size, "%u%%", openrig_ui_percent(value));
            *unit = "";
            break;
    }
}

static void openrig_ui_knob_event(lv_event_t* event)
{
    OpenRigSliderContext* context = lv_event_get_user_data(event);
    lv_obj_t* knob = lv_event_get_target(event);
    uint8_t value;
    char text[40];

    if (ui_updating)
        return;

    value = (uint8_t)lv_arc_get_value(knob);
    if (context->kind == OPENRIG_SLIDER_GLOBAL)
    {
        uint8_t index = context->id;
        const char* unit;
        openrig_usb_set_parameter(global_slider_def[index].parameter, value);
        openrig_ui_format_global(text, sizeof(text), &unit, index, value);
        openrig_ui_set_text_if_changed(global_value_label[index], text);
        openrig_ui_set_text_if_changed(global_unit_label[index], unit);
    }
    else
    {
        uint8_t index = context->id;
        openrig_usb_set_block_parameter(editor_block, index, value);
        snprintf(text, sizeof(text), "%u%%", openrig_ui_percent(value));
        openrig_ui_set_text_if_changed(block_editor_value_label[index], text);
    }
}

static void openrig_ui_toggle_event(lv_event_t* event)
{
    uint8_t* index = lv_event_get_user_data(event);
    const OpenRigGlobalToggle* def = &global_toggle_def[*index];
    OpenRigStatus status;

    if (!openrig_usb_get_status(&status) || !status.parameters_known ||
        !status.parameter_valid[def->parameter])
        return;

    openrig_usb_set_parameter(def->parameter,
                              status.parameters[def->parameter] >= def->on_threshold ? 0 : def->on_value);
}

static void openrig_ui_editor_back_event(lv_event_t* event)
{
    (void)event;
    lv_obj_add_flag(block_editor_panel, LV_OBJ_FLAG_HIDDEN);
}

static void openrig_ui_create_tuner(lv_obj_t* screen)
{
    lv_obj_t* label;
    lv_meter_scale_t* scale;
    lv_meter_indicator_t* zone;
    lv_coord_t radius = OPENRIG_UI_TUNER_RADIUS;
    lv_coord_t label_y;

    tuner_panel = openrig_ui_box(screen, 0, 0, 800, 480, OPENRIG_UI_COLOR_BG, 0);
    lv_obj_add_flag(tuner_panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tuner_panel, openrig_ui_tuner_tapped, LV_EVENT_CLICKED, NULL);

    label = openrig_ui_label(tuner_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 0, 24, 800,
                             LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(label, "TUNER");

    // A -50..+50 cent arc of ticks around a pivot below the note. Ticks between centre and the
    // current pitch light up; the needle rides over the scale.
    tuner_meter = lv_meter_create(tuner_panel);
    lv_obj_remove_style_all(tuner_meter);
    lv_obj_set_size(tuner_meter, 2 * radius, 2 * radius);
    lv_obj_set_pos(tuner_meter, OPENRIG_UI_TUNER_CX - radius, OPENRIG_UI_TUNER_CY - radius);
    lv_obj_set_style_pad_all(tuner_meter, 16, LV_PART_MAIN);
    lv_obj_set_style_text_opa(tuner_meter, LV_OPA_TRANSP, LV_PART_TICKS);
    lv_obj_clear_flag(tuner_meter, LV_OBJ_FLAG_CLICKABLE);
    scale = lv_meter_add_scale(tuner_meter);
    lv_meter_set_scale_ticks(tuner_meter, scale, 41, 3, 18, lv_color_hex(OPENRIG_UI_COLOR_LINE));
    lv_meter_set_scale_major_ticks(tuner_meter, scale, 10, 5, 34, lv_color_hex(OPENRIG_UI_COLOR_ICON_OFF), 10);
    lv_meter_set_scale_range(tuner_meter, scale, -OPENRIG_UI_CENTS_RANGE, OPENRIG_UI_CENTS_RANGE,
                             OPENRIG_UI_TUNER_SWEEP, 270 - (OPENRIG_UI_TUNER_SWEEP / 2));
    zone = lv_meter_add_arc(tuner_meter, scale, 4, lv_color_hex(OPENRIG_UI_COLOR_LINE), 12);
    lv_meter_set_indicator_start_value(tuner_meter, zone, -OPENRIG_UI_CENTS_RANGE);
    lv_meter_set_indicator_end_value(tuner_meter, zone, OPENRIG_UI_CENTS_RANGE);
    zone = lv_meter_add_arc(tuner_meter, scale, 8, lv_color_hex(OPENRIG_UI_COLOR_IN_TUNE), 14);
    lv_meter_set_indicator_start_value(tuner_meter, zone, -OPENRIG_UI_IN_TUNE_CENTS);
    lv_meter_set_indicator_end_value(tuner_meter, zone, OPENRIG_UI_IN_TUNE_CENTS);
    tuner_lit_ticks = lv_meter_add_scale_lines(tuner_meter, scale, lv_color_hex(OPENRIG_UI_COLOR_IN_TUNE),
                                               lv_color_hex(OPENRIG_UI_COLOR_IN_TUNE), false, 0);

    label_y = OPENRIG_UI_TUNER_CY - 168;
    label = openrig_ui_label(tuner_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 116, label_y, 120,
                             LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(label, "-50");
    label = openrig_ui_label(tuner_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 564, label_y, 120,
                             LV_TEXT_ALIGN_RIGHT);
    lv_label_set_text(label, "+50");
    label = openrig_ui_label(tuner_panel, &lv_font_montserrat_14, OPENRIG_UI_COLOR_MUTED, 116, label_y + 26, 120,
                             LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(label, "FLAT");
    label = openrig_ui_label(tuner_panel, &lv_font_montserrat_14, OPENRIG_UI_COLOR_MUTED, 564, label_y + 26, 120,
                             LV_TEXT_ALIGN_RIGHT);
    lv_label_set_text(label, "SHARP");

    tuner_needle = lv_line_create(tuner_panel);
    lv_obj_set_style_line_width(tuner_needle, 8, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(tuner_needle, true, LV_PART_MAIN);
    lv_obj_set_style_line_color(tuner_needle, lv_color_hex(OPENRIG_UI_COLOR_TEXT), LV_PART_MAIN);
    lv_obj_clear_flag(tuner_needle, LV_OBJ_FLAG_CLICKABLE);

    tuner_note_label = lv_label_create(tuner_panel);
    lv_obj_set_style_text_font(tuner_note_label, &openrig_font_note, LV_PART_MAIN);
    lv_obj_set_style_text_color(tuner_note_label, lv_color_hex(OPENRIG_UI_COLOR_TEXT), LV_PART_MAIN);
    tuner_sharp_label = lv_label_create(tuner_panel);
    lv_obj_set_style_text_font(tuner_sharp_label, &lv_font_montserrat_48, LV_PART_MAIN);
    tuner_octave_label = lv_label_create(tuner_panel);
    lv_obj_set_style_text_font(tuner_octave_label, &lv_font_montserrat_30, LV_PART_MAIN);
    lv_obj_set_style_text_color(tuner_octave_label, lv_color_hex(OPENRIG_UI_COLOR_MUTED), LV_PART_MAIN);

    tuner_cents_label = openrig_ui_label(tuner_panel, &lv_font_montserrat_30, OPENRIG_UI_COLOR_MUTED,
                                         250, 330, 300, LV_TEXT_ALIGN_CENTER);
    // Arrows point the way to tune: right (up) when flat, left (down) when sharp.
    tuner_flat_arrow = openrig_ui_label(tuner_panel, &lv_font_montserrat_48, OPENRIG_UI_COLOR_LINE,
                                        150, 318, 110, LV_TEXT_ALIGN_RIGHT);
    lv_label_set_text(tuner_flat_arrow, LV_SYMBOL_RIGHT LV_SYMBOL_RIGHT);
    tuner_sharp_arrow = openrig_ui_label(tuner_panel, &lv_font_montserrat_48, OPENRIG_UI_COLOR_LINE,
                                         540, 318, 110, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(tuner_sharp_arrow, LV_SYMBOL_LEFT LV_SYMBOL_LEFT);

    label = openrig_ui_label(tuner_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 0, 430, 800,
                             LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(label, "Press either footswitch or tap the screen to exit");

    tuner_shown_note = 0xFF;
    lv_obj_add_flag(tuner_panel, LV_OBJ_FLAG_HIDDEN);
}

// A rotary knob: value arc with a raised face and the value printed in the middle.
static lv_obj_t* openrig_ui_knob(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t size,
                                 lv_coord_t width, uint32_t color, lv_obj_t** face)
{
    lv_obj_t* knob = lv_arc_create(parent);

    lv_obj_set_pos(knob, x, y);
    lv_obj_set_size(knob, size, size);
    lv_arc_set_rotation(knob, 135);
    lv_arc_set_bg_angles(knob, 0, 270);
    lv_arc_set_range(knob, 0, 127);
    lv_obj_set_style_bg_opa(knob, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_pad_all(knob, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_width(knob, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(knob, lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(knob, true, LV_PART_MAIN);
    lv_obj_set_style_arc_width(knob, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(knob, lv_color_hex(color), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(knob, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(knob, lv_color_hex(OPENRIG_UI_COLOR_TEXT), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(knob, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_pad_all(knob, 5, LV_PART_KNOB);
    lv_obj_set_style_border_width(knob, 0, LV_PART_KNOB);
    lv_obj_set_style_shadow_width(knob, 0, LV_PART_KNOB);

    *face = openrig_ui_box(parent, x + width + 8, y + width + 8, size - (2 * (width + 8)),
                           size - (2 * (width + 8)), OPENRIG_UI_COLOR_NAV_ACTIVE, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(*face, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(*face, lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
    return knob;
}

static void openrig_ui_tuner_tapped(lv_event_t* event)
{
    (void)event;
    openrig_usb_set_tuner(0);
}

static void openrig_ui_create_stage(lv_obj_t* screen)
{
    lv_obj_t* badge;
    lv_obj_t* label;
    lv_coord_t name_height = 2 * lv_font_get_line_height(&lv_font_montserrat_48);
    lv_coord_t chain_x = (800 - ((OPENRIG_BLOCK_COUNT - 1) * OPENRIG_UI_CHAIN_CHIP_STEP) -
                          OPENRIG_UI_CHAIN_CHIP_WIDTH) / 2;

    stage_panel = openrig_ui_box(screen, 0, 0, 800, 420, OPENRIG_UI_COLOR_BG, 0);
    badge = openrig_ui_box(stage_panel, 34, 30, 170, 170, OPENRIG_UI_COLOR_PANEL, 24);
    lv_obj_set_style_border_width(badge, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(badge, lv_color_hex(OPENRIG_UI_COLOR_ACCENT), LV_PART_MAIN);
    label = openrig_ui_label(badge, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 0, 26, 170,
                             LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(label, "PRESET");
    preset_number_label = openrig_ui_label(badge, &lv_font_montserrat_48, OPENRIG_UI_COLOR_ACCENT, 0, 68,
                                           170, LV_TEXT_ALIGN_CENTER);
    preset_name_label = openrig_ui_wrapped_label(stage_panel, &lv_font_montserrat_48, OPENRIG_UI_COLOR_TEXT, 236,
                                                 30 + ((170 - name_height) / 2),
                                                 OPENRIG_UI_STAGE_NAME_WIDTH, LV_TEXT_ALIGN_LEFT);

    // Read-only signal chain: tap targets stay off Stage so nothing changes by accident.
    chain_caption_label = openrig_ui_label(stage_panel, &lv_font_montserrat_14, OPENRIG_UI_COLOR_MUTED, 0, 222,
                                           800, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(chain_caption_label, "ACTIVE SIGNAL CHAIN");
    lv_obj_add_flag(chain_caption_label, LV_OBJ_FLAG_HIDDEN);
    chain_panel = openrig_ui_box(stage_panel, 0, OPENRIG_UI_CHAIN_PANEL_Y, 800, OPENRIG_UI_CHAIN_PANEL_H,
                                 OPENRIG_UI_COLOR_BG, 0);
    chain_line = openrig_ui_box(chain_panel, chain_x, 49, (OPENRIG_BLOCK_COUNT - 1) * OPENRIG_UI_CHAIN_CHIP_STEP +
                                OPENRIG_UI_CHAIN_CHIP_WIDTH, 2, OPENRIG_UI_COLOR_LINE, 1);
    for (uint8_t index = 0; index < OPENRIG_UI_CHAIN_SPLIT_LINES; index++)
    {
        chain_split_line[index] = openrig_ui_box(chain_panel, 0, 0, 2, 2, OPENRIG_UI_COLOR_LINE, 1);
        lv_obj_add_flag(chain_split_line[index], LV_OBJ_FLAG_HIDDEN);
    }
    for (uint8_t index = 0; index < 2; index++)
    {
        chain_lane_label[index] = openrig_ui_label(chain_panel, &lv_font_montserrat_14,
                                                   index ? OPENRIG_UI_LANE_B_COLOR : OPENRIG_UI_LANE_A_COLOR,
                                                   0, 0, 14, LV_TEXT_ALIGN_LEFT);
        lv_label_set_text(chain_lane_label[index], index ? "B" : "A");
        lv_obj_add_flag(chain_lane_label[index], LV_OBJ_FLAG_HIDDEN);
    }
    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        chain_chip[index] = openrig_ui_box(chain_panel, chain_x + (index * OPENRIG_UI_CHAIN_CHIP_STEP), 8,
                                           OPENRIG_UI_CHAIN_CHIP_WIDTH, 84, OPENRIG_UI_COLOR_OFF, 10);
        chain_icon[index] = openrig_ui_icon(chain_chip[index], openrig_icon_small[OPENRIG_ICON_UNKNOWN],
                                            (OPENRIG_UI_CHAIN_CHIP_WIDTH - 32) / 2, 10);
        chain_label[index] = openrig_ui_label(chain_chip[index], &lv_font_montserrat_14,
                                              OPENRIG_UI_COLOR_MUTED, 0, 54, OPENRIG_UI_CHAIN_CHIP_WIDTH,
                                              LV_TEXT_ALIGN_CENTER);
    }
    lv_obj_add_flag(chain_panel, LV_OBJ_FLAG_HIDDEN);
    chain_message_label = openrig_ui_label(stage_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 0,
                                           278, 800, LV_TEXT_ALIGN_CENTER);

    status_label = openrig_ui_label(stage_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 34, 372,
                                    360, LV_TEXT_ALIGN_LEFT);
    label = openrig_ui_label(stage_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED, 396, 372, 370,
                             LV_TEXT_ALIGN_RIGHT);
    lv_label_set_text(label, "FS1 prev | FS2 next | hold FS2 tuner");
}

static void openrig_ui_create_presets(lv_obj_t* screen)
{
    lv_obj_t* label;
    preset_panel = openrig_ui_box(screen, 0, 0, 800, 420, OPENRIG_UI_COLOR_BG, 0);
    for (uint8_t slot = 0; slot < OPENRIG_PRESET_COUNT; slot++)
    {
        uint8_t row = slot / 4;
        uint8_t column = slot % 4;
        lv_coord_t x = 20 + (column * 190);
        lv_coord_t y = 18 + (row * 96);
        char number[8];

        preset_card[slot] = openrig_ui_box(preset_panel, x, y, 180, 84,
                                            OPENRIG_UI_COLOR_EMPTY, 12);
        lv_obj_add_flag(preset_card[slot], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(preset_card[slot], openrig_ui_preset_event, LV_EVENT_CLICKED,
                            &preset_slot_context[slot]);
        snprintf(number, sizeof(number), "%02u", (unsigned)slot + 1);
        label = openrig_ui_label(preset_card[slot], &lv_font_montserrat_20,
                                 OPENRIG_UI_COLOR_MUTED, 0, 0, 38, LV_TEXT_ALIGN_LEFT);
        lv_label_set_text(label, number);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 12, 0);
        preset_grid_name_label[slot] = openrig_ui_wrapped_label(preset_card[slot], &lv_font_montserrat_20,
                                                                 OPENRIG_UI_COLOR_TEXT, 0, 0,
                                                                 OPENRIG_UI_PRESET_NAME_WIDTH,
                                                                 LV_TEXT_ALIGN_LEFT);
        lv_obj_align(preset_grid_name_label[slot], LV_ALIGN_LEFT_MID, 52, 0);
        lv_label_set_text(preset_grid_name_label[slot], "");
        preset_slot_context[slot] = slot;
    }
}

static void openrig_ui_create_blocks(lv_obj_t* screen)
{
    blocks_panel = openrig_ui_box(screen, 0, 0, 800, 420, OPENRIG_UI_COLOR_BG, 0);
    block_loading_label = openrig_ui_label(blocks_panel, &lv_font_montserrat_24, OPENRIG_UI_COLOR_MUTED,
                                           0, 180, 800, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(block_loading_label, "Open Blocks to load the current preset");
    for (uint8_t block = 0; block < OPENRIG_BLOCK_COUNT; block++)
    {
        uint8_t row = block / 7;
        uint8_t column = block % 7;
        lv_coord_t x = 18 + (column * 110);
        lv_coord_t y = 30 + (row * 180);

        block_card[block] = openrig_ui_box(blocks_panel, x, y, 104, 158,
                                            OPENRIG_UI_COLOR_OFF, 12);
        lv_obj_add_flag(block_card[block], LV_OBJ_FLAG_CLICKABLE);
        block_context[block].id = block;
        block_context[block].long_pressed = 0;
        lv_obj_add_event_cb(block_card[block], openrig_ui_block_event, LV_EVENT_PRESSED,
                            &block_context[block]);
        lv_obj_add_event_cb(block_card[block], openrig_ui_block_event, LV_EVENT_LONG_PRESSED,
                            &block_context[block]);
        lv_obj_add_event_cb(block_card[block], openrig_ui_block_event, LV_EVENT_CLICKED,
                            &block_context[block]);
        block_icon[block] = openrig_ui_icon(block_card[block], openrig_icon_large[OPENRIG_ICON_UNKNOWN],
                                            (104 - 48) / 2, 12);
        block_model_label[block] = openrig_ui_wrapped_label(block_card[block], &lv_font_montserrat_20,
                                                            OPENRIG_UI_COLOR_TEXT, 4, 66, OPENRIG_UI_BLOCK_NAME_WIDTH,
                                                            LV_TEXT_ALIGN_CENTER);
        block_category_label[block] = openrig_ui_label(block_card[block], &lv_font_montserrat_14,
                                                        OPENRIG_UI_COLOR_MUTED, 4, 124, 96,
                                                        LV_TEXT_ALIGN_CENTER);
    }
    block_hint_label = openrig_ui_label(blocks_panel, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED,
                                        0, 378, 800, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(block_hint_label, "Tap a block to toggle  |  Hold a block for settings");
    lv_obj_add_flag(block_hint_label, LV_OBJ_FLAG_HIDDEN);
}

static void openrig_ui_create_global(lv_obj_t* screen)
{
    global_panel = openrig_ui_box(screen, 0, 0, 800, 420, OPENRIG_UI_COLOR_BG, 0);
    for (uint8_t index = 0; index < OPENRIG_UI_GLOBAL_SLIDER_COUNT; index++)
    {
        lv_coord_t size = OPENRIG_UI_GLOBAL_KNOB_SIZE;
        lv_obj_t* card = openrig_ui_box(global_panel, 20 + (index * 192), 14, 176, 186,
                                        OPENRIG_UI_COLOR_PANEL, 10);
        lv_obj_t* name = openrig_ui_label(card, &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED,
                                          8, 10, 160, LV_TEXT_ALIGN_CENTER);
        lv_obj_t* face;

        lv_label_set_text(name, global_slider_def[index].name);
        global_knob[index] = openrig_ui_knob(card, (176 - size) / 2, 46, size, 12, OPENRIG_UI_COLOR_ACCENT,
                                             &face);
        global_value_label[index] = openrig_ui_label(card, &lv_font_montserrat_24, OPENRIG_UI_COLOR_TEXT,
                                                     0, 46 + (size / 2) - 18, 176, LV_TEXT_ALIGN_CENTER);
        lv_label_set_text(global_value_label[index], "--");
        global_unit_label[index] = openrig_ui_label(card, &lv_font_montserrat_14, OPENRIG_UI_COLOR_MUTED,
                                                    0, 46 + (size / 2) + 10, 176, LV_TEXT_ALIGN_CENTER);
        global_slider_context[index].id = index;
        global_slider_context[index].kind = OPENRIG_SLIDER_GLOBAL;
        lv_obj_add_event_cb(global_knob[index], openrig_ui_knob_event, LV_EVENT_VALUE_CHANGED,
                            &global_slider_context[index]);
    }

    // Two rows of four, aligned with the knob cards above.
    for (uint8_t index = 0; index < OPENRIG_UI_GLOBAL_TOGGLE_COUNT; index++)
    {
        lv_obj_t* name;
        uint8_t column = index % OPENRIG_UI_GLOBAL_TOGGLE_COLUMNS;
        uint8_t row = index / OPENRIG_UI_GLOBAL_TOGGLE_COLUMNS;

        global_toggle[index] = openrig_ui_box(global_panel, 20 + (column * 192), 214 + (row * 88), 176, 80,
                                              OPENRIG_UI_COLOR_OFF, 10);
        lv_obj_add_flag(global_toggle[index], LV_OBJ_FLAG_CLICKABLE);
        global_toggle_context[index] = index;
        lv_obj_add_event_cb(global_toggle[index], openrig_ui_toggle_event, LV_EVENT_CLICKED,
                            &global_toggle_context[index]);
        name = openrig_ui_label(global_toggle[index], &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED,
                                8, 10, 160, LV_TEXT_ALIGN_CENTER);
        lv_label_set_text(name, global_toggle_def[index].name);
        global_toggle_state[index] = openrig_ui_label(global_toggle[index], &lv_font_montserrat_24,
                                                      OPENRIG_UI_COLOR_TEXT, 4, 40, 168, LV_TEXT_ALIGN_CENTER);
        lv_label_set_text(global_toggle_state[index], "--");
    }
}

static void openrig_ui_create_block_editor(lv_obj_t* screen)
{
    lv_obj_t* back;
    lv_obj_t* back_label;

    block_editor_panel = openrig_ui_box(screen, 24, 24, 752, 370, OPENRIG_UI_COLOR_BG, 16);
    lv_obj_set_style_border_width(block_editor_panel, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(block_editor_panel, lv_color_hex(OPENRIG_UI_COLOR_ACCENT), LV_PART_MAIN);
    block_editor_icon = openrig_ui_icon(block_editor_panel, openrig_icon_large[OPENRIG_ICON_UNKNOWN], 18, 10);
    block_editor_title = openrig_ui_label(block_editor_panel, &lv_font_montserrat_24, OPENRIG_UI_COLOR_TEXT,
                                          80, 22, 520, LV_TEXT_ALIGN_LEFT);
    back = openrig_ui_box(block_editor_panel, 620, 12, 108, 48, OPENRIG_UI_COLOR_PANEL, 8);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, openrig_ui_editor_back_event, LV_EVENT_CLICKED, NULL);
    back_label = openrig_ui_label(back, &lv_font_montserrat_20, OPENRIG_UI_COLOR_ACCENT,
                                  0, 12, 108, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(back_label, "BACK");

    for (uint8_t index = 0; index < OPENRIG_BLOCK_PARAMETER_COUNT; index++)
    {
        lv_coord_t size = OPENRIG_UI_KNOB_SIZE;
        lv_coord_t x = 18 + (index * 182);
        lv_coord_t knob_y = 60;

        block_editor_card[index] = openrig_ui_box(block_editor_panel, x, 92, 170, 232,
                                                  OPENRIG_UI_COLOR_PANEL, 10);
        block_editor_parameter_label[index] =
            openrig_ui_label(block_editor_card[index], &lv_font_montserrat_20, OPENRIG_UI_COLOR_MUTED,
                             8, 16, 154, LV_TEXT_ALIGN_CENTER);
        block_editor_knob[index] = openrig_ui_knob(block_editor_card[index], (170 - size) / 2, knob_y, size,
                                                   14, OPENRIG_UI_COLOR_ACCENT, &block_editor_face[index]);
        block_editor_value_label[index] =
            openrig_ui_label(block_editor_card[index], &lv_font_montserrat_30, OPENRIG_UI_COLOR_TEXT,
                             0, knob_y + (size / 2) - 17, 170, LV_TEXT_ALIGN_CENTER);
        editor_slider_context[index].id = index;
        editor_slider_context[index].kind = OPENRIG_SLIDER_BLOCK;
        lv_obj_add_event_cb(block_editor_knob[index], openrig_ui_knob_event,
                            LV_EVENT_VALUE_CHANGED, &editor_slider_context[index]);
    }
    lv_obj_add_flag(block_editor_panel, LV_OBJ_FLAG_HIDDEN);
}

static void openrig_ui_create_navigation(lv_obj_t* screen)
{
    for (uint8_t index = 0; index < OPENRIG_UI_VIEW_COUNT; index++)
    {
        lv_coord_t x = 22 + (index * 190);
        nav_button[index] = openrig_ui_box(screen, x, 426, 180, 50, OPENRIG_UI_COLOR_PANEL, 10);
        lv_obj_set_style_border_side(nav_button[index], LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
        lv_obj_set_style_border_color(nav_button[index], lv_color_hex(OPENRIG_UI_COLOR_ACCENT), LV_PART_MAIN);
        lv_obj_add_flag(nav_button[index], LV_OBJ_FLAG_CLICKABLE);
        view_context[index] = (enum OpenRigView)index;
        lv_obj_add_event_cb(nav_button[index], openrig_ui_nav_event, LV_EVENT_CLICKED,
                            &view_context[index]);
        nav_label[index] = openrig_ui_label(nav_button[index], &lv_font_montserrat_20,
                                             OPENRIG_UI_COLOR_MUTED, 0, 13, 180,
                                             LV_TEXT_ALIGN_CENTER);
        lv_label_set_text(nav_label[index], view_name[index]);
    }
}

void openrig_ui_init(void)
{
    lv_obj_t* screen = lv_obj_create(NULL);

    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(OPENRIG_UI_COLOR_BG), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    openrig_ui_create_stage(screen);
    openrig_ui_create_presets(screen);
    openrig_ui_create_blocks(screen);
    openrig_ui_create_global(screen);
    openrig_ui_create_block_editor(screen);
    openrig_ui_create_navigation(screen);
    openrig_ui_create_tuner(screen);

    lv_scr_load(screen);
    memset(&shown, 0, sizeof(shown));
    shown_valid = 0;
    current_view = 0xFF;
    openrig_ui_show_view(OPENRIG_VIEW_STAGE);
    initialized = 1;
}

static void openrig_ui_status_text(const OpenRigStatus* status, char* text, size_t size)
{
    if (!status->connected)
        snprintf(text, size, "Waiting for ToneX One (USB)");
    else if (status->hello_status == OPENRIG_HELLO_OK)
        snprintf(text, size, "OpenRig %u.%u.%u connected", status->firmware_major,
                 status->firmware_minor, status->firmware_patch);
    else if (status->hello_status == OPENRIG_HELLO_INCOMPATIBLE)
        snprintf(text, size, "Incompatible OpenRig protocol");
    else if (status->hello_status == OPENRIG_HELLO_TIMEOUT)
        snprintf(text, size, "No reply - update OpenRig firmware");
    else
        snprintf(text, size, "Connecting...");
}

static uint8_t openrig_ui_split_shown(const OpenRigStatus* status)
{
    return status->chain_known && (status->chain.slot == status->active_slot) && status->chain.split_enabled;
}

// Processing order. Serial presets run chain_order; parallel presets run the PRE lane, then
// Path A and Path B side by side, then POST, each lane keeping its chain order.
static void openrig_ui_display_order(const OpenRigStatus* status, uint8_t order[OPENRIG_BLOCK_COUNT],
                                     uint8_t lane[OPENRIG_BLOCK_COUNT])
{
    uint8_t count = 0;

    if (!openrig_ui_split_shown(status))
    {
        memcpy(order, status->chain_order, OPENRIG_BLOCK_COUNT);
        memset(lane, OPENRIG_UI_NO_LANE, OPENRIG_BLOCK_COUNT);
        return;
    }
    for (uint8_t lane_id = 0; lane_id < OPENRIG_LANE_COUNT; lane_id++)
    {
        for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
        {
            uint8_t id = status->chain.order[index];
            if (status->chain.lane[id] == lane_id)
            {
                order[count] = id;
                lane[count++] = lane_id;
            }
        }
    }
}

static void openrig_ui_split_summary(const OpenRigChain* chain, char* text, size_t size)
{
    int written;

    if (chain->split_type)
    {
        // OpenRig maps 0..127 to 80 * 50^(value / 127) Hz, i.e. 80 Hz .. 4 kHz.
        unsigned hz = (unsigned)((80.0f * powf(50.0f, (float)chain->crossover / 127.0f)) + 0.5f);
        if (hz >= 1000U)
            written = snprintf(text, size, "Crossover %u.%u kHz", hz / 1000U, (hz % 1000U) / 100U);
        else
            written = snprintf(text, size, "Crossover %u Hz", hz);
    }
    else
    {
        written = snprintf(text, size, "Y-split");
    }
    if ((chain->split_flags & 1U) && (written > 0) && ((size_t)written < size))
        snprintf(text + written, size - (size_t)written, "  |  B phase inverted");
}

static void openrig_ui_set_box(lv_obj_t* box, lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_coord_t height)
{
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, width, height);
    if (lv_obj_has_flag(box, LV_OBJ_FLAG_HIDDEN))
        lv_obj_clear_flag(box, LV_OBJ_FLAG_HIDDEN);
}

static void openrig_ui_place_chip(uint8_t index, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                                  lv_coord_t height)
{
    uint8_t tall = height >= 84;

    openrig_ui_set_box(chain_chip[index], x, y, width, height);
    lv_obj_set_pos(chain_icon[index], (width - 32) / 2, tall ? 10 : 4);
    lv_obj_set_pos(chain_label[index], 0, tall ? 54 : 38);
    lv_obj_set_width(chain_label[index], width);
}

static void openrig_ui_layout_split(const uint8_t* lane, uint8_t count, const uint8_t lane_count[OPENRIG_LANE_COUNT],
                                    lv_coord_t width, lv_coord_t step)
{
    const lv_coord_t height = OPENRIG_UI_CHAIN_SPLIT_CHIP;
    const lv_coord_t rise = OPENRIG_UI_CHAIN_ROW_B_Y - OPENRIG_UI_CHAIN_ROW_A_Y + 2;
    uint8_t parallel = (lane_count[OPENRIG_LANE_A] > lane_count[OPENRIG_LANE_B]) ?
                       lane_count[OPENRIG_LANE_A] : lane_count[OPENRIG_LANE_B];
    lv_coord_t pre_width = lane_count[OPENRIG_LANE_PRE] ?
                           ((lane_count[OPENRIG_LANE_PRE] - 1) * step) + width : 0;
    lv_coord_t parallel_width = parallel ? ((parallel - 1) * step) + width : width;
    lv_coord_t post_width = lane_count[OPENRIG_LANE_POST] ?
                            ((lane_count[OPENRIG_LANE_POST] - 1) * step) + width : 0;
    lv_coord_t total = pre_width + parallel_width + post_width + (2 * OPENRIG_UI_CHAIN_NODE_GAP);
    lv_coord_t left = (800 - total) / 2;
    lv_coord_t parallel_x = left + pre_width + OPENRIG_UI_CHAIN_NODE_GAP;
    lv_coord_t post_x = parallel_x + parallel_width + OPENRIG_UI_CHAIN_NODE_GAP;
    lv_coord_t split_x = parallel_x - (OPENRIG_UI_CHAIN_NODE_GAP / 2);
    lv_coord_t merge_x = post_x - (OPENRIG_UI_CHAIN_NODE_GAP / 2);
    uint8_t position[OPENRIG_LANE_COUNT] = { 0 };

    lv_obj_add_flag(chain_line, LV_OBJ_FLAG_HIDDEN);
    openrig_ui_set_box(chain_split_line[0], left, OPENRIG_UI_CHAIN_MID_Y - 1, split_x - left, 2);
    openrig_ui_set_box(chain_split_line[1], merge_x, OPENRIG_UI_CHAIN_MID_Y - 1, left + total - merge_x, 2);
    openrig_ui_set_box(chain_split_line[2], split_x, OPENRIG_UI_CHAIN_ROW_A_Y - 1, merge_x - split_x, 2);
    openrig_ui_set_box(chain_split_line[3], split_x, OPENRIG_UI_CHAIN_ROW_B_Y - 1, merge_x - split_x, 2);
    openrig_ui_set_box(chain_split_line[4], split_x - 1, OPENRIG_UI_CHAIN_ROW_A_Y - 1, 2, rise);
    openrig_ui_set_box(chain_split_line[5], merge_x - 1, OPENRIG_UI_CHAIN_ROW_A_Y - 1, 2, rise);
    lv_obj_set_pos(chain_lane_label[0], split_x + 3, OPENRIG_UI_CHAIN_ROW_A_Y - 18);
    lv_obj_set_pos(chain_lane_label[1], split_x + 3, OPENRIG_UI_CHAIN_ROW_B_Y + 3);
    lv_obj_clear_flag(chain_lane_label[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(chain_lane_label[1], LV_OBJ_FLAG_HIDDEN);

    for (uint8_t index = 0; index < count; index++)
    {
        uint8_t lane_id = (lane[index] < OPENRIG_LANE_COUNT) ? lane[index] : OPENRIG_LANE_POST;
        lv_coord_t offset = position[lane_id]++ * step;

        switch (lane_id)
        {
            case OPENRIG_LANE_PRE:
                openrig_ui_place_chip(index, left + offset, OPENRIG_UI_CHAIN_MID_Y - (height / 2), width, height);
                break;
            case OPENRIG_LANE_A:
                openrig_ui_place_chip(index, parallel_x + offset, OPENRIG_UI_CHAIN_ROW_A_Y - (height / 2),
                                      width, height);
                break;
            case OPENRIG_LANE_B:
                openrig_ui_place_chip(index, parallel_x + offset, OPENRIG_UI_CHAIN_ROW_B_Y - (height / 2),
                                      width, height);
                break;
            default:
                openrig_ui_place_chip(index, post_x + offset, OPENRIG_UI_CHAIN_MID_Y - (height / 2), width, height);
                break;
        }
    }
}

static void openrig_ui_layout_linear(uint8_t count, lv_coord_t width, lv_coord_t step)
{
    lv_coord_t x = (800 - ((count - 1) * step) - width) / 2;

    for (uint8_t index = 0; index < OPENRIG_UI_CHAIN_SPLIT_LINES; index++)
        lv_obj_add_flag(chain_split_line[index], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(chain_lane_label[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(chain_lane_label[1], LV_OBJ_FLAG_HIDDEN);
    openrig_ui_set_box(chain_line, x, 49, ((count - 1) * step) + width, 2);
    for (uint8_t index = 0; index < count; index++)
        openrig_ui_place_chip(index, x + (index * step), 8, width, 84);
}

static void openrig_ui_refresh_chain(const OpenRigStatus* status, uint8_t ready)
{
    static uint8_t chain_shown_count = 0xFF;
    static uint8_t chain_shown_split;
    static uint8_t chain_shown_id[OPENRIG_BLOCK_COUNT];
    static uint8_t chain_shown_category[OPENRIG_BLOCK_COUNT];
    static uint8_t chain_shown_lane[OPENRIG_BLOCK_COUNT];
    uint8_t order[OPENRIG_BLOCK_COUNT];
    uint8_t lane[OPENRIG_BLOCK_COUNT];
    uint8_t active_id[OPENRIG_BLOCK_COUNT];
    uint8_t active_lane[OPENRIG_BLOCK_COUNT];
    uint8_t lane_count[OPENRIG_LANE_COUNT] = { 0 };
    uint8_t count = 0;
    uint8_t columns;
    uint8_t split;
    uint8_t changed;
    char caption[96];
    lv_coord_t width;
    lv_coord_t step;

    if (!(ready && status->blocks_known && !status->chain_loading))
    {
        chain_shown_count = 0xFF;
        openrig_ui_set_text_if_changed(chain_caption_label, "ACTIVE SIGNAL CHAIN");
        if (!lv_obj_has_flag(chain_panel, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(chain_panel, LV_OBJ_FLAG_HIDDEN);
        if (ready)
            lv_obj_clear_flag(chain_caption_label, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(chain_caption_label, LV_OBJ_FLAG_HIDDEN);
        openrig_ui_set_text_if_changed(chain_message_label, ready ? "Loading signal chain..." : "");
        return;
    }
    lv_obj_clear_flag(chain_caption_label, LV_OBJ_FLAG_HIDDEN);

    // Stage shows only enabled blocks, in processing order.
    split = openrig_ui_split_shown(status);
    openrig_ui_display_order(status, order, lane);
    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        uint8_t id = order[index];
        if (status->block[id].flags & 1U)
        {
            active_id[count] = id;
            active_lane[count] = lane[index];
            if (split)
                lane_count[lane[index]]++;
            count++;
        }
    }

    if (split)
    {
        char summary[64];
        openrig_ui_split_summary(&status->chain, summary, sizeof(summary));
        snprintf(caption, sizeof(caption), "PARALLEL SIGNAL CHAIN  |  %s", summary);
        for (char* character = caption; *character != 0; character++)
            *character = (char)toupper((unsigned char)*character);
    }
    else
    {
        snprintf(caption, sizeof(caption), "ACTIVE SIGNAL CHAIN");
    }
    openrig_ui_set_text_if_changed(chain_caption_label, caption);

    changed = (count != chain_shown_count) || (split != chain_shown_split);
    for (uint8_t index = 0; !changed && (index < count); index++)
        changed = (active_id[index] != chain_shown_id[index]) ||
                  (active_lane[index] != chain_shown_lane[index]) ||
                  (status->block[active_id[index]].category != chain_shown_category[index]);
    if (!changed)
        return;

    chain_shown_count = count;
    chain_shown_split = split;
    if (count == 0)
    {
        if (!lv_obj_has_flag(chain_panel, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(chain_panel, LV_OBJ_FLAG_HIDDEN);
        openrig_ui_set_text_if_changed(chain_message_label, "All blocks bypassed");
        return;
    }
    if (lv_obj_has_flag(chain_panel, LV_OBJ_FLAG_HIDDEN))
        lv_obj_clear_flag(chain_panel, LV_OBJ_FLAG_HIDDEN);
    openrig_ui_set_text_if_changed(chain_message_label, "");

    // Fixed chip sizes per column count keep the strip stable; chips widen (up to the wide size)
    // to use the strip so their labels fit.
    columns = count;
    if (split)
    {
        uint8_t parallel = (lane_count[OPENRIG_LANE_A] > lane_count[OPENRIG_LANE_B]) ?
                           lane_count[OPENRIG_LANE_A] : lane_count[OPENRIG_LANE_B];
        columns = lane_count[OPENRIG_LANE_PRE] + (parallel ? parallel : 1) + lane_count[OPENRIG_LANE_POST];
    }
    step = (lv_coord_t)((800 - 16 - (split ? (2 * OPENRIG_UI_CHAIN_NODE_GAP) : 0)) / columns);
    if (step > OPENRIG_UI_CHAIN_WIDE_STEP)
        step = OPENRIG_UI_CHAIN_WIDE_STEP;
    if (step < OPENRIG_UI_CHAIN_CHIP_STEP)
        step = OPENRIG_UI_CHAIN_CHIP_STEP;
    width = (step >= OPENRIG_UI_CHAIN_WIDE_STEP) ? OPENRIG_UI_CHAIN_WIDE_WIDTH :
            step - (OPENRIG_UI_CHAIN_CHIP_STEP - OPENRIG_UI_CHAIN_CHIP_WIDTH);
    if (split)
        openrig_ui_layout_split(active_lane, count, lane_count, width, step);
    else
        openrig_ui_layout_linear(count, width, step);

    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        const OpenRigCategoryStyle* style;

        if (index >= count)
        {
            lv_obj_add_flag(chain_chip[index], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        chain_shown_id[index] = active_id[index];
        chain_shown_lane[index] = active_lane[index];
        chain_shown_category[index] = status->block[active_id[index]].category;
        style = openrig_ui_category(chain_shown_category[index]);
        lv_img_set_src(chain_icon[index], openrig_icon_small[style->icon]);
        openrig_ui_style_block(chain_chip[index], chain_icon[index], style, 1);
        lv_label_set_text(chain_label[index], style->short_name);
        lv_obj_set_style_text_color(chain_label[index], lv_color_hex(OPENRIG_UI_COLOR_TEXT), LV_PART_MAIN);
    }
}

static void openrig_ui_refresh_stage(const OpenRigStatus* status)
{
    char text[64];
    uint8_t ready = status->connected && (status->hello_status == OPENRIG_HELLO_OK);

    if (!shown_valid || (status->connected != shown.connected) ||
        (status->hello_status != shown.hello_status) ||
        (status->firmware_patch != shown.firmware_patch))
    {
        char status_text[56];
        openrig_ui_status_text(status, status_text, sizeof(status_text));
        snprintf(text, sizeof(text), LV_SYMBOL_USB "  %s", status_text);
        lv_label_set_text(status_label, text);
        lv_obj_set_style_text_color(status_label,
                                    lv_color_hex(ready ? OPENRIG_UI_COLOR_IN_TUNE : OPENRIG_UI_COLOR_MUTED),
                                    LV_PART_MAIN);
    }

    if (!shown_valid || (ready != (shown.connected && (shown.hello_status == OPENRIG_HELLO_OK))) ||
        (status->active_slot != shown.active_slot))
    {
        if (ready)
            snprintf(text, sizeof(text), "%u", (unsigned)status->active_slot + 1);
        else
            snprintf(text, sizeof(text), "--");
        lv_label_set_text(preset_number_label, text);
    }

    if (!shown_valid || (ready != (shown.connected && (shown.hello_status == OPENRIG_HELLO_OK))) ||
        (status->presets_known != shown.presets_known) ||
        (strncmp(status->preset_name, shown.preset_name, sizeof(shown.preset_name)) != 0))
    {
        const char* name = "";
        if (ready && (status->preset_name[0] != 0))
            name = status->preset_name;
        else if (ready && status->presets_known)
            name = "(unnamed)";
        openrig_ui_set_wrapped_text(preset_name_label, &lv_font_montserrat_48,
                                    OPENRIG_UI_STAGE_NAME_WIDTH, name);
    }

    openrig_ui_refresh_chain(status, ready);
}

static void openrig_ui_refresh_presets(const OpenRigStatus* status)
{
    for (uint8_t slot = 0; slot < OPENRIG_PRESET_COUNT; slot++)
    {
        uint8_t filled = status->presets_known && ((status->preset[slot].flags & 1U) != 0);
        uint8_t active = slot == status->active_slot;
        uint8_t was_filled = shown_valid && shown.presets_known &&
                             ((shown.preset[slot].flags & 1U) != 0);
        uint8_t was_active = shown_valid && (slot == shown.active_slot);

        if (!shown_valid || (filled != was_filled) || (active != was_active))
            openrig_ui_set_card_style(preset_card[slot], active && filled, !filled);

        if (!shown_valid || (filled != was_filled) ||
            (strncmp(status->preset[slot].name, shown.preset[slot].name,
                      OPENRIG_PRESET_NAME_LENGTH) != 0))
        {
            if (!filled)
                openrig_ui_set_wrapped_text(preset_grid_name_label[slot], &lv_font_montserrat_20,
                                            OPENRIG_UI_PRESET_NAME_WIDTH, "--");
            else if (status->preset[slot].name[0] != 0)
                openrig_ui_set_wrapped_text(preset_grid_name_label[slot], &lv_font_montserrat_20,
                                            OPENRIG_UI_PRESET_NAME_WIDTH, status->preset[slot].name);
            else
                openrig_ui_set_wrapped_text(preset_grid_name_label[slot], &lv_font_montserrat_20,
                                            OPENRIG_UI_PRESET_NAME_WIDTH, "(unnamed)");
        }
    }
}

static void openrig_ui_refresh_blocks(const OpenRigStatus* status)
{
    static const char* const lane_name[OPENRIG_LANE_COUNT] = { "PRE", "A", "B", "POST" };
    uint8_t order[OPENRIG_BLOCK_COUNT];
    uint8_t lane[OPENRIG_BLOCK_COUNT];
    char hint[128];

    if (!status->blocks_known || status->chain_loading)
    {
        const char* message = status->connected ? "Loading blocks..." :
                              "Connect ToneX One to load blocks";
        if (lv_obj_has_flag(block_loading_label, LV_OBJ_FLAG_HIDDEN))
            lv_obj_clear_flag(block_loading_label, LV_OBJ_FLAG_HIDDEN);
        openrig_ui_set_text_if_changed(block_loading_label, message);
        lv_obj_add_flag(block_hint_label, LV_OBJ_FLAG_HIDDEN);
        for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
            lv_obj_add_flag(block_card[index], LV_OBJ_FLAG_HIDDEN);
        blocks_shown_valid = 0;
        return;
    }

    if (!lv_obj_has_flag(block_loading_label, LV_OBJ_FLAG_HIDDEN))
        lv_obj_add_flag(block_loading_label, LV_OBJ_FLAG_HIDDEN);
    if (lv_obj_has_flag(block_hint_label, LV_OBJ_FLAG_HIDDEN))
        lv_obj_clear_flag(block_hint_label, LV_OBJ_FLAG_HIDDEN);

    if (openrig_ui_split_shown(status))
    {
        char summary[64];
        openrig_ui_split_summary(&status->chain, summary, sizeof(summary));
        snprintf(hint, sizeof(hint), "Parallel: %s  |  Tap toggle  |  Hold settings", summary);
    }
    else
    {
        snprintf(hint, sizeof(hint), "Tap a block to toggle  |  Hold a block for settings");
    }
    openrig_ui_set_text_if_changed(block_hint_label, hint);

    openrig_ui_display_order(status, order, lane);
    for (uint8_t index = 0; index < OPENRIG_BLOCK_COUNT; index++)
    {
        uint8_t id = order[index];
        const OpenRigBlock* block = &status->block[id];
        uint8_t was_known = shown_valid && shown.blocks_known && blocks_shown_valid;
        const OpenRigBlock* old = &shown.block[blocks_shown_order[index]];
        uint8_t changed = !was_known || (id != blocks_shown_order[index]) ||
                          (lane[index] != blocks_shown_lane[index]) ||
                          (block->category != old->category) || (block->model != old->model);
        uint8_t active = (block->flags & 1U) != 0;
        uint8_t was_active = !changed && ((old->flags & 1U) != 0);
        const OpenRigCategoryStyle* style = openrig_ui_category(block->category);

        if (lv_obj_has_flag(block_card[index], LV_OBJ_FLAG_HIDDEN))
            lv_obj_clear_flag(block_card[index], LV_OBJ_FLAG_HIDDEN);

        if (changed)
        {
            const OpenRigCatalogModel* model = openrig_catalog_find_model(block->category, block->model);
            char text[32];
            uint32_t lane_color = OPENRIG_UI_COLOR_MUTED;

            if (model != NULL)
                snprintf(text, sizeof(text), "%s", model->name);
            else
                snprintf(text, sizeof(text), "Model %u", block->model);
            lv_img_set_src(block_icon[index], openrig_icon_large[style->icon]);
            openrig_ui_set_wrapped_text(block_model_label[index], &lv_font_montserrat_20,
                                        OPENRIG_UI_BLOCK_NAME_WIDTH, text);
            if (lane[index] < OPENRIG_LANE_COUNT)
            {
                // Parallel presets: the lane replaces the long category name.
                snprintf(text, sizeof(text), "%s %s", lane_name[lane[index]], style->short_name);
                if (lane[index] == OPENRIG_LANE_A)
                    lane_color = OPENRIG_UI_LANE_A_COLOR;
                else if (lane[index] == OPENRIG_LANE_B)
                    lane_color = OPENRIG_UI_LANE_B_COLOR;
                lv_label_set_text(block_category_label[index], text);
            }
            else
            {
                lv_label_set_text(block_category_label[index], openrig_catalog_category_name(block->category));
            }
            lv_obj_set_style_text_color(block_category_label[index], lv_color_hex(lane_color), LV_PART_MAIN);
        }
        if (changed || (active != was_active))
        {
            openrig_ui_style_block(block_card[index], block_icon[index], style, active);
            lv_obj_set_style_text_color(block_model_label[index],
                                        lv_color_hex(active ? OPENRIG_UI_COLOR_TEXT : OPENRIG_UI_COLOR_MUTED),
                                        LV_PART_MAIN);
        }
    }
    memcpy(blocks_shown_order, order, sizeof(blocks_shown_order));
    memcpy(blocks_shown_lane, lane, sizeof(blocks_shown_lane));
    blocks_shown_valid = 1;
}

static void openrig_ui_refresh_global(const OpenRigStatus* status)
{
    char text[40];

    for (uint8_t index = 0; index < OPENRIG_UI_GLOBAL_SLIDER_COUNT; index++)
    {
        uint8_t parameter = global_slider_def[index].parameter;
        uint8_t value = status->parameters[parameter];
        const char* unit = "";

        if (status->parameters_known && status->parameter_valid[parameter])
        {
            lv_obj_clear_state(global_knob[index], LV_STATE_DISABLED);
            if (!lv_obj_has_state(global_knob[index], LV_STATE_PRESSED) &&
                (lv_arc_get_value(global_knob[index]) != value))
            {
                ui_updating = 1;
                lv_arc_set_value(global_knob[index], value);
                ui_updating = 0;
            }
            openrig_ui_format_global(text, sizeof(text), &unit, index, value);
        }
        else
        {
            lv_obj_add_state(global_knob[index], LV_STATE_DISABLED);
            // Older OpenRig firmware omits newer settings such as the limiter.
            snprintf(text, sizeof(text), "%s", status->parameters_known ? "N/A" : "--");
        }
        openrig_ui_set_text_if_changed(global_value_label[index], text);
        openrig_ui_set_text_if_changed(global_unit_label[index], unit);
    }

    for (uint8_t index = 0; index < OPENRIG_UI_GLOBAL_TOGGLE_COUNT; index++)
    {
        const OpenRigGlobalToggle* def = &global_toggle_def[index];
        uint8_t known = status->parameters_known && status->parameter_valid[def->parameter];
        uint8_t on = known && (status->parameters[def->parameter] >= def->on_threshold);
        uint8_t was_known = shown_valid && shown.parameters_known &&
                            shown.parameter_valid[def->parameter];
        uint8_t was_on = was_known && (shown.parameters[def->parameter] >= def->on_threshold);

        if (known)
        {
            lv_obj_clear_state(global_toggle[index], LV_STATE_DISABLED);
            openrig_ui_set_text_if_changed(global_toggle_state[index], on ? def->on_text : def->off_text);
        }
        else
        {
            lv_obj_add_state(global_toggle[index], LV_STATE_DISABLED);
            openrig_ui_set_text_if_changed(global_toggle_state[index],
                                           status->parameters_known ? "N/A" : "--");
        }
        if (!shown_valid || (on != was_on) || (known != was_known))
            openrig_ui_set_card_style(global_toggle[index], on, !known);
    }
}

static void openrig_ui_refresh_block_editor(const OpenRigStatus* status)
{
    const OpenRigBlock* block;
    const OpenRigCatalogModel* model;
    char text[64];

    if (!status->blocks_known)
    {
        lv_obj_add_flag(block_editor_panel, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (lv_obj_has_flag(block_editor_panel, LV_OBJ_FLAG_HIDDEN))
        return;

    block = &status->block[editor_block];
    model = openrig_catalog_find_model(block->category, block->model);
    if (model != NULL)
        snprintf(text, sizeof(text), "%s  -  %s", openrig_catalog_block_slot(editor_block), model->name);
    else
        snprintf(text, sizeof(text), "%s  -  %s %u",
                 openrig_catalog_block_slot(editor_block),
                 openrig_catalog_category_name(block->category), block->model);
    openrig_ui_set_text_if_changed(block_editor_title, text);

    {
        const OpenRigCategoryStyle* style = openrig_ui_category(block->category);
        lv_color_t accent = lv_color_hex(style->color);

        if (lv_img_get_src(block_editor_icon) != openrig_icon_large[style->icon])
            lv_img_set_src(block_editor_icon, openrig_icon_large[style->icon]);
        if (lv_color_to32(lv_obj_get_style_img_recolor(block_editor_icon, LV_PART_MAIN)) !=
            lv_color_to32(accent))
        {
            lv_obj_set_style_img_recolor(block_editor_icon, accent, LV_PART_MAIN);
            lv_obj_set_style_border_color(block_editor_panel, accent, LV_PART_MAIN);
            for (uint8_t index = 0; index < OPENRIG_BLOCK_PARAMETER_COUNT; index++)
                lv_obj_set_style_arc_color(block_editor_knob[index], accent, LV_PART_INDICATOR);
        }
    }

    for (uint8_t index = 0; index < OPENRIG_BLOCK_PARAMETER_COUNT; index++)
    {
        const char* name;
        uint8_t used = model == NULL || ((model->parameter_used_mask & (1U << index)) != 0);
        if (model != NULL)
            name = model->parameter[index];
        else
        {
            snprintf(editor_parameter_name[index], sizeof(editor_parameter_name[index]),
                     "Param %u", (unsigned)index + 1);
            name = editor_parameter_name[index];
        }

        if (!used)
        {
            if (!lv_obj_has_flag(block_editor_knob[index], LV_OBJ_FLAG_HIDDEN))
            {
                lv_obj_add_flag(block_editor_knob[index], LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(block_editor_face[index], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_bg_color(block_editor_card[index], lv_color_hex(OPENRIG_UI_COLOR_EMPTY),
                                          LV_PART_MAIN);
            }
            openrig_ui_set_text_if_changed(block_editor_parameter_label[index], "");
            openrig_ui_set_text_if_changed(block_editor_value_label[index], "");
            continue;
        }

        if (lv_obj_has_flag(block_editor_knob[index], LV_OBJ_FLAG_HIDDEN))
        {
            lv_obj_clear_flag(block_editor_knob[index], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(block_editor_face[index], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(block_editor_card[index], lv_color_hex(OPENRIG_UI_COLOR_PANEL),
                                      LV_PART_MAIN);
        }
        // Leave the knob alone while it is being turned so pedal echoes cannot fight the finger.
        if (!lv_obj_has_state(block_editor_knob[index], LV_STATE_PRESSED) &&
            (lv_arc_get_value(block_editor_knob[index]) != block->parameter[index]))
        {
            ui_updating = 1;
            lv_arc_set_value(block_editor_knob[index], block->parameter[index]);
            ui_updating = 0;
        }
        openrig_ui_set_text_if_changed(block_editor_parameter_label[index], name);
        if (!lv_obj_has_state(block_editor_knob[index], LV_STATE_PRESSED))
        {
            snprintf(text, sizeof(text), "%u%%", openrig_ui_percent(block->parameter[index]));
            openrig_ui_set_text_if_changed(block_editor_value_label[index], text);
        }
    }
}

static uint32_t openrig_ui_tuner_color(int cents)
{
    if (abs(cents) <= OPENRIG_UI_IN_TUNE_CENTS)
        return OPENRIG_UI_COLOR_IN_TUNE;
    return (abs(cents) <= OPENRIG_UI_CLOSE_CENTS) ? OPENRIG_UI_COLOR_WARN : OPENRIG_UI_COLOR_ERR;
}

static void openrig_ui_place_needle(int16_t cents_x16)
{
    // One degree of sweep per cent; lv_trigo uses whole degrees, so interpolate for smoothness.
    int32_t tenths = ((int32_t)cents_x16 * OPENRIG_UI_TUNER_SWEEP * 10) / (2 * OPENRIG_UI_CENTS_RANGE * 16);
    int16_t angle = (int16_t)(tenths / 10);
    int32_t frac = tenths % 10;
    int32_t sine;
    int32_t cosine;

    if (frac < 0)
    {
        angle--;
        frac += 10;
    }
    sine = (lv_trigo_sin(angle) * (10 - frac) + lv_trigo_sin(angle + 1) * frac) / 10;
    cosine = (lv_trigo_cos(angle) * (10 - frac) + lv_trigo_cos(angle + 1) * frac) / 10;
    tuner_needle_points[0].x = OPENRIG_UI_TUNER_CX + (lv_coord_t)((OPENRIG_UI_TUNER_NEEDLE_IN * sine) / 32767);
    tuner_needle_points[0].y = OPENRIG_UI_TUNER_CY - (lv_coord_t)((OPENRIG_UI_TUNER_NEEDLE_IN * cosine) / 32767);
    tuner_needle_points[1].x = OPENRIG_UI_TUNER_CX + (lv_coord_t)((OPENRIG_UI_TUNER_NEEDLE_OUT * sine) / 32767);
    tuner_needle_points[1].y = OPENRIG_UI_TUNER_CY - (lv_coord_t)((OPENRIG_UI_TUNER_NEEDLE_OUT * cosine) / 32767);
    lv_line_set_points(tuner_needle, tuner_needle_points, 2);
}

static void openrig_ui_refresh_tuner(const OpenRigStatus* status)
{
    char text[32];
    uint8_t has_note = status->tuner_active && (status->tuner_note > 0);
    uint8_t note = has_note ? status->tuner_note : 0;
    int cents = status->tuner_cents;
    int16_t target_x16;
    int16_t shown_cents;
    uint32_t color;

    if (!status->tuner_on)
    {
        if (!lv_obj_has_flag(tuner_panel, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(tuner_panel, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (lv_obj_has_flag(tuner_panel, LV_OBJ_FLAG_HIDDEN))
    {
        lv_obj_clear_flag(tuner_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(tuner_panel);
        tuner_shown_note = 0xFF;
    }

    if (!has_note)
    {
        if (tuner_shown_note == 0)
            return;
        tuner_shown_note = 0;
        lv_label_set_text(tuner_note_label, "-");
        lv_obj_set_style_text_color(tuner_note_label, lv_color_hex(OPENRIG_UI_COLOR_ICON_OFF), LV_PART_MAIN);
        lv_obj_align(tuner_note_label, LV_ALIGN_TOP_MID, 0, 165);
        lv_label_set_text(tuner_sharp_label, "");
        lv_label_set_text(tuner_octave_label, "");
        lv_label_set_text(tuner_cents_label, "Play a string");
        lv_obj_set_style_text_color(tuner_cents_label, lv_color_hex(OPENRIG_UI_COLOR_MUTED), LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_flat_arrow, lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_sharp_arrow, lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
        lv_obj_add_flag(tuner_needle, LV_OBJ_FLAG_HIDDEN);
        // Values outside the scale light no ticks.
        lv_meter_set_indicator_start_value(tuner_meter, tuner_lit_ticks, OPENRIG_UI_CENTS_RANGE + 1);
        lv_meter_set_indicator_end_value(tuner_meter, tuner_lit_ticks, OPENRIG_UI_CENTS_RANGE + 1);
        return;
    }

    if (cents > OPENRIG_UI_CENTS_RANGE)
        cents = OPENRIG_UI_CENTS_RANGE;
    if (cents < -OPENRIG_UI_CENTS_RANGE)
        cents = -OPENRIG_UI_CENTS_RANGE;
    target_x16 = (int16_t)(cents * 16);

    // A new note snaps the needle; within a note it eases halfway per refresh to hide jitter.
    if (note != tuner_shown_note)
    {
        tuner_shown_note = note;
        tuner_shown_x16 = target_x16;
        tuner_shown_color = 0;
        snprintf(text, sizeof(text), "%c", note_name[note % 12][0]);
        lv_label_set_text(tuner_note_label, text);
        lv_label_set_text(tuner_sharp_label, note_name[note % 12][1] == '#' ? "#" : "");
        snprintf(text, sizeof(text), "%d", (note / 12) - 1);
        lv_label_set_text(tuner_octave_label, text);
        lv_obj_align(tuner_note_label, LV_ALIGN_TOP_MID, (note_name[note % 12][1] == '#') ? -16 : 0, 165);
        lv_obj_align_to(tuner_sharp_label, tuner_note_label, LV_ALIGN_OUT_RIGHT_TOP, 2, 28);
        lv_obj_align_to(tuner_octave_label, tuner_note_label, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, -26);
        lv_obj_clear_flag(tuner_needle, LV_OBJ_FLAG_HIDDEN);
    }
    else if (tuner_shown_x16 != target_x16)
    {
        int16_t step = (int16_t)((target_x16 - tuner_shown_x16) / 2);
        tuner_shown_x16 = (int16_t)(tuner_shown_x16 + (step != 0 ? step : (target_x16 - tuner_shown_x16)));
    }
    else if ((status->tuner_cents == shown.tuner_cents) && shown_valid && shown.tuner_on)
    {
        return;
    }

    shown_cents = (int16_t)(tuner_shown_x16 / 16);
    openrig_ui_place_needle(tuner_shown_x16);
    lv_meter_set_indicator_start_value(tuner_meter, tuner_lit_ticks, shown_cents < 0 ? shown_cents : 0);
    lv_meter_set_indicator_end_value(tuner_meter, tuner_lit_ticks, shown_cents > 0 ? shown_cents : 0);

    snprintf(text, sizeof(text), "%+d cents", status->tuner_cents);
    openrig_ui_set_text_if_changed(tuner_cents_label, text);

    color = openrig_ui_tuner_color(status->tuner_cents);
    if (color != tuner_shown_color)
    {
        lv_color_t value = lv_color_hex(color);
        uint8_t in_tune = color == OPENRIG_UI_COLOR_IN_TUNE;

        tuner_shown_color = color;
        tuner_lit_ticks->type_data.scale_lines.color_start = value;
        tuner_lit_ticks->type_data.scale_lines.color_end = value;
        lv_obj_invalidate(tuner_meter);
        lv_obj_set_style_line_color(tuner_needle, value, LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_note_label, in_tune ? value : lv_color_hex(OPENRIG_UI_COLOR_TEXT),
                                    LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_sharp_label, in_tune ? value : lv_color_hex(OPENRIG_UI_COLOR_TEXT),
                                    LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_cents_label, value, LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_flat_arrow,
                                    (in_tune || (status->tuner_cents < 0)) ? value :
                                    lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_sharp_arrow,
                                    (in_tune || (status->tuner_cents > 0)) ? value :
                                    lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
    }
    else if (color != OPENRIG_UI_COLOR_IN_TUNE)
    {
        lv_color_t value = lv_color_hex(color);
        lv_obj_set_style_text_color(tuner_flat_arrow, (status->tuner_cents < 0) ? value :
                                    lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
        lv_obj_set_style_text_color(tuner_sharp_arrow, (status->tuner_cents > 0) ? value :
                                    lv_color_hex(OPENRIG_UI_COLOR_LINE), LV_PART_MAIN);
    }
}

void openrig_ui_refresh(void)
{
    OpenRigStatus status;
    uint32_t now = openrig_ui_now_ms();

    if (!initialized || ((now - last_refresh_ms) < OPENRIG_UI_REFRESH_MS))
        return;
    last_refresh_ms = now;

    if (!openrig_usb_get_status(&status))
        return;

    if (!status.connected || (status.hello_status != OPENRIG_HELLO_OK))
    {
        blocks_request_sent = 0;
        parameters_request_sent = 0;
    }
    else if ((current_view == OPENRIG_VIEW_BLOCKS) && !blocks_request_sent)
    {
        openrig_usb_request_blocks();
        blocks_request_sent = 1;
    }
    else if ((current_view == OPENRIG_VIEW_STAGE) && !status.blocks_known && !blocks_request_sent)
    {
        // One read per connection for the Stage signal chain; later preset changes are pushed
        // by the pedal with BLOCKS, so Stage never polls.
        openrig_usb_request_blocks();
        blocks_request_sent = 1;
    }
    else if ((current_view == OPENRIG_VIEW_GLOBAL) && !parameters_request_sent)
    {
        openrig_usb_request_parameters();
        parameters_request_sent = 1;
    }

    openrig_ui_refresh_tuner(&status);
    openrig_ui_refresh_stage(&status);
    openrig_ui_refresh_presets(&status);
    openrig_ui_refresh_blocks(&status);
    openrig_ui_refresh_global(&status);
    openrig_ui_refresh_block_editor(&status);
    shown = status;
    shown_valid = 1;
}

#else

void openrig_ui_init(void)
{
}

void openrig_ui_refresh(void)
{
}

#endif
