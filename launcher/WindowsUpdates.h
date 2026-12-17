// SPDX-License-Identifier: GPL-3.0-only
// The launcher's own updates, through WinSparkle: a signed feed with each release (launcher/appcast.py), checked
// once a day or on the Build page's button, in a short-lived process of its own so a slow feed never holds up Play.
// Never under RecompLauncher, which installs every release itself; never in a build made without the update key.
#pragma once
#include <filesystem>
#include <windows.h>

namespace updates {
// Messages the check's process sends the launcher's window: may it close for an install (the answer: 1 if so), and
// the install has started (it closes)
constexpr UINT reserve_install = WM_APP + 20;
constexpr UINT installer_started = WM_APP + 21;
// Where the settings are kept (updates.ini in the data folder); managed: RecompLauncher's, so no updates at all
void set_location(const std::filesystem::path& data, bool managed);
// Whether this launcher can update itself at all
bool configured();
bool automatic();
void set_automatic(bool enabled);
// A check: `manual`, the player's (with WinSparkle's window whatever it finds); else the daily one, which says
// nothing unless there is an update
void check(HWND owner, bool manual);
void cancel();
bool owns_check(DWORD pid);
bool running();
// The check's process (--check-release)
int worker(HWND owner, bool manual, DWORD sequence);
} // namespace updates
