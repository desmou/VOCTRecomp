// SPDX-License-Identifier: GPL-3.0-only
// The Linux launcher's own file, the port's sources it carries (a zip after the program: launcher/package.py), and
// its install for this user. The Windows launcher's counterparts are WindowsBundle.h and WindowsInstall.h.
#pragma once
#include <filesystem>
#include <string>

namespace bundle {
std::filesystem::path executable();
// Whether the sources are unpacked in this folder.
bool have_support(const std::filesystem::path& folder);
// Unpacks the sources into the folder unless they are there; other versions' folders beside it are removed.
// Throws std::runtime_error with a message for the player.
void unpack_support(const std::filesystem::path& folder);
} // namespace bundle

namespace install {
// Where a launcher installed for this user lives (~/.local/bin/virtual-on-cyber-troopers-recomp), and keeps its Data
// (~/.local/share/Virtual On Cyber Troopers Recomp)
std::filesystem::path standard_program();
std::filesystem::path standard_data();
bool is_standard(const std::filesystem::path& program);
// Copies this program there, with an entry in the applications menu and its icon. Returns the installed program.
std::filesystem::path install_standard();
// Starts a program on its own, with a disc image to set up from if one is given.
void open(const std::filesystem::path& program, const std::filesystem::path& disc = {});
} // namespace install
