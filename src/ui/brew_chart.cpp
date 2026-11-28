// MashTouch - ESP32-S3 touchscreen brew controller
// Copyright (C) 2026 MashTouch contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Chart page of the brew screen (second tile, swipe left from the brew
// page): temperature and setpoint over 20 min, 1 h or the whole history,
// with labelled axes, and heater power and pump state as bands below.
//
// Layout (468 x 268): header 44 (back, temperature, window buttons), plot
// 146 with the y axis on its left, x axis 22, heater band 12, pump band 8,
// page dots at the bottom (drawn by the brew screen).

#include "brew_chart.h"

#include <math.h>
#include <stdio.h>

#include <algorithm>

#include "app/controller.h"
#include "app/history.h"
#include "ui.h"

namespace ui {
namespace brew_chart {
namespace {

using controller::Mode;

constexpr int kW = 468;
constexpr int kPlotX = 40, kPlotY = 50, kPlotW = kW - kPlotX, kPlotH = 146;
constexpr int kPlotPad = 2;
constexpr int kPlotPoints = 214;  // about 2 px per point
constexpr int kMinWindow = 120;   // samples: 20 min
constexpr int kWindows[] = {120, 360, 0};  // 20 min, 1 h, everything
const char* const kWindowNames[] = {"20m", "1h", "All"};

lv_obj_t* tempLabel;
lv_obj_t* infoLabel;
lv_obj_t* plot;
lv_chart_series_t* tempSer;
lv_chart_series_t* spSer;
lv_obj_t* yScale;
lv_obj_t* xScale;
lv_obj_t* heatBand;
lv_chart_series_t* heatSer;
lv_obj_t* pumpBand;
lv_chart_series_t* pumpSer;
lv_obj_t* winBtn[3];
int window = 0;  // index into kWindows; kept while the firmware runs
uint32_t shownKey;
int shownWindow;
char xText[8][8];
const char* xSrc[9];

// Y range of the plot, in tenths of a display degree.
struct Range {
  int32_t lo;
  int32_t hi;
};

int32_t floorTo(int32_t v, int32_t step) { return v >= 0 ? v / step * step : -((-v + step - 1) / step * step); }
int32_t ceilTo(int32_t v, int32_t step) { return -floorTo(-v, step); }

// Tenths of a degree C -> tenths of a display degree.
int32_t toTenths(int32_t c10) { return (int32_t)lroundf(toDisplay(c10 / 10.0f) * 10.0f); }

void setPoints(lv_obj_t* chart, int points) {
  if (chart && (int)lv_chart_get_point_count(chart) != points) lv_chart_set_point_count(chart, (uint32_t)points);
}

// Fills the line chart and, when given, the heater and pump bands.
Range fillAll(lv_obj_t* chart, lv_chart_series_t* temp, lv_chart_series_t* sp, int windowSamples, int maxPoints,
              lv_obj_t* heatChart, lv_chart_series_t* heat, lv_obj_t* pumpChart, lv_chart_series_t* pump) {
  const int n = history::count();
  const int w = windowSamples > 0 ? windowSamples : std::max(n, kMinWindow);
  const int points = std::min(w, maxPoints);
  setPoints(chart, points);
  setPoints(heatChart, points);
  setPoints(pumpChart, points);
  int32_t* tp = lv_chart_get_y_array(chart, temp);
  int32_t* spp = lv_chart_get_y_array(chart, sp);
  int32_t* hp = heatChart ? lv_chart_get_y_array(heatChart, heat) : nullptr;
  int32_t* pp = pumpChart ? lv_chart_get_y_array(pumpChart, pump) : nullptr;
  const int start = n - w;  // may be negative: no data yet at the left
  int32_t lo = INT32_MAX, hi = INT32_MIN;
  for (int k = 0; k < points; k++) {
    int a = start + (int)((int64_t)k * w / points);
    int b = start + (int)((int64_t)(k + 1) * w / points);
    int32_t sum = 0;
    int cnt = 0;
    int16_t lastSp = history::kNone;
    uint8_t duty = 0, on = 0;
    for (int i = std::max(a, 0); i < std::min(b, n); i++) {
      const history::Sample& s = history::at(i);
      if (s.temp10 != history::kNone) {
        sum += s.temp10;
        cnt++;
      }
      lastSp = s.sp10;
      duty = std::max(duty, s.duty);
      on |= s.pump;
    }
    tp[k] = cnt ? toTenths(sum / cnt) : LV_CHART_POINT_NONE;
    spp[k] = lastSp != history::kNone ? toTenths(lastSp) : LV_CHART_POINT_NONE;
    if (hp) hp[k] = duty;
    if (pp) pp[k] = on ? 100 : 0;
    for (int32_t v : {tp[k], spp[k]}) {
      if (v == LV_CHART_POINT_NONE) continue;
      lo = std::min(lo, v);
      hi = std::max(hi, v);
    }
  }
  if (lo > hi) {  // no data: an empty 10..70 °C frame
    lo = toTenths(100);
    hi = toTenths(700);
  }
  // At least 10 °C, rounded out to 5 display degrees, with a little margin.
  const int32_t minSpan = (int32_t)lroundf(deltaToDisplay(10) * 10);
  lo = floorTo(lo - 5, 50);
  hi = ceilTo(hi + 5, 50);
  if (hi - lo < minSpan) {
    lo -= ceilTo((minSpan - (hi - lo)) / 2, 50);
    hi = std::max(hi, ceilTo(lo + minSpan, 50));
  }
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, lo, hi);
  lv_chart_refresh(chart);
  if (heatChart) lv_chart_refresh(heatChart);
  if (pumpChart) lv_chart_refresh(pumpChart);
  return Range{lo, hi};
}

// Minutes between x-axis ticks for a window of m minutes (at most 7 ticks).
int xStep(int m) { return m <= 20 ? 5 : m <= 60 ? 10 : m <= 120 ? 20 : m <= 180 ? 30 : 60; }

// Degrees between y-axis ticks for a span of s display degrees.
int yStep(int s) { return s <= 30 ? 5 : s <= 60 ? 10 : s <= 120 ? 20 : 50; }

void refresh(bool force) {
  uint32_t key = dataKey();
  if (!force && key == shownKey && window == shownWindow) return;
  shownKey = key;
  shownWindow = window;
  for (int i = 0; i < 3; i++) kit::setColor(winBtn[i], i == window ? kit::accent() : kit::panel());

  // Window in minutes; "All" is rounded up to whole x-axis steps.
  int w = kWindows[window];
  int minutes;
  if (w == 0) {
    int n = std::max(history::count(), kMinWindow);
    minutes = (int)((n * history::kStepS + 59) / 60);
    minutes = ceilTo(minutes, xStep(minutes));
    w = (int)(minutes * 60 / history::kStepS);
  } else {
    minutes = (int)(w * history::kStepS / 60);
  }
  Range r = fillAll(plot, tempSer, spSer, w, kPlotPoints, heatBand, heatSer, pumpBand, pumpSer);

  // Y axis: whole steps from lo to hi (hi raised to the next step).
  int step = yStep((r.hi - r.lo) / 10);
  r.hi = r.lo + ceilTo(r.hi - r.lo, step * 10);
  lv_chart_set_range(plot, LV_CHART_AXIS_PRIMARY_Y, r.lo, r.hi);
  int yTicks = (r.hi - r.lo) / (step * 10) + 1;
  lv_scale_set_range(yScale, r.lo / 10, r.hi / 10);
  lv_scale_set_total_tick_count(yScale, (uint32_t)yTicks);

  // X axis: minutes before now.
  int xs = xStep(minutes);
  int xTicks = minutes / xs + 1;
  for (int i = 0; i < xTicks && i < 8; i++) {
    int v = -minutes + i * xs;
    if (v == 0) snprintf(xText[i], sizeof(xText[i]), "now");
    else if (xs >= 60) snprintf(xText[i], sizeof(xText[i]), "%dh", v / 60);
    else snprintf(xText[i], sizeof(xText[i]), "%d", v);
    xSrc[i] = xText[i];
  }
  xSrc[std::min(xTicks, 8)] = nullptr;
  lv_scale_set_range(xScale, -minutes, 0);
  lv_scale_set_total_tick_count(xScale, (uint32_t)xTicks);
  lv_scale_set_text_src(xScale, xSrc);
  lv_obj_invalidate(xScale);

  lv_chart_set_div_line_count(plot, (uint8_t)yTicks, (uint8_t)xTicks);
  lv_chart_refresh(plot);
}

lv_obj_t* scale(lv_obj_t* tile, lv_scale_mode_t mode) {
  lv_obj_t* s = lv_scale_create(tile);
  lv_scale_set_mode(s, mode);
  lv_scale_set_major_tick_every(s, 1);
  lv_scale_set_label_show(s, true);
  lv_obj_set_style_pad_all(s, 0, 0);
  lv_obj_set_style_line_color(s, kit::dim(), LV_PART_MAIN);
  lv_obj_set_style_line_width(s, 1, LV_PART_MAIN);
  lv_obj_set_style_line_color(s, kit::dim(), LV_PART_INDICATOR);
  lv_obj_set_style_line_width(s, 1, LV_PART_INDICATOR);
  lv_obj_set_style_length(s, 4, LV_PART_INDICATOR);
  lv_obj_set_style_text_font(s, kit::kSmall, LV_PART_INDICATOR);
  lv_obj_set_style_text_color(s, kit::dim(), LV_PART_INDICATOR);
  return s;
}

lv_obj_t* band(lv_obj_t* tile, int y, int h, const char* name, lv_color_t c, lv_chart_series_t** ser) {
  lv_obj_t* l = kit::label(tile, name, kit::kSmall);
  lv_obj_set_style_text_color(l, kit::dim(), 0);
  lv_obj_set_pos(l, 0, y + h / 2 - 8);
  lv_obj_t* b = lv_chart_create(tile);
  lv_obj_set_pos(b, kPlotX, y);
  lv_obj_set_size(b, kPlotW, h);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(b, LV_CHART_TYPE_BAR);
  lv_chart_set_range(b, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
  lv_chart_set_div_line_count(b, 0, 0);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_set_style_pad_column(b, 0, 0);
  lv_obj_set_style_radius(b, 0, 0);
  lv_obj_set_style_radius(b, 0, LV_PART_ITEMS);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_set_style_bg_color(b, kit::panel(), 0);
  *ser = lv_chart_add_series(b, c, LV_CHART_AXIS_PRIMARY_Y);
  return b;
}

}  // namespace

uint32_t dataKey() {
  int n = history::count();
  return n ? history::at(n - 1).t ^ (uint32_t)n : 0;
}

bool rate(float& cPerMin) {
  const int n = history::count();
  if (n < 2) return false;
  const uint32_t newest = history::at(n - 1).t;
  // Least squares over (minutes before newest, temperature).
  double sx = 0, sy = 0, sxx = 0, sxy = 0;
  int cnt = 0;
  float span = 0;
  for (int i = n - 1; i >= 0; i--) {
    const history::Sample& s = history::at(i);
    float x = (float)(newest - s.t) / 60.0f;
    if (x > 3.0f) break;
    if (s.temp10 == history::kNone) continue;
    float y = s.temp10 / 10.0f;
    sx += x;
    sy += y;
    sxx += x * x;
    sxy += x * y;
    cnt++;
    span = x;
  }
  double d = cnt * sxx - sx * sx;
  if (cnt < 6 || span < 1.0f || d <= 0) return false;
  cPerMin = (float)(-(cnt * sxy - sx * sy) / d);  // x counts backwards
  return true;
}

void create(lv_obj_t* tile, kit::Fn back) {
  shownKey = 0;
  shownWindow = -1;

  // ---- Header: back, temperature + setpoint/timer, window buttons
  lv_obj_t* b = kit::button(tile, LV_SYMBOL_LEFT " Brew", back);
  lv_obj_set_size(b, 104, 44);
  lv_obj_set_pos(b, 0, 0);
  tempLabel = kit::label(tile, "--.-", kit::kLarge);
  lv_obj_set_pos(tempLabel, 112, -2);
  infoLabel = kit::label(tile, "", kit::kSmall);
  lv_obj_set_style_text_color(infoLabel, kit::dim(), 0);
  lv_obj_set_pos(infoLabel, 112, 28);
  const int bw = 56;
  for (int i = 0; i < 3; i++) {
    winBtn[i] = kit::button(tile, kWindowNames[i], [i]() {
      window = i;
      refresh(true);
    });
    lv_obj_set_size(winBtn[i], bw, 44);
    lv_obj_set_style_pad_hor(winBtn[i], 4, 0);
    lv_obj_set_pos(winBtn[i], kW - (3 - i) * bw - (2 - i) * kit::kPad, 0);
  }

  // ---- Plot with its axes
  plot = lv_chart_create(tile);
  lv_obj_set_pos(plot, kPlotX, kPlotY);
  lv_obj_set_size(plot, kPlotW, kPlotH);
  lv_obj_remove_flag(plot, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(plot, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(plot, LV_CHART_TYPE_LINE);
  lv_obj_set_style_size(plot, 0, 0, LV_PART_INDICATOR);  // no point markers
  lv_obj_set_style_line_width(plot, 2, LV_PART_ITEMS);
  lv_obj_set_style_pad_all(plot, kPlotPad, 0);
  lv_obj_set_style_bg_color(plot, kit::panel(), 0);
  lv_obj_set_style_border_width(plot, 0, 0);
  lv_obj_set_style_line_color(plot, lv_color_hex(0x3A4048), LV_PART_MAIN);  // grid
  spSer = lv_chart_add_series(plot, kit::dim(), LV_CHART_AXIS_PRIMARY_Y);
  tempSer = lv_chart_add_series(plot, kit::heat(), LV_CHART_AXIS_PRIMARY_Y);

  yScale = scale(tile, LV_SCALE_MODE_VERTICAL_LEFT);
  lv_obj_set_pos(yScale, 0, kPlotY + kPlotPad);
  lv_obj_set_size(yScale, kPlotX - 2, kPlotH - 2 * kPlotPad);
  xScale = scale(tile, LV_SCALE_MODE_HORIZONTAL_BOTTOM);
  lv_obj_set_pos(xScale, kPlotX + kPlotPad, kPlotY + kPlotH);
  lv_obj_set_size(xScale, kPlotW - 2 * kPlotPad, 22);

  // ---- Heater power and pump below
  heatBand = band(tile, 222, 12, "Heat", kit::heat(), &heatSer);
  pumpBand = band(tile, 240, 8, "Pump", kit::pump(), &pumpSer);

  update();
}

void update() {
  const controller::Status& st = controller::status();
  char t[16], tm[16], buf[64];
  if (st.tempOk) fmtTemp(t, sizeof(t), st.tempC);
  else snprintf(t, sizeof(t), "--.-%s", unit());
  lv_label_set_text(tempLabel, t);
  lv_obj_set_style_text_color(tempLabel, st.reached ? kit::good() : lv_color_white(), 0);

  if (st.mode == Mode::Idle) {
    buf[0] = 0;
  } else {
    fmtTemp(t, sizeof(t), st.setpointC);
    bool up = (st.mode == Mode::Auto && st.phase == ::brew::Phase::Cooling) ||
              (st.mode == Mode::Manual && !st.manualCountdown);
    if (st.mode == Mode::Autotune) tm[0] = 0;
    else fmtTime(tm, sizeof(tm), up ? st.elapsedMs : st.remainingMs);
    snprintf(buf, sizeof(buf), LV_SYMBOL_RIGHT " %s   %s", t, tm);
  }
  lv_label_set_text(infoLabel, buf);

  refresh(false);
}

}  // namespace brew_chart
}  // namespace ui
