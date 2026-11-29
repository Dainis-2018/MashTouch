// MashTouch - ESP32-S3 touchscreen brew controller
// Copyright (C) 2026 MashTouch contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Firmware updates from the release page (GitHub Releases): looks for a
// newer version and, when the user asks, downloads and installs it.
//
// The newest release publishes manifest.json at MT_UPDATE_URL (platformio.ini):
//   {"version":"0.2.0", "url":"https://.../mashtouch-0.2.0.bin",
//    "size":1234567, "sha256":"...", "date":"2026-12-05", "notes":"..."}
// Only the X.Y.Z version is compared with MT_VERSION (custom_version), so a
// local build is never offered a release of the same or an older version.
//
// Rules:
// - Checks once a day while idle, the first one a minute after Wi-Fi joins
//   the home network (settings net.updateCheck); never in setup-AP mode.
// - Installs only when asked and only while idle; no mode can start while
//   the download runs. The size and SHA-256 must match the manifest.
// - All network work runs in its own task, so loop() never waits for it.
// - A new firmware is marked good after it has run for a while; if it
//   resets before that, the bootloader goes back to the old one.
#pragma once
#include <stdint.h>

#include <string>

namespace updater {

enum class State : uint8_t { Idle, Checking, Downloading, Restarting };

struct Status {
  State state = State::Idle;
  bool checked = false;    // a check has succeeded since boot
  bool available = false;  // the newest release is newer than this firmware
  std::string latest;      // newest release, e.g. "0.2.0"
  std::string date;        // its date, e.g. "2026-12-05"
  std::string notes;       // its release notes
  uint32_t size = 0;       // its firmware size, bytes
  uint8_t pct = 0;         // download progress
  std::string error;       // last check or install error, empty = none
  uint32_t checkedAgoS = 0;
};

void begin();
void loop();
Status status();

// False when no update URL is built in.
bool enabled();
// Look for a newer release now. False (and lastError()) when refused.
bool check();
// Download and install the newest release (after a check found it).
bool install();
// A check or a download is running.
bool busy();
const char* lastError();
const char* stateName(State s);

}  // namespace updater
