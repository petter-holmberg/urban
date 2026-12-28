#include "paths.h"

#include <Windows.h>
#include <ShlObj.h>
#include <cerrno>
#include <stdexcept>
#include <system_error>
#include <vector>
#include <fstream>
#include <algorithm>

namespace urban {
const std::filesystem::path& asset_directory()
{
    static const auto directory = [] {
        std::vector<wchar_t> buffer(512);
        for (;;) {
            const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (!length) {
                throw std::system_error(GetLastError(), std::system_category(), "GetModuleFileNameW");
            }
            if (length < buffer.size()) {
                return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path() / L"data";
            }
            buffer.resize(buffer.size() * 2);
        }
    }();
    return directory;
}

const std::filesystem::path& user_directory()
{
    static const auto directory = [] {
        PWSTR folder = nullptr;
        const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &folder);
        if (FAILED(result)) {
            throw std::system_error(static_cast<int>(result), std::system_category(), "LocalAppData");
        }
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> owner(folder, CoTaskMemFree);
        auto path = std::filesystem::path(folder) / L"Urban";
        std::filesystem::create_directories(path);
        return path;
    }();
    return directory;
}

File open_file(const std::filesystem::path& path, const wchar_t* mode)
{
    FILE* file = nullptr;
    const errno_t error = _wfopen_s(&file, path.c_str(), mode);
    if (error) {
        const auto utf8 = path.u8string();
        throw std::system_error(error, std::generic_category(), "Cannot open " + std::string(utf8.begin(), utf8.end()));
    }
    return File(file, std::fclose);
}

bool read_user_file(const char* name, void* data, size_t size)
{
    const auto path = user_directory() / name;
    if (!std::filesystem::exists(path)) {
        return false; // First run: keep the caller's defaults.
    }
    const auto bytes = read_binary_file(path, size);
    if (bytes.size() != size) {
        throw std::runtime_error(std::string("Invalid or unreadable user file: ") + name);
    }
    std::copy(bytes.begin(), bytes.end(), static_cast<char*>(data));
    return true;
}

void write_user_file(const char* name, const void* data, size_t size)
{
    const auto path = user_directory() / name;
    write_binary_file(path, { static_cast<const char*>(data), size });
}

std::vector<char> read_binary_file(const std::filesystem::path& path, size_t max_size)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    file.exceptions(std::ios::failbit | std::ios::badbit);
    const auto size = file.tellg();
    if (size < 0 || static_cast<uintmax_t>(size) > max_size ||
        static_cast<uintmax_t>(size) > static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error("Binary file exceeds the allowed size");
    }
    std::vector<char> bytes(static_cast<size_t>(size));
    file.seekg(0);
    if (!bytes.empty()) file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.close();
    return bytes;
}

void write_binary_file(const std::filesystem::path& path, std::span<const char> bytes)
{
    if (bytes.size() > static_cast<size_t>(std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error("Binary output exceeds the stream size limit");
    }
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.exceptions(std::ios::failbit | std::ios::badbit);
    if (!bytes.empty()) file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.close();
}
}
