// SPDX-License-Identifier: GPL-3.0-only
// Where the launcher lives: Portable (the program and a Data folder beside it, anywhere) or Standard (installed for
// this Windows user, with a Start menu shortcut). Nothing here is used under RecompLauncher, which installs the game.
#pragma once
#include <filesystem>
#include <string>
#include <windows.h>

namespace install {
// The Standard program's folder: %LOCALAPPDATA%\Programs\Virtual On Cyber Troopers Recomp
std::filesystem::path standard_folder();
// Everything a Standard launcher and its game write: %LOCALAPPDATA%\Virtual On Cyber Troopers Recomp
std::filesystem::path standard_data();
// The Standard program itself
std::filesystem::path standard_program();
// Whether this program is the Standard one
bool is_standard(const std::filesystem::path& program);
// Copies this program to the Standard folder (over an older one) and makes the Start menu shortcut. Returns the
// installed program. Throws std::runtime_error with a message for the player.
std::filesystem::path install_standard();
// For an update: waits for the given processes to end, then puts this program in the place of `target`. Throws
// std::runtime_error with a message for the player.
void replace(const std::filesystem::path& target, DWORD launcher_pid, DWORD worker_pid);
// Starts a program, with one argument or none
void open(const std::filesystem::path& program, const std::wstring& argument = {});
} // namespace install
