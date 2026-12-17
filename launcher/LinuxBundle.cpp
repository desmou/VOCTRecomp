// SPDX-License-Identifier: GPL-3.0-only
#include "LinuxBundle.h"
#include "linux_assets.h"
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include <zlib.h>

namespace fs = std::filesystem;

namespace {
fs::path home() {
    const char* value = std::getenv("HOME");
    if (!value || !*value) throw std::runtime_error("HOME is not set: the launcher cannot tell where your home folder is.");
    return value;
}
fs::path data_home() {
    const char* value = std::getenv("XDG_DATA_HOME");
    return value && *value == '/' ? fs::path(value) : home() / ".local/share";
}
} // namespace

namespace bundle {
fs::path executable() {
    std::error_code ec;
    const fs::path self = fs::read_symlink("/proc/self/exe", ec);
    if (ec || self.empty()) throw std::runtime_error("Linux could not locate the launcher.");
    return self;
}

namespace {
const char* const broken = "This launcher's embedded files are damaged. Download it again.";
constexpr char magic[8] = {'V', 'O', 'C', 'T', 'S', 'R', 'C', '1'};

struct Bytes {
    std::vector<uint8_t> data;
    size_t size() const { return data.size(); }
    uint32_t u16(size_t at) const { need(at, 2); return data[at] | data[at + 1] << 8; }
    uint32_t u32(size_t at) const { need(at, 4); return u16(at) | u16(at + 2) << 16; }
    void need(size_t at, size_t count) const { if (at > size() || count > size() - at) throw std::runtime_error(broken); }
};

// The zip package.py puts after the program: its bytes, then their count (8 bytes, little-endian) and the magic.
Bytes carried() {
    std::ifstream self(executable(), std::ios::binary | std::ios::ate);
    if (!self) throw std::runtime_error("The launcher could not read its own file.");
    const auto end = static_cast<uint64_t>(self.tellg());
    uint8_t tail[16];
    if (end < 16 || !self.seekg(std::streamoff(end - 16)) || !self.read(reinterpret_cast<char*>(tail), 16) ||
        std::memcmp(tail + 8, magic, 8) != 0)
        throw std::runtime_error("This launcher is missing its embedded files.");
    uint64_t size = 0;
    for (int i = 7; i >= 0; --i) size = size << 8 | tail[i];
    if (size < 22 || size > end - 16 || size > (256u << 20)) throw std::runtime_error(broken);
    Bytes zip;
    zip.data.resize(size_t(size));
    if (!self.seekg(std::streamoff(end - 16 - size)) || !self.read(reinterpret_cast<char*>(zip.data.data()), std::streamsize(size)))
        throw std::runtime_error(broken);
    return zip;
}

// A name from the zip as a path under the folder: forward slashes, no way out of the folder (as WindowsBundle.cpp).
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
        if (part == "." || part == "..") throw std::runtime_error(broken);
        start = end + 1;
    }
    return fs::path(name);
}

std::vector<uint8_t> inflated(const Bytes& zip, size_t at, size_t packed, size_t size, uint32_t method) {
    zip.need(at, packed);
    std::vector<uint8_t> out(size);
    if (method == 0) {
        if (packed != size) throw std::runtime_error(broken);
        if (size) std::memcpy(out.data(), zip.data.data() + at, size);
        return out;
    }
    if (method != 8) throw std::runtime_error(broken);
    z_stream stream{};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) throw std::runtime_error("Out of memory.");
    stream.next_in = const_cast<Bytef*>(zip.data.data() + at);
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
    const Bytes zip = carried();
    // (the archive's last record: package.py writes no comment after it)
    if (zip.u32(zip.size() - 22) != 0x06054b50) throw std::runtime_error(broken);
    const size_t count = zip.u16(zip.size() - 22 + 10);
    size_t entry = zip.u32(zip.size() - 22 + 16);
    for (size_t i = 0; i < count; ++i) {
        if (zip.u32(entry) != 0x02014b50) throw std::runtime_error(broken);
        const uint32_t method = zip.u16(entry + 10), crc = zip.u32(entry + 16);
        const size_t packed = zip.u32(entry + 20), size = zip.u32(entry + 24), name_size = zip.u16(entry + 28);
        const size_t local = zip.u32(entry + 42);
        zip.need(entry + 46, name_size);
        const std::string name(reinterpret_cast<const char*>(zip.data.data() + entry + 46), name_size);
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
    return fs::is_regular_file(folder / "unpacked.txt", ec) && fs::is_regular_file(folder / "scripts/build_game.py", ec) &&
           fs::is_regular_file(folder / "scripts/prepare_linux.sh", ec);
}

