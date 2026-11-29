// MashTouch - ESP32-S3 touchscreen brew controller
// Copyright (C) 2026 MashTouch contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>
#include <stdio.h>

#include <string>
#include <utility>
#include <vector>

#include "app/controller.h"
#include "bringup.h"
#include "core/settings.h"
#include "hal/display.h"
#include "kit.h"
#include "logo.h"
#include "net/updater.h"
#include "net/wifi.h"
#include "screens.h"

namespace ui {
namespace {

constexpr int kTopBarH = 40;
constexpr uint32_t kRefreshMs = 250;
constexpr uint32_t kSplashMs = 1500;  // start-up logo, then a fade

lv_obj_t* logoMark;
lv_obj_t* titleLabel;
lv_obj_t* statusLabel;
lv_obj_t* faultIcon;
lv_obj_t* simIcon;
lv_obj_t* heatIcon;
lv_obj_t* pumpIcon;
lv_obj_t* updateIcon;
lv_obj_t* wifiIcon;
lv_obj_t* content;
lv_obj_t* root = nullptr;

Screen cur = Screen::Home;
Screen pending = Screen::Home;
bool goQueued = false;
controller::Mode lastMode = controller::Mode::Idle;
lv_obj_t* alertBox = nullptr;  // open alerts (see showAlert)
void closeAlerts();


void build(Screen s) {
  kit::closePopups(alertBox);  // alerts stay until they get an OK
  if (root) lv_obj_delete(root);
  root = kit::box(content);
  lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
  cur = s;
  if (s == Screen::Home) lv_obj_remove_flag(logoMark, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(logoMark, LV_OBJ_FLAG_HIDDEN);
  switch (s) {
    case Screen::Home: setTitle("MashTouch"); home::create(root); break;
    case Screen::Brew: setTitle("Brew"); brew::create(root); break;
    case Screen::Recipes: setTitle("Recipes"); recipes::create(root); break;
    case Screen::RecipeEdit: setTitle("Edit recipe"); recipe_edit::create(root); break;
    case Screen::Settings: setTitle("Settings"); settings_screen::create(root); break;
    case Screen::Sensors: setTitle("Sensors"); sensors_screen::create(root); break;
    case Screen::Tools: setTitle("Tools"); tools::create(root); break;
    case Screen::Bringup: setTitle("Output test"); ui_bringup::create(root); break;
    case Screen::Wifi: setTitle("Wi-Fi"); wifi_screen::create(root); break;
  }
}

void updateScreen() {
  switch (cur) {
    case Screen::Home: home::update(); break;
    case Screen::Brew: brew::update(); break;
    case Screen::Recipes: recipes::update(); break;
    case Screen::RecipeEdit: recipe_edit::update(); break;
    case Screen::Settings: settings_screen::update(); break;
    case Screen::Sensors: sensors_screen::update(); break;
    case Screen::Tools: tools::update(); break;
    case Screen::Bringup: ui_bringup::update(); break;
    case Screen::Wifi: wifi_screen::update(); break;
  }
}


void updateTopBar(const controller::Status& st) {
  lv_label_set_text(faultIcon, st.faults ? LV_SYMBOL_WARNING : "");
  lv_label_set_text(simIcon, st.sim ? "SIM" : "");
  lv_label_set_text(heatIcon, st.heaterOn ? LV_SYMBOL_CHARGE : "");
  lv_label_set_text(pumpIcon, st.pumpOn ? LV_SYMBOL_REFRESH : "");
  // A newer firmware on the release page: a quiet notice, only while idle.
  bool update = st.mode == controller::Mode::Idle && updater::status().available;
  lv_label_set_text(updateIcon, update ? LV_SYMBOL_DOWNLOAD : "");
  wifi::Status w = wifi::status();
  lv_label_set_text(wifiIcon, w.connected || w.apOn ? LV_SYMBOL_WIFI : "");
  lv_obj_set_style_text_color(wifiIcon, w.connected ? lv_color_white() : kit::warn(), 0);
  char t[16];
  if (st.tempOk) fmtTemp(t, sizeof(t), st.tempC);
  else snprintf(t, sizeof(t), "--.-%s", unit());
  lv_label_set_text(statusLabel, t);
}

lv_obj_t* icon(lv_obj_t* bar, lv_color_t c) {
  lv_obj_t* l = kit::label(bar, "", kit::kNormal);
  lv_obj_set_style_text_color(l, c, 0);
  return l;
}

void tick(lv_timer_t*) {
  const controller::Status& st = controller::status();
  if (st.mode != lastMode) {
    if (lastMode == controller::Mode::Idle) go(Screen::Brew);
    else if (st.mode == controller::Mode::Idle && cur == Screen::Brew) go(Screen::Home);
    lastMode = st.mode;
  }
  updateTopBar(st);
  if (alertBox && !controller::alertsOpen()) closeAlerts();  // OK given elsewhere
  if (!goQueued) updateScreen();
}

// Open alerts in one message, newest first. It closes when the alerts are
// acknowledged here, in the web UI or with the Start button.
std::vector<std::pair<std::string, std::string>> alertLines;  // title, text

void closeAlerts() {
  if (alertBox) lv_obj_delete(alertBox);
  alertBox = nullptr;
  alertLines.clear();
}

void showAlert(const std::string& title, const std::string& text) {
  alertLines.insert(alertLines.begin(), std::make_pair(title, text));
  if (alertBox) lv_obj_delete(alertBox);
  std::string body;
  std::string head = alertLines.size() == 1 ? title : std::to_string(alertLines.size()) + " alerts";
  for (size_t i = 0; i < alertLines.size(); i++) {
    if (i) body += "\n\n";
    body += alertLines.size() == 1 ? alertLines[i].second : alertLines[i].first + ": " + alertLines[i].second;
  }
  alertBox = kit::message(head.c_str(), body.c_str(), []() {
    alertLines.clear();
    controller::ackAlerts();
  });
  // However it closes (OK, closeAlerts), forget the pointer.
  lv_obj_add_event_cb(alertBox, [](lv_event_t* ev) {
    if (lv_event_get_target(ev) == alertBox) alertBox = nullptr;
  }, LV_EVENT_DELETE, nullptr);
}

void onEvent(const events::Event& e) {
  using events::Type;
  char buf[96];
  switch (e.type) {
    case Type::Addition: {
      const auto& adds = controller::brewRecipe().additions;
      if (e.arg < 0 || e.arg >= (int)adds.size()) break;
      const auto& a = adds[e.arg];
      if (a.amount > 0) snprintf(buf, sizeof(buf), "%s %g %s", a.name.c_str(), a.amount, a.unit.c_str());
      else snprintf(buf, sizeof(buf), "%s", a.name.c_str());
      showAlert("Add now", buf);
      break;
    }
    case Type::TimerDone: showAlert("Timer", "The countdown has finished."); break;
    case Type::TempReached: kit::toast("Temperature reached"); break;
    case Type::HopstandReached: showAlert("Hopstand", "Temperature reached: stop the chiller."); break;
    case Type::BoilSoon: showAlert("Close to the boil", "Watch for a boil-over."); break;
    case Type::BoilStalled: {
      char t[16];
      fmtTemp(t, sizeof(t), controller::status().tempC);
      snprintf(buf, sizeof(buf), "The temperature stopped rising at %s.\nIs it boiling? Start the boil timer?", t);
      kit::confirm(buf, LV_SYMBOL_PLAY " Start timer", []() { controller::startTimerNow(); });
      break;
    }
    case Type::AutotuneDone: {
      const auto& h = settings::current().heater;
      snprintf(buf, sizeof(buf), "New PID gains (saved):\nkp %.2f  ki %.4f  kd %.1f", h.kp, h.ki, h.kd);
      showAlert("Autotune done", buf);
      break;
    }
    case Type::AutotuneFailed: showAlert("Autotune", "Autotune did not finish (timeout or fault)."); break;
    case Type::SensorFault: showAlert(LV_SYMBOL_WARNING " Sensor fault", "The heater and pump are off."); break;
    case Type::SafetyCut: showAlert(LV_SYMBOL_WARNING " Safety cut", "The heater is off."); break;
    default: break;
  }
}

}  // namespace

void begin() {
  display::setBrightness(settings::current().brightness);

  lv_indev_t* indev = lv_indev_get_next(nullptr);
  if (indev) lv_indev_set_long_press_time(indev, 800);  // hold-to-confirm

  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x111418), 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* bar = kit::box(scr);
  lv_obj_set_size(bar, LV_PCT(100), kTopBarH);
  lv_obj_set_style_bg_color(bar, kit::panel(), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(bar, 8, 0);

  lv_obj_t* home = kit::button(bar, LV_SYMBOL_HOME, []() { go(Screen::Home); });
  lv_obj_set_size(home, 56, kTopBarH);
  lv_obj_set_style_radius(home, 0, 0);
  logoMark = lv_image_create(bar);
  lv_image_set_src(logoMark, &mt_logo_mark);
  titleLabel = kit::label(bar, "", kit::kNormal);
  lv_obj_set_flex_grow(titleLabel, 1);
  faultIcon = icon(bar, kit::bad());
  simIcon = icon(bar, kit::warn());
  heatIcon = icon(bar, kit::heat());
  pumpIcon = icon(bar, kit::pump());
  updateIcon = icon(bar, kit::accent());
  lv_obj_add_flag(updateIcon, LV_OBJ_FLAG_CLICKABLE);
  kit::onClick(updateIcon, []() { go(Screen::Tools); });
  wifiIcon = icon(bar, lv_color_white());
  lv_obj_add_flag(wifiIcon, LV_OBJ_FLAG_CLICKABLE);
  kit::onClick(wifiIcon, []() { go(Screen::Wifi); });
  statusLabel = kit::label(bar, "", kit::kNormal);
  lv_obj_set_style_pad_right(statusLabel, 8, 0);

  content = kit::box(scr);
  lv_obj_set_size(content, display::WIDTH, display::HEIGHT - kTopBarH);
  lv_obj_set_pos(content, 0, kTopBarH);
  lv_obj_set_style_pad_all(content, kit::kPad, 0);

  controller::addEventListener(onEvent);
  build(controller::status().mode == controller::Mode::Idle ? Screen::Home : Screen::Brew);
  lv_timer_create(tick, kRefreshMs, nullptr);

  // Start-up logo over everything; it also swallows touches until it is gone.
  lv_obj_t* splash = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(splash);
  lv_obj_set_size(splash, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_color(splash, lv_color_hex(0x111418), 0);
  lv_obj_set_style_bg_opa(splash, LV_OPA_COVER, 0);
  lv_obj_add_flag(splash, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* logo = lv_image_create(splash);
  lv_image_set_src(logo, &mt_logo_wide);
  lv_obj_center(logo);
  lv_obj_fade_out(splash, 400, kSplashMs);
  lv_obj_delete_delayed(splash, kSplashMs + 450);
}

void go(Screen s) {
  pending = s;
  if (goQueued) return;
  goQueued = true;
  kit::later([]() {
    goQueued = false;
    build(pending);
  });
}

Screen current() { return cur; }

void setTitle(const char* text) { lv_label_set_text(titleLabel, text); }

bool fahrenheit() { return settings::current().fahrenheit; }
const char* unit() { return fahrenheit() ? "\xC2\xB0" "F" : "\xC2\xB0" "C"; }
float toDisplay(float c) { return fahrenheit() ? c * 1.8f + 32 : c; }
float fromDisplay(float d) { return fahrenheit() ? (d - 32) / 1.8f : d; }
float deltaToDisplay(float c) { return fahrenheit() ? c * 1.8f : c; }
float deltaFromDisplay(float d) { return fahrenheit() ? d / 1.8f : d; }

void fmtTemp(char* buf, size_t n, float c, int decimals) {
  snprintf(buf, n, "%.*f%s", decimals, toDisplay(c), unit());
}

void fmtTime(char* buf, size_t n, uint32_t ms) {
  uint32_t s = ms / 1000;
  if (s >= 3600) snprintf(buf, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
  else snprintf(buf, n, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

}  // namespace ui
