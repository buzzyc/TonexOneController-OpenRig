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

#ifndef _OPENRIG_CATALOG_H
#define _OPENRIG_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint8_t category;
    uint8_t model;
    const char* name;
    const char* short_name;         // at most 14 characters, for tiles
    const char* parameter[4];
    const char* parameter_short[4];
    uint8_t parameter_used_mask;
} OpenRigCatalogModel;

const OpenRigCatalogModel* openrig_catalog_find_model(uint8_t category, uint8_t model);
const char* openrig_catalog_category_name(uint8_t category);
const char* openrig_catalog_block_slot(uint8_t id);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
