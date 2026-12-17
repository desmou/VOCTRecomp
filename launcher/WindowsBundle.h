// SPDX-License-Identifier: GPL-3.0-only
// The launcher's own file, and the port's sources it carries (a zip: resource 201).
#pragma once
#include <filesystem>
#include <string>
#include <windows.h>

namespace bundle {
std::filesystem::path executable();
// One argument of a Windows command line, quoted as CommandLineToArgvW reads it back.
std::wstring quote(const std::wstring& value);
// Whether the sources are unpacked in this folder.
bool have_support(const std::filesystem::path& folder);
// Unpacks the sources into the folder unless they are there; other versions' folders beside it are removed.
// Throws std::runtime_error with a message for the player.
void unpack_support(const std::filesystem::path& folder);
} // namespace bundle
