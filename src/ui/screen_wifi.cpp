// MashTouch - ESP32-S3 touchscreen brew controller
// Copyright (C) 2026 MashTouch contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Wi-Fi: connection state with a QR code (join the setup access point, or
// open the web UI), network scan and connect, forget.

#include <stdio.h>

#include <string>

#include "core/settings.h"
#include "kit.h"
#include "net/wifi.h"
#include "screens.h"
#include "ui.h"

namespace ui {
namespace wifi_screen {
namespace {

lv_obj_t* statusLabel;
lv_obj_t* qr;
lv_obj_t* qrNote;
lv_obj_t* netList;
std::string shownQr;
std::string shownStatus;
bool waitingScan = false;

// Signal strength in words, with a colour.
const char* signalText(int rssi, lv_color_t& c) {
  if (rssi >= -60) {
    c = kit::good();
    return "strong";
  }
  if (rssi >= -70) {
    c = kit::good();
    return "good";
  }
  if (rssi >= -80) {
    c = kit::warn();
    return "weak";
  }
  c = kit::bad();
  return "very weak";
}

// One network: a full-width button "name ... signal, secured >". A tap
// asks for the password (secured) or connects at once (open).
void networkButton(const wifi::Network& n, bool current) {
  lv_obj_t* b = lv_button_create(netList);
  lv_obj_set_size(b, LV_PCT(100), kit::kRowH);
  lv_obj_set_style_bg_color(b, current ? kit::accent() : kit::panel(), 0);
  lv_obj_set_style_pad_hor(b, 12, 0);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(b, 10, 0);

  lv_obj_t* name = kit::label(b, n.ssid.c_str(), kit::kNormal);
  lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
  lv_obj_set_flex_grow(name, 1);

  lv_color_t c;
  const char* sig = signalText(n.rssi, c);
  lv_obj_t* s = kit::label(b, (std::string(LV_SYMBOL_WIFI " ") + sig).c_str(), kit::kSmall);
  lv_obj_set_style_text_color(s, c, 0);
  lv_obj_t* kind = kit::label(b, current ? LV_SYMBOL_OK " connected" : n.open ? "open" : "secured", kit::kSmall);
  lv_obj_set_style_text_color(kind, current ? lv_color_white() : kit::dim(), 0);
  if (!current) kit::label(b, LV_SYMBOL_RIGHT, kit::kNormal);

  std::string ssid = n.ssid;
  bool open = n.open;
  kit::onClick(b, [ssid, open, current]() {
    if (current) {
      kit::toast("Already connected to this network");
      return;
    }
    if (open) {
      wifi::connect(ssid, "");
      kit::toast(("Connecting to " + ssid + "...").c_str());
      return;
    }
    kit::editText(("Wi-Fi password for " + ssid).c_str(), "", [ssid](const std::string& pw) {
      wifi::connect(ssid, pw);
      kit::toast(("Connecting to " + ssid + "...").c_str());
    });
  });
}

void showNetworks() {
  lv_obj_clean(netList);
  std::vector<wifi::Network> nets = wifi::scanResults();
  if (nets.empty()) {
    kit::label(netList, "No networks found. Try Scan again.", kit::kSmall);
    return;
  }
  lv_obj_t* hint = kit::label(netList, "Tap a network to connect:", kit::kSmall);
  lv_obj_set_style_text_color(hint, kit::dim(), 0);
  wifi::Status w = wifi::status();
  for (const auto& n : nets) networkButton(n, w.connected && n.ssid == w.ssid);
  // The list starts below the QR card: scroll it into view.
  lv_obj_update_layout(netList);
  lv_obj_scroll_to_y(lv_obj_get_parent(netList), lv_obj_get_y(netList), LV_ANIM_ON);
}

}  // namespace

void create(lv_obj_t* root) {
  shownQr.clear();
  shownStatus.clear();
  lv_obj_t* list = kit::scrollList(root);

  lv_obj_t* top = kit::card(list);
  lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(top, 10, 0);
  lv_obj_t* left = kit::column(top);
  lv_obj_set_flex_grow(left, 1);
  lv_obj_set_width(left, LV_SIZE_CONTENT);
  statusLabel = kit::label(left, "", kit::kNormal);
  lv_label_set_long_mode(statusLabel, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(statusLabel, 290);
  qrNote = kit::label(left, "", kit::kSmall);
  lv_obj_set_style_text_color(qrNote, kit::dim(), 0);
  qr = lv_qrcode_create(top);
  lv_qrcode_set_size(qr, 130);
  lv_qrcode_set_dark_color(qr, lv_color_black());
  lv_qrcode_set_light_color(qr, lv_color_white());
  lv_obj_set_style_border_color(qr, lv_color_white(), 0);
  lv_obj_set_style_border_width(qr, 6, 0);

  lv_obj_t* r = kit::row(list);
  lv_obj_t* scan = kit::button(r, LV_SYMBOL_REFRESH " Scan networks", []() {
    wifi::startScan();
    waitingScan = true;
    lv_obj_clean(netList);
    kit::label(netList, "Scanning...", kit::kSmall);
  });
  lv_obj_set_flex_grow(scan, 1);
  lv_obj_t* forget = kit::button(r, LV_SYMBOL_TRASH " Forget", []() {
    kit::confirm("Forget the home network? The setup access point opens.", "Forget", []() { wifi::forget(); });
  });
  kit::setColor(forget, kit::dim());

  netList = kit::column(list);
  update();
}

void update() {
  wifi::Status w = wifi::status();
  char buf[200];
  std::string qrText, note;
  if (w.connected) {
    snprintf(buf, sizeof(buf), LV_SYMBOL_WIFI " %s  (%d dBm)\nhttp://%s.local\nhttp://%s", w.ssid.c_str(), w.rssi,
             w.hostname.c_str(), w.ip.c_str());
    qrText = "http://" + w.ip + "/";
    note = "Scan to open the web UI";
  } else if (w.apOn) {
    const std::string& pw = settings::current().net.apPassword;
    if (w.apOpen)
      snprintf(buf, sizeof(buf), "Setup access point:\n%s (open)\nthen open http://%s", w.apSsid.c_str(), w.apIp.c_str());
    else
      snprintf(buf, sizeof(buf), "Setup access point:\n%s\npassword: %s\nthen open http://%s", w.apSsid.c_str(),
               pw.c_str(), w.apIp.c_str());
    qrText = "WIFI:T:" + std::string(w.apOpen ? "nopass" : "WPA") + ";S:" + w.apSsid + ";P:" + (w.apOpen ? "" : pw) + ";;";
    note = w.ssid.empty() ? "Scan to join, or choose a home network below"
                          : "Could not reach " + w.ssid + "; retrying";
  } else {
    snprintf(buf, sizeof(buf), "Connecting to %s...", w.ssid.c_str());
  }
  if (buf != shownStatus) {
    shownStatus = buf;
    lv_label_set_text(statusLabel, buf);
    lv_label_set_text(qrNote, note.c_str());
  }
  if (qrText != shownQr) {
    shownQr = qrText;
    if (qrText.empty()) {
      lv_obj_add_flag(qr, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_remove_flag(qr, LV_OBJ_FLAG_HIDDEN);
      lv_qrcode_update(qr, qrText.c_str(), qrText.size());
    }
  }
  if (waitingScan && !wifi::scanning()) {
    waitingScan = false;
    showNetworks();
  }
}

}  // namespace wifi_screen
}  // namespace ui
