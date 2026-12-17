// SPDX-License-Identifier: GPL-3.0-only
#define WIN32_LEAN_AND_MEAN
#include "WindowsBundle.h"
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <zlib.h>

namespace fs = std::filesystem;
namespace bundle {
fs::path executable() {
    wchar_t path[32768];
    DWORD size = GetModuleFileNameW(nullptr, path, 32768);
    if (!size || size == 32768) throw std::runtime_error("Windows could not locate the launcher.");
    return std::wstring(path, size);
}

std::wstring quote(const std::wstring& value) {
    std::wstring out(1, L'"');
    size_t slashes = 0;
    for (wchar_t ch : value) {
        if (ch == L'\\') { ++slashes; continue; }
        out.append(ch == L'"' ? 2 * slashes + 1 : slashes, L'\\');
        out += ch;
        slashes = 0;
    }
    out.append(2 * slashes, L'\\');
    return out + L'"';
}

namespace {
const char* const broken = "This launcher's embedded files are damaged. Download it again.";

struct Bytes {
    const uint8_t* data = nullptr;
    size_t size = 0;
    uint32_t u16(size_t at) const { need(at, 2); return data[at] | data[at + 1] << 8; }
    uint32_t u32(size_t at) const { need(at, 4); return u16(at) | u16(at + 2) << 16; }
    void need(size_t at, size_t count) const { if (at > size || count > size - at) throw std::runtime_error(broken); }
};

Bytes resource(int id) {
    HMODULE app = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(app, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    DWORD size = res ? SizeofResource(app, res) : 0;
    auto bytes = res ? static_cast<const uint8_t*>(LockResource(LoadResource(app, res))) : nullptr;
    if (!bytes || !size) throw std::runtime_error("This launcher is missing its embedded files.");
    return {bytes, size};
}

// A name from the zip as a path under the folder: forward slashes, no drive, no way out of the folder.
fs::path member(const std::string& name) {
    if (name.empty() || name.size() > 200 || name.front() == '/' || name.find("//") != std::string::npos)
        throw std::runtime_error(broken);
    for (unsigned char ch : name)
        if (ch < 32 || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|')
            throw std::runtime_error(broken);
    size_t start = 0;
    while (start <= name.size()) {
        size_t end = name.find('/', start);
        if (end == std::string::npos) end = name.size();
        const std::string part = name.substr(start, end - start);
        if (part == "." || part == ".." || (!part.empty() && (part.back() == '.' || part.back() == ' ')))
            throw std::runtime_error(broken);
        start = end + 1;
    }
    return fs::path(std::u8string(name.begin(), name.end()));
}

std::vector<uint8_t> inflated(const Bytes& zip, size_t at, size_t packed, size_t size, uint32_t method) {
    zip.need(at, packed);
    std::vector<uint8_t> out(size);
    if (method == 0) {
        if (packed != size) throw std::runtime_error(broken);
        if (size) std::memcpy(out.data(), zip.data + at, size);
        return out;
    }
    if (method != 8) throw std::runtime_error(broken);
    z_stream stream{};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) throw std::runtime_error("Windows is out of memory.");
    stream.next_in = const_cast<Bytef*>(zip.data + at);
    stream.avail_in = static_cast<uInt>(packed);
    stream.next_out = out.data();
    stream.avail_out = static_cast<uInt>(size);
    const int result = inflate(&stream, Z_FINISH);
    const bool whole = result == Z_STREAM_END && stream.total_out == size;
    inflateEnd(&stream);
    if (!whole) throw std::runtime_error(broken);
    return out;
}

void extract(const fs::path& folder) {
    const Bytes zip = resource(201);
    // (the archive's last record: package.py writes no comment after it)
    if (zip.size < 22 || zip.u32(zip.size - 22) != 0x06054b50) throw std::runtime_error(broken);
    const size_t count = zip.u16(zip.size - 22 + 10);
    size_t entry = zip.u32(zip.size - 22 + 16);
    for (size_t i = 0; i < count; ++i) {
        if (zip.u32(entry) != 0x02014b50) throw std::runtime_error(broken);
        const uint32_t method = zip.u16(entry + 10), crc = zip.u32(entry + 16);
        const size_t packed = zip.u32(entry + 20), size = zip.u32(entry + 24), name_size = zip.u16(entry + 28);
        const size_t local = zip.u32(entry + 42);
        zip.need(entry + 46, name_size);
        const std::string name(reinterpret_cast<const char*>(zip.data + entry + 46), name_size);
        entry += 46 + name_size + zip.u16(entry + 30) + zip.u16(entry + 32);
        if (!name.empty() && name.back() == '/') continue;
        if (size > (64u << 20) || zip.u32(local) != 0x04034b50) throw std::runtime_error(broken);
        const auto bytes = inflated(zip, local + 30 + zip.u16(local + 26) + zip.u16(local + 28), packed, size, method);
        if (crc32(crc32(0, nullptr, 0), bytes.data(), static_cast<uInt>(bytes.size())) != crc) throw std::runtime_error(broken);
        const fs::path target = folder / member(name);
        fs::create_directories(target.parent_path());
        std::ofstream file(target, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        file.close();
        if (!file) throw std::runtime_error("The launcher's files could not be written.");
    }
}
} // namespace

bool have_support(const fs::path& folder) {
    std::error_code ec;
    return fs::is_regular_file(folder / L"unpacked.txt", ec) && fs::is_regular_file(folder / L"scripts/build_game.py", ec) &&
           fs::is_regular_file(folder / L"scripts/prepare_windows.ps1", ec);
}

void unpack_support(const fs::path& folder) {
    if (have_support(folder)) return;
    const char* const unwritable =
        "The launcher could not write its files beside itself. Keep it in a folder of your own, such as C:\\Games\\Virtual On: Cyber Troopers, "
        "and not too deep: Windows limits a path to 259 characters.";
    try {
        fs::create_directories(folder.parent_path());
        fs::path stage = folder;
        stage += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        std::error_code ec;
        fs::remove_all(stage, ec);
        fs::remove_all(folder, ec); // (one that was cut short)
        extract(stage);
        std::ofstream(stage / L"unpacked.txt") << "complete\n";
        fs::rename(stage, folder, ec);
        if (ec) {
            // (another launcher of this folder was a moment ahead)
            fs::remove_all(stage);
            if (!have_support(folder)) throw std::runtime_error(unwritable);
        }
        // (sources of other versions of the launcher, each named by sixteen digits: nothing is kept in them)
        std::vector<fs::path> old;
        for (const auto& other : fs::directory_iterator(folder.parent_path(), ec)) {
            const std::wstring name = other.path().filename().wstring();
            if (other.path() != folder && other.is_directory(ec) && name.size() == 16 &&
                name.find_first_not_of(L"0123456789abcdef") == std::wstring::npos)
                old.push_back(other.path());
        }
        for (const auto& path : old) fs::remove_all(path, ec);
    } catch (const fs::filesystem_error&) {
        throw std::runtime_error(unwritable);
    }
}
} // namespace bundle