void unpack_support(const fs::path& folder) {
    if (have_support(folder)) return;
    const char* const unwritable = "The launcher could not write its files in its Data folder. Keep it in a folder of your own.";
    try {
        fs::create_directories(folder.parent_path());
        fs::path stage = folder;
        stage += "." + std::to_string(getpid()) + ".tmp";
        std::error_code ec;
        fs::remove_all(stage, ec);
        fs::remove_all(folder, ec); // (one that was cut short)
        extract(stage);
        std::ofstream(stage / "unpacked.txt") << "complete\n";
        fs::rename(stage, folder, ec);
        if (ec) {
            // (another launcher of this folder was a moment ahead)
            fs::remove_all(stage);
            if (!have_support(folder)) throw std::runtime_error(unwritable);
        }
        // (sources of other versions of the launcher, each named by sixteen digits: nothing is kept in them)
        std::vector<fs::path> old;
        for (const auto& other : fs::directory_iterator(folder.parent_path(), ec)) {
            const std::string name = other.path().filename().string();
            if (other.path() != folder && other.is_directory(ec) && name.size() == 16 &&
                name.find_first_not_of("0123456789abcdef") == std::string::npos)
                old.push_back(other.path());
        }
        for (const auto& path : old) fs::remove_all(path, ec);
    } catch (const fs::filesystem_error&) {
        throw std::runtime_error(unwritable);
    }
}
} // namespace bundle

namespace install {
fs::path standard_program() { return home() / ".local/bin/virtual-on-cyber-troopers-recomp"; }
fs::path standard_data() { return data_home() / "Virtual On Cyber Troopers Recomp"; }

bool is_standard(const fs::path& program) {
    std::error_code ec;
    return fs::equivalent(program, standard_program(), ec);
}

namespace {
void write_file(const fs::path& path, const void* data, size_t size, mode_t mode) {
    fs::create_directories(path.parent_path());
    fs::path temp = path;
    temp += "." + std::to_string(getpid()) + ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(static_cast<const char*>(data), std::streamsize(size));
        out.close();
        if (!out) throw std::runtime_error("Could not write " + path.string());
    }
    chmod(temp.c_str(), mode);
    std::error_code ec;
    fs::rename(temp, path, ec);
    if (ec) {
        fs::remove(temp, ec);
        throw std::runtime_error("Could not write " + path.string());
    }
}
// A value of a .desktop file's Exec line: in double quotes, with the characters it gives a meaning to escaped
std::string exec_argument(const std::string& value) {
    std::string out = "\"";
    for (char ch : value) {
        if (ch == '"' || ch == '`' || ch == '$' || ch == '\\') out += "\\\\";
        if (ch == '%') out += '%';
        out += ch;
    }
    return out + "\"";
}
} // namespace

fs::path install_standard() {
    const fs::path program = standard_program();
    std::ifstream self(bundle::executable(), std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(self)), std::istreambuf_iterator<char>());
    if (bytes.empty()) throw std::runtime_error("The launcher could not read its own file.");
    if (!is_standard(bundle::executable())) write_file(program, bytes.data(), bytes.size(), 0755);
    fs::create_directories(standard_data());
    const fs::path icon = data_home() / "icons/hicolor/256x256/apps/virtual-on-cyber-troopers-recomp.png";
    write_file(icon, launcher_icon_png, launcher_icon_png_size, 0644);
    const std::string entry = "[Desktop Entry]\nType=Application\nName=Virtual On Cyber Troopers Recomp\n"
                              "Comment=Virtual On: Cyber Troopers for the Sega Saturn, built from your own disc\n"
                              "Exec=" + exec_argument(program.string()) + " %f\nIcon=virtual-on-cyber-troopers-recomp\nTerminal=false\n"
                              "Categories=Game;\nStartupWMClass=virtual-on-cyber-troopers-recomp\n";
    write_file(data_home() / "applications/virtual-on-cyber-troopers-recomp.desktop", entry.data(), entry.size(), 0644);
    return program;
}

void open(const fs::path& program, const fs::path& disc) {
    const pid_t child = fork();
    if (child < 0) throw std::runtime_error("Linux could not start the launcher.");
    if (child == 0) {
        // (on its own: its own session, and a second fork so that nothing waits for it)
        setsid();
        if (fork() != 0) _exit(0);
        if (disc.empty())
            execl(program.c_str(), program.c_str(), static_cast<char*>(nullptr));
        else
            execl(program.c_str(), program.c_str(), disc.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    int status = 0;
    while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
}
} // namespace install
