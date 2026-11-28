// MashTouch - ESP32-S3 touchscreen brew controller
// Copyright (C) 2026 MashTouch contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Temperature chart from the controller's history (src/app/history: one
// sample every 10 s, 6 h deep): the chart page of the brew screen, and the
// heating/cooling rate shown on the brew page.
#pragma once
#include <lvgl.h>
#include <stdint.h>

#include "kit.h"

namespace ui {
namespace brew_chart {

// Changes whenever the history gets a new sample (also once it is full).
uint32_t dataKey();

// Temperature change in °C per minute of controller time: a least-squares
// fit over the last 3 minutes of history. False until there are enough
// valid samples (at least 6, spanning a minute or more).
bool rate(float& cPerMin);

// The chart page, built into a tileview tile. back() returns to the brew page.
void create(lv_obj_t* tile, kit::Fn back);
void update();

}  // namespace brew_chart
}  // namespace ui
